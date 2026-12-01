# Abyss: Evolution

中央大學 115-1「程式語言及其應用」期末專題：以 C++20 製作的 2D 開放世界海洋生存遊戲。

**目前進度：Phase 3／3.1 與 Phase 4A 已驗收（PASS_WITH_LIMITS），下一階段 Phase 4 — Simulation Optimization。** 原生 macOS arm64 hosted CI 已通過；作者同意延後個人 Mac 重測。Phase 3.1 已試玩，剩餘手感與平衡留到 Phase 5。見 [基準驗證](docs/PHASE_4A.md) 與 [Linux 遊戲截圖](docs/ROADMAP.md#phase-31-驗證紀錄)。

## 怎麼玩

- **滑鼠**導引帶圓環的淺綠領頭魚，指標靠近時減速。**左鍵點敵魚**下達狩獵，橘圈和生命值標出目標；領頭仍由你操控，嘴要碰到獵物才咬中。**左鍵點空水域**取消；**按住右鍵**取消狩獵並集結，放開後回到覓食。只有 **Space** 會加速並消耗能量。**F** 顯示身體與嘴部的碰撞幾何。
- 從出生點向右沿金色浮游生物覓食。攝食補充能量、增加體型並累積演化點（EP）；**生命值（Health）**與**能量（Energy）**分開顯示。狩獵成功後，游到較大的橘色屍體旁才能取食；附近同伴和野生魚也能各自分食。青色為野生魚群，橘紅色為獵魚，洋紅色為頂級掠食者。
- **點擊演化卡片**（或按 **1／2／3**）選升級。可點 **Breeding**（或按 **B**）暫停／恢復繁殖。可點 **Pause／Resume**（或按 **Esc**）暫停／繼續；暫停和演化選單凍結模擬，游標移到操作面板上不會把領頭導向面板。視窗失焦會暫停並清除狩獵指令。暫停選單可確認重開或退出，也可按 **Q** 或關閉視窗退出。
- **目標：** 帶著族群進入午夜帶，讓領頭在內至少 3 隻成員各有至少 26 能量，連續維持 12 秒。深水消耗較多能量，可退回淺海補給。達成後可繼續探索；領頭死亡時由存活同伴接手，整族滅絕後可點 **Restart**（或按 **R**）回到正常開局。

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

`headless-debug` 設定 `ABYSS_BUILD_GAME=OFF`，不會搜尋或下載 raylib，也不需要顯示伺服器、音訊或網路。CTest 執行 `abyss_tests` 的核心案例和 `abyss_playthrough` 的兩條正式開局路線。

```sh
cmake --preset headless-release
cmake --build --preset headless-release
ctest --preset headless-release --output-on-failure
./build/headless-release/abyss_playthrough
./build/headless-release/abyss_playthrough 73 1550
```

## Apple Silicon macOS：原生建置與試玩

在登入桌面的**原生 arm64** 終端機上操作。第一次使用且尚未安裝 Apple 命令列工具時，先執行 `xcode-select --install`。已安裝 Homebrew 的話，可用 `brew install cmake ninja` 補齊工具。以下以 PR 最新文件配對固定的 Phase 4A 程式碼提交，檢出後本機 README 可能仍是舊版。請使用乾淨的工作目錄；自訂建置目錄避免沿用舊快取：

```sh
(
  set -e
  test "$(uname -m)" = arm64
  sha=bb72a4717738e139184ef0a8e147d0ee406c8fc9
  git fetch origin feature/phase-3-core-gameplay
  git switch --detach "$sha"
  test "$(git rev-parse HEAD)" = "$sha"
  git rev-parse HEAD
  sw_vers
  xcode-select -p
  c++ --version
  cmake --version
  ninja --version
  cmake --preset desktop-debug -B build/macos-phase4a
  cmake --build build/macos-phase4a --parallel 4
  file build/macos-phase4a/abyss
  ctest --test-dir build/macos-phase4a --no-tests=error --output-on-failure
)
```

確認 `uname -m` 與 `file` 顯示 `arm64`，預期 CTest 29/29，包含 `seeded_sampling` 與原本兩條通關回歸。若只想確認這三項或保留通關刻數，即使成功也顯示日誌：`ctest --test-dir build/macos-phase4a -R '^(seeded_sampling|normal_playthrough|alternate_playthrough)$' -V`。

Phase 3.1 的畫面與操作已由作者試玩；需要再次核對視窗時，以 `./build/macos-phase4a/abyss` 啟動並參考以下清單。

1. 正常開局沿右側金點攝食，確認體型、EP 與族群增加。點 **Breeding**、用 **Space** 加速，左鍵點水面不得加速。演化選單出現時先等數秒確認魚群與能量停住，再點一張卡片，確認只選到一次。
2. 領頭正在游動時，把游標從水域移到左上操作面板：領頭應減速，不會轉向追游標。點 **Pause／Resume**，確認魚群、能量與深海計時均停住；在暫停選單點 **Restart**，先點 **Cancel**，再確認重開回到單魚與零 EP。帶著族群穿越暮光、午夜兩個邊界，觀察逃生、右鍵集結與放開後的覓食。
3. `combat`：左鍵點洋紅色大魚，保持手動導引領頭，觀察多隻魚相繼咬中、目標 HP 下降及橘色屍體出現。先試右鍵撤退及左鍵清除，再選取一次完成狩獵；切換到另一個視窗應暫停，回來繼續不得恢復舊指令。
4. `midnight`：原領頭死亡後，三隻存活魚接手。依序點 **Metabolism**、**Depth adaptation**，讓游標留在領頭附近並按住右鍵約 12 秒；確認達成後仍可游動。`extinction`：點 **Restart** 從 Game Over 回到單魚、零 EP。三個場景都標示 `DEMO SCENARIO`；額外核對 **Q** 與視窗關閉各以 `0` 結束。

```sh
./build/macos-phase4a/abyss --demo=midnight
./build/macos-phase4a/abyss --demo=extinction
./build/macos-phase4a/abyss --demo=combat
```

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

- `include/abyss/`、`src/{simulation,steering,boids,ocean,geometry,combat,resources,evolution,progress}.cpp`：獨立模擬核心 `abyss_core`。
- `src/{main,renderer,ui}.cpp`：桌面程式 `abyss`，負責 raylib 視窗、輸入、相機、時間累加及繪製。
- `tests/simulation_test.cpp`：26 個功能案例與 1 個同平台重播，包含掃掠、協作、資源競爭、亂數座標哨點與 3,600 刻動態人口檢查。`tests/playthrough.cpp`：兩條正式開局通關回歸。`tests/linux_gui.sh`：Linux 實際滑鼠操作與截圖。
- [正式提案](docs/proposal.pdf) · [設計](docs/DESIGN.md) · [路線圖](docs/ROADMAP.md) · [開發流程](docs/DEVELOPMENT.md) · [依賴與引用](docs/REFERENCES.md) · [AGENTS.md](AGENTS.md)

完整的早期設計討論另見 [專案筆記](https://github.com/wulukewu/ai-memory/blob/main/reference/cpp-final-project-abyss-evolution.md)（可能需要私人儲存庫權限）。
