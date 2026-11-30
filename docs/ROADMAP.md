# Roadmap and acceptance gates

Phase 0 complete (proposal submitted); Phase 1 accepted by owner on 2026-11-30; Phase 2 is next. Hosted CI remains blocked. Dates below are targets, not completed work. Prioritize a working game over optional optimization. The syllabus lists presentation on 12/18; L10 p.6 labels presentation/demo 12/19, so confirm actual session date with teacher and target readiness by 12/17. Slides due 12/19 00:00, report 12/25 00:00 per course announcement.

| Gate | Scope | Evidence required | Status |
|---|---|---|---|
| 0 | Proposal/design | Submitted proposal | COMPLETE (user reported) |
| 1 | Foundation | CMake targets and presets; core builds without raylib; headless test via CTest; graphical smoke build on Linux if dependencies present; Mac native build and window smoke test; build docs and CI | ACCEPTED — PASS_WITH_LIMITS (hosted CI blocked) |
| 2 | Playable prototype | Mouse steering, fixed-step world, camera, food, schooling/Boids, basic NPCs, brute-force baseline; deterministic fixture tests; owner can play and feed | NEXT |
| 3 | Gameplay | Three seamless zones, predator/prey, energy, reproduction toggle, shared evolution choices, regroup/boost, succession, milestones and sustained survival/defeat; automated scenarios and owner playtest | PENDING |
| 4 | Optimization | Grid equals brute-force neighbors; pool and double buffer with local events; conflict tests, single/parallel comparison, sanitizer evidence and reproducible benchmark | PENDING |
| 5 | Polish | Readable procedural creatures, zone transitions, HUD, pause/restart, debug overlay, visual and control verification on Mac | PENDING |
| 6 | Delivery | Release candidate, offline native demo, recording, citations, 5–7 slides, 4–8 page IEEE report, reproducible benchmark evidence | PENDING |

Suggested dates: Phase 1–2 by 12/3; Phase 3 by 12/8; Phase 4 by 12/12; Phase 5–6 by 12/17. Overlap only when it does not jeopardize acceptance. Cut optional effects, multiplayer, SoA/SIMD and elaborate species before core functionality. Preserve baseline and reviewable commits.

## Phase 1 驗證紀錄

- Ubuntu Server VM 22.04.5 LTS（x86_64，Linux 5.15.0-204）：GCC 11.4.0、Git 2.34.1；CMake／CTest 3.22.6、Ninja 1.13.0 裝在隔離目錄。原 VM 未安裝 X11／OpenGL 開發套件。
- VM 無圖形版：`cmake --preset headless-debug`、`cmake --build --preset headless-debug`、`ctest --preset headless-debug --output-on-failure`。清除 `DISPLAY`／`WAYLAND_DISPLAY` 並以 `unshare --user --map-root-user --net` 停用網路後，從乾淨副本建置及測試：1/1 通過，未建立 `_deps`。`ldd` 確認測試程式無圖形或音訊動態依賴。
- 核心可獨立建置：以 `ABYSS_BUILD_GAME=OFF`、`BUILD_TESTING=OFF` 設定，執行 `cmake --build <build-dir> --target abyss_core` 通過。負向測試：將暫存副本的步進改為每次加 2，Release 的 CTest 如預期失敗（`Expected tick 1, got 2`，離開碼 8）。
- Linux 桌面版：在 Ubuntu 24.04.5 LTS x86_64 容器（GCC 13.3.0、CMake／CTest 3.28.3、Ninja 1.11.1）執行 `cmake --preset desktop-debug`、`cmake --build --preset desktop-debug --parallel 4` 及 `ctest --preset desktop-debug --output-on-failure`，通過 1/1。另於停用容器網路時，以 Xvfb 和 Mesa llvmpipe 啟動 `./build/desktop-debug/abyss`，確認 800×450 視窗顯示專案標題及 `Core tick: 1`，送出 Esc 後正常退出（離開碼 0）。
- GitHub Actions：[首次 PR 執行](https://github.com/wulukewu/abyss-evolution/actions/runs/46420883366)已觸發，但 GitHub 回報帳務或支出上限問題，兩個工作均未啟動。已在 Ubuntu 24.04.5 容器重現 Linux CI 的建置與測試指令（1/1 通過）；macOS hosted CI 未驗證；原生本機驗證見下一項。
- 2026-11-30 作者於 Apple M4 Pro 原生 macOS 終端驗證 commit `5364a166a078d17f9cbb073559731fae6e6326cc`：arm64、AppleClang 21.0.0.21000334、CMake 4.5.1、Ninja 1.13.2、Command Line Tools。desktop-debug configure/build 成功，CTest 1/1 通過，Mach-O 64-bit arm64；raylib 5.5 GLFW/Cocoa 初始化成功，Apple M4 Pro OpenGL 4.1 / GLSL 4.10，800×450 視窗正常關閉，exit 0。上游 CMake/OpenGL/stb_vorbis 警告非阻塞。作者同意結束 Phase 1 並進入下一階段；貼出的 log 只含一次退出，未分別提供 Esc、關閉按鈕與畫面文字的獨立證據，不宣稱兩次實測皆有紀錄。
- Review: PR #1 的全部 11 個變更檔案已審閱，無阻塞性程式碼問題。Phase 1 判定 **PASS_WITH_LIMITS / ACCEPTED**；接受 GitHub hosted CI 未啟動的限制，以實際 Ubuntu 與 macOS 測試作為此次驗收依據。

## Course demo requirements (L10 p.6)

5–7 slides; 5 minutes presentation + 3 minutes demo + 2 minutes Q&A. Slides cover project goal, flowchart, namespaces/classes and key functions. Play the game for two minutes, record the demo, provide test-accelerating backdoor keys (in this game, explicit local demo/debug controls, e.g. grant evolution points, spawn a colony, change depth; visibly label them and do not mix with normal progression or benchmarks). Ensure debug tools cannot contaminate benchmark fixtures. L10 p.7 lists Chun-Chen Wu as ninth in presentation order. Date discrepancy above is unresolved; check announcement.

## Gate report template

- Gate and scope; commit/PR; PASS / PASS_WITH_LIMITS / FAIL.
- Commands, environment, test counts and actual outputs; paths to artifacts.
- Manual Mac acceptance steps and PENDING items.
- Known flaws, tradeoffs, changed assumptions, next gate (do not start without owner review).
