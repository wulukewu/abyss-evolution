# Abyss: Evolution

中央大學 115-1「程式語言及其應用」期末專題：以 C++20 製作的 2D 開放世界海洋生存遊戲。

**目前進度：Phase 5 玩法與視覺體驗，等待作者試玩驗收。** 見 [修改與驗證](docs/PHASE_5.md)。循序均勻網格（uniform grid）仍是桌面預設；暴力搜尋（brute force）與執行緒池（thread pool）皆可選。Phase 4 的[效能實驗](docs/PERFORMANCE.md)是歷史基準。

## 怎麼玩

- 按 **Start game**。**滑鼠**導引腹下帶淺綠弧線的領頭魚：移近時鎖定世界目的地並減速，研究敵魚或浮游食物時不會因相機跟拍而漂移；把指標移遠即可持續游動。**左鍵點敵魚**下達狩獵；橘色括號標記目標。領頭仍由你操控，嘴碰到獵物才咬中。**左鍵點空水域**取消。**Space** 加速並消耗能量；**F** 可看碰撞幾何。
- **按住右鍵**取消狩獵並集結，放開後回到覓食。落後太遠且有足夠能量的同伴能短暫加速追趕，遇到危險仍會先逃。從出生點向右沿金色浮游生物覓食；成員會各自攝取食物或分食橘色屍體。領頭補滿時可在食物旁停一下，讓落單或能量較低的隊友補給。
- 日照帶可放慢速度加速脫戰恢復；暮光帶補給較珍貴、掠食者更活躍；午夜帶資源稀疏。HUD 分開顯示生命值（Health）、能量（Energy）和全隊平均能量。演化兩輪可選機動／代謝／感知與繁殖／防禦／深海適應，效果全隊與新生個體共享。
- **點擊演化卡片**（或按 **1／2／3**）選升級。可點 **Breeding**（或按 **B**）暫停／恢復繁殖。可點 **Pause／Resume**（或按 **Esc**）暫停／繼續；暫停和演化選單凍結模擬，游標移到操作面板上不會把領頭導向面板。視窗失焦會暫停並清除狩獵指令。暫停選單可確認重開或退出，也可按 **Q** 或關閉視窗退出。
- **目標：** 帶著族群進入午夜帶，讓領頭在內至少 3 隻成員各有至少 26 能量，連續維持 12 秒。深水消耗較多能量，可退回淺海補給。達成後可繼續探索；領頭死亡時由存活同伴接手，整族滅絕後可點 **Restart**（或按 **R**）回到正常開局。

可調整視窗大小或從主選單切換全螢幕。`--quick-start` 跳過主選單，`--seed=73` 指定正式生態的種子。`--backend=brute|grid|parallel` 選後端；`--workers=1..64` 只適用 `parallel`，省略時依硬體執行緒數取 1 至 8。**F3** 切換開發者資訊，`--dev-info` 可在啟動時開啟。重開保留後端、工作者及正式開局種子；Demo 可直接啟動。`--help` 顯示參數。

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

`headless-debug` 設定 `ABYSS_BUILD_GAME=OFF`，不會搜尋或下載 raylib，也不需要顯示伺服器、音訊或網路。CTest 包含 36 項測試：原有 29 項，加上網格、完整等價、工作池各一項，以及兩個最佳化後端各跑兩條正式通關路線。

```sh
cmake --preset headless-release
cmake --build --preset headless-release
ctest --preset headless-release --output-on-failure
./build/headless-release/abyss_playthrough
./build/headless-release/abyss_playthrough 73 1550 parallel 4
```

## Apple Silicon macOS：原生建置與試玩

在登入桌面的**原生 arm64** 終端機上操作。第一次使用且尚未安裝 Apple 命令列工具時，先執行 `xcode-select --install`。已安裝 Homebrew 的話，可用 `brew install cmake ninja` 補齊工具。從乾淨工作目錄檢出 Phase 5 PR，確認印出的 SHA 與要驗收的提交一致：

