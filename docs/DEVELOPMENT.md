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

`Vec2` 自行實作向量運算，以 `double` 計算長度平方。`World` 持有 `std::vector<Agent>`（AoS）、食物槽與世界尺寸。每個 `Agent` 各有穩定 ID、物種、族群 ID、位置、速度、能量、體型及冷卻；`SpeciesParameters` 由同物種共用。`Simulation` 保存領頭的 ID（以已排序的陣列查找），負責更新、族群狀態、演化與里程碑。`Simulation(seed)` 建立完整生態，`Simulation(World, seed)` 可注入測試世界；只有明確啟用的世界會補充野生動物。

每次 `Simulation::step()` 固定推進 1/60 秒：

1. 取 `PlayerInput`（目標、加速脈衝、集結狀態），以 ID 排列的當前個體／食物為唯讀資料。領頭由玩家操控；`autonomous_steering()` 依威脅優先序與 `find_neighbors_brute_force()`／`boids_forces()` 計算自主移動。每個個體只寫自己的下一刻位置、速度、朝向、冷卻及扣除代謝／深度／加速後的能量。
2. `resolve_predation()` 用移動後的狀態產生每個捕食者最多一項競爭。先處理頂級掠食者，再按接觸距離、捕食者 ID、獵物 ID 排序。兩方仍存活才可成交；同一獵物死亡後不可再次成交，後續也不能攝食。飢餓歸零的個體在這一步已不具資格。
3. `update_food()` 為每槽選最近的存活個體，同距保留最低 ID，先收集再結算能量、成長與 EP。捕食獎勵只給能量。食物再生後下一刻才可食用。
4. 移除死亡個體，存活父母按 ID 繁殖，最後才補充野生族群。新生／補充使用單調增加的 ID；本刻不再參加移動、捕食或繁殖。暫存索引只在刪除前使用，每刻依當前人口重新調整工作陣列。
5. 交換陣列；如果領頭死亡，查找存活同族的最低 ID、取消舊領頭的加速。最後更新里程碑及連續深海存活刻數。`world()` 與 `leader()` 只提供本刻的唯讀視圖，跨刻不得保存指標或個體索引。

`evolution.cpp` 提供固定兩輪選單；有待選選項或已滅絕時，核心拒絕推進 `step()`。升級效果只存一份，`effects_for()` 按族群決定是否套用。`progress.cpp` 集中紀錄里程碑、資格及勝利後的持續遊玩。

應用程式以相機將畫面座標轉成世界座標（`GetScreenToWorld2D`）；每幀最多補算 8 步，停頓超過的部分捨棄，暫停或演化不累積欠步。`renderer.cpp` 只讀提交狀態，依可見範圍繪製。兩個 `--demo` 場景只在桌面程式顯式選用，按 R 一律回正式開局。暴力鄰居、威脅與接觸搜尋保留 `O(N²)`；個體／食物掃描為 `O(F×N)`。同建置、種子與輸入序列可重播；跨工具鏈的浮點位元一致性並未保證。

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
