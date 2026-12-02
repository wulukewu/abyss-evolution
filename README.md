# Abyss: Evolution

中央大學 115-1「程式語言及其應用」期末專題：以 C++20 製作的 2D 開放世界海洋生存遊戲。

**目前進度：Phase 6A–6C 已接受為大修前的遊戲雛形基準（PASS_WITH_LIMITS）；接下來 Phase 7 玩法重新設計，正式簡報、報告與錄影暫緩。最新版個人 Mac 完整驗收仍待確認。** [交付資料](docs/delivery/README.md)收錄離線指令、三分鐘展示、架構與研究證據。桌面預設循序均勻網格（uniform grid）；暴力搜尋（brute force）與執行緒池（thread pool）皆可選。[Phase 4 效能實驗](docs/PERFORMANCE.md)是歷史基準。

## 怎麼玩

- 按 **Start game**。**滑鼠**導引腹下帶淺綠弧線的領頭魚：移近時鎖定世界目的地並減速；把指標移遠即可持續游動。游過金色浮游生物就會吃並成長。**Space** 加速並消耗能量。
- **左鍵點魚**可直接下達狩獵，也可先點 **Attack** 再選魚。橘色括號標記獵物；獵物旁顯示要接近、嘴已對準、正在冷卻或能量不足。領頭仍由你操控，必須讓嘴圈碰到獵物才會扣血。群游魚不會咬玩家；正在追咬隊伍的掠食者會標紅箭頭。**F** 可選擇查看碰撞幾何。
- **Forage** 或左鍵點空水域取消狩獵；**Regroup** 可開關持續集結。從水域**按住右鍵**暫時優先集結並取消狩獵；放開回到覓食或已開啟的持續集結。狩獵成功後游進橘色屍體，數個成員可以分食；下方短刻度與指向時的數字表示剩餘能量。能量較低的魚優先，吃過需要等待下一口。
- 日照帶可放慢速度加速脫戰恢復；暮光帶補給較珍貴、掠食者更活躍；午夜帶資源稀疏。HUD 分開顯示生命值（Health）、能量（Energy）和全隊平均能量。演化兩輪可選機動／代謝／感知與繁殖／防禦／深海適應，效果全隊與新生個體共享。
- **點擊演化卡片**（或按 **1／2／3**）選升級。可點 **Breeding**（或按 **B**）暫停／恢復繁殖。可點 **Pause／Resume**（或按 **Esc**）暫停／繼續；暫停和演化選單凍結模擬，游標移到操作面板上不會把領頭導向面板。視窗失焦會暫停並清除狩獵指令。暫停選單可確認重開或退出，也可按 **Q** 或關閉視窗退出。
- **目標：** 帶著族群進入午夜帶，讓領頭在內至少 3 隻成員各有至少 26 能量，連續維持 12 秒。深水消耗較多能量，可退回淺海補給。達成後可繼續探索；領頭死亡時由存活同伴接手，整族滅絕後可點 **Restart**（或按 **R**）回到正常開局。

可調整視窗大小或從主選單切換全螢幕。`--quick-start` 跳過主選單，`--seed=73` 指定正式生態的種子。`--backend=brute|grid|parallel` 選後端；`--workers=1..64` 只適用 `parallel`，省略時依硬體執行緒數取 1 至 8。**F3** 切換開發者資訊，`--dev-info` 可在啟動時開啟。重開保留後端、工作者及正式開局種子；Demo 可直接啟動。`--help` 顯示參數。

展示入口：`./build/desktop-release/abyss --demo-mode`。**F2** 開場景選單，點卡或按 **1–8** 載入，**Esc** 返回。此模式全程標明 DEMO；場景及快捷鍵見[展示流程](docs/delivery/DEMO.md)。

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

`headless-debug` 設定 `ABYSS_BUILD_GAME=OFF`，不會搜尋或下載 raylib，也不需要顯示伺服器、音訊或網路。CTest 包含 37 項測試，含游動、攝食與狩獵、網格、逐刻等價、工作池，以及三後端各跑兩條正式通關路線。

```sh
cmake --preset headless-release
cmake --build --preset headless-release
ctest --preset headless-release --output-on-failure
./build/headless-release/abyss_playthrough
./build/headless-release/abyss_playthrough 73 1550 parallel 4
```

## Apple Silicon macOS：原生建置與試玩

從乾淨的工作目錄檢出待驗的 Phase 6 PR 提交，在已登入桌面的**原生 arm64** 終端機執行。首次需要 `xcode-select --install` 和 `brew install cmake ninja`，詳見[候選版清單](docs/delivery/RELEASE_CANDIDATE.md)。

```sh
test "$(uname -m)" = arm64
git rev-parse HEAD
cmake --preset desktop-release
cmake --build --preset desktop-release --parallel 4
file build/desktop-release/abyss | grep -F arm64
ctest --preset desktop-release --no-tests=error --output-on-failure
./build/desktop-release/abyss --demo-mode
```

預期 CTest 37/37。此後依[人工驗收清單](docs/delivery/RELEASE_CANDIDATE.md#作者原生-mac-人工驗收pending)重跑離線啟動、Retina、縮放、全螢幕及實際狩獵、演化與接管。CI 的原生編譯不等於作者完成操作。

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
正式展示改用 `desktop-release`，同樣有 configure、build 和 test preset。沒有執行期資料檔需要搬移；解包及離線試跑見[候選版](docs/delivery/RELEASE_CANDIDATE.md)。

## 專案結構與文件

- `include/abyss/`、`src/{simulation,steering,boids,ocean,geometry,combat,resources,evolution,progress,state,thread_pool}.cpp`：獨立模擬核心 `abyss_core`。
- `src/{main,renderer,ui,feedback}.cpp`：桌面程式 `abyss`，負責 raylib 視窗、輸入、相機、時間累加、事件回饋及繪製。
- `tests/simulation_test.cpp`：27 個功能案例與 1 個同平台重播。`tests/playthrough.cpp`：兩條正式開局通關回歸，最佳化後端逐刻與暴力版本對照。`tests/optimization_test.cpp`：網格、等價與工作池測試。`tests/linux_gui.sh`：Linux 實際滑鼠操作與截圖。
- `benchmarks/`：[重現效能實驗](docs/PERFORMANCE.md)，含工作負載、執行腳本及原始數據連結。
- [正式提案](docs/proposal.pdf) · [玩法改善](docs/PHASE_5.md) · [設計](docs/DESIGN.md) · [路線圖](docs/ROADMAP.md) · [開發流程](docs/DEVELOPMENT.md) · [依賴與引用](docs/REFERENCES.md) · [AGENTS.md](AGENTS.md)

完整的早期設計討論另見 [專案筆記](https://github.com/wulukewu/ai-memory/blob/main/reference/cpp-final-project-abyss-evolution.md)（可能需要私人儲存庫權限）。