```sh
(
  set -e
  test "$(uname -m)" = arm64
  git fetch origin feature/phase-5-gameplay-polish
  sha=$(git rev-parse FETCH_HEAD)
  git switch --detach "$sha"
  test "$(git rev-parse HEAD)" = "$sha"
  git rev-parse HEAD
  sw_vers
  xcode-select -p
  c++ --version
  cmake --version
  ninja --version
  cmake --preset desktop-debug -B build/macos-phase5
  cmake --build build/macos-phase5 --parallel 4
  file build/macos-phase5/abyss | grep -F arm64
  ctest --test-dir build/macos-phase5 --no-tests=error --output-on-failure
)
```

預期 CTest 36/36。可用 `ctest --test-dir build/macos-phase5 --no-tests=error -L 'playthrough|optimization' -V` 保留逐案紀錄（共 9 項）。

以 `./build/macos-phase5/abyss` 啟動。先看主選單；把視窗縮小及切至全螢幕，確認滑鼠按在真正看見的按鈕上。開始後用 **F3**（或 **Fn+F3**）核對 `grid / 0 workers`。下方三個演示涵蓋各後端。

1. 正常開局沿右側金點攝食，確認體型、EP 與族群增加。點 **Breeding**、用 **Space** 加速，左鍵點水面不得加速。演化選單出現時先等數秒確認魚群與能量停住，再點一張卡片，確認只選到一次。
2. 領頭正在游動時，把游標從水域移到左上操作面板：領頭應減速，不會轉向追游標。點 **Pause／Resume**，確認魚群、能量與深海計時均停住；在暫停選單點 **Restart**，先點 **Cancel**，再確認重開回到單魚與零 EP。帶著族群穿越暮光、午夜兩個邊界，觀察逃生、右鍵集結與放開後的覓食。
3. `combat`：左鍵點洋紅色大魚，保持手動導引領頭，觀察多隻魚相繼咬中、目標 HP 下降及橘色屍體出現。先試右鍵撤退及左鍵清除，再選取一次完成狩獵；切換到另一個視窗應暫停，回來繼續不得恢復舊指令。
4. `midnight`：原領頭死亡後，三隻存活魚接手。依序點 **Metabolism**、**Depth adaptation**，讓游標留在領頭附近並按住右鍵約 12 秒；確認達成後仍可游動。`extinction`：點 **Restart** 從 Game Over 回到單魚、零 EP。三個場景都標示 `DEMO SCENARIO`；額外核對 **Q** 與視窗關閉各以 `0` 結束。

```sh
./build/macos-phase5/abyss --backend=brute --demo=midnight --dev-info
./build/macos-phase5/abyss --backend=parallel --workers=4 --demo=extinction --dev-info
./build/macos-phase5/abyss --backend=grid --demo=combat --dev-info
./build/macos-phase5/abyss --seed=73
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

- `include/abyss/`、`src/{simulation,steering,boids,ocean,geometry,combat,resources,evolution,progress,state,thread_pool}.cpp`：獨立模擬核心 `abyss_core`。
- `src/{main,renderer,ui}.cpp`：桌面程式 `abyss`，負責 raylib 視窗、輸入、相機、時間累加及繪製。
- `tests/simulation_test.cpp`：26 個功能案例與 1 個同平台重播。`tests/playthrough.cpp`：兩條正式開局通關回歸，最佳化後端逐刻與暴力版本對照。`tests/optimization_test.cpp`：網格、等價與工作池測試。`tests/linux_gui.sh`：Linux 實際滑鼠操作與截圖。
- `benchmarks/`：[重現效能實驗](docs/PERFORMANCE.md)，含工作負載、執行腳本及原始數據連結。
- [正式提案](docs/proposal.pdf) · [玩法改善](docs/PHASE_5.md) · [設計](docs/DESIGN.md) · [路線圖](docs/ROADMAP.md) · [開發流程](docs/DEVELOPMENT.md) · [依賴與引用](docs/REFERENCES.md) · [AGENTS.md](AGENTS.md)

完整的早期設計討論另見 [專案筆記](https://github.com/wulukewu/ai-memory/blob/main/reference/cpp-final-project-abyss-evolution.md)（可能需要私人儲存庫權限）。
