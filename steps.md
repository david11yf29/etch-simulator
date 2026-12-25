# Etch Simulator 開發步驟
 
> 每步都先編譯、測試通過，再 commit。
 
## 進度
 
- [x] 第 1 步：跑通骨架 // 建立專案骨架，確認編譯、執行、測試都能跑
- [x] 第 2 步：補完狀態轉換 // 補齊 Pumping、Processing、Alarm 的轉換規則，不合法的事件一律拒絕
- [x] 第 3 步：加 `toString(State)` // 把狀態轉成文字，才能印出 `Idle -> Pumping`
- [x] 第 4 步：加 `EtchMachine` class // 用 class 保存目前狀態，只能透過 `handle()` 改變
- [x] 第 5 步：加指令迴圈 // 從鍵盤讀取 `start`、`reset`、`quit` 來操作機台
- [x] 第 6 步：加感測器檢查 // 用 `sense` 模擬量測壓力，超過 50 mTorr 就進入 Alarm
- [x] 第 6b 步：Reset 安全檢查（interlock） // 壓力仍超標時拒絕 reset，維持在 Alarm
- [ ] 第 7a 步：感測器 thread // 背景每 500 ms 自動量測壓力，用 mutex 保護共用資料
- [ ] 第 7b 步：改用 event queue // 鍵盤和感測器只送事件，由控制 thread 統一處理並改變狀態
- [ ] 第 7c 步：安全停機 // 輸入 `quit` 時依序結束所有 thread，不卡住也不崩潰
- [ ] 第 8a 步：可抽換感測器 // 感測器抽成介面，正式執行用亂數，測試用固定數值
- [ ] 第 8b 步：寫入檔案的 log // 把時間、thread、狀態、事件寫進檔案，方便追查 Alarm 原因
- [ ] 第 8c 步：GitHub Actions 自動測試 // 每次 push 自動在 Linux 上編譯、測試並檢查 race condition
- [ ] 第 9a 步：README 和設計圖 // 用英文 README 和圖說明專案，讓別人能自行編譯執行
- [ ] 第 9b 步：除錯紀錄 // 記錄真正遇到的 bug：現象、原因、修正、預防
- [ ] 第 9c 步：面試問答與驗收 // 不看程式碼回答設計問題，並做最後驗收
 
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
 
把貼文的程式碼打進空檔案，然後執行：
 
```bash
cmake -S . -B build && cmake --build build && ./build/etch_sim && ctest --test-dir build
```
 
## 第 2 步：補完狀態轉換
 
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
 
## 第 3 步：加 `toString(State)`
 
用 `switch` 回傳名稱，log 才能印出 `Idle -> Pumping`。
 
## 第 4 步：加 `EtchMachine` class
 
- 保存目前狀態
- 提供 `bool handle(Event)`
 
**會學到：** class、`private`、`const` 方法
 
## 第 5 步：加指令迴圈
 
在 `main.cpp` 用 `std::getline` 讀取以下指令：
 
- `start`
- `reset`
- `quit`
 
## 第 6 步：加感測器檢查
 
壓力超過 50 mTorr 就觸發 `Fault`。
 
1. 先用固定數值測試
2. 再加亂數模擬
 
## 第 6b 步：Reset 安全檢查（interlock）
 
壓力仍超過 50 mTorr 時，拒絕 `Reset`，維持在 `Alarm`。
 
- 把判斷寫成獨立函式，才容易測試
- 測試兩種情況：壓力正常時可以 reset、壓力過高時不行
 
**會學到：** 安全條件與狀態轉換分開設計
 
## 第 7a 步：感測器 thread（建議 12 月底前）
 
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
 
輸入 `quit` 時，依序結束所有 thread：
 
1. 通知感測器 thread 停止，並 `join()`
2. 關閉 queue
3. 控制 thread 處理完剩餘事件後結束，並 `join()`
 
感測器 thread 改用 `condition_variable` 的 `wait_for()` 取代 `sleep_for()`，才能立刻被叫醒，不用等完 500 ms。
 
**完成標準：** 在每個狀態下輸入 `quit` 都能立即正常結束，沒有卡住或崩潰。
 
**會學到：** 物件生命週期、thread 結束順序、deadlock 預防
 
## 第 8a 步：可抽換感測器（建議 1 月下旬前）
 
定義抽象類別 `PressureSensor`，提供 `virtual double read() = 0;` 和 `virtual` destructor。
 
- `SimulatedSensor`：亂數模擬
- `FixedSensor`：固定數值，給測試使用
- 用 `std::unique_ptr<PressureSensor>` 傳入使用它的物件
 
**完成標準：** 測試不依賴亂數，能穩定重現 `Fault`。
 
**會學到：** `virtual`、多型、`std::unique_ptr`、dependency injection
 
## 第 8b 步：寫入檔案的 log（建議 1 月下旬前）
 
加一個 `Logger` class，建構時開檔，解構時自動關檔（RAII）。
 
- 格式固定為 `時間 | thread | 狀態 | 事件`
- 多個 thread 會同時寫入，需要用 `std::mutex` 保護
 
**完成標準：** 只看 log 就能找出 `Alarm` 發生前的最後幾筆事件。
 
**會學到：** RAII、`std::ofstream`、禁止複製（`= delete`）
 
## 第 8c 步：GitHub Actions 自動測試（建議 1 月下旬前）
 
