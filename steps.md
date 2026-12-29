# Etch Simulator 導覽與開發步驟
 
> 每步都先編譯、測試通過，再 commit。
 
> 第一次接觸這個專案，先讀「專案導覽」；要動手寫，再照「重寫路線」和各步驟進行。

## 專案導覽

**一句話：** 這個程式模擬蝕刻機的「控制軟體」。背景持續量壓力，壓力一超標就進入警報，而且沒恢復安全前不准重置。

### 要解決的問題

蝕刻機在真空腔體（chamber）裡，用電漿在晶圓上刻出電路。流程是先抽真空，壓力夠低才能開始製程。控制軟體要同時做好三件事：

- **聽操作員的指令**：開始、重置、結束
- **一直盯著壓力**：不能因為在等鍵盤輸入就停止監控
- **保證安全**：任何時候出問題，都要進入警報

這裡沒有真的機台，壓力是 0–60 mTorr 的亂數，超過 50 就算異常。重點是控制邏輯，不是物理模擬。

### 核心：狀態機

機台在任何時刻只會處於四種狀態之一：

| 目前狀態 | 收到事件 | 下一個狀態 |
|---|---|---|
| `Idle` 待機 | `Start` | `Pumping` |
| `Pumping` 抽真空 | `PressureReady` | `Processing` |
| `Processing` 製程中 | `ProcessDone` | `Idle` |
| `Alarm` 警報 | `Reset`，且壓力 ≤ 50 mTorr | `Idle` |
| 任何狀態 | `Fault` | `Alarm` |

- 表上沒有的組合一律拒絕，狀態不變。
- 「壓力沒恢復就不准 `Reset`」叫做 **interlock（安全互鎖）**，避免在危險還沒解除時就重新啟動。

### 架構：三個 thread，一個 queue

```text
主執行緒（鍵盤） ── Start / Reset ──────────┐
                                            ▼
                                       EventQueue ──► 控制 thread ──► EtchMachine
                                            ▲                         （目前狀態）
感測器 thread  ── PressureReady / Fault ────┘
（每 500 ms）
```

像餐廳一樣：鍵盤和感測器是外場，只負責送單；控制 thread 是唯一的廚師，照順序處理。

**最重要的設計決定：只有控制 thread 能改變機台狀態。** 所以 `EtchMachine` 不用加鎖，也不會有兩個 thread 搶著改狀態。

另外有兩個共用的東西：

- **最新壓力值**：用 `std::atomic<double>` 保存，給 interlock 和 `sense` 指令讀取
- **`etch.log`**：用 mutex 保護，記錄每個事件，方便追查警報原因

### 流程：跟著一次警報走一遍

1. 輸入 `start`，主執行緒把 `Start` 放進 queue。
2. 控制 thread 取出事件，`Idle -> Pumping`。
3. 感測器量到 30，送出 `PressureReady`，`Pumping -> Processing`。
4. 感測器量到 55，送出 `Fault`，`Processing -> Alarm`。
5. 輸入 `reset`。最新壓力還是 55 就拒絕；降到 50 以下（含）才回到 `Idle`。
6. 輸入 `quit`，依序停止感測器、關閉 queue、等控制 thread 處理完剩餘事件。

第 6 步的順序不能亂。如果還沒關 queue 就等控制 thread 結束，它會一直等新事件，程式就卡死了。

### 程式碼地圖

建議照這個順序讀，由內而外：

| 順序 | 檔案 | 負責什麼 | 對應步驟 |
|---|---|---|---|
| 1 | `state_machine` | 純規則：狀態 + 事件 → 下一個狀態 | 1–3 |
| 2 | `etch_machine` | 記住目前狀態，並檢查 interlock | 4、6、6b |
| 3 | `event_queue` | thread 之間安全傳遞事件 | 7b |
| 4 | `pressure_sensor` | 感測器介面，正式版用亂數，測試用固定值 | 8a |
| 5 | `pressure_monitor` | 讀感測器，判斷要送 `PressureReady` 還是 `Fault` | 8a |
| 6 | `logger` | 寫入 log 檔 | 8b |
| 7 | `main.cpp` | 建立以上物件和 thread，全部接起來 | 5、7a–7c、8a–8b |

前六個編成 `etch_core` library，主程式和測試共用。規則和 thread 分開，所以大部分邏輯不用啟動 thread 就能測。

### 目前的限制

- **製程不會正常完成**：主程式沒有送出 `ProcessDone`，所以 `Processing` 只能等 `Fault` 才離開。
- **queue 沒有上限**：現在每 500 ms 一筆沒問題，資料量大時就要處理。

### 延伸閱讀

- [README.md](README.md)：編譯、執行方式和設計圖（英文）
- [docs/debugging.md](docs/debugging.md)：除錯紀錄
- [docs/interview.md](docs/interview.md)：面試問答與驗收結果

## 重寫路線

| 階段 | 目標 | 對應步驟 |
|---|---|---|
| 1. 核心規則 | 不碰 thread，完成狀態機、`EtchMachine`、interlock 和測試 | 1–4、6、6b |
| 2. 單執行緒版 | 用鍵盤輸入 `start`、`sense`、`reset`、`quit` 操作 | 5、6 |
| 3. Event queue | 先單獨測好 `EventQueue`，再接上控制 thread | 7b |
| 4. 感測器與停機 | 加入感測器 thread，同時完成安全停機 | 7a、7c、8a |
| 5. 收尾 | 加 log、CI 和文件 | 8b、8c、9a–9c |

- **7a 的 mutex 版可以略過**：7a 先用 mutex 保護 `EtchMachine`，7b 再改成 queue。重寫時可以直接做 queue 版，但要能說出為什麼 queue 比較好。`CMakeLists.txt` 設定和 ThreadSanitizer 指令仍然需要。
- **log 的毫秒要用 `milliseconds` 換算**：舊版誤用 `microseconds`，造成時間倒退，見 [docs/debugging.md](docs/debugging.md)。
- **卡住時先問自己**：「這件事該由哪個 thread 負責？」

## 進度
 
