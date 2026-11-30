# Development workflow

## Environments

Primary coding-agent workspace: Ubuntu Server VM (suggest Ubuntu 24.04 LTS, 4–8 vCPU, 8–16 GB RAM, 40–60 GB SSD, adjust to host capacity). GPU/desktop not required. Native Apple Silicon macOS workspace: GUI tests and demo. Keep two separate clones, independent build caches and native binaries. GitHub is the source of truth, not rsync of build directories. Prefer dedicated VM or unprivileged user, SSH keys, persistent tmux or existing agent session manager. No secrets in repository. VM needs outbound access to dependencies/GitHub/agent API as appropriate.

Ubuntu 與原生 macOS 的套件、建置及執行步驟見 [README](../README.md)。macOS 沿用 Xcode 命令列工具的 AppleClang，兩個平台的建置目錄與 CMake 快取各自保留。

## Git workflow

main = accepted checkpoints. Phase 3 uses `feature/phase-3-core-gameplay`; the owner fetches the same commit on Mac, tests, reviews, and merges. No permanent dev branch necessary initially. Prefer `git pull --ff-only` on main. Review branch via `git fetch origin` and `git switch --detach <reviewed-commit-sha>` in clean checkout; use local branch for edits, avoid simultaneous edits on agent branch. Never copy built binaries between OS/architecture.

## 建置約定

- `headless-debug`、`headless-release`、`desktop-debug` 都可用 configure、build 和 test 預設組態（presets），輸出至各自的 `build/<preset>/`。預設 `ABYSS_BUILD_GAME=OFF`；開啟時才啟用 C 編譯器並取得 raylib。
- `abyss_core` 是標準 C++ 靜態函式庫，供 `abyss_tests` 與 `abyss` 連結；只有後者連結 raylib。各預設都由 CTest 執行測試，未註冊測試也會以錯誤離開。
- 持續整合（CI）設定 Ubuntu 無圖形與 arm64 macOS 桌面版建置及核心測試。CI 不開視窗；請依 [README](../README.md#apple-silicon-macos原生建置與試玩) 進行人工驗收。

Hosted CI was blocked before jobs started during Phase 1 (billing/spending limit per agent report). Owner accepted Linux manual/automated evidence plus native macOS build/test/run evidence for Phase 1. Phase 2 was also accepted on 2026-11-30 based on Linux evidence, code review, and owner-reported successful Mac playtest; detailed macOS logs were not supplied. Continue reporting hosted checks separately; do not bypass required branch protection or claim CI passed. Ubuntu 22.04/GCC 11.4 and native AppleClang are current validated toolchains.

## 核心資料與更新順序

`Vec2` 自行實作加減、縮放、正規化和限長。長度平方用 `double` 計算，避免有限 `float` 的分量平方溢位；零向量不會除以零。`World` 持有 `std::vector<Agent>`（AoS）、食物槽與世界尺寸。`Agent` 保留穩定 ID、物種、位置、速度、朝向、能量、體型及攝食數。`SpeciesParameters` 由同物種共用。`Simulation` 持有世界、下一刻陣列、暫存鄰居索引和食物獎勵；初始及再生用各自的種子亂數序列。可用 `Simulation(seed)` 建立正常世界，或提供 `World` 建立可控測試場景。

每次 `Simulation::step()` 固定推進 1/60 秒：

1. 確立本刻的滑鼠目標，以及依穩定 ID 排列的唯讀個體狀態。
2. 玩家由目標位置算轉向；NPC 以 `find_neighbors_brute_force` 掃描所有個體，剔除自身及異種，再以精確半徑過濾。`boids_forces` 將分離、對齊與凝聚分開計算。所有個體只寫自己的下一刻資料，並處理加速度、速度、位移、邊界、朝向和代謝。
3. `update_food` 以移動後、尚未成長的資料集中選定每份食物的贏家，結算能量和體型。食物倒數歸零時換位置，下一刻才可攝食。
4. 交換兩個個體陣列並增加 tick；`world()` 和 `player()` 用於讀取最新提交狀態，跨 tick 不應保留個體參考。

應用程式從上一畫面的相機做 `GetScreenToWorld2D`，一幀最多累加及執行 8 個模擬步長，丟棄超出的停頓時間。滑鼠移出或失焦時瞄準玩家當前中心以減速。`renderer.cpp` 只讀取提交資料，按可見範圍繪製食物和 NPC。沒有執行緒；暴力搜尋是 `O(N²)`，攝食掃描是 `O(F×N)`，兩者可作為後續最佳化的串行基準。相同建置下同 seed 和同輸入序列可重播；可見畫面、輸入取樣及跨工具鏈的浮點位元一致性不在此保證內。

## Linux 無圖形消毒器（Sanitizers）

在 Ubuntu/GCC 上使用獨立目錄，同時啟用位址消毒器（AddressSanitizer）與未定義行為消毒器（UndefinedBehaviorSanitizer）：

```sh
cmake -S . -B build/headless-sanitize -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug -DABYSS_BUILD_GAME=OFF -DBUILD_TESTING=ON \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined -no-pie'
cmake --build build/headless-sanitize
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
  UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build/headless-sanitize --output-on-failure
```

## Performance

Use VM for functional tests and exploratory headless benchmarks. For final numbers use a stable host or reserved VM resources; record CPU, vCPU topology, host contention, compiler, OS, flags, seed, workload and repeat trials. No simultaneous heavy agent builds on the benchmark VM. Linux perf PMU/cache counters may not be available in virtualized environment; verify support and disclose if unavailable. Native Mac measurements can be a separate experiment. Release builds for timing; debug/sanitized builds for correctness. No GPU passthrough or remote rendering infrastructure for this project unless justified later.
