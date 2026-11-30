# Abyss: Evolution

中央大學 115-1「程式語言及其應用」期末專題：以 C++20 製作的 2D 開放世界海洋生存遊戲。

**目前進度：Phase 1 — Project Foundation 已驗收（PASS_WITH_LIMITS），下一階段 Phase 2。** Ubuntu 無圖形測試與 Apple Silicon macOS 原生建置／視窗啟動已驗證；GitHub hosted CI 仍受阻。實測結果見[開發路線圖](docs/ROADMAP.md#phase-1-驗證紀錄)。

## Ubuntu：無圖形建置與測試

需要支援 C++20 的編譯器、CMake 3.22 以上及 Ninja。安裝工具後，從儲存庫根目錄執行：

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build git
cmake --preset headless-debug
cmake --build --preset headless-debug
ctest --preset headless-debug --output-on-failure
./build/headless-debug/abyss_tests
```

`headless-debug` 設定 `ABYSS_BUILD_GAME=OFF`，不會搜尋或下載 raylib，也不需要顯示伺服器、音訊或網路。`abyss_tests` 就是 CTest 執行的無圖形測試程式。

## Apple Silicon macOS：原生建置與視窗驗收

在登入桌面的**原生 arm64** 終端機上操作。第一次使用且尚未安裝 Apple 命令列工具時，先執行 `xcode-select --install` 並完成安裝。已安裝 Homebrew 的話，可用 `brew install cmake ninja` 補齊工具。請先同步要驗收的版本（已驗收版本為 main，待審版本可 checkout PR 的確切 commit），再於專案根目錄執行：

```sh
git rev-parse HEAD
uname -m
xcode-select -p
c++ --version
cmake --version
ninja --version
cmake --preset desktop-debug
cmake --build --preset desktop-debug
ctest --preset desktop-debug --output-on-failure
file build/desktop-debug/abyss
./build/desktop-debug/abyss
```

確認 `uname -m` 與 `file` 的執行檔架構皆為 `arm64`。視窗標題應為 `Abyss: Evolution`，深藍畫面上應清楚顯示 `Phase 1 - Project Foundation` 與 `Core tick: 1`。按 Esc，接著用 `echo $?` 確認正常退出（`0`）；重新啟動，再用視窗關閉按鈕確認一次。記錄 Git SHA、macOS 與編譯器版本，以及兩種關閉方式的結果。若曾用 Rosetta 建置，請使用乾淨的原生建置目錄，避免沿用 x86_64 的 CMake 快取。

## Ubuntu：選擇性建置圖形版

圖形版使用 X11。先安裝開發套件，再使用與 macOS 相同的建置及測試指令：

```sh
sudo apt install libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
cmake --preset desktop-debug
cmake --build --preset desktop-debug
ctest --preset desktop-debug --output-on-failure
./build/desktop-debug/abyss
```

執行視窗需有支援 OpenGL 的 X11 工作階段；純伺服器環境請用無圖形版。兩平台的圖形版皆在首次設定時下載固定版本的 raylib；建置完成後，啟動程式不需連網。

## 專案結構與文件

- `include/abyss/`、`src/simulation.cpp`：獨立模擬核心 `abyss_core`，由呼叫者逐步推進，目前只記錄步數。
- `src/main.cpp`：圖形程式 `abyss`，負責 raylib 視窗及繪圖。
- `tests/simulation_test.cpp`：從程式入口驗證步數與實例狀態，失敗時回傳非零離開碼。
- [正式提案](docs/proposal.pdf) · [設計](docs/DESIGN.md) · [路線圖](docs/ROADMAP.md) · [開發流程](docs/DEVELOPMENT.md) · [依賴與引用](docs/REFERENCES.md) · [AGENTS.md](AGENTS.md)

完整的早期設計討論另見 [專案筆記](https://github.com/wulukewu/ai-memory/blob/main/reference/cpp-final-project-abyss-evolution.md)（可能需要私人儲存庫權限）。