- [x] 第 1 步：跑通骨架 // 建立專案骨架，確認編譯、執行、測試都能跑
- [x] 第 2 步：補完狀態轉換 // 補齊 Pumping、Processing、Alarm 的轉換規則，不合法的事件一律拒絕
- [x] 第 3 步：加 `toString(State)` // 把狀態轉成文字，才能印出 `Idle -> Pumping`
- [x] 第 4 步：加 `EtchMachine` class // 用 class 保存目前狀態，只能透過 `handle()` 改變
- [x] 第 5 步：加指令迴圈 // 從鍵盤讀取 `start`、`reset`、`quit` 來操作機台
- [x] 第 6 步：加感測器檢查 // 用 `sense` 模擬量測壓力，超過 50 mTorr 就進入 Alarm
- [x] 第 6b 步：Reset 安全檢查（interlock） // 壓力仍超標時拒絕 reset，維持在 Alarm
- [x] 第 7a 步：感測器 thread // 背景每 500 ms 自動量測壓力，用 mutex 保護共用資料
- [x] 第 7b 步：改用 event queue // 鍵盤和感測器只送事件，由控制 thread 統一處理並改變狀態
- [x] 第 7c 步：安全停機 // 輸入 `quit` 時依序結束所有 thread，不卡住也不崩潰
- [x] 第 8a 步：可抽換感測器 // 感測器抽成介面，正式執行用亂數，測試用固定數值
- [x] 第 8b 步：寫入檔案的 log // 把時間、thread、狀態、事件寫進檔案，方便追查 Alarm 原因
- [x] 第 8c 步：GitHub Actions 自動測試 // 每次 push 自動在 Linux 上編譯、測試並檢查 race condition
- [x] 第 9a 步：README 和設計圖 // 用英文 README 和圖說明專案，讓別人能自行編譯執行
- [x] 第 9b 步：除錯紀錄 // 記錄真正遇到的 bug：現象、原因、修正、預防
- [x] 第 9c 步：面試問答與驗收 // 不看程式碼回答設計問題，並做最後驗收
 
以上全部完成，專案就算合格。以下選做，不影響投履歷：
 
- [ ] 選做 1：Observer pattern // 進入 Alarm 時，自動通知 log、停機等多個模組
- [ ] 選做 2：C# log 分析工具 // 讀取 log，統計各狀態停留時間和 alarm 次數
- [ ] 選做 3：Watchdog // 監控感測器 thread，太久沒回報就觸發 Fault
- [ ] 選做 4：template 版 queue // 把 `EventQueue` 改成可存放任何型別的 `ThreadSafeQueue<T>`
 
進階加深，開始投履歷後再依面試結果挑選：
 
- [ ] 進階 1：故障注入與 log 重播 // 模擬感測器故障，再用 log 重現同一個 Alarm
- [ ] 進階 2：多 chamber 排程 // 一支機械手臂服務多個 chamber，避免 deadlock
- [ ] 進階 3：Recipe 引擎 // 從檔案讀取製程配方，換配方不用重新編譯
- [ ] 進階 4：硬體通訊層 // 模擬 UART 封包，處理資料損壞和逾時重試
- [ ] 進階 5：SECS/GEM（簡化版） // 用 TCP 向工廠主機回報狀態和 alarm，並接收指令
- [ ] 進階 6：效能優化 // 量測事件處理延遲，比較加鎖和 lock-free queue
 
## 第 1 步：跑通骨架

### 1. 為什麼需要這一步？

- C++ 專案要先處理編譯器、CMake、測試框架和資料夾結構。這些沒設定好，後面寫的程式碼都無法驗證。
- 先用最少的程式碼確認工具能運作，之後出錯時就知道問題在新寫的程式，不在環境。

### 2. 這一步主要做什麼事情？

- 建立 `include/`、`src/`、`tests/` 和 `CMakeLists.txt`。
- 把核心邏輯編成 `etch_core` library，主程式 `etch_sim` 和測試 `etch_tests` 都連結它。
- 用 `FetchContent` 下載 GoogleTest。
- 只實作兩條規則：`Idle` 收到 `Start` 進入 `Pumping`，以及任何狀態收到 `Fault` 都進入 `Alarm`。

### 3. 這一步能解決什麼問題？

- **測不到主程式的邏輯**：邏輯放在 library，測試就能直接呼叫，不用執行整個程式。
- **環境問題和程式問題混在一起**：從第一天就能編譯、執行、測試，之後每一步都有可靠的起點。

### 實作細節

建立以下檔案：

| 檔案 | 內容 |
|---|---|
| `CMakeLists.txt` | 建置設定，包含 library、主程式和測試 |
| `include/state_machine.h` | `State`、`Event` 和 `nextState()` 的宣告 |
| `src/state_machine.cpp` | `nextState()` 的實作 |
| `src/main.cpp` | 呼叫一次 `nextState()` 並印出結果 |
| `tests/state_machine_test.cpp` | 狀態轉換的測試 |
| `.gitignore` | 忽略 `build/` |

然後執行：
 
```bash
cmake -S . -B build && cmake --build build && ./build/etch_sim && ctest --test-dir build
```

**完成標準：** 編譯沒有錯誤，程式印出 `Idle -> Pumping`，測試全部通過。

## 第 2 步：補完狀態轉換

### 1. 為什麼需要這一步？

- 第 1 步只有兩條規則，機台進入 `Pumping` 後，除了故障哪裡也去不了。
- 設備軟體不能靠「應該不會發生」。每個狀態遇到每個事件，都要有明確結果。

### 2. 這一步主要做什麼事情？

- 補上三條規則：抽真空完成、製程完成、警報重置。
- 不合法的組合回傳 `std::nullopt`，代表「拒絕，狀態不變」。
- 每條規則各寫一個測試，並測試不合法的事件會被拒絕。

### 3. 這一步能解決什麼問題？

- **不合法的操作**：例如待機時收到 `ProcessDone`，會被明確拒絕，不會讓機台進入錯誤狀態。
- **規則散落各處**：所有轉換集中在 `nextState()`，要查或要改都只看一個地方。
- **漏掉新狀態**：拿掉 `default` 後，編譯器會提醒哪個狀態還沒處理。

### 實作細節

用這段取代 `default`，每條規則各加一個測試：
 
```cpp
case State::Pumping:
    if (e == Event::PressureReady) return State::Processing;
    break;
case State::Processing:
    if (e == Event::ProcessDone) return State::Idle;
    break;
case State::Alarm:
    if (e == Event::Reset) return State::Idle;
    break;
```
 
刪掉 `default` 後，日後新增狀態卻忘了處理，編譯器會警告你。

**完成標準：** 每條規則都有測試，不合法的事件會回傳 `std::nullopt`，編譯沒有警告。

## 第 3 步：加 `toString(State)`

