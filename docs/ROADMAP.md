# Roadmap and acceptance gates

Phases 0–4 are accepted with recorded limits. The owner tried the [Phase 5 baseline](PHASE_5.md) and asked for clearer combat and feeding. [Phase 5.1](PHASE_5_1.md) is accepted with limits for proceeding to delivery on 2026-12-02; latest personal Mac checks remain unverified. Phase 6A–6C is accepted as the pre-redesign prototype checkpoint on 2026-12-02; Phase 7 gameplay redesign was accepted on 2026-12-06, and slide/report drafts now live in docs/final/. The syllabus lists presentation on 12/18; L10 p.6 labels presentation/demo 12/19, so confirm the actual session date with the teacher and target readiness by 12/17. Slides due 12/19 00:00, report 12/25 00:00 per course announcement.

| Gate | Scope | Evidence required | Status |
|---|---|---|---|
| 0 | Proposal/design | Submitted proposal | COMPLETE (user reported) |
| 1 | Foundation | CMake targets and presets; core builds without raylib; headless test via CTest; graphical smoke build on Linux if dependencies present; Mac native build and window smoke test; build docs and CI | ACCEPTED — PASS_WITH_LIMITS (hosted CI blocked) |
| 2 | Playable prototype | Mouse steering, fixed-step world, camera, food, schooling/Boids, basic NPCs, brute-force baseline; deterministic fixture tests; owner can play and feed | ACCEPTED — PASS_WITH_LIMITS (hosted CI blocked; owner reports successful native run) |
| 3 | Gameplay | Three seamless zones, predator/prey, energy, reproduction toggle, shared evolution choices, regroup/boost, succession, milestones and sustained survival/defeat; automated scenarios and owner playtest | ACCEPTED — PASS_WITH_LIMITS; gameplay refinement and baseline see 3.1/4A |
| 3.1 | Gameplay & interaction refinement | Mouse-first UI, shared geometry and health combat, cooperative hunts and finite resource sharing, reproducible normal-start regression and owner playtest | ACCEPTED — owner playtest acceptable, polish deferred; original Mac failures addressed in 4A |
| 4A | Baseline preflight | Diagnose macOS normal/alternate playthrough failures, retain portable regression and establish sequential reference | ACCEPTED — PASS_WITH_LIMITS; Linux, emulated ARM64 and native macOS CI passed; personal Mac retest deferred |
| 4 | Optimization | Grid equals brute-force neighbors; pool and double buffer with local events; conflict tests, single/parallel comparison, sanitizer evidence and reproducible benchmark | ACCEPTED — PASS_WITH_LIMITS; native CI 36/36, owner accepts proceeding, detailed personal Mac evidence not supplied |
| 5 | Gameplay Polish & Visual Experience | Natural mouse-first controls, meaningful colony cooperation and progression, distinct ocean atmosphere, readable feedback, integrated owner playtest; preserve Phase 4 backends and historical evidence | ACCEPTED — PASS_WITH_LIMITS; owner authorizes proceeding, remaining polish deferred; latest personal Mac checks pending |
| 6A–6C | Delivery preparation | Desktop Release, offline runtime, opt-in demo and recording reference, editable architecture/benchmark evidence | ACCEPTED — PASS_WITH_LIMITS; prototype checkpoint, latest detailed personal Mac verification pending |
| 7 | Gameplay Redesign & Final Refinement | Owner-led design discussion, incremental implementation and playtest, revised regression/equivalence evidence | ACCEPTED (2026-12-06) — 7A–7G merged (7D #10, 7E #9, 7F #15 with difficulty #17, 7G #22; Windows support #8), followed by the pause/victory/settings cards (#23), the app icon (#25) and textured art (#26). The owner played the integrated main on Mac and found it acceptable ("目前都可以"). Windows 11 playtest remains open; the current-version performance re-measurement is recorded in [PERFORMANCE](PERFORMANCE.md) (2026-12-06). See [Current status](#目前狀態2026-12-06) |
| Art (parallel) | Art direction A: lighting, palette, creatures, cues, hit feel per [ART_DIRECTION](ART_DIRECTION.md) | Staged before/after captures, independent review, owner Mac check per stage | ACCEPTED (2026-12-06) — first full pass #18; round 2 #21 (retrace, icon HUD, pause button, trait cards, onboarding, Leviathan guidance, synthesised audio, hit feel); pause/victory cards and settings #23; app icon #25; textured meshes from the full-size originals #26. Owner checked the integrated main on Mac and found it acceptable |
| 6D–6F | Final course submission | Author recording, 5–7 slides, 4–8 page IEEE report, delivery decision | IN PROGRESS — drafts of the slides, report and demo script are in [docs/final/](final/); recording and owner review pending |

Suggested dates: Phase 1–2 by 12/3; Phase 3 by 12/8; Phase 4 by 12/12; Phase 5–6 by 12/17. Overlap only when it does not jeopardize acceptance. Cut optional effects, multiplayer, SoA/SIMD and elaborate species before core functionality. Preserve baseline and reviewable commits.

## 目前狀態（2026-12-06）

**已合併進 main。作者 2026-12-06 在 Mac 試玩整合後的 main，表示目前都可以接受；最後一欄保留各階段當時列出的細項，作為之後回歸時的檢查清單（Windows 11 實機試玩仍未做）：**

| 項目 | 合併 | 驗證紀錄 | 仍待作者確認 |
|---|---|---|---|
| Windows x64 支援與三平台下載檔 | #8 | [Windows 支援驗證紀錄](PHASE_7.md#windows-支援驗證紀錄)：MSVC 建置、完整 CTest、四工具鏈逐刻比較 | Windows 11 實機試玩、100%／150% 縮放 |
| 7D 巨獸戰、勝利統計、展示場景、即時切換後端 | #10 | [7D 驗證紀錄](PHASE_7.md#7d-驗證紀錄) | 作者驗收、原生正式通關計時 |
| 7E 生態互動、掠食者強化、滑鼠操作 | #9 | [7E 驗證紀錄](PHASE_7.md#7e-驗證紀錄) | 作者實機試玩 |
| 7F 攝食回體、狂熱、Burst、狀態效果；難度中等提升 | #15、#17 | [7F 驗證紀錄](PHASE_7.md#7f-驗證紀錄)、[7F 難度驗證紀錄](PHASE_7.md#7f-難度驗證紀錄) | 作者實機試玩 |
| 美術方向 A 第一輪與第二輪（介面、新手提示、合成音效、重描美術） | #18、#21 | [ART_DIRECTION](ART_DIRECTION.md) 實作紀錄 | 第二輪的 Mac 觀感 |
| 7G 海盆地形、持續型狂熱、魚群上限隨等級成長、節奏 | #22 | [7G 驗證](PHASE_7.md#7g-地形狂熱魚群上限與節奏2026-12-06-作者授權通宵進行)：完整 CTest 67/67，新手危險判定改用 30 個種子與主線比較（作者決定） | 地形手感、峽谷導航、狂熱與大魚群 |
| 暫停、勝利、全滅雙欄卡片與設定存檔 | #23 | [ART_DIRECTION](ART_DIRECTION.md) 實作紀錄：完整 CTest 68/68 | Mac 設定路徑、全螢幕 |
| App icon（視窗、Windows 執行檔、網站、README） | #25 | `tools/icon/render_icon.py`；Windows CI 建置含圖示 | 手動上傳 GitHub 分享預覽圖 |
| 貼圖網格美術（1254 px 原檔） | #26 | [ART_DIRECTION](ART_DIRECTION.md) 實作紀錄：完整 CTest 68/68 | 無（作者已在 Mac 確認可接受） |
| 以小搏大：紅圈大魚改為低機率咬中（1.6 倍 4%，隨體型比平方遞減），咬中會喚醒休息中的掠食者；被魚群咬過的魚頭上顯示血條（約 2.5 秒淡出），巨獸在畫面內時於狀態列下方顯示 Boss 血條（皆為佔位圖形，最終樣式由美術分支處理） | #50 | `long_shot_bites`、`health_capacity`、`synth_clips`（血條計時）測試；4000 種子實測命中率 4.2%／2.7%／1.3%（1.6／2／3 倍） | 作者實機試玩手感與數值；血條實機畫面（螢幕鎖定，尚未截圖確認） |
| 巨獸戰加難：巨獸也適用以小搏大但與每刻 8 口上限共用（作者決定；5 級硬磨約每分鐘 5%、6 級約 9.5%，同時每分鐘失約 90 隻；6 級直衝硬磨 14.75 分鐘只削 36% 即全滅）、每刻最多 8 口咬中、被咬後休息最多 1 秒、HP 420 → 12000；Boss 血條改疊在狂熱／連擊條下方 | #50 | `leviathan_crowding` 測試；巨獸戰 Demo 無畫面實測：直衝不衝刺約 10.8 秒、被撲中 2 次，衝刺約 3.6 秒（原本 0.5／0.25 秒、來不及撲咬）。取代 [PHASE_7](PHASE_7.md) 7A「巨獸 420 HP」的數值 | 作者實機試玩巨獸戰難度 |
| 破關後巨獸陸續回來：打贏後每 60 秒在深淵底三個巢位（原巢與左右各 2000）之一升起一隻滿血巨獸，最多同時 3 隻；吃掉一隻後 60 秒再補；魚群任一隻在巢位 1200 內就不在那裡生成。音樂、Boss 血條、撲咬提示跟隨離魚群最近的一隻，勝利後靠近巨獸會重新響起 Boss 音樂（作者決定：破關前只有一隻、破關後慢慢變多，取代 [PHASE_7](PHASE_7.md)「全場唯一」） | #50 | `leviathan_return` 測試（逐隻出現、上限、避開魚群、空巢補回、世界驗證上限） | 作者實機試玩破關後的節奏與數量 |
| 展示後門鍵（F1 按鍵列表、F3 隱藏整個展示疊層、F8 立刻狂熱、F9 補滿體力、F10 快轉 1／2／4 倍、F12 巨獸剩 1 HP）與 `make`／`make run`／`make demo`／`make test` 捷徑 | #51 | 見 [PR #51](https://github.com/wulukewu/abyss-evolution/pull/51) | 作者實機試玩 |

**工具與文件：** CI 分層在 [PR #19](https://github.com/wulukewu/abyss-evolution/pull/19) 驗證，快速層 8 分 14 秒、完整層 26 分 01 秒，合併前規則見 [CI 分層](DEVELOPMENT.md#ci-分層)。專案網站與 README 在 #20 改為英文，網站由 `docs/site/` 與標頭註解產生。Release 工作流程（手動 dispatch、日期版號 `vYYYY.MM.DD[.N]`、固定檔名三平台下載包＋`SHA256SUMS.txt`、一律先開 draft release，publish 由作者按）於 2026-12-09 由作者授權新增（PR #43）；首個正式版 v2026.12.11 已於 2026-12-11 發布並標為 Latest（建於 #50、#51 合併之前，所以還不含那兩個 PR 的內容），`releases/latest/download/<檔名>` 直鏈已生效。2026-12-02「No formal release or tag authorized」的決定自此由「可建 pipeline、publish 仍由作者逐次決定」取代。同日作者授權 macOS 改出 universal2 包（`x86_64;arm64`、deployment target 11.0），冒煙測試含 Rosetta 實跑 x86_64 切片；Intel Mac 支援的實機試玩仍 **PENDING**（作者可先以 `arch -x86_64` Rosetta 試玩代替）。

**課程期限（依課程公告；實際報告日請向老師確認）：** 課綱列 12/18 報告，L10 p.6 標示 12/19 報告／展示，目標 12/17 前準備好；投影片 12/19 00:00、IEEE 報告 12/25 00:00 截止。`docs/delivery/` 是 Phase 6 改版前原型的交付快照，期末交付資料（6D–6F）的草稿在 [docs/final/](final/)（投影片、IEEE 報告、Demo 腳本），待錄影與作者確認。

## Phase 1 驗證紀錄

- Ubuntu Server VM 22.04.5 LTS（x86_64，Linux 5.15.0-204）：GCC 11.4.0、Git 2.34.1；CMake／CTest 3.22.6、Ninja 1.13.0 裝在隔離目錄。原 VM 未安裝 X11／OpenGL 開發套件。
- VM 無圖形版：`cmake --preset headless-debug`、`cmake --build --preset headless-debug`、`ctest --preset headless-debug --output-on-failure`。清除 `DISPLAY`／`WAYLAND_DISPLAY` 並以 `unshare --user --map-root-user --net` 停用網路後，從乾淨副本建置及測試：1/1 通過，未建立 `_deps`。`ldd` 確認測試程式無圖形或音訊動態依賴。
- 核心可獨立建置：以 `ABYSS_BUILD_GAME=OFF`、`BUILD_TESTING=OFF` 設定，執行 `cmake --build <build-dir> --target abyss_core` 通過。負向測試：將暫存副本的步進改為每次加 2，Release 的 CTest 如預期失敗（`Expected tick 1, got 2`，離開碼 8）。
- Linux 桌面版：在 Ubuntu 24.04.5 LTS x86_64 容器（GCC 13.3.0、CMake／CTest 3.28.3、Ninja 1.11.1）執行 `cmake --preset desktop-debug`、`cmake --build --preset desktop-debug --parallel 4` 及 `ctest --preset desktop-debug --output-on-failure`，通過 1/1。另於停用容器網路時，以 Xvfb 和 Mesa llvmpipe 啟動 `./build/desktop-debug/abyss`，確認 800×450 視窗顯示專案標題及 `Core tick: 1`，送出 Esc 後正常退出（離開碼 0）。
- GitHub Actions：[首次 PR 執行](https://github.com/wulukewu/abyss-evolution/actions/runs/46420883366)已觸發，但 GitHub 回報帳務或支出上限問題，兩個工作均未啟動。已在 Ubuntu 24.04.5 容器重現 Linux CI 的建置與測試指令（1/1 通過）；macOS hosted CI 未驗證；原生本機驗證見下一項。
- 2026-11-30 作者於 Apple M4 Pro 原生 macOS 終端驗證 commit `5364a166a078d17f9cbb073559731fae6e6326cc`：arm64、AppleClang 21.0.0.21000334、CMake 4.5.1、Ninja 1.13.2、Command Line Tools。desktop-debug configure/build 成功，CTest 1/1 通過，Mach-O 64-bit arm64；raylib 5.5 GLFW/Cocoa 初始化成功，Apple M4 Pro OpenGL 4.1 / GLSL 4.10，800×450 視窗正常關閉，exit 0。上游 CMake/OpenGL/stb_vorbis 警告非阻塞。作者同意結束 Phase 1 並進入下一階段；貼出的 log 只含一次退出，未分別提供 Esc、關閉按鈕與畫面文字的獨立證據，不宣稱兩次實測皆有紀錄。
- Review: PR #1 的全部 11 個變更檔案已審閱，無阻塞性程式碼問題。Phase 1 判定 **PASS_WITH_LIMITS / ACCEPTED**；接受 GitHub hosted CI 未啟動的限制，以實際 Ubuntu 與 macOS 測試作為此次驗收依據。

## Phase 2 驗證紀錄

以 `2d06b5a00991a6880543bbf2611003e6598696bf` 建立分支。`62726b0`（2A 世界）、`126f5f1`（2B 玩家／相機）、`5775be9`（2C 群游）、`17b1b57`（2D 攝食）、`90ef91f`（2E 繪製）分別驗證 Ubuntu 無圖形與 Linux 桌面建置。

| 驗證 | 實際環境與結果 |
|---|---|
| Headless Debug | Ubuntu 22.04.5 x86_64 VM，GCC 11.4.0、CMake／CTest 3.22.6、Ninja 1.13.0。停用網路及顯示環境後從乾淨輸出目錄建置，CTest 14/14；直接執行 `abyss_tests` 也通過，無 `_deps`，`ldd` 無圖形及音訊連結。 |
| Headless Release | 同 VM，使用 `headless-release`。CTest 14/14。 |
| ASan／UBSan | 同 VM，使用 [消毒器指令](DEVELOPMENT.md#linux-無圖形消毒器sanitizers)，CTest 14/14，未回報錯誤。 |
| 反向測試 | 隔離副本的 Release 建置：故意把個體狀態提早寫回，`schooling_tick` 因對稱性被破壞而失敗；故意讓同距離的高 ID 搶走食物，`feeding_contention` 失敗。兩個 CTest 皆回傳 8。 |
| Linux 桌面／Xvfb | Ubuntu 24.04.5 x86_64 容器，GCC 13.3.0、CMake／CTest 3.28.3、Ninja 1.11.1，CTest 14/14。以 1200×800×24 Xvfb、Mesa llvmpipe 及 `xdotool` 操作：960×600 視窗可見，滑鼠向右可移動並攝食，HUD 體型 14.0→15.6、`FED` 0→1；移至右牆仍見玩家。Esc 和 X11 `WM_DELETE_WINDOW` 訊息分別測試，皆正常關閉、狀態碼 0。 |
| GitHub hosted CI／macOS | Hosted CI 的結果見 PR Checks；Phase 1 帳務阻塞紀錄見上方。Phase 2 hosted CI 的 Linux 與 macOS 工作均未啟動；作者本機試玩紀錄見下方。 |

無圖形與桌面建置指令見 [README](../README.md)。離線 Debug 以 `env -u DISPLAY -u WAYLAND_DISPLAY unshare --user --map-root-user --net` 執行 `cmake --preset headless-debug -B "$build_dir"`、`cmake --build "$build_dir"` 及 `ctest --test-dir "$build_dir" --output-on-failure`。桌面容器設定 `cmake --preset desktop-debug -B "$desktop_build"`、`cmake --build "$desktop_build" --parallel 4`、`ctest --test-dir "$desktop_build" --output-on-failure`，在停用網路的容器內以 `xvfb-run -a -s '-screen 0 1200x800x24'` 啟動，對視窗送出滑鼠與關窗事件並用 `xwd` 擷取畫面。

同一次 Linux 執行： [攝食前](evidence/phase-2-before.png) · [攝食後與魚群](evidence/phase-2-after.png) · [右側邊界](evidence/phase-2-wall.png)。HUD 的 FPS 是當時畫面顯示，未作為效能評估。

### Phase 2 owner acceptance (2026-11-30)

- Reviewed the core, renderer, build configuration, and all 14 test cases at `ec7c08ff1e85a4cfa7d5e66274c3c6b608d4fe7c`. No blocking issues found for the prototype scope.
- Owner reports the game runs without significant problems on their Mac and prefers proceeding to core gameplay, deferring minor detail refinements. No Phase 2 terminal output or individual checklist evidence was supplied, so macOS test counts, exact binary architecture and each exit method are not independently verified for this revision.
- Linux Debug/Release/ASan+UBSan 14/14 and GUI smoke results are agent-reported and recorded above. Hosted CI remains blocked before job execution. Acceptance: **PASS_WITH_LIMITS**. Proceed to Phase 3.
- Defer visual polish, numerical tuning, movement/camera feel and minor boundary presentation until integrated gameplay is available. No specific bug was reported by the owner. Correctness, crashes, core architecture and cross-platform regressions remain blocking.
- Phase 3 must separate species, colony membership and controlled leader identity; preserve stable IDs and immutable current/next updates, deterministic interaction resolution and the brute-force reference. Phase 4 will address neighbor/feeding scan costs and per-worker scratch storage.

## Phase 3 驗證紀錄

下列為 Phase 3 原型的歷史紀錄；不可用來驗收 Phase 3.1。

基底 `52ed3df0ccec6619c776a75ef93488350d114728`。分開提交：`ddc39d0`（3A 族群生命週期）、`999743a`（3B 海域）、`1e35ea5`（3C 捕食）、`7c5a5c2`（3D 演化）、`83cb1e3`（3E 族群控制）、`42615c9`（3F 目標與重開）。

| 驗證 | 實際結果 |
|---|---|
| Offline Headless Debug | Ubuntu 22.04.5 x86_64 VM、GCC 11.4.0、CMake／CTest 3.22.6、Ninja 1.13.0。乾淨目錄、無顯示和網路，22/22；沒有 `_deps`，測試執行檔無圖形動態依賴。 |
| Headless Release | 同一 VM，22/22。 |
| ASan／UBSan | 同一 VM，22/22，未回報錯誤；指令見 [DEVELOPMENT](DEVELOPMENT.md)。 |
| Linux Desktop Debug | Ubuntu 24.04.5 x86_64 容器、GCC 13.3.0、CMake／CTest 3.28.3、Ninja 1.11.1，22/22。 |
| Linux Xvfb／Mesa 實機視窗 | `xdotool` 實際送出滑鼠與鍵盤。正常開局驗證攝食、繁殖、開關、加速、演化、暫停及穿入暮光帶；兩個顯式場景驗證交棒、深海達成後移動、滅絕及 R 重開。Q 與 X11 `WM_DELETE_WINDOW` 都以 `0` 退出。 |
| 正式種子無圖形試跑 | 暫存 C++ 驅動程式只使用公開操作，沒有套用演示場景：先逐一瞄準淺海活躍食物，選代謝與深海適應，達六隻後停止繁殖，集結往 `x≈1900` 下潛，於午夜帶就地覓食。第 **3,225** 刻有三隻存活並達成目標；同一建置重跑輸出一致。另兩條測試路線未勝，不視為平衡驗收。 |
| Hosted CI／macOS | 以 PR Checks 為準，既有帳務限制不可當成通過。作者在 Apple Silicon 上針對 Phase 3 的原生建置與操作為 **PENDING**。 |

主要命令：`cmake --preset headless-debug`／`headless-release`、`cmake --build --preset <preset>`、`ctest --preset <preset> --output-on-failure`。離線 Debug 另在 `env -u DISPLAY -u WAYLAND_DISPLAY unshare --user --map-root-user --net` 內用 `cmake --preset headless-debug -B "$build_dir"`、`cmake --build "$build_dir"`、`ctest --test-dir "$build_dir" --output-on-failure`。Linux 桌面容器用 `cmake --preset desktop-debug -B "$desktop_build"`、`cmake --build "$desktop_build" --parallel 4`、`ctest --test-dir "$desktop_build" --output-on-failure`；GUI 在無網路容器內用 `xvfb-run -a -s '-screen 0 1200x800x24 -noreset'` 啟動，擷取工具為 `xwd`。

- 正式開局：[初次繁殖與演化](evidence/phase-3-normal-feed.png)（`FED 4 / COLONY 2`）、[進入暮光帶並集結](evidence/phase-3-twilight.png)（`COLONY 3`，畫面可見獵魚及深處的頂級掠食者）。
- `--demo=midnight`：[原領頭死後的三隻成員及第二輪演化](evidence/phase-3-offer-two.png)、[目標達成](evidence/phase-3-victory.png)、[達成後繼續探索](evidence/phase-3-exploring.png)。
- `--demo=extinction`：[Game Over](evidence/phase-3-extinction.png)、[按 R 回到正常開局](evidence/phase-3-restarted.png)。

Linux 驗證可作為程式正確性的證據，不代表原生 macOS 手感。遊戲數值與視覺仍待 [後續調整](DESIGN.md#後續調整polish-backlog)。本階段不以 HUD FPS 作效能結論。

## Phase 3.1 驗證紀錄

本輪以 `5697c4e` 為基底，依賴順序是 3.1B 幾何／咬擊 `b9f9fef` → C 狩獵 `7a17acf` → D 資源 `5a3c550` → A 操作 `01a6b43` → E 正式開局回歸、演示與驗證 `80c6b32`。原型的舊通關時間不沿用。

| 驗證 | 環境與實際結果 |
|---|---|
| Headless Debug／Release | Ubuntu 22.04.5 x86_64 VM、GCC 11.4.0、CMake／CTest 3.22.6、Ninja 1.13.0。各 **28/28**。 |
| ASan／UBSan | 同一 VM，啟用 AddressSanitizer、UndefinedBehaviorSanitizer 與 leak detection，**28/28**，未回報錯誤。精確組態見 [DEVELOPMENT](DEVELOPMENT.md#linux-無圖形消毒器sanitizers)。 |
| Linux Desktop Debug | Ubuntu 24.04.5 x86_64 容器、GCC 13.3.0、CMake／CTest 3.28.3、Ninja 1.11.1；維持 raylib 5.5，**28/28**。 |
| Linux Xvfb／Mesa | 960×600 遊戲視窗，Xvfb 1200×800×24、Mesa llvmpipe，五組實際 X11 滑鼠驗證均通過。正式開局攝食與繁殖切換、Space 加速、暫停／繼續、重開取消／確認；午夜場景兩輪點選、領頭交接與達成後移動；滅絕重開；縮放中獵物選取、個別咬擊與分食；右鍵撤回、空水清除、面板不穿透、失焦暫停與恢復。 |
| Hosted CI／macOS | Phase 3.1 [首次提交驗證](https://github.com/wulukewu/abyss-evolution/actions/runs/46485529604) 的 Linux、macOS 工作均因 GitHub 帳務或支出上限而未啟動。最新結果見 [PR Checks](https://github.com/wulukewu/abyss-evolution/pull/3/checks)。原生 macOS 建置與作者試玩為 **PENDING**；見 [README 驗收清單](../README.md#apple-silicon-macos原生建置與試玩)。 |

無圖形命令：對 `headless-debug` 及 `headless-release` 分別執行 `cmake --preset <preset>`、`cmake --build --preset <preset>`、`ctest --preset <preset> --output-on-failure`。桌面容器在 `/src` 以已設定的 `desktop-debug` 快取執行 `cmake --build "$desktop_build" --parallel 4`、`ctest --test-dir "$desktop_build" --output-on-failure`；GUI 命令見 [Linux 真實滑鼠驗證](DEVELOPMENT.md#linux-真實滑鼠驗證)。同一 Linux Release 執行檔兩次跑預設路線，標準輸出由 `cmp` 比對一致。

正式開局驅動：`./build/headless-release/abyss_playthrough <seed> <corridor-x>`。僅呼叫公開命令和輸入，策略為日照帶覓食、選代謝與深海適應、下令狩獵及分食、集結下潛、午夜帶就地覓食；有機會時繞開掠食者。兩個 CTest 回歸案例要求出生、兩輪升級、實際咬中及至少兩隻分食，並達成目標後存活 120 刻。多魚咬同一獵物另由 `cooperative_combat` 和桌面場景驗證。

| 種子／下潛 X | 最高族群 | 咬中者／分食者 | Linux Release 結果 |
|---|---:|---:|---|
| `20261130 / 2100`（預設回歸） | 7 | 1／3 | 第 2,485 刻勝利、6 隻存活；續玩到 2,605 刻 |
| `73 / 1550`（替代回歸） | 8 | 2／4 | 第 2,283 刻勝利、6 隻存活；續玩到 2,403 刻 |
| `42 / 1680` | 6 | 2／3 | 第 2,135 刻勝利、5 隻存活；續玩到 2,255 刻 |
| `20261130 / 1900` | 7 | 1／3 | 未達標；第 4,370 刻滅絕 |
| `20261130 / 600` | 7 | 1／3 | 未達標；第 8,515 刻滅絕 |

- 正常開局：[出生](evidence/phase-3.1/normal-start.png)、[實際攝食](evidence/phase-3.1/normal-feeding.png)、[重開確認](evidence/phase-3.1/restart-confirm.png)。
- 狩獵：[滑鼠鎖定](evidence/phase-3.1/combat-target.png)、[命中及幾何](evidence/phase-3.1/combat-bites.png)、[屍體分食](evidence/phase-3.1/combat-feeding.png)、[撤回與集結](evidence/phase-3.1/regroup.png)、[失焦暫停](evidence/phase-3.1/focus-paused.png)。
- 選單和結局：[第一輪演化](evidence/phase-3.1/evolution-one.png)、[第二輪演化](evidence/phase-3.1/evolution-two.png)、[深海目標](evidence/phase-3.1/midnight-victory.png)、[勝利後探索](evidence/phase-3.1/midnight-exploring.png)、[滅絕](evidence/phase-3.1/game-over.png)。另附 [實際事件摘錄](evidence/phase-3.1/events.txt)。

限制：Linux 桌面自動操作驗到正式開局攝食；完整正式路線是無圖形回歸，桌面狩獵與深海目標使用明示場景。跨平台數值及原生上手體驗待 macOS 試玩，五組路線也不足以宣稱整體平衡。作者已同意玩法方向可先接受、剩餘手感與平衡留到 Phase 5；技術驗收仍待以下 preflight。

### Owner playtest and Phase 4 baseline preflight

- Owner reports the revised gameplay is acceptable, but not fully satisfying; defer further gameplay feel, combat pacing, cooperation tuning and balance to Phase 5 rather than reopening the full design now.
- 作者提供原生 macOS `f93c695` 的兩條通關失敗日誌：皆完成演化、狩獵／分食後在午夜階段滅絕，分別為第 5,475、6,973 刻。其餘 26 項依前次摘要推定通過；新版仍待重跑。
- Investigate on existing PR #3 before accepting the technical baseline. Compare initial seeded world, RNG/distributions, trajectory and failure predicate; do not assume library differences without evidence. Preserve strict deterministic fixture rules and complete normal-start gameplay regression. If stochastic route viability is platform-sensitive, distinguish deterministic scenario/replay contracts from exploratory balance outcomes, with independently justified portable fixtures and actual successful normal-start evidence on target platforms. Do not disable tests, lower victory conditions, silently mark expected failures, cherry-pick seeds or add platform-specific gameplay rules merely to obtain green tests.
- Keep gameplay changes narrow. Sequential soft food reservations currently depend on stable ID ordering and updated reservations within the tick; explicitly preserve that semantic in Phase 4 (separate ordered allocation if necessary), not just parallelize the existing loop. Combat simultaneous damage, carcass budgets, stable IDs and event order must remain unchanged unless a documented correctness fix is accepted.
- PR #3 stays open pending the baseline check and owner review. No optimization or merge in this preflight. Phase 5 should revisit player experience with integrated playtests, not only visual polish.

### Phase 4A 驗證結果

- `bb72a47` 確認融合乘加（FMA）可重現兩條原版滅絕；統一捨入政策後，Linux Debug、Release、ASan／UBSan、Desktop Debug 和模擬 ARM64／Clang／libc++ Release 各 **29/29**。兩條原路線仍須完整通關。
- Phase 4A 的 [hosted CI](https://github.com/wulukewu/abyss-evolution/actions/runs/46558876524) 已實際執行：Ubuntu **29/29**，原生 macOS 15.8.2 arm64／AppleClang 17 **29/29**，兩條通關測試皆過；作者自己的 Mac 重測待確認。
- [對照實驗、命令與限制](PHASE_4A.md) · [循序基準與軟保留設計](DESIGN.md#phase-4a循序參考與平行化順序約束) · [Mac 重測](../README.md#apple-silicon-macos原生建置與試玩)。

### Owner acceptance (2026-12-01)

- Owner accepts Phase 3.1 gameplay as adequate, not fully satisfying; postpone gameplay feel, combat readability, cooperation tuning, difficulty, exploration and visual polish to Phase 5.
- Phase 4A FMA diagnosis and compiler policy accepted based on agent-reported controlled experiments, Linux tests and verified successful native macOS arm64 hosted CI. Original Mac failures remain historical evidence. Personal M4 Pro retest is deferred at the owner's request, not recorded as a pass.
- Phase 3/3.1/4A accepted as the sequential reference. Phase 4 must retain the reference, original gameplay and floating-point policy, sequential reservation semantics and two normal-start playthroughs. Require same-build equivalence tests before performance claims. The owner will revisit native GUI/functional checks at a later integrated checkpoint.

## Phase 4 驗證紀錄

基底 `a9e036bafb84ec515b5d879098877e5e307d5125`（PR #3 合併後）。4B 基準／診斷 `ae01cd4`、4C 循序網格 `9516b7f`、4D 工作池 `99b6837`、4E 等價測試 `cb0215a`、4F 實驗腳本與首輪結果 `cc45f82`／`cbf9ad6`、4G 桌面參數與 F3 資訊 `acd40be`。`ed51aa2` 將工作池改為 libc++ 也能使用的 `std::thread`，補測跨格的浮游食物成長如何影響同刻屍體接觸；提交的效能數據以此版工作池重跑。所有變更留在 `feature/phase-4-simulation-optimization` 供驗收。

| 驗證 | 實際結果與命令 |
|---|---|
| Linux Headless Debug／Release | Ubuntu 22.04.5 x86_64 VM／GCC 11.4.0，各 **36/36**。以 `cmake --preset <preset>`、`cmake --build --preset <preset>`、`ctest --preset <preset> --no-tests=error --output-on-failure`，其中 `<preset>` 為 `headless-debug` 或 `headless-release`。 |
| ASan／UBSan | 同一 VM，含 leak detection，**36/36**，未回報錯誤。依 [消毒器指令](DEVELOPMENT.md#linux-無圖形消毒器sanitizers) 執行。 |
| 獨立 TSan | 同一 VM，**3/3**（網格、逐刻等價、工作池），未回報競態；涵蓋已執行案例。依同一節 TSan 指令與 `-L '^optimization$'` 執行。 |
| Linux Desktop Debug | Ubuntu 24.04 x86_64 容器／GCC 13.3.0／CMake 3.28.3／Ninja 1.11.1，離線使用固定 raylib 5.5 源碼。以 `cmake --preset desktop-debug`、`cmake --build --preset desktop-debug` 及 `ctest --preset desktop-debug --no-tests=error --output-on-failure`（容器另指定建置目錄與 raylib 快取），**36/36**。 |
| Linux Xvfb 操作 | `tests/linux_gui.sh`：預設網格的 `normal`／`midnight`／`extinction`／`combat`／`orders` 全通過；暴力及 4-worker 平行各重跑正式開局，覆蓋 F3、攝食、加速、暫停與重開保留後端。另以 `--dev-info` 啟動平行滅絕演示並成功重開。見 [重現指令](DEVELOPMENT.md#linux-真實滑鼠驗證) 及 [開發者資訊畫面](evidence/phase-4/developer-info.png)。 |
| GitHub hosted CI | 見 [Phase 4 分支檢查](https://github.com/wulukewu/abyss-evolution/actions/workflows/build.yml?query=branch%3Afeature%2Fphase-4-simulation-optimization)。 |

- 兩條正式路線保留原 seed 與下潛座標，`grid`、`parallel` 逐刻與同一執行檔的 `brute` 比較世界、控制、事件和亂數；三後端各完成勝利並繼續存活 120 刻。Linux Release 的兩條路線分別於 2,485、2,283 刻達成。
- 29 組工作負載、790 個 Release 計時試次和 158 個獨立診斷試次。原始正式開局循序網格最快，作為桌面預設；高密度保留退化案例。參見 [實驗與限制](PERFORMANCE.md)、[原始試次](evidence/phase-4/trials.csv) 及 [圖表](evidence/phase-4/speedup.svg)。
- 2026-12-01 作者回覆目前可接受並同意繼續。先前貼出的 28 項 CTest 是舊版 f93c695；最新 Phase 4 個人 Mac CTest 36/36 與各操作的逐項輸出未提供，不宣稱已逐項驗證。原生 macOS hosted CI 與 Linux hosted CI 的 [實際執行紀錄](https://github.com/wulukewu/abyss-evolution/actions/runs/46598337261) 均 36/36。審查核對 948 筆 CSV、158 組中位數與各情境 digest；未重新執行效能或消毒器實驗。Phase 4 接受為 PASS_WITH_LIMITS。Phase 5 改善操作、戰鬥與群體合作、演化與探索、美術及平衡，並重新跑所有適用的功能、通關與後端等價測試。保留 Phase 4 原始資料及受測提交 1f8bc41abf88310cb1a90e1abc5c87fb2c1c0483，不把歷史數值冒充 Phase 5 效能。

## Phase 5 驗證紀錄

基底 `1ae626d4e14e1de47097f84db2c43b6b77450cf7`（PR #4 後）。5A 操作 `c866add`、5B 族群 `8b449ce`、5C 成長 `cb16939`、5D 美術 `d2565e4`、5E 介面 `8f5f266`；5F 的通關、視窗畫面、消毒器及效能抽查見 [Phase 5 驗證紀錄](PHASE_5.md#5f整合驗證)。完整六次正式通關回歸與各後端等價通過；[跨平台工作流程](https://github.com/wulukewu/abyss-evolution/actions/workflows/build.yml?query=branch%3Afeature%2Fphase-5-gameplay-polish)只驗建置與核心。作者原生 Mac 實玩及最終驗收仍 **PENDING**。

Phase 5.1 基底 `984aa3e`。已修正嘴部接觸漏判，改善狩獵、分食與受攻擊的情境提示，提供點擊命令與事件回饋；[實跑指令、結果與限制](PHASE_5_1.md#51e驗證)。雲端建置與核心測試見 [PR Checks](https://github.com/wulukewu/abyss-evolution/pull/5/checks)，原生 Mac 介面和試玩仍 **PENDING**。

### Owner acceptance (2026-12-02)

- Phase 5 owner ratings: movement/camera, colony movement, growth/evolution and exploration/balance each 4/5; combat/feeding and visuals each 3/5; UX 2/5. Phase 5.1 addressed combat/feeding clarity and fixed a real contact regression. Owner now authorizes moving to the next phase and revisiting polish later; no updated numeric ratings or latest native Mac logs were provided. Do not infer that all manual acceptance checks passed or that the owner is fully satisfied.
- Accept Phase 5/5.1 as PASS_WITH_LIMITS on reviewed code and event records, agent-reported Linux Debug/Release/Desktop/ASan+UBSan 37/37, TSan 3/3 and 17 GUI scenarios, plus verified Linux and native macOS hosted CI 37/37 at PR head baa97c79c666239b8910a1f3892c434e982e643f (run 46707351070). Personal Mac Retina, fullscreen, CTest and gameplay confirmation for latest revision remain pending for integrated delivery acceptance.
- Phase 6 is authorized: delivery candidate, reproducible offline native demo, explicit labelled test scenarios/shortcuts, evidence and technical report/presentation preparation. Freeze major features; preserve historical Phase 4 benchmark data and distinguish revised gameplay. Final submission, release publication and any further gameplay changes require owner review. Combat/feeding feel, UI readability, visual refinement, optional audio and exact Mac acceptance remain follow-up items; do not silently mark them resolved.

## Course demo requirements (L10 p.6)

5–7 slides; 5 minutes presentation + 3 minutes demo + 2 minutes Q&A. Slides cover project goal, flowchart, namespaces/classes and key functions. Play the game for two minutes, record the demo, provide test-accelerating backdoor keys (in this game, explicit local demo/debug controls, e.g. grant evolution points, spawn a colony, change depth; visibly label them and do not mix with normal progression or benchmarks). Ensure debug tools cannot contaminate benchmark fixtures. L10 p.7 lists Chun-Chen Wu as ninth in presentation order. Date discrepancy above is unresolved; check announcement.

### Phase 6A–6C 交付候選版

從 `16e0794` 開始；`f84deda` 提供 Release 與原生建置檢查，`b73df41` 提供明示場景切換與桌面回歸。[離線驗證、指令及人工驗收](delivery/RELEASE_CANDIDATE.md) · [三分鐘流程、錄影與備援](delivery/DEMO.md) · [架構、提案追溯、正確性及效能圖表](delivery/README.md)。Linux 無圖形與桌面 Debug／Release、ASan／UBSan 各 37/37；TSan 3/3；桌面 18 組，另有 124 秒獨立無網路執行。原生 Mac 個人試玩及錄影為 **PENDING**，正式簡報、報告及發布決策留給作者。

### Owner decision (2026-12-02): prototype baseline and redesign

- Owner considers the current game acceptable as a prototype, not the final game; explicitly authorizes merging PR #6 and wants to discuss a substantial redesign with the local agent. Phase 6A–6C is accepted as PASS_WITH_LIMITS: verified Linux/macOS hosted CI 37/37 at `a06dea02574e53af8c7721964249d9ca45c0a407` ([run 46814503896](https://github.com/wulukewu/abyss-evolution/actions/runs/46814503896)), agent-reported Linux GUI 18/18 and 124-second offline soak. Latest personal Mac CTest, Retina/fullscreen and complete rehearsal/recording details remain pending; no claim of final delivery.
- Phase 7 is a design-first stage, not an approved list of code changes. Owner will discuss ideas with the local agent; clarify integrated game mechanics, then split implementation into small reviewable gates with actual playtests. Existing combat, colony, progression, ecology, world, victory, controls, UX, art and sound may be reconsidered; specific redesign choices are not yet decided. Preserve the accepted prototype and historic Phase 4/5 evidence. Prefer retaining the proven C++ core, three backends, fixed-step architecture and deterministic arbitration, but reassess rules and tests as justified by the redesign. Revalidate same-build equivalence, representative benchmarks and native operation after changes; do not reuse historical measurements as current results.
- Defer formal slides, IEEE report and author recording until the new gameplay is settled. Existing delivery assets are a reusable starting point, not final materials. No formal release or tag authorized; keep 12/17 readiness target and confirm actual course presentation date.

## Gate report template

- Gate and scope; commit/PR; PASS / PASS_WITH_LIMITS / FAIL.
- Commands, environment, test counts and actual outputs; paths to artifacts.
- Manual Mac acceptance steps and PENDING items.
- Known flaws, tradeoffs, changed assumptions, next gate (do not start without owner review).
