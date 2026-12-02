# Development workflow

## Environments

Primary coding-agent workspace: Ubuntu Server VM (suggest Ubuntu 24.04 LTS, 4–8 vCPU, 8–16 GB RAM, 40–60 GB SSD, adjust to host capacity). GPU/desktop not required. Native Apple Silicon macOS workspace: GUI tests and demo. Keep two separate clones, independent build caches and native binaries. GitHub is the source of truth, not rsync of build directories. Prefer dedicated VM or unprivileged user, SSH keys, persistent tmux or existing agent session manager. No secrets in repository. VM needs outbound access to dependencies/GitHub/agent API as appropriate.

Ubuntu 與原生 macOS 的套件、建置及執行步驟見 [README](../README.md)。macOS 沿用 Xcode 命令列工具的 AppleClang，兩個平台的建置目錄與 CMake 快取各自保留。

## Git workflow

main = accepted checkpoints. Phase 7 begins with owner/local-agent design discussion; create a separate redesign branch only after agreeing on the scope. Preserve the accepted Phase 6 prototype and historical evidence; the owner reviews each gate and may explicitly defer a personal Mac retest if suitable automated native evidence exists. No permanent dev branch necessary initially. Prefer `git pull --ff-only` on main. Review branch via `git fetch origin` and `git switch --detach <reviewed-commit-sha>` in clean checkout; use local branch for edits, avoid simultaneous edits on agent branch. Never copy built binaries between OS/architecture.

## 建置約定

