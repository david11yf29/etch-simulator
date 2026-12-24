# Etch Simulator 開發步驟

> 每步都先編譯、測試通過，再 commit。

## 進度

- [x] 第 1 步：跑通骨架
- [x] 第 2 步：補完狀態轉換
- [x] 第 3 步：加 `toString(State)`
- [x] 第 4 步：加 `EtchMachine` class
- [x] 第 5 步：加指令迴圈
- [x] 第 6 步：加感測器檢查
- [ ] 第 6b 步：Reset 安全檢查（interlock）
- [ ] 第 7a 步：感測器 thread
- [ ] 第 7b 步：改用 event queue
- [ ] 第 7c 步：安全停機
- [ ] 第 8a 步：可抽換感測器
- [ ] 第 8b 步：寫入檔案的 log
- [ ] 第 9 步：收尾（README、狀態圖、面試問答）
- [ ] 選做：Observer pattern、template 版 queue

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

## 第 9 步：收尾（建議 1 月底前）

- [ ] README：專案目的、編譯方式、執行範例
- [ ] 狀態圖和 thread 架構圖
- [ ] 設計取捨：為什麼用 queue、為什麼只有一個 thread 能改狀態、停機順序
- [ ] 不看程式碼，能口頭回答以上取捨

完成後就停手，開始投履歷。

## 選做：有時間再做

- **Observer pattern**：`Alarm` 時同時通知 log、停機等模組（`std::function`、lambda）
- **Template 版 queue**：把 `EventQueue` 改成 `ThreadSafeQueue<T>`（template、move semantics）