### 1. 為什麼需要這一步？

- `enum class` 不能直接用 `std::cout` 印出，也不會自動轉成整數。
- 就算轉成數字，看到 `0 -> 1` 也不知道機台發生了什麼事。

### 2. 這一步主要做什麼事情？

- 寫一個 `toString(State)`，用 `switch` 把每個狀態轉成名稱。
- 用測試確認四個狀態的文字都正確。
- 第 8b 步寫 log 時，會用同樣做法再加上 `toString(Event)`。

### 3. 這一步能解決什麼問題？

- **輸出看不懂**：畫面和 log 可以直接顯示 `Idle -> Pumping`。
- **文字不一致**：名稱只定義一次，不會有的地方寫 `Idle`、有的地方寫 `idle`。

### 實作細節

用 `switch` 回傳名稱，log 才能印出 `Idle -> Pumping`。

**完成標準：** 四個狀態的名稱都有測試。

## 第 4 步：加 `EtchMachine` class

### 1. 為什麼需要這一步？

- `nextState()` 只負責計算，不會記住機台現在的狀態。
- 如果把狀態放在 `main()` 的普通變數裡，任何程式碼都能直接改掉它，繞過轉換規則。

### 2. 這一步主要做什麼事情？

- 建立 `EtchMachine`，用 `private` 成員 `state_` 保存狀態，初始值是 `Idle`。
- `handle(Event)` 呼叫 `nextState()`：合法就更新狀態並回傳 `true`，不合法就維持原狀並回傳 `false`。
- `state()` 只提供讀取，宣告成 `const`。

### 3. 這一步能解決什麼問題？

- **狀態被任意修改**：外部只能送事件，不能直接指定狀態，所以規則一定會被檢查。
- **規則和資料混在一起**：`nextState()` 保持純函式，`EtchMachine` 負責記憶，兩者可以分開測試。

### 實作細節

- 保存目前狀態
- 提供 `bool handle(Event)`
 
**完成標準：** 測試涵蓋初始狀態、合法事件、不合法事件，以及走完一輪回到 `Idle`。

**會學到：** class、`private`、`const` 方法

## 第 5 步：加指令迴圈

### 1. 為什麼需要這一步？

- 到目前為止，流程都寫死在程式裡，執行一次就結束。
- 真正的機台會持續運作，並等待操作員下指令。

### 2. 這一步主要做什麼事情？

- 用迴圈搭配 `std::getline` 讀取指令，把文字轉成 `Event`，再交給 `EtchMachine`。
- 成功時印出狀態變化，被拒絕時印出原因，不認得的指令也要提示。
- 輸入 `quit` 或輸入結束（Ctrl-D）時離開迴圈。

### 3. 這一步能解決什麼問題？

- **無法互動**：可以親手操作機台，觀察合法和不合法的指令各有什麼結果。
- **輸入和邏輯混在一起**：`main.cpp` 只處理輸入輸出，狀態規則仍留在 `etch_core`。
- **輸入結束時無限迴圈**：檢查 `std::getline` 的結果，Ctrl-D 也能正常離開。

### 實作細節

在 `main.cpp` 用 `std::getline` 讀取以下指令：
 
- `start`
- `reset`
- `quit`

**完成標準：** 能用鍵盤操作機台；不合法和不認得的指令都有提示；`quit` 和 Ctrl-D 都能離開。

## 第 6 步：加感測器檢查

### 1. 為什麼需要這一步？

- 只聽操作員的指令還不夠。機台要能根據壓力自己判斷是否異常。
- 壓力過高時繼續製程，可能損壞晶圓或設備。

### 2. 這一步主要做什麼事情？

- 定義上限 `kMaxPressureMTorr = 50.0`，並在 `EtchMachine` 加上 `checkPressure()`，超標就觸發 `Fault`。
- 新增 `sense` 指令，用 0–60 mTorr 的亂數模擬一次量測。
- 用固定數值測試正常、剛好 50.0 和超標 50.1 三種情況。

第 7b 步起，超標判斷會改由感測器端送出 `Fault`，主程式就不再呼叫 `checkPressure()`。

### 3. 這一步能解決什麼問題？

- **異常沒人處理**：壓力超標時，不需要操作員介入就會進入 `Alarm`。
- **邊界不清楚**：測試明確規定剛好 50 mTorr 算正常，超過才算異常。
- **亂數很難測試**：判斷邏輯接收數值參數，測試不必依賴亂數。

### 實作細節

壓力超過 50 mTorr 就觸發 `Fault`。
 
1. 先用固定數值測試
2. 再加亂數模擬

**完成標準：** 50.0 維持原狀，50.1 進入 `Alarm`，兩者都有測試。

## 第 6b 步：Reset 安全檢查（interlock）

### 1. 為什麼需要這一步？

- 第 6 步能進入 `Alarm`，但操作員可以馬上 `reset`，就算壓力還是超標。
- 真實設備用 interlock（安全互鎖）防止這種情況：危險沒解除，就不允許重新啟動。

### 2. 這一步主要做什麼事情？

- 把安全判斷寫成獨立函式 `isPressureSafe()`。
- 加上 `EtchMachine::reset(double mTorr)`，先確認壓力安全，才送出 `Reset`。
- 被拒絕時印出目前壓力，讓操作員知道原因。

### 3. 這一步能解決什麼問題？

- **危險還在就重新啟動**：壓力恢復到 50 mTorr 以下（含）前，機台會一直停在 `Alarm`。
- **判斷標準不一致**：觸發警報和允許重置都用同一個 `isPressureSafe()`，不會各寫一套。

### 實作細節

壓力仍超過 50 mTorr 時，拒絕 `Reset`，維持在 `Alarm`。
 
- 把判斷寫成獨立函式，才容易測試
- 測試兩種情況：壓力正常時可以 reset、壓力過高時不行
 
**完成標準：** 壓力正常時可以 reset、過高時會被拒絕，兩者都有測試。

**會學到：** 安全條件與狀態轉換分開設計

## 第 7a 步：感測器 thread（建議 12 月底前）

### 1. 為什麼需要這一步？

- 第 6 步要輸入 `sense` 才會量測。程式停在 `std::getline` 等輸入時，完全沒有人在監控壓力。
- 監控必須持續進行，不能被鍵盤輸入卡住，所以需要另一個 thread。

### 2. 這一步主要做什麼事情？

