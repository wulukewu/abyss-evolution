# Development workflow

## Environments

Primary coding-agent workspace: Ubuntu Server VM (suggest Ubuntu 24.04 LTS, 4–8 vCPU, 8–16 GB RAM, 40–60 GB SSD, adjust to host capacity). GPU/desktop not required. Native Apple Silicon macOS workspace: GUI tests and demo. Keep two separate clones, independent build caches and native binaries. GitHub is the source of truth, not rsync of build directories. Prefer dedicated VM or unprivileged user, SSH keys, persistent tmux or existing agent session manager. No secrets in repository. VM needs outbound access to dependencies/GitHub/agent API as appropriate.

Ubuntu 與原生 macOS 的套件、建置及執行步驟見 [README](../README.md)。macOS 沿用 Xcode 命令列工具的 AppleClang，兩個平台的建置目錄與 CMake 快取各自保留。

## Git workflow

main = accepted checkpoints. Agent works on the current gate's feature branch (next: `feature/phase-2-playable-prototype`); commits and pushes and opens PR. Owner fetches same commit on Mac, tests, reviews, merges. No permanent dev branch necessary initially. Prefer `git pull --ff-only` on main. Review branch via `git fetch origin` and `git switch --detach <reviewed-commit-sha>` in clean checkout; use local branch for edits, avoid simultaneous edits on agent branch. Never copy built binaries between OS/architecture. Ensure .gitignore excludes build caches.

## Phase 1 建置約定

- `headless-debug` 與 `desktop-debug` 都提供 configure、build、test 預設組態（presets），分別輸出至 `build/headless-debug/` 與 `build/desktop-debug/`。預設 `ABYSS_BUILD_GAME=OFF`，僅在開啟時啟用 C 編譯器並下載、建置和連結 raylib。
- `abyss_core` 是標準 C++ 靜態函式庫。`Simulation` 由各呼叫端以值持有，`step()` 明確推進一個步數，不讀取系統時鐘。圖形程式啟動時呼叫一次並顯示結果；這個占位測試不定義世界更新頻率。
- `abyss_tests` 直接連結核心並由 CTest 執行。兩組預設都啟用測試，若沒有註冊測試也會以錯誤離開。`abyss` 是唯一連結 raylib 的專案目標，負責開啟視窗、繪圖與釋放視窗資源。
- 持續整合（CI）以 GitHub Actions 在 Ubuntu 建置無圖形版，並在 arm64 macOS 建置桌面版及執行核心測試。CI 不開視窗；以 [README](../README.md#apple-silicon-macos原生建置與視窗驗收) 的本機步驟驗收。

Hosted CI was blocked before jobs started during Phase 1 (billing/spending limit per agent report). Owner accepted Linux manual/automated evidence plus native macOS build/test/run evidence for Phase 1. Continue reporting hosted checks separately; do not bypass required branch protection or claim CI passed. Ubuntu 22.04/GCC 11.4 and native AppleClang are current validated toolchains.

## Performance

Use VM for functional tests and exploratory headless benchmarks. For final numbers use a stable host or reserved VM resources; record CPU, vCPU topology, host contention, compiler, OS, flags, seed, workload and repeat trials. No simultaneous heavy agent builds on the benchmark VM. Linux perf PMU/cache counters may not be available in virtualized environment; verify support and disclose if unavailable. Native Mac measurements can be a separate experiment. Release builds for timing; debug/sanitized builds for correctness. No GPU passthrough or remote rendering infrastructure for this project unless justified later.
