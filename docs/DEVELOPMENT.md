# Development workflow

## Environments

Primary coding-agent workspace: Ubuntu Server VM (suggest Ubuntu 24.04 LTS, 4–8 vCPU, 8–16 GB RAM, 40–60 GB SSD, adjust to host capacity). GPU/desktop not required. Native Apple Silicon macOS workspace: GUI tests and demo. Keep two separate clones, independent build caches and native binaries. GitHub is the source of truth, not rsync of build directories. Prefer dedicated VM or unprivileged user, SSH keys, persistent tmux or existing agent session manager. No secrets in repository. VM needs outbound access to dependencies/GitHub/agent API as appropriate.

Ubuntu、原生 macOS 及 Windows 的套件、建置及執行步驟見 [README](../README.md)。macOS 使用 Xcode 命令列工具的 AppleClang，Windows 使用 Visual Studio 2022 的 MSVC。各平台的建置目錄與 CMake 快取各自保留。

## Git workflow

main = accepted checkpoints. Phase 7 begins with owner/local-agent design discussion; create a separate redesign branch only after agreeing on the scope. Preserve the accepted Phase 6 prototype and historical evidence; the owner reviews each gate and may explicitly defer a personal Mac retest if suitable automated native evidence exists. No permanent dev branch necessary initially. Prefer `git pull --ff-only` on main. Review branch via `git fetch origin` and `git switch --detach <reviewed-commit-sha>` in clean checkout; use local branch for edits, avoid simultaneous edits on agent branch. Never copy built binaries between OS/architecture.

## 建置約定

- `headless-debug`、`headless-release`、`desktop-debug`、`desktop-release` 及 `windows-release` 都可用 configure、build 和 test 預設組態（presets），輸出至 `build/<preset>/`。預設 `ABYSS_BUILD_GAME=OFF`；開啟時才啟用 C 編譯器並取得 raylib。Windows 使用 Visual Studio 多組態產生器（multi-config generator），執行檔位於 `build/windows-release/Release/`。展演請用桌面 Release，見[交付候選版](delivery/RELEASE_CANDIDATE.md)。
- `abyss_core` 是標準 C++ 靜態函式庫，供 `abyss_tests`、`abyss_playthrough`、`abyss_optimization_tests`、`abyss_benchmark` 和桌面 `abyss` 連結；只有桌面版連結 raylib。CTest 測試預設組態把零測試視為錯誤；使用自訂建置路徑時以 `ctest --test-dir <dir> --no-tests=error` 保留該檢查。
- [持續整合（CI）](../.github/workflows/build.yml)用 `headless-release` 跑 Ubuntu 完整 CTest：核心組執行 `-LE '^playthrough$' -j 2`，`normal_playthrough`、`alternate_playthrough` 各在獨立執行器執行。三組皆通過才會使 `Linux headless` 成功。macOS arm64（`macos-15`）用 `desktop-release`，Windows x64（`windows-2022`）用 `windows-release`，各跑完整 CTest。正式路線用 `ctest -V` 顯示每個後端的勝利及續玩刻；每條有 2,400 秒上限，ASan／UBSan 前綴組態仍為 3,600 秒。
- Ubuntu glibc、Alpine musl、原生 macOS 及 Windows 各上傳兩份 `--trace-grid` 逐刻摘要（`trace-*`）；`compare-traces` 對照勝利刻及每筆記錄，並在執行摘要列出結果。Alpine 工作只驗 Grid 摘要。Ubuntu、macOS、Windows 各另存一份 `abyss-*` 桌面下載檔，保留內層壓縮檔及執行權限，不建立 GitHub Release。CI 的桌面檢查不開視窗；請依 [README](../README.md) 進行人工驗收。