- 建立感測器 thread，每 500 ms 量測一次並檢查是否超標。
- 主執行緒繼續讀取鍵盤指令，`sense` 改成顯示最新的壓力值。
- 兩個 thread 都會用到壓力值和 `EtchMachine`，所以用同一個 mutex 保護。
- 開始用 ThreadSanitizer 檢查 race condition。

### 3. 這一步能解決什麼問題？

- **等輸入時無法監控**：操作員什麼都不做，壓力超標仍會進入 `Alarm`。
- **race condition**：加鎖後，同一時間只有一個 thread 能讀寫共用資料。

這一步留下兩個問題，後面會處理：兩個 thread 都能改變狀態（7b），以及停機時可能要等完 500 ms（7c）。

### 實作細節

用 `std::thread` 每 500 ms 產生一次壓力值，存進共用變數；主執行緒照常接收指令。
 
1. 用 `std::mutex` 和 `std::lock_guard` 保護共用的壓力值和 `EtchMachine`
2. 用 `std::atomic<bool>` 通知 thread 結束
3. 離開 `main` 前一定要 `join()`，否則程式會呼叫 `std::terminate()` 而崩潰
 
`CMakeLists.txt` 加上（target 名稱依專案調整）：
 
```cmake
find_package(Threads REQUIRED)
target_link_libraries(etch_sim PRIVATE Threads::Threads)
```
 
從這一步開始，每次都用 ThreadSanitizer 檢查 race condition：
 
```bash
cmake -S . -B build-tsan -DCMAKE_CXX_FLAGS="-fsanitize=thread -g" && cmake --build build-tsan && ./build-tsan/etch_sim
```
 
**完成標準：** 感測器回報時仍可輸入指令，ThreadSanitizer 沒有警告。
 
**會學到：** `std::thread`、`std::mutex`、race condition
 
## 第 7b 步：改用 event queue（建議 1 月上旬前）

### 1. 為什麼需要這一步？

- 7a 的鍵盤和感測器都能直接改變狀態。每次使用都要記得加鎖，漏掉一次就是 race condition。
- 之後 thread 越多，就越難知道是誰、在什麼時候改了狀態。

### 2. 這一步主要做什麼事情？

- 建立 `EventQueue`，用 mutex 保護資料，用 condition variable 通知有新事件。
- 新增控制 thread，由它獨自擁有 `EtchMachine`，並依序處理事件。
- 鍵盤和感測器改成只送事件，不再直接接觸 `EtchMachine`。
- 最新壓力值用 `std::atomic<double>` 共用，給 interlock 和 `sense` 讀取。

### 3. 這一步能解決什麼問題？

- **多個 thread 搶著改狀態**：只剩控制 thread 能改，所以 `EtchMachine` 不用加鎖。
- **事件被覆蓋**：queue 依序保留每個事件，不像共用變數只留最新值。
- **空等浪費 CPU**：沒有事件時，控制 thread 會休眠，有事件才被叫醒。

### 實作細節

鍵盤和感測器都只把 `Event` 放進 queue，由控制 thread 取出並呼叫 `handle()`。
 
| Thread | 工作 |
|---|---|
| 主執行緒（鍵盤） | 送出 `Start`、`Reset` |
| 感測器 thread | 送出 `PressureReady`、`Fault` |
| 控制 thread | 唯一可以改變 `EtchMachine` 狀態的 thread |
 
`EventQueue` 先只支援 `Event`，不用寫成 template：
 
```cpp
class EventQueue {
public:
    void push(Event e);
    std::optional<Event> pop();  // 沒資料時等待；關閉且取完後回傳 std::nullopt
    void close();
private:
    std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<Event> queue_;
    bool closed_ = false;
};
```
 
- `cv_.wait()` 要帶條件，避免 spurious wakeup
- 測試程式會用到 thread，它的 target 也要連結 `Threads::Threads`
- 第 6b 步的檢查需要最新壓力值，想清楚控制 thread 要怎麼安全取得
 
**完成標準：** `EtchMachine` 不用加鎖；`EventQueue` 有單元測試，包含「關閉後仍能取完剩餘資料」。
 
**會學到：** `std::condition_variable`、`std::unique_lock`、producer-consumer
 
## 第 7c 步：安全停機（建議 1 月中旬前）

### 1. 為什麼需要這一步？

- 三個 thread 各自在等待不同的東西。直接離開 `main()`，還沒 `join` 的 `std::thread` 會讓程式崩潰。
- 結束順序錯了，程式可能永遠卡住，或漏掉最後幾筆事件。

### 2. 這一步主要做什麼事情？

- 依「先停產生事件的人，再停處理事件的人」的順序停機：感測器 → queue → 控制 thread。
- 感測器改用 `wait_for()` 等待，收到停止通知就立刻醒來。
- 在四個狀態下都測試 `quit`，也測試 Ctrl-D。

### 3. 這一步能解決什麼問題？

- **程式卡死**：先關閉 queue，控制 thread 才知道不會再有事件，可以結束。
- **漏掉事件**：queue 關閉後仍會處理完剩餘事件，不會遺失停機前的 `Fault`。
- **停機延遲**：不用等完 500 ms 的量測間隔。

### 實作細節

輸入 `quit` 時，依序結束所有 thread：
 
1. 通知感測器 thread 停止，並 `join()`
2. 關閉 queue
3. 控制 thread 處理完剩餘事件後結束，並 `join()`
 
感測器 thread 改用 `condition_variable` 的 `wait_for()` 取代 `sleep_for()`，才能立刻被叫醒，不用等完 500 ms。
 
**完成標準：** 在每個狀態下輸入 `quit` 都能立即正常結束，沒有卡住或崩潰。
 
**會學到：** 物件生命週期、thread 結束順序、deadlock 預防
 
## 第 8a 步：可抽換感測器（建議 1 月下旬前）

### 1. 為什麼需要這一步？

- 感測器的亂數寫死在 thread 裡，測試無法指定壓力，也就無法穩定重現 `Fault`。
- 未來要換成真實感測器或重播 log 時，不應該修改監控邏輯。

### 2. 這一步主要做什麼事情？

- 定義 `PressureSensor` 介面，監控程式只依賴介面，不管數值從哪裡來。
- 建立 `PressureMonitor`，負責讀取感測器、保存最新壓力，並送出 `PressureReady` 或 `Fault`。
- 正式執行傳入 `SimulatedSensor`，測試傳入 `FixedSensor`。

### 3. 這一步能解決什麼問題？

