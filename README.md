# Abyss: Evolution

中央大學 115-1「程式語言及其應用」期末專題：以 C++20 製作的 2D 開放世界海洋生存遊戲。

**目前進度：Phase 7C 和 Fun pass 的 Mac 試玩已完成；試玩後加入原生解析度繪製、頂部狀態列及衝刺回充修正。** [Phase 7 規格與驗證](docs/PHASE_7.md)記錄規則、無圖形回歸與截圖。桌面預設循序均勻網格（uniform grid）；暴力搜尋（brute force）與執行緒池（thread pool）皆可選。[Phase 4 效能實驗](docs/PERFORMANCE.md)及 [Phase 6 交付資料](docs/delivery/README.md)保留原型歷史紀錄。

## 怎麼玩

- 按 **Start game** 或 **Enter**。主選單的 **How to play** 提供四格玩法說明及 **Species atlas**，**Credits** 列出素材來源與授權。移動滑鼠指揮魚群；**按住左鍵或 Space 衝刺**。耗盡後持續回充，兩者都放開再按才能重新衝刺；咬中黃圈獵物時造成三倍傷害。**按住右鍵散開，或用 Tab 切換散開／收攏**。散開擴大覓食範圍，卻容易被獵群盯上。頂部狀態列不攔截滑鼠。
- 掠食者蓄力時會縮身、發亮，紅色虛線指出撲擊方向。游離虛線或衝刺閃避，大型掠食者一次可能吃掉多隻。海藻林能遮蔽魚群但會減速；水母刺會讓個體短暫麻痺。粉紫光點可能是鮟鱇誘餌；魷魚墨雲會遮蔽視線，深海章魚能躲在熱泉旁。
- 游過金色浮游生物，或讓魚嘴碰到獵物。體型為己方 **80% 以下**的魚可吞、會逃跑（淡綠、無外圈）；**超過 80%、未達 160%** 的魚要合力咬（黃圈）；**160% 以上**咬不動（紅圈）。正在追你的掠食者會脈動發紅光，畫外接近的危險魚會在邊緣顯示箭頭。魚群會反咬靠近且體型允許的掠食者。掠食者吃掉一隻魚後會離開約三秒，開局前 12 秒避開出生點一帶。
- 攝食填充 **Next fish** 繁殖條。填滿會自動生一隻魚並清空；30 隻滿編時保留滿格，遭掠食造成空缺後可補一隻。魚群不會餓死；太小的食物仍能累積繁殖進度，但提供的升級成長較少。
- 每兩秒內接著攝食可維持 **Combo**，每一口將成長倍率多加 `0.1`，上限 `1.5` 倍。沿淡色邊緣標記可尋找珊瑚礁、海藻林或熱泉，附近有密集食物也有掠食者巡游。
- 升級會放大整群魚、解鎖可吞的物種。選卡用輪廓圖示列出新可吞及仍咬不動的魚；**點卡或按 1／2／3** 選一項可疊加的特質。**目標：** 在 `20000 × 16000` 的海洋潛至午夜帶底部，合力吃掉深淵巨獸（Leviathan）；勝利後可以繼續遊玩，魚群全被吃掉則結束。
- **M** 開關音樂與音效，重開本局保留設定。**Esc** 暫停／繼續，暫停選單可重開。滅絕後可按 **R** 重開；**Q**、視窗關閉按鈕皆可退出。**F** 顯示碰撞幾何，**F3** 切換開發者資訊。

可調整視窗大小或從主選單切換全螢幕。遊戲依畫面緩衝區（framebuffer）的原生像素繪製，海洋視野依長寬比調整，頂部一列顯示魚群、成長、繁殖、體力、深度與有效連擊。`--quick-start` 跳過主選單，`--seed=73` 指定正式開局種子。`--backend=brute|grid|parallel` 選後端；`--workers=1..64` 只適用 `parallel`，省略時依硬體執行緒數取 1 至 8。`--dev-info` 可在啟動時開啟開發者資訊，`--no-audio` 跳過音訊裝置。重開保留後端、工作者及種子；`--help` 顯示參數。

目前只有正式開局，**Demo 場景於 7D 重做**。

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

`headless-debug` 設定 `ABYSS_BUILD_GAME=OFF`，不會搜尋或下載 raylib，也不需要顯示伺服器、音訊或網路。CTest 包含 **54 項測試**：43 個功能案例、1 個同平台重播、3 個最佳化案例、2 個正式通關案例（每個跑三後端）、4 個天真玩家路線與 1 個配對閃避測試。Grid、Parallel 通關逐刻共用同種子的 Brute 對照，完整大世界回歸較耗時。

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

預期 CTest 54/54。作者已試玩 7B、7C 及 Fun pass。HiDPI 修改待用 Retina 實機確認文字和魚輪廓、視窗縮放及全螢幕往返；也請實際點擊選單並把滑鼠移到頂部狀態列確認轉向。

## Windows x64：原生建置與試玩

安裝 Visual Studio 2022 或 Build Tools 2022 的 **使用 C++ 的桌面開發**（含 MSVC v143 x64 工具及 Windows SDK），以及 CMake 3.22 以上。從 PowerShell 在儲存庫根目錄執行：

```powershell
cmake --preset windows-release
cmake --build --preset windows-release --parallel 4
ctest --preset windows-release --output-on-failure
.\build\windows-release\Release\abyss.exe
```

預期 CTest 54/54。遊戲是視窗程式；若要讀 `--help` 或 `--font-license` 的輸出，可在 PowerShell 等待並重新導向，例如：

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
- `src/{main,renderer,creatures,landmarks,ui,feedback,audio}.cpp`：桌面程式 `abyss`，負責 raylib 視窗、輸入、相機、時間累加、事件回饋、程序化繪製及音訊。
- `tests/simulation_test.cpp`：43 個功能案例與 1 個同平台重播。`tests/playthrough.cpp`：兩條三後端正式通關、四種天真路線和配對閃避測試。`tests/optimization_test.cpp`：網格、等價與工作池測試。`tests/linux_gui.sh`：Linux 實際滑鼠攝食、暫停、退出、掠食者遭遇與介面穿透。
- `benchmarks/`：[Phase 7B 正式開局壓力測試](docs/PHASE_7.md#7b-驗證紀錄)；[Phase 4 效能紀錄](docs/PERFORMANCE.md)保留舊規則的工作負載與數據。
- [正式提案](docs/proposal.pdf) · [玩法改善](docs/PHASE_5.md) · [設計](docs/DESIGN.md) · [路線圖](docs/ROADMAP.md) · [開發流程](docs/DEVELOPMENT.md) · [依賴與引用](docs/REFERENCES.md) · [AGENTS.md](AGENTS.md)

完整的早期設計討論另見 [專案筆記](https://github.com/wulukewu/ai-memory/blob/main/reference/cpp-final-project-abyss-evolution.md)（可能需要私人儲存庫權限）。