Hosted CI was blocked before jobs started during Phase 1 (billing/spending limit per agent report). Owner accepted Linux manual/automated evidence plus native macOS build/test/run evidence for Phase 1. Phase 2 was also accepted on 2026-11-30 based on Linux evidence, code review, and owner-reported successful Mac playtest; detailed macOS logs were not supplied. Phase 3/3.1/4A accepted on 2026-12-01 after native macOS arm64 and Linux hosted CI passed; owner deferred personal M4 Pro retest. Phase 4 accepted on 2026-12-01 after code/evidence review, native macOS and Linux hosted CI 36/36, and owner agreement to proceed. Personal Mac detailed logs for the latest revision were not supplied. Preserve historical Phase 4 benchmark results at 1f8bc41abf88310cb1a90e1abc5c87fb2c1c0483 and revalidate all backends if gameplay changes. Phase 5/5.1 accepted with limits on 2026-12-02 after code/evidence review and native macOS/Linux hosted CI 37/37; owner authorizes proceeding while deferring additional gameplay polish. Latest personal Mac logs and Retina/fullscreen checks remain pending. Phase 6A–6C accepted as prototype baseline on 2026-12-02; owner explicitly approved merging PR #6 and deferring slides/report until redesign. Latest personal Mac detailed evidence remains pending. Continue reporting hosted checks separately; do not bypass required branch protection or claim CI passed. Ubuntu 22.04/GCC 11.4 and native AppleClang are current validated toolchains.

## 核心資料與更新順序

`Vec2` 自行實作向量運算，以 `double` 計算長度平方。`World` 持有個體結構陣列（array of structures, AoS）、浮游食物槽、世界尺寸及共享飽食度。個體有穩定 ID、物種、姿態與體型，僅野生魚有 HP。`Simulation(seed)` 建立正式生態，`Simulation(World, seed)` 可注入測試世界；只有明確啟用的世界會補充野生魚。

每次 `Simulation::step()` 固定推進 1/60 秒：

1. 取 `PlayerInput` 的群體目標點與衝刺，更新衝刺體力。以當前姿態及食物為唯讀資料計算游向；暴力搜尋掃全陣列，網格只替換候選來源，鄰居仍以原索引順序處理。`parallel` 的工作者只讀快照、寫入分派到的個體下一刻欄位。
2. 工作池同步後，`combat.cpp` 依攻擊者 ID，在前後姿態快照上判定每條魚至多一口。`geometry.cpp` 沿用膠囊和嘴圓相對掃掠，轉向時檢查兩端和八段內部近似；沒有實體推擠。死亡在批次完成後移除，因此當刻被吃的魚仍可咬。每個獵物依穩定順序只發放一次。
3. 只讓移動後存活的己方魚競爭浮游食物槽。最小中心距離、同距最小 ID 得食；再生當刻不能吃。餐食填入繁殖條及成長值；移除被掠食個體後，滿格且有空位就生一隻魚，接著野生補充並更新等級與里程碑。新生只參與次刻模擬；跨刻只保留 ID，不快取指標或索引。

待選演化特質或族群滅絕時，核心不推進 `step()`；打倒巨獸後可繼續。`main.cpp` 用畫面相機反推游標的世界座標，游標在資訊卡上也能指揮魚群，落在畫布外時以群中心為預設目標。視窗失焦暫停、每幀最多補算 8 步、選單開啟時停止累積。重開保留執行設定；核心預設 Brute，桌面預設 Grid。現行規則及歷次回歸見 [Phase 7](PHASE_7.md)。

## Linux 真實滑鼠驗證