- `headless-debug`、`headless-release`、`desktop-debug`、`desktop-release` 都可用 configure、build 和 test 預設組態（presets），輸出至各自的 `build/<preset>/`。預設 `ABYSS_BUILD_GAME=OFF`；開啟時才啟用 C 編譯器並取得 raylib。展演使用 `desktop-release`，見[交付候選版](delivery/RELEASE_CANDIDATE.md)。
- `abyss_core` 是標準 C++ 靜態函式庫，供 `abyss_tests`、`abyss_playthrough`、`abyss_optimization_tests`、`abyss_benchmark` 和桌面 `abyss` 連結；只有桌面版連結 raylib。CTest 測試預設組態把零測試視為錯誤；使用自訂建置路徑時以 `ctest --test-dir <dir> --no-tests=error` 保留該檢查。
- 持續整合（CI）設定 Ubuntu 無圖形與 arm64 macOS 桌面版建置及核心測試。CI 不開視窗；請依 [README](../README.md#apple-silicon-macos原生建置與試玩) 進行人工驗收。

Hosted CI was blocked before jobs started during Phase 1 (billing/spending limit per agent report). Owner accepted Linux manual/automated evidence plus native macOS build/test/run evidence for Phase 1. Phase 2 was also accepted on 2026-11-30 based on Linux evidence, code review, and owner-reported successful Mac playtest; detailed macOS logs were not supplied. Phase 3/3.1/4A accepted on 2026-12-01 after native macOS arm64 and Linux hosted CI passed; owner deferred personal M4 Pro retest. Phase 4 accepted on 2026-12-01 after code/evidence review, native macOS and Linux hosted CI 36/36, and owner agreement to proceed. Personal Mac detailed logs for the latest revision were not supplied. Preserve historical Phase 4 benchmark results at 1f8bc41abf88310cb1a90e1abc5c87fb2c1c0483 and revalidate all backends if gameplay changes. Phase 5/5.1 accepted with limits on 2026-12-02 after code/evidence review and native macOS/Linux hosted CI 37/37; owner authorizes proceeding while deferring additional gameplay polish. Latest personal Mac logs and Retina/fullscreen checks remain pending. Phase 6A–6C accepted as prototype baseline on 2026-12-02; owner explicitly approved merging PR #6 and deferring slides/report until redesign. Latest personal Mac detailed evidence remains pending. Continue reporting hosted checks separately; do not bypass required branch protection or claim CI passed. Ubuntu 22.04/GCC 11.4 and native AppleClang are current validated toolchains.

## 核心資料與更新順序

`Vec2` 自行實作向量運算，以 `double` 計算長度平方。`World` 持有個體結構陣列（array of structures, AoS）、食物槽、屍體池與世界尺寸。個體有穩定 ID、物種、族群、姿態、HP、能量、體型和冷卻。`Simulation` 以 ID 排序的陣列查找領頭與狩獵對象。`Simulation(seed)` 建立完整生態，`Simulation(World, seed)` 可注入測試世界；只有明確啟用的世界會補充野生動物。

每次 `Simulation::step()` 固定推進 1/60 秒：

1. 取 `PlayerInput`（游向、加速、集結）與狩獵 ID。以當前姿態及食物為唯讀資料，領頭手動操控；跟隨魚依威脅、狩獵、集結或覓食決定方向，群游使用各後端的候選搜尋。食物保留由上一刻有效的 `(slot, generation)` 開始，按 ID 逐一移除舊保留並加入新保留。這是確定性的意圖分配，接觸競爭不受保留影響。移動、扣代謝／加速成本及冷卻都寫入下一刻陣列；`parallel` 的工作者僅處理野生魚的這個階段。
2. `combat.cpp` 以兩個姿態的相對運動判定每隻攻擊者至多一個有效咬擊，操作者按 ID 檢查，先扣各自咬擊能量及設定冷卻，再一次套用所有 HP 傷害。代謝後已飢餓歸零者不參與；被本批咬死者仍可留下原本有效的咬擊。`geometry.cpp` 在朝向固定時將相對線段與固定膠囊比較；有旋轉時補查首末姿態，區間內以最短轉角的八段嘴部弦線與各段中點的獵物朝向近似。區間內急轉擦邊仍可能有誤差，沒有實體推擠。
3. `update_food()` 依移動後、成長前的活體接觸分配浮游食物，再結算能量、成長與 EP。食物再生時提高世代，下一刻才可取食。`resources.cpp` 先處理既有屍體的期限及有限份額，再按新死亡的 ID 建立屍體，因此新屍體下一刻才可吃。屍體 ID 永不轉移給其他魚；屍體池滿時略過新屍體。有效咬擊沒有直接能量獎勵。
4. 存活者恢復 HP；移除死亡個體，存活父母按 ID 繁殖，最後才補充野生族群。新生／補充使用單調增加的 ID，本刻不再參加移動、咬擊或繁殖。
5. 交換陣列，必要時由存活同族最低 ID 接管、清除舊領頭加速，退出失效狩獵，再更新里程碑與連續深海存活刻數。`world()`／`leader()` 是當前唯讀視圖；跨刻只保留 ID，不能快取指標或索引。

`evolution.cpp` 提供固定兩輪選單；有待選選項或已滅絕時，核心拒絕推進 `step()`。升級效果只存一份，`effects_for()` 按族群決定是否套用。`progress.cpp` 集中紀錄里程碑、資格及勝利後的持續遊玩。

`ui.cpp` 以共用矩形繪製並命中按鈕；`main.cpp` 先處理選單，再使用畫面顯示的相機將游標反推為世界座標（`GetScreenToWorld2D`）。局部選魚以身體膠囊加 4 個畫面像素的容差判斷，重疊時按最近中心及 ID 選一隻。游標在介面時以領頭所在位置作減速目標；失焦立即暫停並清除狩獵、集結與加速。每幀最多補算 8 步，暫停或演化不累積欠步。`renderer.cpp` 使用相同幾何繪製；`feedback.cpp` 在每個實際推進的刻收集事件，渲染幀只讀文字提示及其剩餘時間。`--demo` 僅由桌面程式顯式啟動；重開回正式開局並保留執行設定。C++ 呼叫未指定後端時保留 `brute`；桌面程式明確選用 `grid`。開發者資訊的計時包住一次 `step()`，在資訊關閉時不讀取該時鐘；實驗使用獨立無圖形程式。

## Linux 真實滑鼠驗證

先依 [Ubuntu 圖形建置](../README.md#ubuntu選擇性建置圖形版) 建好 `desktop-debug`。需要 `xvfb`（含 `xvfb-run`）、`xauth`、`xdotool`、`x11-apps`（`xwd`）與 `x11-utils`（`xwininfo`）。在儲存庫根目錄執行；腳本只在隔離 X11 畫面操作，將真實畫面和 `--trace` 記錄寫至指定目錄：

```sh
out=$(mktemp -d)
for mode in normal grow explore resize fullscreen midnight extinction combat school school-bite danger orders commands quick demo-mode; do
  xvfb-run -a -s '-screen 0 1200x800x24 -noreset' \
    bash tests/linux_gui.sh "$PWD/build/desktop-debug/abyss" "$out" "$mode" ||
    { rc=$?; printf '%s: FAIL (exit %s)\n' "$mode" "$rc" >&2; exit "$rc"; }
done
```

`grow` 從正式世界出生、繁殖及點第一張演化卡，並核對同刻至少兩個不同的有效食物保留；`explore` 在正式世界實際連續穿越三帶。`resize` 測 740×540 視窗、留黑區及縮放後點擊，`fullscreen` 測進出無邊框全螢幕及操作。`commands` 測縮放下的命令列及右鍵優先；`school`、`danger`、`combat` 分別重現群游魚／缺能、被追擊／受傷死後接管、合作擊殺／分食。可追加 `--backend=brute --seed=73` 執行另一正式種子，或 `--backend=parallel --workers=4` 走同一桌面入口。正式通關回歸仍各用兩個既有種子跑全部三後端。

`demo-mode` 驗證明示啟用、鍵鼠換場、暫停、真實出生與演化、清除舊目標和回饋、後端設定保留；`normal` 另外核對 F2 不會誤開場景選單。快速場景只在桌面建立，無圖形入口不讀旗標或按鍵。

用 `display`（ImageMagick）開啟 `.xwd`，或用 `convert "$out/combat-feeding.xwd" "$out/combat-feeding.png"` 轉換。可在模式名稱後追加 `--backend=parallel --workers=4` 等參數，使用不同輸出目錄保留各次結果。`--trace` 列出啟動／重開的後端、定期狀態、咬擊、浮游攝食、分食、死亡原因與接管。正式開局測試會依浮游食物的畫布座標移動滑鼠。按鈕 ID 可對照 `src/ui.hpp`；狩獵狀態可對照 `include/abyss/simulation.hpp` 的 `BiteStatus`。完整路線使用無圖形 `abyss_playthrough`，不需要 Xvfb。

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
| 確定性功能測試 | `ctest --preset headless-debug -L '^functional$'` | 明確的接觸、事件裁決、繁殖、演化等測試配置；`seeded_sampling` 另鎖定正式世界與再生流的一組座標哨點。 |
| 同平台重播（replay regression） | `ctest --preset headless-debug -L '^replay$'` | 同一執行檔、種子、固定刻與操作序列，提交的世界、里程碑與 EP 每刻必須精確相同。 |
| 正式開局通關回歸 | `ctest --preset headless-debug -L '^playthrough$'` | `20261130 / X=2100` 和 `73 / X=1550` 各跑三後端。保留出生、繁殖、兩次演化、實際狩獵與分食、午夜帶目標及再存活 120 刻。最佳化後端另在每個操作與模擬刻對照同執行檔的 `brute`。 |
| 最佳化正確性 | `ctest --preset headless-debug -L '^optimization$'` | 精確比對完整提交狀態與亂數流；測格線、邊界、重疊、動態索引、分布、診斷模式及 1／2／4／8 個工作者，含池的空批次、不均等量與失敗後續跑。 |
| 探索性種子／策略 | `./build/headless-release/abyss_playthrough <seed> <corridor-x>` | 探索難度及策略敏感性，記錄勝利、逾時與滅絕；負面結果保留為觀測，探索樣本不納入預期通關的 CTest。 |

GCC、Clang、AppleClang 的 `abyss_core` 及其 C++ 呼叫端統一使用 `-ffp-contract=off`，讓乘法與加法各自捨入，避免編譯器產生新的融合乘加（fused multiply-add, FMA）。不要用 `-ffast-math` 覆寫參考組態。`std::mt19937`、分布類型、種子與抽樣順序不變。不同標準函式庫未受標準保證會永遠採用相同浮點映射，各平台的三角函式與完整逐刻狀態也可能不同；通關回歸驗遊戲結果，同工具鏈的未來最佳化對照仍須保留明確的事件與提交順序。實驗過程見 [Phase 4A](PHASE_4A.md)。

## Performance

[Phase 4 實驗](PERFORMANCE.md) 收錄同一台 VM 的 Release 實測、暖機與固定刻數、各次 trial、重現腳本、分析與環境限制。測量時避免同 VM 進行其他重型建置；用跨平台 CI、Debug 和消毒器驗證正確性，不將其耗時放入效能資料。若另做原生 Mac 效能實驗，請保留獨立環境與結果。
