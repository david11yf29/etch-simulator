# Etch Simulator

用 C++17 狀態機模擬蝕刻機的運作流程。開發步驟見 [steps.md](steps.md)。

## 環境需求

- 支援 C++17 的編譯器（Clang 或 GCC）
- CMake 3.20 以上（`ctest --test-dir` 需要此版本）
- Git
- 網路連線（第一次建置會下載 GoogleTest）

安裝方式：

```bash
# macOS（CMake 需先安裝 Homebrew）
xcode-select --install
brew install cmake
```

```bash
# Ubuntu / Debian
sudo apt update && sudo apt install -y build-essential cmake git
```

## 第一次使用

```bash
# 1. 下載專案
git clone https://github.com/david11yf29/etch-simulator.git
cd etch-simulator

# 2. 產生建置檔
cmake -S . -B build

# 3. 編譯
cmake --build build

# 4. 執行主程式
./build/etch_sim

# 5. 執行測試
ctest --test-dir build --output-on-failure
```

## 修改代碼後

重新編譯，再執行主程式和測試：

```bash
cmake --build build && ./build/etch_sim && ctest --test-dir build --output-on-failure
```

## 重新建置

換電腦、搬動專案資料夾或建置出現異常時，刪掉 `build/` 重來：

```bash
rm -rf build
cmake -S . -B build && cmake --build build
```

## 專案結構

```text
CMakeLists.txt   建置設定
include/         header（宣告）
src/             核心邏輯與主程式
tests/           GoogleTest 測試
build/           建置產物（不進 git）
```
