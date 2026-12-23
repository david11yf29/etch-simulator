# Etch Simulator 開發步驟

> 每步都先編譯、測試通過，再 commit。

## 進度

- [x] 第 1 步：跑通骨架
- [ ] 第 2 步：補完狀態轉換
- [ ] 第 3 步：加 `toString(State)`
- [ ] 第 4 步：加 `EtchMachine` class
- [ ] 第 5 步：加指令迴圈
- [ ] 第 6 步：加感測器檢查
- [ ] 第 7 步（選做）：用 `std::thread` 回報感測值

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

## 第 7 步（選做）：用 `std::thread` 回報感測值

用 `std::thread` 持續回報感測值。

**會牽涉：** `std::mutex`、race condition

前六步穩定後再做。