- **測試時好時壞**：固定輸入 50.1，每次都會得到 `Fault`。
- **換感測器要改很多地方**：只要新增一個實作 `read()` 的 class，再傳進去即可。
- **不確定誰負責釋放**：`std::unique_ptr` 明確表示感測器由 `PressureMonitor` 擁有。

### 實作細節

定義抽象類別 `PressureSensor`，提供 `virtual double read() = 0;` 和 `virtual` destructor。
 
- `SimulatedSensor`：亂數模擬
- `FixedSensor`：固定數值，給測試使用
- 用 `std::unique_ptr<PressureSensor>` 傳入使用它的物件
 
**完成標準：** 測試不依賴亂數，能穩定重現 `Fault`。
 
**會學到：** `virtual`、多型、`std::unique_ptr`、dependency injection
 
## 第 8b 步：寫入檔案的 log（建議 1 月下旬前）

### 1. 為什麼需要這一步？

- 畫面上的訊息關掉就消失，而且只顯示狀態變化，看不到警報前發生過什麼。
- 設備出問題時，工程師通常不在現場，只能靠 log 還原經過。

### 2. 這一步主要做什麼事情？

- 建立 `Logger`，每筆記錄寫成一行，並立即寫入檔案。
- 控制 thread 記錄每個事件和狀態變化，主執行緒記錄鍵盤輸入。
- 測試格式、多 thread 同時寫入、無法開檔，以及時間不會倒退。

### 3. 這一步能解決什麼問題？

- **查不出警報原因**：可以從 `Alarm` 往回看，找到之前的事件。
- **多個 thread 的文字混在一起**：mutex 確保一次只寫完整的一行。
- **忘記關檔**：檔案跟著 `Logger` 的生命週期自動關閉。

注意：毫秒要用 `std::chrono::milliseconds` 換算。舊版誤用 `microseconds`，造成時間倒退，見 [docs/debugging.md](docs/debugging.md)。

### 實作細節

加一個 `Logger` class，建構時開檔，解構時自動關檔（RAII）。
 
- 格式固定為 `時間 | thread | 狀態 | 事件`
- 多個 thread 會同時寫入，需要用 `std::mutex` 保護
 
**完成標準：** 只看 log 就能找出 `Alarm` 發生前的最後幾筆事件。
 
**會學到：** RAII、`std::ofstream`、禁止複製（`= delete`）
 
## 第 8c 步：GitHub Actions 自動測試（建議 1 月下旬前）

### 1. 為什麼需要這一步？

- 手動測試很容易忘記，而且只驗證了自己的 Mac。
- macOS 的 Clang 和 Linux 的 GCC 使用不同的標準函式庫。少寫一個 `#include`，可能只在其中一邊編譯失敗。

### 2. 這一步主要做什麼事情？

- 新增 GitHub Actions workflow，每次 push 和 pull request 都自動執行。
- 在全新的 Ubuntu 上編譯並執行所有測試。
- 再用 ThreadSanitizer 版本重跑一次測試。

### 3. 這一步能解決什麼問題？

- **「我的電腦可以跑」**：每次都從乾淨的環境開始，能發現漏掉的檔案或設定。
- **改壞了卻不知道**：測試失敗會直接顯示在 GitHub 上，並指出是哪個 commit。
- **race condition 太晚發現**：每次 push 都會檢查。

限制：`ctest` 不會執行 `main.cpp`，所以主程式的 thread 和停機流程仍要另外測試。

### 實作細節

每次 push 都在 Linux 上自動編譯、測試，並用 ThreadSanitizer 檢查。新增 `.github/workflows/ci.yml`：
 
```yaml
name: CI

on: [push, pull_request]

jobs:
  test:
    runs-on: ubuntu-latest
    timeout-minutes: 15
    steps:
      - uses: actions/checkout@v7

      - name: Build and test
        run: |
          cmake -S . -B build
          cmake --build build
          ctest --test-dir build --output-on-failure

      - name: ThreadSanitizer
        run: |
          # 避免 ThreadSanitizer 在新版 Linux kernel 上啟動失敗
          sudo sysctl vm.mmap_rnd_bits=28
          cmake -S . -B build-tsan -DCMAKE_CXX_FLAGS="-fsanitize=thread -g"
          cmake --build build-tsan
          ctest --test-dir build-tsan --output-on-failure
```
 
**完成標準：** GitHub 上顯示綠色勾勾。
 
**會學到：** CI、跨平台編譯（Mac 開發、Linux 驗證）
 
## 第 9a 步：README 和設計圖（建議 1 月底前）

### 1. 為什麼需要這一步？

- 程式寫得再好，別人看不懂或跑不起來，就無法評估它。
- 面試官通常先看 README，再決定要不要看程式碼。

### 2. 這一步主要做什麼事情？

- 用英文說明專案目的、安裝需求、編譯方式和執行範例。
- 用 Mermaid 畫出狀態圖、thread 架構圖和 class diagram，GitHub 會直接顯示。
- 誠實寫出限制，例如壓力是亂數、主程式還不會送出 `ProcessDone`。

### 3. 這一步能解決什麼問題？

- **別人無法執行**：照著 README 的指令，就能從零開始編譯並執行。
- **架構難以理解**：看圖就能知道誰送事件、誰改變狀態，不用先讀完程式碼。
- **對專案的期待有落差**：清楚說明這是學習用的模擬器。

### 實作細節

- [ ] README（英文）：專案目的、編譯方式、執行範例
- [ ] 狀態圖：所有狀態、事件和 interlock 條件
- [ ] Thread 架構圖：誰送事件、誰處理事件
- [ ] UML class diagram：主要 class 和彼此的關係
 
**完成標準：** 別人只看 README 就能編譯並執行。
 
## 第 9b 步：除錯紀錄（從第 7a 步開始邊做邊記）

### 1. 為什麼需要這一步？

- 面試常問「你遇過最難的 bug 是什麼」。沒有記錄，過幾週就會忘記細節。
- 寫下來也能確認自己真的找到了原因，而不是碰巧修好。

### 2. 這一步主要做什麼事情？

- 挑選真正遇到的 bug，寫下現象、找原因、修正和預防。
- 附上 log、commit 或測試作為證據。
- 換回舊程式碼執行新測試，確認它真的會失敗。

### 3. 這一步能解決什麼問題？

- **說不清楚除錯過程**：有固定結構，就能在 2 分鐘內講完。
- **同樣的 bug 再次出現**：新增的測試會擋住它。
- **回答缺乏說服力**：有實際的 log 和 commit 可以佐證。

