# Abyss: Evolution

中央大學 115-1「程式語言及其應用」期末專題：以 C++20 製作的 2D 開放世界海洋生存遊戲。

**目前進度：Phase 7F 加入攝食回體、狂熱模式與新版狀態提示；原生試玩與追加難度校準待完成。** [Phase 7 規格與驗證](docs/PHASE_7.md)記錄規則、無圖形回歸與截圖。桌面預設循序均勻網格（uniform grid）；暴力搜尋（brute force）與執行緒池（thread pool）皆可選。[Phase 4 效能實驗](docs/PERFORMANCE.md)及 [Phase 6 交付資料](docs/delivery/README.md)保留原型歷史紀錄。

## 怎麼玩

- 按 **Start game** 或 **Enter**。主選單的 **How to play** 提供四格玩法說明及 **Species atlas**，**Credits** 列出素材來源與授權。移動滑鼠指揮魚群；**按住左鍵或 Space 衝刺**。平常耗盡後，兩者都放開再按才能重新衝刺；咬中黃圈獵物時造成三倍傷害（狂熱時四倍）。**按住右鍵散開，或用 Tab 切換散開／收攏**。散開擴大覓食範圍，卻容易被獵群盯上。頂部狀態列不攔截滑鼠。每個工作階段的第一局會在畫面下方依序淡入簡短提示（移動、進食、衝刺、成長、新海域、最終 Leviathan 方向）；`--no-hints` 關閉，`--demo-mode` 預設不顯示（加 `--hints` 可強制開啟）。達到 Lv 6 後，Leviathan 離開畫面時邊緣會出現箭頭與距離。
- 掠食者蓄力時會縮身、發亮，紅色虛線指出撲擊方向。游離虛線或衝刺閃避，大型掠食者一次可能吃掉多隻。海藻林能遮蔽魚群但會減速；水母刺會讓個體短暫麻痺。粉紫光點可能是鮟鱇誘餌；魷魚墨雲會遮蔽視線，深海章魚能躲在熱泉旁。
- 游過金色浮游生物，或讓魚嘴碰到獵物。體型為己方 **80% 以下**的魚可吞、會逃跑（淡綠、無外圈）；**超過 80%、未達 160%** 的魚要合力咬（黃圈）；**160% 以上**咬不動（紅圈）。正在追你的掠食者會脈動發紅光，畫外接近的危險魚會在邊緣顯示箭頭。魚群會反咬靠近且體型允許的掠食者。掠食者吃掉一隻魚後會離開約三秒，開局前 12 秒避開出生點一帶。
- 攝食填充 **Next fish** 繁殖條。填滿會自動生一隻魚並清空；滿編（隨等級提高，Lv1 為 30 隻、每升一級 +10，Lv7 為 90 隻）時保留滿格，遭掠食造成空缺後可補一隻。魚群不會餓死；太小的食物仍能累積繁殖進度，但提供的升級成長較少。
- 每兩秒內接著攝食可維持 **Combo**；連擊提高成長倍率（最高 `1.5` 倍），也提高每口回復的體力。連吃 15 口觸發 **Frenzy**：衝刺免費、咬擊更強，黃色掠食者會避開且咬不死你，紅色仍致命。Frenzy 持續 5 秒，期間每吞下一條魚就加 1 秒（剩餘時間上限約 8 秒、沒有總時長上限），所以持續獵魚可一直維持；浮游生物只累積連擊、不延長 Frenzy。沿淡色邊緣標記可尋找珊瑚礁、海藻林或熱泉。
- 升級會放大整群魚、解鎖可吞的物種。選卡用輪廓圖示列出新可吞及仍咬不動的魚；**點卡或按 1／2／3** 選一項可疊加的特質。**目標：** 在 `20000 × 16000` 的海洋潛至午夜帶底部，合力吃掉深淵巨獸（Leviathan）。巨獸發光、吼叫並震動畫面時，衝刺離開撲擊路徑；撲空時可以反擊。勝利結算時間、最大族群、損失、最終等級、擊殺數及選過的特質，按 **Continue** 或 **Enter** 繼續探索；魚群全滅則本局結束。
- **M** 開關音樂與音效，重開本局保留設定。左上角的暫停鈕（滑鼠懸停顯示 Esc）或 **Esc** 暫停／繼續。暫停選單左側是 Resume／Restart／Quit，右側有兩頁（點標籤、按 **Tab** 或 **1／2** 切換）：**Overview** 以實際魚群圖加數據面板顯示魚群數／上限、等級與成長、體型、所在海域、吃掉與損失數量、歷史最大魚群、遊玩時間、已選特性及累積效果與下一個目標（操作速查在左欄）；勝利與 Game Over 畫面採用同一個雙欄卡片與右側面板；**Settings** 提供主音量、音樂、音效三個滑桿，靜音、亮度（70%–130%，100% 為預設畫面）、畫面震動、新手提示、全螢幕開關（滑鼠拖曳或點擊；鍵盤 ↑↓ 選擇、←→ 調整）。滅絕後可按 **R** 重開；**Q**、視窗關閉按鈕皆可退出。**F** 顯示碰撞幾何，**F3** 切換開發者資訊。

