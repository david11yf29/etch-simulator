# 面試問答與驗收

## 驗收結果

驗收日期：2026-12-29，commit `11d5c20`

| 項目 | 結果 |
|---|---|
| 一般版測試（Mac） | 32/32 通過 |
| ThreadSanitizer 版測試（Mac） | 32/32 通過，沒有警告 |
| [Linux CI](https://github.com/david11yf29/etch-simulator/actions) | 通過 |
| 各狀態安全停機 | 160 次全部正常結束，沒有卡住、崩潰或 ThreadSanitizer 警告 |

停機測試涵蓋：

- 4 個狀態：`Idle`、`Pumping`、`Processing`、`Alarm`
- 2 種結束方式：`quit` 和 Ctrl-D（EOF）
- 2 種版本：一般版和 ThreadSanitizer 版

每種組合至少 6 次，最慢 45 ms 就結束。CI 的 `ctest` 不會執行 `main.cpp`，所以主程式的停機流程是另外在 Mac 上測的。

## 面試問答

先自己講一遍，再對答案。

### Q1. 為什麼用 queue，不直接共用變數？

- 共用變數只留最新值，中間的 `Fault` 可能被蓋掉；queue 會依序保留每個事件。
- 送出和處理事件的 thread 不用互相認識，沒事件時控制 thread 會休眠，不必一直輪詢。
- 最新壓力值仍用 `std::atomic<double>` 共用，因為 interlock 只需要最新值。

### Q2. 為什麼只有一個 thread 能改變狀態？

- `EtchMachine` 不用加鎖，也不會有兩個 thread 同時改狀態。
- 事件逐一處理，行為容易推理、測試和用 log 追查。

### Q3. `lock_guard` 和 `unique_lock` 差在哪？為什麼 `wait()` 要用 `unique_lock`？

- `lock_guard`：建構時上鎖，解構時解鎖，中途不能解鎖。
- `unique_lock`：可以中途解鎖再上鎖。
- `wait()` 睡著時要放開鎖，讓別人能 `push()`，醒來再鎖回去，所以需要 `unique_lock`。

### Q4. 什麼是 spurious wakeup？怎麼處理？

- 沒有人 `notify`，`wait()` 也可能醒來。
- 處理方式是帶條件，條件不成立就繼續睡：

  ```cpp
  cv_.wait(lock, [this] { return closed_ || !queue_.empty(); });
  ```

- 帶條件也能避免漏掉通知：如果資料在 `wait()` 之前就到了，會直接往下執行。

### Q5. 停機順序是什麼？順序顛倒會怎樣？

正確順序：

1. 通知感測器 thread 停止，並 `join()`
2. 關閉 queue
3. 控制 thread 處理完剩餘事件後結束，並 `join()`

順序錯誤的後果：

- 先 `join` 控制 thread 才關 queue：它會一直等事件，主執行緒也一直等它，程式卡死。
- 先關 queue 才停感測器：不會崩潰，但之後的事件會被丟掉，可能漏掉 `Fault`。
- 忘記 `join`：`std::thread` 解構時會呼叫 `std::terminate()`。

### Q6. 哪裡用到 RAII？沒有它會發生什麼事？

- `lock_guard`／`unique_lock` 管鎖，`Logger` 的 `ofstream` 管檔案，`unique_ptr` 管感測器。
- 沒有 RAII，提早 `return` 或丟出例外時可能忘記解鎖、關檔或釋放記憶體，造成 deadlock 或資源洩漏。
- `std::thread` 是例外：C++17 不會自動 `join`，C++20 的 `std::jthread` 才會。

### Q7. 為什麼 `PressureSensor` 需要 `virtual` destructor？

- `unique_ptr<PressureSensor>` 會透過 base class 指標刪除 `SimulatedSensor`。
- 沒有 `virtual` destructor 就是 undefined behavior，常見結果是 derived class 的 destructor 沒被執行。

### Q8. 如果感測器送資料比處理還快，queue 會怎樣？你會怎麼改？

- 目前 queue 沒有上限，記憶體會持續增加，`Fault` 也會排在舊事件後面，延遲反應。
- 我會設容量上限，重複的 `PressureReady` 只留一筆，但 `Fault` 不能丟，並且優先處理。
- 目前每 500 ms 才一筆，所以還沒有這個問題。

## 可能的追問

### 製程怎麼正常完成？

- 目前主程式不會送出 `ProcessDone`，所以 `Processing` 只能因 `Fault` 離開。
- 轉換規則已實作並測試，還缺一個計時器在製程結束時送出事件。
- 直接承認這個限制，再說明做法即可。
