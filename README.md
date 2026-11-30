# Abyss: Evolution

中央大學 115-1「程式語言及其應用」期末專題：以 C++20 製作的 2D 開放世界海洋生存遊戲。

**目前進度：Phase 2 — 可玩原型（Playable Prototype），待人工審查與 macOS 試玩。** 玩家可用滑鼠游動、攝食與成長，周圍有自主群游的魚。見 [Linux 遊戲截圖](docs/evidence/phase-2-after.png)與[驗證紀錄](docs/ROADMAP.md#phase-2-驗證紀錄)。

## 怎麼玩

- 把滑鼠移向想游的方向；滑鼠靠近玩家時會減速。淺綠、帶圓環的是玩家，青色的是自主魚群。
- 游向琥珀色浮游生物。攝食後，左上方的 `ENERGY` 能量、`SIZE` 體型和 `FED` 攝食次數會更新。
- 沿水域探索，觀察魚群在不同位置聚散與轉向。能量會隨時間消耗，Prototype 中降至 0 仍可游動及進食。Esc 或視窗關閉按鈕退出。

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

```sh
cmake --preset headless-release
cmake --build --preset headless-release
ctest --preset headless-release --output-on-failure
```

## Apple Silicon macOS：原生建置與試玩

在登入桌面的**原生 arm64** 終端機上操作。第一次使用且尚未安裝 Apple 命令列工具時，先執行 `xcode-select --install` 並完成安裝。已安裝 Homebrew 的話，可用 `brew install cmake ninja` 補齊工具。在乾淨的專案工作目錄內，切到驗收分支；若要重現某次驗收，把 `FETCH_HEAD` 換成該次 PR 的完整 SHA：

```sh
git fetch origin feature/phase-2-playable-prototype
git switch --detach FETCH_HEAD
git rev-parse HEAD
sw_vers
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
echo $?
```

確認 `uname -m` 與 `file` 的執行檔架構皆為 `arm64`，CTest 14/14 通過。若曾用 Rosetta 建置，請使用乾淨的原生建置目錄。

1. 開啟視窗後，把滑鼠置於淺綠圓環魚附近，魚應減速。把滑鼠移向右側，再移往左側：應能感受到加速及轉向，相機跟隨時水中微粒會平移。
2. 靠近金色浮游生物：食物應消失，`FED` 加一，`ENERGY` 和 `SIZE` 增加（飽和時維持上限），魚身變大。等幾秒繼續探索，食物會在其他位置再生。
3. 玩家停在原處時，青色 NPC 仍會自主群游。朝視窗邊緣游到水域外框：玩家中心不可穿牆，沿邊界的方向仍可移動。
4. 按 Esc，確認狀態碼為 `0`。重新啟動，再用視窗關閉按鈕確認一次。記錄 Git SHA、macOS、編譯器與兩種退出結果。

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

- `include/abyss/`、`src/simulation.cpp`、`src/boids.cpp`：獨立模擬核心 `abyss_core`、固定步長、暴力鄰居搜尋和攝食。
- `src/main.cpp`、`src/renderer.cpp`：桌面程式 `abyss`，負責 raylib 視窗、滑鼠、相機、時間累加及繪製。
- `tests/simulation_test.cpp`：CTest 的無圖形測試，包括相同輸入重播、三種 Boids 行為、攝食衝突與 3,600 刻狀態檢查。
- [正式提案](docs/proposal.pdf) · [設計](docs/DESIGN.md) · [路線圖](docs/ROADMAP.md) · [開發流程](docs/DEVELOPMENT.md) · [依賴與引用](docs/REFERENCES.md) · [AGENTS.md](AGENTS.md)

完整的早期設計討論另見 [專案筆記](https://github.com/wulukewu/ai-memory/blob/main/reference/cpp-final-project-abyss-evolution.md)（可能需要私人儲存庫權限）。