### 實作細節

在 `docs/debugging.md` 記錄 1–2 個開發時真正遇到的 bug，每個寫四點：
 
1. **現象**：看到什麼
2. **找原因**：用了什麼工具（log、debugger、ThreadSanitizer）、排除了哪些可能
3. **修正**：改了什麼、為什麼這樣改
4. **預防**：加了什麼測試
 
**完成標準：** 每個 bug 都能用英文在 2 分鐘內講完。
 
## 第 9c 步：面試問答與驗收（建議 1 月底前）

### 1. 為什麼需要這一步？

- 能寫出來不代表能解釋清楚。面試看重的是為什麼這樣設計，以及有哪些取捨。
- 專案也需要明確的終點，否則會一直加功能，延後投履歷。

### 2. 這一步主要做什麼事情？

- 不看程式碼，口頭回答八個設計問題，講不清楚的就回去看對應的步驟。
- 執行最後驗收：所有測試、ThreadSanitizer，以及四個狀態下的停機。
- 參考答案和上次的驗收結果在 [docs/interview.md](docs/interview.md)，先自己回答再對照。

### 3. 這一步能解決什麼問題？

- **只會寫、不會講**：提早找出自己沒真正理解的地方。
- **不知道何時算完成**：有明確的驗收條件，通過就停手。
- **最後才發現問題**：投履歷前，先確認整個專案都能正常運作。

### 實作細節

不看程式碼，口頭回答：
 
- [ ] 為什麼用 queue，不直接共用變數？
- [ ] 為什麼只有一個 thread 能改變狀態？
- [ ] `lock_guard` 和 `unique_lock` 差在哪？為什麼 `wait()` 要用 `unique_lock`？
- [ ] 什麼是 spurious wakeup？怎麼處理？
- [ ] 停機順序是什麼？順序顛倒會怎樣？
- [ ] 哪裡用到 RAII？沒有它會發生什麼事？
- [ ] 為什麼 `PressureSensor` 需要 `virtual` destructor？
- [ ] 如果感測器送資料比處理還快，queue 會怎樣？你會怎麼改？
 
最後驗收：
 
- [ ] 所有測試通過，ThreadSanitizer 沒有警告
- [ ] 在每個狀態下都能安全停機
- [ ] 以上問題都能清楚回答
 
**驗收通過就停手，2 月開始投履歷。**
 
## 選做（第 9c 步完成後才做，依順序）
 

### 選做 1：Observer pattern

#### 1. 為什麼需要這一步？

- 進入 `Alarm` 時，印訊息和寫 log 都直接寫在控制 thread 的迴圈裡。
- 之後要再加蜂鳴器、停機或通知主機，就得一直修改同一段程式碼。

#### 2. 這一步主要做什麼事情？

- 讓其他模組可以登記「進入 `Alarm` 時要做什麼」。
- 狀態變成 `Alarm` 時，依序呼叫所有登記的函式。
- 把警報訊息和警報 log 改成其中兩個模組；一般事件的 log 維持原樣。

#### 3. 這一步能解決什麼問題？

- **控制邏輯越來越長**：新增反應只要多登記一個函式，不用修改控制 thread。
- **模組互相綁死**：控制 thread 不需要知道有哪些模組。
- **通知難以測試**：測試可以登記一個假的函式，確認它有被呼叫。

#### 實作細節

- `Alarm` 時同時通知 log、停機等模組
- 用 `std::vector<std::function<void()>>` 保存登記的函式，再用 lambda 登記
- 只在「進入」`Alarm` 時通知一次；已經在 `Alarm` 又收到 `Fault` 時不重複通知
- 登記的函式會在控制 thread 上執行，所以不能做太久，也不能在裡面 `join` 控制 thread，否則會 deadlock

**完成標準：** 新增一個通知模組時，不用修改控制 thread；測試確認每次進入 `Alarm` 只通知一次。

**會學到：** `std::function`、lambda、Observer pattern

### 選做 2：C# log 分析工具

#### 1. 為什麼需要這一步？

- log 能還原經過，但資料一多，用眼睛找很慢，也看不出整體趨勢。
- 很多設備公司的上位機和工具使用 C#，這能展示你可以跨語言處理資料。

#### 2. 這一步主要做什麼事情？

- 用 .NET console app 逐行讀取 `etch.log`，拆成時間、thread、狀態和事件。
- 統計各狀態停留多久、進入 `Alarm` 幾次。
- 列出每次進入 `Alarm` 前的最後幾筆事件。

#### 3. 這一步能解決什麼問題？

- **人工看 log 太慢**：一個指令就能得到摘要。
- **看不出趨勢**：能比較停留時間和 alarm 次數，而不是只看單一事件。
- **排查時漏看線索**：自動列出每次警報前發生的事。

#### 實作細節

- 用 .NET console app 讀取 8b 的 log，統計各狀態停留時間、alarm 次數，並列出 alarm 前的最後幾筆事件
- 狀態欄位有兩種格式：狀態改變時是 `Idle -> Pumping`，沒改變時是 `Idle`
- 鍵盤輸入的狀態欄位是 `-`，計算停留時間時要略過
- 只有從其他狀態「變成」`Alarm` 才算一次；`Alarm` 期間的 `Fault` 不能重複計算
- log 會累加多次執行的紀錄，兩次執行之間的空檔不能算進停留時間。log 目前沒有啟動標記，建議先在程式啟動時多寫一行
- 遇到格式錯誤的行要略過並提示，不能直接崩潰

**完成標準：** 用一份內容已知的小型 log 測試，統計結果和手算相同。

**會學到：** C#、檔案解析、LINQ

### 選做 3：Watchdog

#### 1. 為什麼需要這一步？

- 感測器 thread 如果卡住，就不會再送出任何事件。
- 系統會以為一切正常，但其實已經沒有人在監控壓力。沒有消息不等於安全。

#### 2. 這一步主要做什麼事情？

- 感測器每次量測後，更新「最後回報時間」。
- 另一個 watchdog thread 定期檢查，太久沒更新就送出 `Fault`。

#### 3. 這一步能解決什麼問題？

- **感測器無聲失效**：逾時就進入 `Alarm`，不會在沒有監控的情況下繼續製程。
- **用舊資料做判斷**：可以分辨壓力是剛量到的，還是很久以前留下的。

#### 實作細節

