# Abyss: Evolution

中央大學 115-1「程式語言及其應用」期末專題：以 C++20 製作的 2D 開放世界海洋生存遊戲。

**目前進度：Phase 3 — 核心玩法（Core Gameplay），待人工審查與 macOS 試玩。** 從一隻魚開始，繁殖與演化後帶領族群下潛。見 [Linux 遊戲截圖與驗證紀錄](docs/ROADMAP.md#phase-3-驗證紀錄)。

## 怎麼玩

- **滑鼠**導引帶圓環的淺綠領頭魚，指標靠近時減速。**Space／左鍵**短暫加速並消耗能量；**按住右鍵**集結，放開後成員自主覓食。**B** 暫停或恢復己方自動繁殖。
- 靠近浮游生物攝食以補充能量、增加體型並累積全族群共用的演化點（EP）。每次選單出現時，按 **1／2／3** 選擇；選單開啟時世界暫停。青色為野生魚群，橘紅色為獵魚，洋紅色為深海頂級掠食者。
- 先在日照帶建立族群，再往暮光帶和午夜帶游。沒有深度門檻，但深處消耗更多能量；可退回淺海。領頭死亡會交棒給存活成員，整族滅絕後按 **R** 重新開始。
- **目標：** 讓領頭在內至少 3 隻族群成員留在午夜帶，且這些成員各有至少 26 能量，連續維持 12 秒。達成後可以繼續探索。**Esc** 暫停／繼續；**Q** 或視窗關閉按鈕退出。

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

在登入桌面的**原生 arm64** 終端機上操作。第一次使用且尚未安裝 Apple 命令列工具時，先執行 `xcode-select --install`。已安裝 Homebrew 的話，可用 `brew install cmake ninja` 補齊工具。請使用乾淨的專案工作目錄；若要重現某次驗收，可把 `FETCH_HEAD` 換成該次 PR 的完整 SHA：

```sh
git fetch origin feature/phase-3-core-gameplay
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

確認 `uname -m` 與 `file` 顯示 `arm64`，CTest 22/22 通過。若曾用 Rosetta 建置，請使用乾淨的原生建置目錄。

1. 正常開局沿出生點右方攝食，確認體型與 EP 增加及第一隻後代出生。用 B 切換繁殖、按住右鍵再放開、用 Space 或左鍵加速，確認 HUD 與能量符合操作。
2. 演化選單出現後先不操作，確認魚群與能量停住；用 1–3 選擇後繼續游動。按 Esc 再驗證手動暫停／繼續。
3. 帶著族群向下游，確認可穿越兩個區域邊界、漸層和提示正常，反覆穿過同一邊界不會一直重播。觀察掠食者追逐與成員逃離；若族群散開，可停下集結。
4. 如要快速逐項驗收接管、深海目標與滅絕，分別啟動下面兩個獨立場景。各驗一次 Q 與視窗關閉按鈕，記錄退出碼 `0`。

```sh
./build/desktop-debug/abyss --demo=midnight
./build/desktop-debug/abyss --demo=extinction
```

`midnight` 場景開場失去原領頭，餘下三隻接管並開啟兩次演化。可依序按 `2`、`3`，讓滑鼠留在領頭附近並按住右鍵約 12 秒，確認目標達成後仍能游動。`extinction` 場景會進入 Game Over，按 R 應回到一隻生物、零 EP 的正常開局。兩個場景都標示 `DEMO SCENARIO`，不改動正式開局或無圖形測試配置。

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

- `include/abyss/`、`src/{simulation,steering,boids,ocean,predation,evolution,progress}.cpp`：獨立模擬核心 `abyss_core`，包含生態、族群、演化與目標。
- `src/main.cpp`、`src/renderer.cpp`：桌面程式 `abyss`，負責 raylib 視窗、滑鼠、相機、時間累加及繪製。
- `tests/simulation_test.cpp`：22 個無圖形測試，涵蓋重播、群游、競食、生命週期、演化與深海目標，及 3,600 刻動態人口檢查。
- [正式提案](docs/proposal.pdf) · [設計](docs/DESIGN.md) · [路線圖](docs/ROADMAP.md) · [開發流程](docs/DEVELOPMENT.md) · [依賴與引用](docs/REFERENCES.md) · [AGENTS.md](AGENTS.md)

完整的早期設計討論另見 [專案筆記](https://github.com/wulukewu/ai-memory/blob/main/reference/cpp-final-project-abyss-evolution.md)（可能需要私人儲存庫權限）。
