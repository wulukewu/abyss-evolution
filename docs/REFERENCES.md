# References and attribution

Submitted proposal references:
1. C. W. Reynolds, “Flocks, herds, and schools: A distributed behavioral model,” SIGGRAPH 1987, pp. 25–34, https://doi.org/10.1145/37401.37406.
2. raylib, https://github.com/raysan5/raylib — graphics/window/input/audio only.
3. R. Nystrom, Spatial Partition, Game Programming Patterns (2014), https://gameprogrammingpatterns.com/spatial-partition.html.

Record every added library, borrowed source, font, image, sound and license here; include exact version/source and role. Keep external library functionality separate from student-authored contributions (simulation, behavior, ecological/game mechanics, spatial search, parallel scheduling/event resolution and benchmark design). Course announcement L9 p.12 and L10 p.5 requires citations; external libraries do not count as contribution. Document AI assistance and actual student validation in the final report; do not infer permission for the final project from midterm rules. Verify instructor policy if uncertain.

## Phase 1 外部依賴與授權

| 依賴 | 用途與授權 |
|---|---|
| [raylib 5.5](https://github.com/raysan5/raylib/releases/tag/5.5) | 視窗、輸入、繪圖及內建字型；[zlib/libpng](https://github.com/raysan5/raylib/blob/c1ab645ca298a2801097931d1079b10ff7eb9df8/LICENSE)。CMake 固定提交 `c1ab645ca298a2801097931d1079b10ff7eb9df8`，並驗證來源壓縮檔 SHA-256。 |
| raylib 內附元件 | 隨相同提交取得，例如 [GLFW 3.4](https://github.com/raysan5/raylib/blob/c1ab645ca298a2801097931d1079b10ff7eb9df8/src/external/glfw/LICENSE.md)（zlib/libpng）及 OpenGL 載入器。各元件授權以[固定版本的原始碼標頭及授權檔](https://github.com/raysan5/raylib/tree/c1ab645ca298a2801097931d1079b10ff7eb9df8/src/external)為準；另見[上游依賴清單](https://github.com/raysan5/raylib/wiki/raylib-dependencies)。 |
| 平台圖形元件 | Ubuntu 使用 X.Org（主要為 MIT/X11 授權；完整條款見各套件的 `/usr/share/doc/<package>/copyright`）及 [Mesa/OpenGL](https://docs.mesa3d.org/license.html)；macOS 使用 Apple 隨 SDK／系統提供的框架（依 Apple 的 SDK／系統條款）。 |
| [CMake／CTest](https://github.com/Kitware/CMake/blob/master/Copyright.txt)、[Ninja](https://github.com/ninja-build/ninja/blob/master/COPYING) | 建置與測試工具，分別為 BSD-3-Clause、Apache-2.0；不隨遊戲執行檔發行。 |
| [actions/checkout v6.0.3](https://github.com/actions/checkout/tree/df4cb1c069e1874edd31b4311f1884172cec0e10) | CI 檢出原始碼；[MIT](https://github.com/actions/checkout/blob/df4cb1c069e1874edd31b4311f1884172cec0e10/LICENSE)。 |

本階段未加入外部圖片、音效或字型檔，也未將 raylib 原始碼提交到本儲存庫。專案自有程式碼當時尚未選定授權（之後採用 MIT，見 `LICENSE`）。

## Phase 1 AI 協助

OpenCode 中的 AI 助手協助撰寫 C++ 基礎程式、CMake、CI 及建置文件，並執行 Linux 驗證。作者於 2026-11-30 提供原生 macOS 建置、CTest 及視窗正常退出紀錄並同意進入 Phase 2；ChatGPT 協助審查 PR #1 及整理驗收文件。課程 AI 使用規範仍應依教師公告確認。

## Phase 2 引用與協助

- `src/boids.cpp` 依 Reynolds 1987 的分離、對齊、凝聚概念設計，未引用外部 Boids 原始碼。鄰居搜尋、步進、邊界、攝食裁決及測試均為本專案內實作。
- 持續使用 Phase 1 固定的 raylib 5.5。魚形、魚尾、水域微粒及 HUD 皆由程式繪製，文字沿用 raylib 內建字型；未新增執行期依賴、圖片、音效或字型素材。`docs/evidence/` 的圖是本專案在 Linux 執行時截取的畫面。
- OpenCode 中的 AI 助手協助實作原型、測試及文件，並驗證 Ubuntu 無圖形建置與 Linux 圖形啟動。ChatGPT 協助審查 Phase 2 原始碼及測試；專題作者於 2026-11-30 回報 Mac 試玩無重大問題，接受先推進核心玩法，細節後續調整。未提供逐項 Mac 測試紀錄。

## Phase 3 引用與協助

- 群游延續 Reynolds（1987）的三項行為；個體生命週期、事件裁決、深度成本、演化與目標由此專案實作。未新增外部原始碼、執行期函式庫或素材；仍使用 raylib 5.5 的基元與內建字型。
- Phase 3.1 的嘴圓／膠囊相對掃掠、HP 同批結算、追擊與資源競爭由專案實作；圖形仍使用 raylib 5.5，沒有新增執行期依賴或外部素材。Linux 驗證用 [X.Org](https://www.x.org/) 的 Xvfb／`xwd`（MIT/X11）與 [xdotool](https://github.com/jordansissel/xdotool)（BSD-3-Clause）輸入真正的 X11 事件；測試工具不隨遊戲發行。
- OpenCode 中的 AI 助手協助實作、撰寫測試與文件，並執行 Linux 驗證。PNG 為實際執行時的 X11 視窗畫面，僅轉換檔案格式。作者試玩 Phase 3.1 後同意先接受玩法，並提供原生 macOS 通關回歸失敗紀錄。課程 AI 使用規定由作者確認。

## Phase 4A 引用與協助

- OpenCode 中的 AI 助手協助隔離浮點問題、更新測試與盤點循序基準。交叉驗證使用 Ubuntu 提供的 [LLVM Clang／libc++ 18](https://llvm.org/LICENSE.txt)（Apache-2.0 WITH LLVM-exception）及 [QEMU 8.2](https://www.qemu.org/docs/master/about/license.html)（GPL-2.0，個別元件依檔案授權），僅用於測試環境，未加入遊戲依賴。

## Phase 4 最佳化、實驗與協助

- 均勻網格延續提案引用的 Nystrom 空間分割概念。連續格偏移、候選排序、索引時序和工作池均在此專案自行實作；工作池使用標準函式庫的 `std::thread`、mutex 和 condition variable。圖形仍使用固定版本的 raylib，未新增素材。
- `benchmarks/run_suite.py` 使用 [Python 標準函式庫](https://docs.python.org/3/license.html)（PSF License），執行試次、彙整 CSV 並直接繪製 SVG，未引入第三方 Python 套件。GCC ASan、UBSan 與 TSan 僅用於開發與正確性驗證；效能資料來自無消毒器的 Release。
- OpenCode 中的 AI 助手協助實作後端、回歸測試、工作池、基準程式、文件與 Linux 驗證。作者於 2026-12-01 同意接受 Phase 4 並繼續，最新個人 Mac 逐項測試日誌未提供。ChatGPT 協助審查程式碼、核對原始 CSV 中位數及 CI log。課程 AI 使用規定仍由作者確認；架構、實驗限制與重跑方式見 [設計](DESIGN.md#phase-4三個執行後端) 與 [效能實驗](PERFORMANCE.md)。

## Phase 5 玩法、美術與協助

- 魚形、海床、光束、視差及選單仍由專案用 raylib 5.5 基元與內建字型繪製；沒有新增第三方素材或音訊依賴。證據 PNG 為 Linux 實際視窗截圖。
- 比較工具 `benchmarks/phase5_compare.py` 仍只使用 Python 標準函式庫。OpenCode 中的 AI 助手協助玩法、視覺、測試及對照；作者的原生高 DPI、手感與課程規定確認仍由作者驗收。
- Phase 5.1 的捕食提示與事件回饋由 OpenCode 中的 AI 助手協助實作及驗證，沿用 raylib 基元與內建字型。[FFmpeg](https://ffmpeg.org/legal.html)（使用含 libx264 的 GPL 建置）僅用於轉換 Linux X11 截圖與錄製驗證影片，不隨遊戲發行。沒有加入音訊或素材。

- 2026-12-02：作者同意先進入 Phase 6，保留後續玩法改善；ChatGPT 協助審查 Phase 5／5.1 核心程式、事件證據、Phase 5 CSV 摘要與 CI。未提供最新個人 Mac 驗收日誌，不記為通過。課程 AI 使用規範仍由作者確認。

## Phase 6A–6C 交付準備

- OpenCode 的 AI 助手協助 Desktop Release、桌面展示場景與驗證、Linux 參考錄影、實作追溯、架構圖和 CSV 圖表。作品原始資料與運行結果為圖表來源，未以 AI 製造數值。作者提出課程題目、完成提案、執行早期原生 Mac 試玩／測試、提供流程及體驗回饋並決定階段驗收與交付範圍；最新原生驗收與正式錄影仍由作者確認。
- [演算法與實作分工](delivery/PROPOSAL.md)：Reynolds 的群游規則及 Nystrom 的空間分割是設計參考；網格建置、標準 C++ 工作池、移動、碰撞與資源裁決都是本專案程式。固定版 raylib 提供窗口、輸入、繪圖、內建字型及平台整合，不提供模擬規則；遊戲沒有新音訊、圖片或字型素材。
- 研究 SVG 由 Python 標準函式庫生成；架構圖提供可編輯 [Mermaid](https://github.com/mermaid-js/mermaid/blob/develop/LICENSE)（MIT）來源。Linux 參考影片使用 FFmpeg `n9.0.2` 家族的 X11 擷取與 libx264。這些文件、測試與錄影工具均不是遊戲執行期依賴。

## Phase 7A 核心規則

- 作者提出原型問題並與 OpenCode 規劃新版玩法。OpenCode 的 AI 助手依定案實作模擬、桌面接線、測試與 Linux 驗證；作者原生 macOS 試玩及專題驗收待完成。
- 群游、網格、工作池及繪圖沿用既有專案與上述引用。7A 未新增外部函式庫、字型、圖片或音效。



字型、音樂與音效的下列授權均於 **2026-12-03** 核對（音訊由主工作階段逐一核對作者原頁）。所有檔案直接嵌入桌面執行檔。除 Freesound 提供的高品質預覽本身已是 Ogg 版本外，均使用表中來源所提供的原檔；專案未轉檔、剪輯或改寫素材。播放音量、淡入淡出與循環是執行期混音。

| 用途 | 素材／作者與原頁 | 授權 | 儲存庫檔案／修改 |
|---|---|---|---|
| 全遊戲字型 | [Inter](https://github.com/google/fonts/tree/main/ofl/inter)／The Inter Project Authors | [SIL OFL 1.1](../assets/fonts/OFL.txt) | `assets/fonts/Inter.ttf`，未修改 |
| 日照帶 | [Aquaria](https://opengameart.org/content/aquaria)／cynicmusic | CC0 1.0 | `aquaria.wav`，未修改 |
| 暮光帶 | [Dark Fog](https://incompetech.com/music/royalty-free/index.html?isrc=USUAN1300031)／Kevin MacLeod | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | `dark-fog.mp3`，未修改 |
| 午夜帶 | [Ancient caverns](https://opengameart.org/content/ancient-caverns-horror-ambient-loop)／congusbongus | CC0 1.0 | `caverns.ogg`，未修改 |
| 巨獸戰 | [Last One Standing (6low)](https://opengameart.org/content/last-one-standing)／Centurion_of_war | CC0 1.0 | `last-one.ogg`，未修改 |
| 攝食 | [bubbles 'pop'](https://opengameart.org/content/bubbles-pop)／farfadet46 | CC0 1.0 | `pop.ogg`，未修改 |
| 失魚 | [Low Thud](https://freesound.org/people/Qvantor/sounds/879272/)／Qvantor | CC0 1.0 | `low-thud.ogg`，站方 HQ 預覽，未修改 |
| 升級 | [Shine Chime](https://freesound.org/people/Qvantor/sounds/879797/)／Qvantor | CC0 1.0 | `shine.ogg`，站方 HQ 預覽，未修改 |
| 巨獸預警 | [CC0 Deep Monster Roar](https://opengameart.org/content/cc0-deep-monster-roar)／trazzz123 | CC0 1.0 | `roar.wav`，未修改；7D 在每次蓄力開始時播放 |
| 衝刺 | [bubble bursting](https://freesound.org/people/florianreichelt/sounds/683097/)／florianreichelt | CC0 1.0 | `burst.ogg`，站方 HQ 預覽，未修改 |
| 出生 | [health_restore](https://opengameart.org/content/magic-words-healing-sound-effect)／Spring Spring | CC0 1.0 | `birth.wav`，未修改 |
| 勝利 | [Win Jingle](https://opengameart.org/content/win-jingle)／Fupi | CC0 1.0 | `win.ogg`，未修改 |
| 滅絕 | [Lose Game Short Music Clip](https://opengameart.org/content/lose-game-short-music-clip)／Robin Lamb | CC0 1.0 | `lose.ogg`，未修改 |

打擊感音效（群體咬擊、掠食者咬擊、狂熱開始與結束、連擊音階、升級、巨獸衝刺與命中）由 `src/synth.hpp` 在啟動時以程式合成（正弦掃頻、衰減包絡、低通雜訊），不含任何外部素材，因此沒有額外授權；波形與頻譜由 `tests/synth_test.cpp` 檢查有限值、峰值與確定性。

音檔均位於 `assets/audio/`。單獨取得執行檔時，可用 `abyss --font-license` 離線查看完整字型授權。Dark Fog 的完整署名：

> "Dark Fog" Kevin MacLeod (incompetech.com) Licensed under Creative Commons: By Attribution 4.0 License http://creativecommons.org/licenses/by/4.0/

作者挑選音樂、音效並決定呈現方向。OpenCode 的 AI 助手協助實作輪廓、介面、美術、音訊與 Linux 驗證；7C 當時所有生物輪廓由本專案程式生成，未使用外部角色圖片；2026-12-05 起改用 AI 生成的生物與場景圖，見下方「美術方向」節。

## Phase 7D 目標與展示

作者定案巨獸戰、結算項目、展示場景及節奏目標。OpenCode 的 AI 助手協助實作、回歸測試及 Linux/Xvfb 驗證。沒有新增遊戲依賴或素材；巨獸吼聲和戰鬥音樂沿用上表，截圖是實際視窗擷取後轉成 PNG。真人正式通關與課程交付仍由作者驗收。

## Phase 7E 生態互動與操作

作者定案生態互動（掠食者強化）與滑鼠操作改善。OpenCode 的 AI 助手協助實作、回歸測試及 Linux/Xvfb 驗證（PR #9；驗證紀錄見 PHASE_7.md 的 7E 節）。沒有新增遊戲依賴或素材。

## Phase 7F 狂熱與狀態提示

OpenCode 的 AI 助手依作者定案協助實作、測試及擷取 Linux/Xvfb 畫面。沿用 7C 已嵌入的音效及 raylib 程序繪圖，未新增外部素材或函式庫。

## Phase 7G 地形與節奏

海盆地形、持續型狂熱、魚群上限隨等級成長與節奏調整由作者定案（PR #22）。OpenCode 的 AI 助手協助實作與驗證：完整 CTest 67/67；新手危險改用 30 個種子與主線比較作為回歸判準（作者決定的驗證方式，見 PHASE_7.md 的 7G 驗證紀錄）。地形手感、峽谷導航與狂熱／大魚群觀感屬作者 Mac 實機確認事項。沒有新增外部素材或函式庫。

## Phase 7 驗收後收尾（2026-12-05 至 2026-12-09）

2026-12-06 作者在 Mac 試玩整合後的 main 判可接受後，以下批次依作者的個別授權繼續收尾；皆為小步 PR、full-tier CI 全綠：

- 暫停／勝利／全滅雙欄卡片與設定存檔（PR #23）、app icon 以 `tools/icon/render_icon.py` 程序化產生（PR #25）、貼圖網格美術（PR #26，詳見下方美術方向節）。作者於 Mac 確認整合版可接受。
- 美術修正與收尾：獨立審查五項修正（PR #29）、玩家魚貼圖凹四邊形被 face culling 剔除的黑點修正（PR #30）、午夜大型掠食者頂緣光與眼睛加強（PR #32）、美術最終收尾：預警線上層化、食物全深度暖金、暮光掠食者壓暗、天空漸層、礁影與光束等（PR #35）。第三次獨立審查約 4/5 後判定報酬遞減、停手。
- macOS Dock 圖示改為執行期以 Objective-C++ 設定 unbundled 執行檔的 `NSApplication.applicationIconImage`（PR #34；OBJCXX 需在頂層 enable_language）。
- 操作與玩法調整：F 全螢幕切換、H 碰撞幾何顯示（PR #36）；升級不暫停並自動套用固定特質（L2 Swift Fins 至 L7 Tight School）＋食物鏈橫幅（PR #37）；簡報、報告與 demo 腳本同步該玩法（PR #38，效能數據仍引用既有量測並註明未重測）。
- UI 一致性：ui_metrics 版面尺度（邊距 12／間距 8／固定圓角、主 44 次 38 按鈕）（PR #39）、七階 ui_type 字級並整理世界標記避讓 HUD（PR #40）。
- 建置與穩定性：修 Clang `-Wcomment` 對藝術註解中星號序列的警告（PR #41）；對局中按 Q 改為先確認再退出，標題／Game Over／場景選單維持直接退出（PR #42）。
- 狂熱殘影改為速度閘門：低於 250 u/s 不畫、250–340 u/s 平滑淡入、衝刺全程保留三層動態模糊；只動呈現層，不影響模擬決定性（PR #45，作者於 Mac 回報巡航速度殘影像多條魚排隊）。

以上批次未新增任何第三方函式庫、字型、圖片或音效。Playthrough/novice 測試群的驗證在 Linux 容器以 headless-release 重跑通過（Debug 版容器內撞 CTest TIMEOUT 屬環境效能限制）。作者隨批次的部分 Mac 實機抽查與最終整體確認仍待完成。

## 2026-12-09 之後的批次

- macOS 下載包改為 universal2（`7b98b44`）、作者手動觸發的 draft release 工作流程（`9c202ac`，`.github/workflows/release.yml`）、狂熱殘影淡入（`997df5f`）、Doxygen 零警告與嚴格檢查（#46、`a2722e8`）、網站分享預覽（`058f8f8`）、展示後門鍵（`a57ef82`、#51）、長射咬擊與巨獸強化（#50）：均未新增第三方函式庫或素材。這些批次使用的 AI 工具未記錄在提交或 PR 中，**待作者補充**。
- 展示後門鍵（#49、`a57ef82`）與 F3 隱藏展示疊層（#51）：由 Anthropic 的 Claude Code（Claude Opus）協助實作與驗證；依課程 L11 要求設定後門鍵加速測試，由作者審查合併。
- 期末交付（2026-12-18）：簡報、IEEE 報告的修訂與 Fig. 1 由 Claude Code（Claude Opus）協助。報告依 L11 補上示範影片與 Doxygen 連結、改以最終提交 `88ba47a` 的 CI 結果為準；Fig. 1 是 Claude Code 在作者 Mac 上執行 `88ba47a` 的 desktop release（展示模式，疊層以 F3 隱藏）後擷取裁切。簡報封面與三區插圖由 Claude Code 以 Pillow 腳本把遊戲既有貼圖（`assets/art/textures/`）合成，不是遊戲截圖，也沒有新增外部素材。課程 AI 規範（L1 課綱）由作者核對；報告第 IX 節的揭露文字由作者定稿。
- 報告擴寫到 8 頁（2026-12-19）：由 Claude Code（Claude Opus）依 L11 p.9 逐項補齊並擴寫：新增流程圖（依簡報第 3 頁重畫）、物種表、前端與後門鍵小節、執行緒池程式碼節錄、各階段耗時表（取自 `docs/evidence/phase-7-perf/trials.csv` 的診斷列）與結論；圖表改用提案圖的配色。Fig. 4 是作者自己在錄製示範時的遊戲截圖。內容都對照程式碼與量測檔查證，由作者審閱。
- 報告逐段審閱與改寫（2026-12-19）：作者逐節審閱，由 Claude Code（Claude Opus）依作者意見與定稿簡報的架構重寫：三個版本改稱 Brute force、Grid、Parallel，移除與提案的對照表、commit 雜湊與指令細節，AI 使用說明依作者意思改寫。Claude Code 在作者的 Apple M4 Pro 上以最終程式碼重跑正式世界的效能測試，原始數據放在 `docs/evidence/final-m4/`。
- 報告圖表重新設計（2026-12-19）：由 Claude Code（Claude Opus）把流程圖、執行順序、架構與效能曲線改畫成遊戲與定稿簡報的深色配色，圖中文字用遊戲的 Inter 字型；在作者的 Mac 上重拍 Fig. 3 的遊戲截圖；新增「誰吃誰」、物種總覽、網格查詢示意與美術流程四張圖，生物圖直接取自 `assets/art/textures`，美術流程的後四格由 `tools/art/art_sheet.cpp` 產生。門檻與體型都對照程式碼查證，由作者審閱定稿。
- 網站圖片更新（2026-12-19）：由 Claude Code（Claude Opus）依作者要求，把 Doxygen 網站首頁主視覺改成定稿簡報封面那張插畫（全版背景、文字在左，比照簡報第一頁），三個深度區換成簡報第 2 頁的三區插畫；這些插畫都由 `tools/art/deck/` 的腳本以遊戲既有貼圖合成（腳本自簡報工作資料夾收入倉庫，重新輸出與簡報版逐像素相同；午夜區另加 16:10 網站版構圖）。How to play 畫面在作者 Mac 上以遊戲內建 F12 截圖重拍（Retina 解析度）。架構頁的兩張 Graphviz 圖改成手繪的 SVG 圖與分階段清單，效能圖由 `tools/docs/site_speedup_chart.py` 從 `docs/evidence/phase-4/summary.csv` 以深色重畫（數據與原圖相同）。由作者審閱。
- README 重整、網站首頁改版（依作業系統推薦下載、首頁 Boids 魚群動畫、捲動動畫）與文件過時內容稽核修正（2026-12-17 起的 README 與網站提交，以及其後的文件 PR）：由 Anthropic 的 Claude Code（Claude Opus）協助撰寫與驗證，稽核另派 Claude Sonnet 子代理比對原始碼；作者決定範圍並審查合併。網站以 GitHub 公開 REST API 讀取最新 release 的版本與檔案大小，沒有新增函式庫、字型或圖片。

## Documentation toolchain

| 工具 | 用途與授權 |
|---|---|
| [Doxygen](https://www.doxygen.nl/) 1.9.8 | 從 `docs/site/` 的英文導覽頁與 `include/`、`src/` 標頭註解產生專案網站（首頁為 `docs/site/index.md`），由 `.github/workflows/docs.yml` 建置並部署到 GitHub Pages。授權：[GPL-2.0](https://www.doxygen.nl/license.html)。 |
| [Graphviz](https://graphviz.org/)（Ubuntu 24.04 內建版本） | Doxygen 的 `dot` 外掛，產生類別關係圖與呼叫／被呼叫圖。授權：[EPL-1.0](https://graphviz.org/license/)。 |
| [PptxGenJS](https://github.com/gitbrent/PptxGenJS)（npm，由 `docs/final/slides/build_slides.js` 使用） | 產生期末簡報 pptx；PDF 由下方 LibreOffice 渲染。授權：[MIT](https://github.com/gitbrent/PptxGenJS/blob/master/LICENSE)。 |
| [LibreOffice](https://www.libreoffice.org/)（headless `soffice`） | 將簡報 pptx 轉成 PDF。授權：MPL-2.0。 |
| [Pillow](https://python-pillow.org/)（Python） | app icon 工具 `tools/icon/render_icon.py`（點陣輸出）與簡報截圖裁切 `docs/final/slides/crop_images.py` 使用；美術管線的既有引用見上方。授權：MIT-CMU。 |
| [resvg_py](https://pypi.org/project/resvg-py/)（Python 綁定 [resvg](https://github.com/linebender/resvg)） | `tools/icon/render_icon.py` 將 SVG 圖示轉為點陣圖。授權：Apache-2.0 或 MIT（resvg 自 0.45 起；更早版本為 MPL-2.0）。 |
| LaTeX 工具鏈（IEEEtran 文件類別、TikZ／pgfplots、latexmk） | 排版 IEEE 雙欄報告 `abyss-evolution-report.tex`（僅離線排版執行檔外文件）。皆為 TeX Live 自由散布套件，授權依各套件發行聲明（LPPL／GPL 家族）。 |

兩者皆僅在開發機與 CI 作為**建置工具**執行，其輸出為靜態網頁；本遊戲不散布也不連結它們，執行檔無任何新增依賴。

交付文件的建置映像（Node＋PptxGenJS＋LibreOffice＋Python／Pillow＋TeX Live）於作者環境組裝時，其 Dockerfile 留在工作階段暫存目錄、未提交至本倉庫；重建請以上方與 `docs/final/slides/README.md`、`docs/final/report/README.md` 的離線指令為準。

- 2026-12-06 網站整理：導覽頁改為全英文（`docs/site/`），頁首、頁尾與樣式表（`docs/site/theme/`）以 Doxygen 1.9.8 的 `doxygen -w html` 範本修改，配色取自 `src/ui_palette.hpp`。網頁字型沿用遊戲已嵌入的 Inter（`assets/fonts/Inter.ttf`，SIL OFL 1.1 允許隨網頁散布，授權檔同目錄）。`docs/site/img/` 的截圖是本專案 `desktop-release` 在 Ubuntu 24.04 容器的 Xvfb 中實際執行（`--seed=73 --no-audio`，一般開局加 `--no-hints`，部分場景用 `--demo-mode`）擷取後裁切；裁掉展示模式右上角的效能疊層，因為 Xvfb 軟體繪圖的 FPS 不代表實機效能。OpenCode 中的 AI 助手（Claude）協助撰寫英文頁、樣式與截圖驗證。

- 2026-12-04 起的公開介面規則見 `AGENTS.md`：新增或修改公開 API 必須附英文 Doxygen 註解（`@brief`、`@param`、`@return`）。`docs.yml` 的 PR job 上傳 HTML artifact 預覽，push 到 `main` 才部署 Pages。

## 美術方向（平行軌道，2026-12-05 起）

- `docs/art/concept-a-target.jpg` 與 `docs/art/direction-comparison.jpg` 中的兩張概念圖，由 Google Gemini 圖像模型依文字描述生成（經 Composio 呼叫），只作為方向示意，不打包進遊戲、不作為素材。比較圖左欄是本專案實際截圖。
- 後製管線（顏色層＋光層、bloom、調色、水下光紋）由本專案以 raylib 5.5 的 render texture 與 GLSL 330 shader 實作；高斯模糊使用常見的「線性取樣 9-tap」權重（Rákos, "Efficient Gaussian blur with linear sampling", 2010）。未引入外部程式或素材。
- 「顏色層＋光層」與「預備、命中停格、餘韻」的觀念參考 [pixelfx](https://github.com/patch-gg/pixelfx)（MIT）的公開說明；未使用其程式碼或特效素材。
- OpenCode 中的 AI 助手（Claude）協助規劃美術規則書、實作與 Linux 截圖驗證；方向選擇與驗收由作者決定。
- 2026-12-05 起的生物美術：`assets/art/source/*.png` 由作者的 Google Antigravity CLI（`agy`）內建圖像生成工具依 `tools/art/creatures.json` 的描述生成（AI 生成，以 anglerfish 一張為風格參考），再由本專案的 `tools/art/trace.py` 轉成向量三角形 `assets/art/creatures.bin` 嵌入遊戲。轉換只用於離線工具、不隨遊戲發行的套件：[vtracer](https://github.com/visioncortex/vtracer) 1.0.0（MIT OR Apache-2.0，點陣轉向量）、[mapbox-earcut](https://github.com/skogler/mapbox_earcut_python) 2.1.0（ISC，多邊形三角化）、[svgelements](https://github.com/meerk40t/svgelements) 1.9.6（MIT，SVG 路徑解析）、NumPy／SciPy（BSD-3-Clause）、Pillow（MIT-CMU）。遊戲內的姿態對應、尾巴擺動、深海剪影、邊緣光與發光層屬本專案程式。AI 生成素材是否符合課程規範由作者確認。
- 更正（2026-12-05 稍晚）：為了風格一致，13 種生物與 9 個場景物件（`assets/art/source/`、`assets/art/props-source/`）全部改用作者以 ChatGPT 內建圖像生成依 `tools/art/CHATGPT_PROMPTS.md` 生成的版本（以 ChatGPT 自己生成的 leviathan 為風格參考）；先前 Antigravity 生成的 7 張已被取代。場景物件由 `tools/art/trace_props.py` 轉成 `assets/art/props.bin`。工具與授權同上。
- 2026-12-06 貼圖美術（`feat/art-textured`）：`assets/art/source/` 與 `assets/art/props-source/` 的 22 張圖換成作者 ChatGPT 生成的原始檔全尺寸版本（1254 x 1254 px；先前倉庫內是縮到 800 px 的複本），檔名不變。`tools/art/texture.py` 以與 `trace.py` 相同的去背與裁切產生 `assets/art/textures/*.png`（RGBA，長邊至多 1024 px，player 640、shoal 512、lanternfish／shrimp 640、puffer／shallow_hunter 768；總計約 6.9 MB，嵌入執行檔），執行期以三角網格貼圖繪製，向量描摹資料（`creatures.bin`、`props.bin`，已用 1254 px 原圖重描）保留為邊緣光、輪廓、發光器官與退路（`--vector-art`）。素材授權與 AI 生成註記同上，沒有新增第三方素材或程式庫。`tools/art/art_sheet.cpp`（目標 `abyss_art_sheet`，不屬於遊戲或 CTest）用真實繪製程式碼輸出向量對貼圖的比較圖、小尺寸、動畫幀與對位疊圖。OpenCode 中的 AI 助手（Claude）協助實作與 Linux 軟體 GL 截圖驗證。
- App icon (2026-12-06): `assets/icon/abyss-icon.svg` was drawn for this project as hand-written SVG (AI-assisted by the coding agent, no external artwork, no third-party licence). `tools/icon/render_icon.py` renders it with resvg-py and Pillow to the PNG sizes, `abyss.ico` (Windows executable icon), the site favicon and logo, and `docs/site/img/social-preview.png` (uses the bundled Inter font, SIL OFL 1.1).