可調整視窗大小或從主選單切換全螢幕。遊戲依畫面緩衝區（framebuffer）的原生像素繪製，海洋視野依長寬比調整，頂部一列顯示魚群、成長、繁殖、體力、深度與有效連擊。`--quick-start` 跳過主選單，`--seed=73` 指定正式開局種子。`--backend=brute|grid|parallel` 選後端；`--workers=1..64` 只適用 `parallel`，省略時依硬體執行緒數取 1 至 8。`--dev-info` 可在啟動時開啟開發者資訊，`--no-audio` 跳過音訊裝置。重開保留後端、工作者及種子；`--help` 顯示參數。

### 展示模式

執行 `./abyss --demo-mode`（Windows PowerShell：`.\abyss.exe --demo-mode`），畫面持續標示 **DEMO**。按 **F2** 開啟場景選單，點選或按 **1–6** 載入開局、暮光帶圍攻、即將升級、巨獸戰、滅絕或狀態效果展示；再按 F2 或 Esc 可關閉選單。同一場景及 `--seed` 可重建同一起始狀態。

| 按鍵 | 展示用途 |
|---|---|
| **F4** | 即時循環切換 Brute → Grid → Parallel。疊層顯示後端、背景工作者數、總魚數、每刻平均／最近耗時與 FPS。 |
| **F5** | 在遊玩中填滿下一級成長條，進入演化選卡。 |
| **F6** | 最多新增五隻己方魚；全隊最多為當前等級的魚群上限（Lv1 30、每級 +10、Lv7 90）。 |
| **F7** | 瞬移到下一個深度帶：日照帶 → 暮光帶 → 午夜帶 → 日照帶。 |

展示計時從最近一次切換或載入重算；桌面 FPS 和刻耗時用於展示，正式基準請使用 `abyss_benchmark`。上述快捷鍵在正式開局無效。

## API documentation

公開類別、函式、常數的參考頁由 Doxygen 從標頭註解自動產生，並由 GitHub Actions（`docs.yml`）在推送到 `main` 後部署至：

> https://wulukewu.github.io/abyss-evolution/

頁面包含各類別的成員說明、UML 關係圖，以及每個函式的呼叫圖與被呼叫圖（需 Graphviz）。拉取請求也會建立 HTML artifact 供預覽，並在執行紀錄印出 `build/docs/warnings.log`。在本機重新產生相同內容：

```sh
doxygen Doxyfile                       # 直接輸出到 build/docs/html/
cmake --preset headless-debug && cmake --build build/headless-debug --target docs   # 找得到 Doxygen 時才會有 docs 目標
```

結果與線上站點相同，可用瀏覽器打開 `build/docs/html/index.html` 檢查。