每次 push 都在 Linux 上自動編譯、測試，並用 ThreadSanitizer 檢查。新增 `.github/workflows/ci.yml`：
 
```yaml
name: CI
on: [push, pull_request]
jobs:
  test:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: Build and test
        run: |
          cmake -S . -B build
          cmake --build build
          ctest --test-dir build --output-on-failure
      - name: ThreadSanitizer
        run: |
          sudo sysctl vm.mmap_rnd_bits=28   # 避免 ThreadSanitizer 在新版 Linux kernel 上啟動失敗
          cmake -S . -B build-tsan -DCMAKE_CXX_FLAGS="-fsanitize=thread -g"
          cmake --build build-tsan
          ctest --test-dir build-tsan --output-on-failure
```
 
**完成標準：** GitHub 上顯示綠色勾勾。
 
**會學到：** CI、跨平台編譯（Mac 開發、Linux 驗證）
 
## 第 9a 步：README 和設計圖（建議 1 月底前）
 
- [ ] README（英文）：專案目的、編譯方式、執行範例
- [ ] 狀態圖：所有狀態、事件和 interlock 條件
- [ ] Thread 架構圖：誰送事件、誰處理事件
- [ ] UML class diagram：主要 class 和彼此的關係
 
**完成標準：** 別人只看 README 就能編譯並執行。
 
## 第 9b 步：除錯紀錄（從第 7a 步開始邊做邊記）
 
在 `docs/debugging.md` 記錄 1–2 個開發時真正遇到的 bug，每個寫四點：
 
1. **現象**：看到什麼
2. **找原因**：用了什麼工具（log、debugger、ThreadSanitizer）、排除了哪些可能
3. **修正**：改了什麼、為什麼這樣改
4. **預防**：加了什麼測試
 
**完成標準：** 每個 bug 都能用英文在 2 分鐘內講完。
 
## 第 9c 步：面試問答與驗收（建議 1 月底前）
 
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
 
1. **Observer pattern**：`Alarm` 時同時通知 log、停機等模組（`std::function`、lambda）
2. **C# log 分析工具**：用 .NET console app 讀取 8b 的 log，統計各狀態停留時間、alarm 次數，並列出 alarm 前的最後幾筆事件
3. **Watchdog**：感測器 thread 定期回報心跳，逾時未回報就觸發 `Fault`
4. **Template 版 queue**：把 `EventQueue` 改成 `ThreadSafeQueue<T>`（template、move semantics）
 
## 進階加深（開始投履歷後才做）
 
順序：必做 → 投履歷 → 選做 → 進階。不用全部做完，依面試結果挑選：
 
- 只選一個 → 進階 1
- 排程或 deadlock 答不好 → 進階 2
- 拿到要求 I2C/SPI/UART 的面試（例如 Lam SE3）→ 進階 4
- 面試都順利 → 不用再加深，時間留給刷題
 
### 進階 1：故障注入與 log 重播
 
故意製造故障，再用 log 重現問題。
 
1. 新增 `FaultySensor`，模擬斷線、數值飄移、突然飆高
2. 新增 `ReplaySensor`，從 log 讀取壓力值並依序重播（8b 的 log 需要記錄壓力值）
 
**完成標準：** 用一份 log 就能穩定重現同一個 `Alarm`。
 
**會學到：** 可測試性設計、除錯方法
 
### 進階 2：多 chamber 排程
 
一支機械手臂服務多個 chamber，每個 chamber 有自己的狀態機。
 
1. 先做兩個 chamber，用簡單的先到先服務
2. 再加入優先順序，並處理 chamber 進入 `Alarm` 的情況
 
**完成標準：** 多片 wafer 能全部跑完，不會 deadlock；其中一個 chamber 故障時，其他仍可繼續。
 
**會學到：** 資源競爭、deadlock 預防、排程演算法
 
### 進階 3：Recipe 引擎
 
從檔案讀取多步驟配方，每步包含壓力、氣體流量和時間，依序執行。
 
**完成標準：** 換配方不用重新編譯；格式錯誤或數值超出範圍時拒絕執行，並說明原因。
 
**會學到：** 檔案解析、輸入驗證、資料驅動設計
 
### 進階 4：硬體通訊層
 
模擬 UART 封包，用來讀取感測器數值。
 
1. 定義封包格式：開頭、長度、資料、checksum
2. 處理資料不完整、checksum 錯誤和逾時重試
 
**完成標準：** 封包損壞或逾時時能重試；超過次數上限就觸發 `Fault`。
 
**會學到：** 位元操作、協定設計、逾時處理
 
### 進階 5：SECS/GEM（簡化版）
 
SECS/GEM 是設備和工廠主機通訊的半導體標準。只做最小範圍：用 TCP 連線、回報狀態變化和 alarm、接收 `start` 指令。
 
**完成標準：** 另一個程式能連線，並收到狀態變化和 alarm。README 註明這是簡化版，不是完整實作。
 
**會學到：** TCP、訊息協定實作
 
### 進階 6：效能優化
 
1. 量測事件從放進 queue 到處理完成的延遲，記錄平均值、p99 和最大值
2. 比較加鎖的 queue 和 lock-free queue（單一 producer、單一 consumer）
 
**完成標準：** 用實際數據說明哪一種較適合這個專案，以及原因。
 
**會學到：** latency 分析、`std::atomic`、memory ordering
 