- 感測器 thread 定期回報心跳，逾時未回報就觸發 `Fault`
- 逾時要比量測間隔長，例如 500 ms 量一次，就設 2 秒，避免誤報
- 時間用 `std::chrono::steady_clock`，不受系統校時影響
- interlock 也要檢查資料是否過期。否則感測器卡住前的最後一筆若是正常值，`reset` 仍會被允許
- watchdog 也要能安全停機，並在關閉 queue 之前 `join`
- 如果感測器真的卡在 `read()` 裡，`join()` 也會跟著卡住，所以 `read()` 本身也需要逾時

**完成標準：** 用會停止回報的假感測器測試：逾時後進入 `Alarm`，而且在恢復回報前不能 `reset`。

**會學到：** 心跳監控、`steady_clock`、fail-safe 設計

### 選做 4：Template 版 queue

#### 1. 為什麼需要這一步？

- `EventQueue` 只能放 `Event`。想傳壓力值、log 或指令時，就得再寫一個幾乎相同的 class。
- 加鎖和等待的邏輯很容易寫錯，不應該複製好幾份。

#### 2. 這一步主要做什麼事情？

- 把 `EventQueue` 改寫成 `ThreadSafeQueue<T>`，邏輯不變，只把 `Event` 換成型別參數。
- 支援不能複製、只能移動的型別，例如 `std::unique_ptr`。

#### 3. 這一步能解決什麼問題？

- **重複的程式碼**：同一份經過測試的 queue，可以用在任何型別。
- **不必要的複製**：用 move 傳遞大型資料，減少成本。

#### 實作細節

- 把 `EventQueue` 改成 `ThreadSafeQueue<T>`（template、move semantics）
- template 的實作要放在 header，否則連結時會找不到定義
- `push(T value)` 和 `pop()` 都用 `std::move` 移動資料
- 保留 `using EventQueue = ThreadSafeQueue<Event>;`，現有程式碼和測試就不用改

**完成標準：** 原有的 `EventQueue` 測試不用修改就能通過，並新增 `ThreadSafeQueue<std::unique_ptr<int>>` 的測試。

**會學到：** template、move semantics

## 進階加深（開始投履歷後才做）
 
順序：必做 → 投履歷 → 選做 → 進階。不用全部做完，依面試結果挑選：
 
- 只選一個 → 進階 1
- 排程或 deadlock 答不好 → 進階 2
- 拿到要求 I2C/SPI/UART 的面試（例如 Lam SE3）→ 進階 4
- 面試都順利 → 不用再加深，時間留給刷題
 
### 進階 1：故障注入與 log 重播

#### 1. 為什麼需要這一步？

- 亂數感測器只會產生隨機壓力，無法模擬斷線、飄移這類真實故障。
- 現場問題常常難以重現。無法重現，就無法確認是否真的修好。

#### 2. 這一步主要做什麼事情？

- 做一個能依設定產生各種故障的感測器。
- 做一個能從 log 讀取壓力並依序重播的感測器。
- 兩者都實作第 8a 步的 `PressureSensor`，可以直接替換現有的感測器。

#### 3. 這一步能解決什麼問題？

- **故障情境沒測過**：可以主動測試斷線、飄移和突然飆高。
- **bug 無法重現**：用同一份 log，每次都會得到相同結果。
- **不確定是否修好**：修正前後重播同一份 log，直接比較結果。

#### 實作細節

故意製造故障，再用 log 重現問題。
 
1. 新增 `FaultySensor`，模擬斷線、數值飄移、突然飆高
2. 新增 `ReplaySensor`，從 log 讀取壓力值並依序重播（8b 的 log 需要記錄壓力值）

實作時要注意：

- 目前的 log 沒有壓力值，要先加上這個欄位，並同步更新格式測試
- 目前的 `read()` 只能回傳 `double`，無法表示斷線。可以改成 `std::optional<double>`，並讓 `PressureMonitor` 在沒有數值時送出 `Fault`；這是唯一需要改到監控邏輯的地方
- 重播測試直接呼叫 `poll()`，不用真的等待 500 ms
- 鍵盤指令也會影響結果，重現時要連同 `start`、`reset` 的順序一起重播

**完成標準：** 用一份 log 就能穩定重現同一個 `Alarm`。
 
**會學到：** 可測試性設計、除錯方法
 
### 進階 2：多 chamber 排程

#### 1. 為什麼需要這一步？

- 真實設備通常有多個 chamber 共用一支機械手臂，產能取決於怎麼安排順序。
- 多個工作搶同一個資源，是 deadlock 最典型的來源。

#### 2. 這一步主要做什麼事情？

- 每個 chamber 有自己的 `EtchMachine`，手臂是共用資源。
- 由排程器決定手臂下一個服務誰。
- 處理其中一個 chamber 故障的情況。

#### 3. 這一步能解決什麼問題？

- **資源衝突**：手臂同一時間只服務一個 chamber。
- **互相等待而卡死**：例如手臂拿著 wafer 等 chamber 清空，chamber 又在等手臂來取片。
- **一個故障拖垮全部**：故障的 chamber 會被跳過，其他繼續運作。

#### 實作細節

一支機械手臂服務多個 chamber，每個 chamber 有自己的狀態機。
 
1. 先做兩個 chamber，用簡單的先到先服務
2. 再加入優先順序，並處理 chamber 進入 `Alarm` 的情況

實作時要注意：

- 要先有 `ProcessDone`：目前主程式不會送出，wafer 永遠做不完
- 沿用「單一控制 thread」的設計，由排程器獨自決定手臂動作，就不需要替手臂加鎖
- `Event` 要能分辨來自哪個 chamber，例如包成 `{chamberId, event}`
- 放片前先確認目標 chamber 是空的，避免手臂拿著 wafer 無處可放

**完成標準：** 多片 wafer 能全部跑完，不會 deadlock；其中一個 chamber 故障時，其他仍可繼續。
 
**會學到：** 資源競爭、deadlock 預防、排程演算法
 
### 進階 3：Recipe 引擎

#### 1. 為什麼需要這一步？

- 目前壓力上限寫死在程式裡，製程也沒有步驟和時間的概念。
- 工廠會針對不同產品使用不同配方，不可能每次都重新編譯軟體。

#### 2. 這一步主要做什麼事情？

- 定義配方檔格式，每一步包含壓力、氣體流量和時間。
- 載入時先檢查全部內容，通過後才能執行。
- 依序執行每一步，全部完成後送出 `ProcessDone`。