## 下載桌面版

登入 GitHub，打開 [Actions → Build and test](https://github.com/wulukewu/abyss-evolution/actions/workflows/build.yml)，選擇欲下載分支的一筆成功執行紀錄，捲到 **Artifacts**。Windows 支援開發期間可從 [Draft PR #8 的檢查](https://github.com/wulukewu/abyss-evolution/pull/8/checks)進入該次執行。

Draft PR 的快速層已產出各桌面下載包並比對四工具鏈軌跡；PR 轉 Ready 後，完整層加跑 Windows 和 macOS 的三後端通關。合併前須確認完整層全綠，詳見 [CI 分層](docs/DEVELOPMENT.md#ci-分層)。

| 平台 | 選擇的 Artifact | 解壓縮後執行 |
|---|---|---|
| Windows x64 | `abyss-windows-x64` | 解開內層 ZIP，雙擊 `abyss.exe`。 |
| Apple Silicon macOS | `abyss-macos-arm64` | 解開內層 ZIP，在該目錄執行 `./abyss`。 |
| Ubuntu 24.04 x86_64 | `abyss-linux-x86_64` | `tar -xzf abyss-linux-x86_64.tar.gz`，再執行 `./abyss`。 |

各包附 `HOW_TO_RUN.txt`。若系統因未簽章或未經公證而阻擋，確認來源後，Windows 可在 SmartScreen 按「其他資訊 → 仍要執行」；macOS 可在 Finder 按右鍵「打開」，或在終端機執行 `xattr -d com.apple.quarantine ./abyss` 後重試。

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

`headless-debug` 設定 `ABYSS_BUILD_GAME=OFF`，不會搜尋或下載 raylib，也不需要顯示伺服器、音訊或網路。CTest 包含 **61 項測試**：49 個功能案例、1 個同平台重播、4 個最佳化案例、2 個正式通關案例（每個跑三後端）、4 個天真玩家生存案例（每個跑 5 個種子）及 1 個閃避回歸。Grid、Parallel 通關逐刻共用同種子的 Brute 對照，完整大世界回歸較耗時。

```sh
cmake --preset headless-release
cmake --build --preset headless-release
ctest --preset headless-release --output-on-failure
./build/headless-release/abyss_playthrough
./build/headless-release/abyss_playthrough 73 parallel 4
```

## Apple Silicon macOS：原生建置與試玩

從乾淨的工作目錄檢出待驗提交，在已登入桌面的**原生 arm64** 終端機執行。首次需要 `xcode-select --install` 和 `brew install cmake ninja`。

```sh
test "$(uname -m)" = arm64
git rev-parse HEAD
cmake --preset desktop-release
cmake --build --preset desktop-release --parallel 4
file build/desktop-release/abyss | grep -F arm64
ctest --preset desktop-release --no-tests=error --output-on-failure
./build/desktop-release/abyss
```

預期 CTest 60/60。作者已試玩 7B、7C 及 Fun pass。HiDPI 修改待用 Retina 實機確認文字和魚輪廓、視窗縮放及全螢幕往返；也請實際點擊選單並把滑鼠移到頂部狀態列確認轉向。

## Windows x64：原生建置與試玩

安裝 Visual Studio 2022 或 Build Tools 2022 的 **使用 C++ 的桌面開發**（含 MSVC v143 x64 工具及 Windows SDK），以及 CMake 3.22 以上。從 PowerShell 在儲存庫根目錄執行：

```powershell
cmake --preset windows-release
cmake --build --preset windows-release --parallel 4
ctest --preset windows-release --output-on-failure
.\build\windows-release\Release\abyss.exe
```

預期 CTest 60/60。遊戲是視窗程式；若要讀 `--help` 或 `--font-license` 的輸出，可在 PowerShell 等待並重新導向，例如：

```powershell
Start-Process .\build\windows-release\Release\abyss.exe -ArgumentList '--help' -Wait -RedirectStandardOutput help.txt
Get-Content help.txt
```

Windows 11 實機試玩待確認：在 100% 和 150% 顯示縮放下點擊選單、確認魚群跟著滑鼠移動，往返全螢幕並測試音訊。

## Ubuntu：選擇性建置圖形版

圖形版使用 X11。先安裝開發套件，再使用與 macOS 相同的建置及測試指令：

```sh
sudo apt install libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
cmake --preset desktop-debug
cmake --build --preset desktop-debug
ctest --preset desktop-debug --output-on-failure
./build/desktop-debug/abyss
```

執行視窗需有支援 OpenGL 的 X11 工作階段；純伺服器環境請用無圖形版。三平台的圖形版皆在首次設定時下載固定版本的 raylib；建置完成後，啟動程式不需連網。
正式展示改用 `desktop-release`，同樣有 configure、build 和 test preset。字型與音訊已嵌入執行檔，沒有執行期資料檔需要搬移；舊版候選包流程保留於 [Phase 6 紀錄](docs/delivery/RELEASE_CANDIDATE.md)。

## 專案結構與文件

- `include/abyss/`、`src/{simulation,steering,boids,ocean,geometry,combat,resources,evolution,progress,state,thread_pool}.cpp`：獨立模擬核心 `abyss_core`。
- `src/{main,renderer,creatures,landmarks,ui,feedback,audio}.cpp`（打擊感由標頭 `hit_feel.hpp`、程序合成音效由 `synth.hpp` 提供）：桌面程式 `abyss`，負責 raylib 視窗、輸入、相機、時間累加、事件回饋、程序化繪製及音訊。
- `tests/simulation_test.cpp`：48 個功能案例與 1 個同平台重播。`tests/playthrough.cpp`：兩條三後端正式通關路線、四組天真玩家策略與閃避。`tests/optimization_test.cpp`：網格、等價、工作池與途中切換後端測試。`tests/linux_gui.sh`：Linux 實際滑鼠攝食、暫停、退出、掠食者遭遇與介面穿透；`tests/linux_demo.sh`：展示模式的場景、快捷鍵與後端切換。
- `benchmarks/`：[Phase 7B 正式開局壓力測試](docs/PHASE_7.md#7b-驗證紀錄)；[Phase 4 效能紀錄](docs/PERFORMANCE.md)保留舊規則的工作負載與數據。
- [正式提案](docs/proposal.pdf) · [玩法改善](docs/PHASE_5.md) · [設計](docs/DESIGN.md) · [路線圖](docs/ROADMAP.md) · [開發流程](docs/DEVELOPMENT.md) · [依賴與引用](docs/REFERENCES.md) · [AGENTS.md](AGENTS.md)

完整的早期設計討論另見 [專案筆記](https://github.com/wulukewu/ai-memory/blob/main/reference/cpp-final-project-abyss-evolution.md)（可能需要私人儲存庫權限）。

## 設定檔

設定在變更後自動存檔，下次啟動自動載入；檔案遺失或損毀時使用預設值，數值會被限制在合法範圍。格式為簡單的 `key=value` 文字檔：

| 作業系統 | 位置 |
|---|---|
| macOS | `~/Library/Application Support/AbyssEvolution/settings.ini` |
| Linux | `$XDG_CONFIG_HOME/abyss-evolution/settings.ini`（未設定則 `~/.config/abyss-evolution/settings.ini`） |
| Windows | `%APPDATA%\AbyssEvolution\settings.ini` |

鍵：`master_volume`、`music_volume`、`sfx_volume`（0–1）、`muted`、`brightness`（0.70–1.30）、`screen_shake`、`hints`、`fullscreen`（true／false）。命令列旗標 `--no-audio`、`--no-hints`、`--hints`（以及 `--demo-mode` 預設關閉提示）只在該次執行覆蓋設定，不會寫回檔案。`--trace` 會印出 `settings loaded` 與 `settings saved` 行。