先依 [Ubuntu 圖形建置](../README.md#ubuntu選擇性建置圖形版) 建好 `desktop-debug`。需要 `xvfb`（含 `xvfb-run`）、`xauth`、`xdotool`；有 `xwd` 時另存暫停畫面。從儲存庫根目錄執行：

```sh
mkdir -p build/desktop-debug/gui
xvfb-run -a -s '-screen 0 1200x800x24 -noreset' \
  bash tests/linux_gui.sh build/desktop-debug/abyss build/desktop-debug/gui normal
```

腳本從主選單開局，移動滑鼠吃浮游生物，再按 Esc 暫停和 Q 退出。`normal.log` 記錄餐食及暫停前後的刻數；可追加 `--backend=parallel --workers=4` 驗證相同桌面入口。完整通關使用無圖形 `abyss_playthrough`，不需要 Xvfb。Phase 6 的展示與腳本應在原型提交重現。

## Linux 無圖形消毒器（Sanitizers）

在 Ubuntu/GCC 上使用獨立目錄，同時啟用位址消毒器（AddressSanitizer）與未定義行為消毒器（UndefinedBehaviorSanitizer）。`-O1` 讓上千隻魚的完整通關回歸可在測試時限內執行，仍保留消毒器、除錯資訊與相同斷言：

```sh
cmake -S . -B build/headless-sanitize -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug -DABYSS_BUILD_GAME=OFF -DBUILD_TESTING=ON \
  -DCMAKE_CXX_FLAGS='-O1 -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined -no-pie'
cmake --build build/headless-sanitize
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
  UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build/headless-sanitize --no-tests=error --output-on-failure
```

執行緒消毒器（ThreadSanitizer, TSan）獨立建置，涵蓋網格、逐刻等價與工作池：

```sh
cmake -S . -B build/headless-tsan -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug -DABYSS_BUILD_GAME=OFF -DBUILD_TESTING=ON \
  -DCMAKE_CXX_FLAGS='-fsanitize=thread -fno-omit-frame-pointer -fno-pie' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=thread -no-pie'
cmake --build build/headless-tsan
ctest --test-dir build/headless-tsan --no-tests=error -L '^optimization$' --output-on-failure
```

## 測試與跨平台重現契約

| 類型 | 入口 | 保證與限制 |
|---|---|---|
| 確定性功能測試 | `ctest --preset headless-debug -L '^functional$'` | 接觸幾何、體型門檻、咬擊與進食裁決、全群控制、繁殖、演化、生態與勝利等測試。 |
| 同平台重播（replay regression） | `ctest --preset headless-debug -L '^replay$'` | 同一執行檔、種子、固定刻與操作序列，完整狀態每刻必須相同。 |
| 正式開局通關回歸 | `ctest --preset headless-debug -L '^playthrough$'` | `20261130` 和 `73` 各跑三後端。升滿級、吃掉巨獸後繼續存活 240 刻；最佳化後端在每次選擇與模擬刻對照同執行檔的 Brute。 |
| 最佳化正確性 | `ctest --preset headless-debug -L '^optimization$'` | 精確比對完整提交狀態與亂數流；測格線、邊界、重疊、動態索引、分布、診斷模式及 1／2／4／8 個工作者，含池的空批次、不均等量與失敗後續跑。 |
| 探索性種子／策略 | `./build/headless-release/abyss_playthrough <seed> [backend [workers]]` | 記錄勝利、逾時與滅絕；探索樣本不納入預期通關的 CTest。 |

GCC、Clang、AppleClang 的 `abyss_core` 及其 C++ 呼叫端使用 `-ffp-contract=off`；MSVC 使用 `/fp:precise` 且不啟用 `/fp:contract`，讓乘法與加法各自捨入，避免編譯器產生融合乘加（fused multiply-add, FMA）。Windows x64 保持預設指令集，不提高 `/arch`；勿以 `/fp:fast` 或 `-ffast-math` 覆寫。核心沿用 `std::mt19937` 與明確的隨機值轉換，三角函式使用 `portable_math`；支援 IEEE 754 binary32／binary64、預設捨入方式。呈現層動畫可以使用平台數學函式庫。歷史實驗見 [Phase 4A](PHASE_4A.md)，跨函式庫測試詳見 [Phase 7](PHASE_7.md)。

用不同工具鏈各自建置，對兩個正式種子輸出每刻已提交狀態的摘要（digest），並逐行比較：

```sh
for seed in 20261130 73; do
  ./build/headless-release/abyss_playthrough --trace-grid "$seed" 1 > "build/gcc-$seed.trace"
  ./build/libcxx-release/abyss_playthrough --trace-grid "$seed" 1 > "build/libcxx-$seed.trace"
  cmp "build/gcc-$seed.trace" "build/libcxx-$seed.trace"
done
```

`--trace-grid` 使用同一套正式策略及通關斷言，以 Grid 單獨輸出初始狀態、按指定間隔的狀態、勝利刻和續玩刻。完整 CTest 另在每刻用 `same_state()` 比較 Brute、Grid、Parallel；摘要重現驗證不能取代完整狀態比較。

## Performance

[Phase 7A](PHASE_7.md#7a-驗證紀錄)收錄新版正式開局；[Phase 4 實驗](PERFORMANCE.md)與腳本是舊規則的歷史基準，請使用其記載的提交重現。效能資料只使用 Release，Debug、CI 與消毒器用於正確性驗證。若另做原生 Mac 效能實驗，請保留獨立環境與結果。