#### 3. 這一步能解決什麼問題？

- **換配方要改程式**：只要換一個檔案。
- **錯誤的配方造成危險**：開始前就拒絕，不會執行到一半才發現。
- **製程不會正常完成**：配方跑完就送出 `ProcessDone`，補上目前主程式的限制。

#### 實作細節

從檔案讀取多步驟配方，每步包含壓力、氣體流量和時間，依序執行。

實作時要注意：

- 格式從簡單開始，例如 CSV，一行一個步驟
- 錯誤訊息要包含行號和原因，例如 `line 3: pressure 80 exceeds 50 mTorr`
- 計時不要在控制 thread 裡 `sleep`，否則 `Fault` 會來不及處理。改用計時器 thread 送出事件
- 進入 `Alarm` 時要中止配方，之前還沒觸發的計時也要作廢

**完成標準：** 換配方不用重新編譯；格式錯誤或數值超出範圍時拒絕執行，並說明原因。
 
**會學到：** 檔案解析、輸入驗證、資料驅動設計
 
### 進階 4：硬體通訊層

#### 1. 為什麼需要這一步？

- 目前直接呼叫 `read()` 就能拿到數值，但真實感測器是透過 UART 這類介面傳送位元組。
- 傳輸過程中，資料可能不完整、損壞或沒有回應。

#### 2. 這一步主要做什麼事情？

- 定義封包格式，並實作編碼和解碼。
- 用模擬的 UART 傳送資料，並能刻意製造錯誤。
- 做一個 `UartSensor`，實作 `PressureSensor`，把通訊細節藏在裡面。

#### 3. 這一步能解決什麼問題？

- **讀到錯誤數值**：checksum 不符就丟棄，不會拿來判斷壓力。
- **偶發錯誤造成停機**：先重試，連續失敗才觸發 `Fault`。
- **無限等待**：逾時就放棄這次讀取，不會卡住感測器 thread。

#### 實作細節

模擬 UART 封包，用來讀取感測器數值。
 
1. 定義封包格式：開頭、長度、資料、checksum
2. 處理資料不完整、checksum 錯誤和逾時重試

實作時要注意：

- 資料可能分成好幾段抵達，解碼器要能逐位元組處理，並在出錯後重新找到封包開頭
- 明確定義位元組順序（endianness），不要直接把 `struct` 複製成位元組，因為可能有 padding
- 重試的總時間要小於量測間隔；如果做了 watchdog，也要小於它的逾時
- 讀取失敗要能和正常數值區分，做法和進階 1 的 `std::optional<double>` 相同

**完成標準：** 封包損壞或逾時時能重試；超過次數上限就觸發 `Fault`。
 
**會學到：** 位元操作、協定設計、逾時處理
 
### 進階 5：SECS/GEM（簡化版）

#### 1. 為什麼需要這一步？

- 工廠的設備不會只靠鍵盤操作，主機要能遠端監控狀態並下達指令。
- SECS/GEM 是半導體設備常見的通訊標準，了解基本概念對面試有幫助。

#### 2. 這一步主要做什麼事情？

- 用 TCP 建立連線，讓另一個程式扮演工廠主機。
- 狀態改變或發生 alarm 時，主動通知主機。
- 接收主機的 `start` 指令，轉成 `Event` 放進 queue。

#### 3. 這一步能解決什麼問題？

- **只能在現場操作**：主機可以遠端啟動並查看狀態。
- **警報沒人知道**：發生 alarm 時立即通知主機。
- **多一個操作來源就要改架構**：網路 thread 只送事件，狀態仍然只由控制 thread 改變。

#### 實作細節

SECS/GEM 是設備和工廠主機通訊的半導體標準。只做最小範圍：用 TCP 連線、回報狀態變化和 alarm、接收 `start` 指令。

實作時要注意：

- 相關標準：SECS-II（SEMI E5）定義訊息內容、GEM（E30）定義設備行為、HSMS（E37）定義 TCP 傳輸
- 先用自訂的文字訊息完成流程，有餘力再實作一小部分真正的 HSMS 格式
- TCP 是連續的位元組，不保證一次收到一則完整訊息，要自己定義訊息邊界，例如長度開頭或換行
- 傳送不能卡住控制 thread，由網路 thread 負責傳送
- 斷線不能影響機台運作；停機時也要能中斷正在等待的網路讀取
- 沒有身分驗證，所以只監聽 `127.0.0.1`

**完成標準：** 另一個程式能連線，並收到狀態變化和 alarm。README 註明這是簡化版，不是完整實作。
 
**會學到：** TCP、訊息協定實作
 
### 進階 6：效能優化

#### 1. 為什麼需要這一步？

- 「lock-free 比較快」不一定成立，要用數據判斷。
- 設備控制不只看平均速度，更在意最慢的情況，因為 `Fault` 晚處理就有風險。

#### 2. 這一步主要做什麼事情？

- 替每個事件記錄放入和處理完成的時間，統計延遲。
- 實作單一 producer、單一 consumer 的 lock-free queue。
- 用相同的負載比較兩種 queue。

#### 3. 這一步能解決什麼問題？

- **靠感覺優化**：用平均值、p99 和最大值做決定。
- **找錯瓶頸**：可能發現時間其實花在寫 log，而不是加鎖。
- **過度設計**：每 500 ms 才一個事件，數據很可能支持繼續使用加鎖版本，這也是有價值的結論。

#### 實作細節

1. 量測事件從放進 queue 到處理完成的延遲，記錄平均值、p99 和最大值
2. 比較加鎖的 queue 和 lock-free queue（單一 producer、單一 consumer）

實作時要注意：

- 本專案有鍵盤和感測器兩個 producer，不能直接共用一個單一 producer 的 queue。要各用一個，或只在獨立的效能測試中比較
- 用 Release 版（`-DCMAKE_BUILD_TYPE=Release`）量測，不要用 ThreadSanitizer 版
- 時間用 `std::chrono::steady_clock`，並重複多次，避免單次結果誤導
- 量測時把 log 和畫面輸出分開，否則會蓋過 queue 的差異
- lock-free 版沒有資料時，要說明是持續檢查（耗 CPU）還是休眠（多一點延遲），兩者要公平比較
- lock-free 版也要用 ThreadSanitizer 測試正確性

**完成標準：** 用實際數據說明哪一種較適合這個專案，以及原因。
 
**會學到：** latency 分析、`std::atomic`、memory ordering
 
