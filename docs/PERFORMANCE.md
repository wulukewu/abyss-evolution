# Phase 4：模擬效能實驗

## 問題與方法

比較 V0 全掃描、V1 循序網格、V2 使用同一網格加持久工作池。問題分成候選削減、分布與局部密度、以及一到八個背景工作者在不同工作量的收益。三者使用同一時間步長、固定 seed `42`、預先產生的滑鼠目的地及集結序列。遇到演化選單在計時區間外選第一項；如果步進未增加，程式報錯，不把空步進算為速度。每次 trial 重新建立相同世界，五次獨立執行並輪替後端次序。固定 `2400×1800` 世界，235 個浮游食物槽；正常遊戲則直接使用正式 seeded world。所有合成壓力配置使用完整模擬 tick、沿用正式裁決，超過 100 隻時以明示的 benchmark 設定提高上限。它們不代表可玩人口，也不是單獨的群游核心測試。

| 配置 | 起始條件 | 暖機／計時刻數 |
|---|---|---|
| `normal` | 正式開局及原生生態，初始 48 隻 | 30／180 |
| `uniform`／`clustered`／`dense` | 25、50、100；均勻、四個 220×220 可能群塊、或一個 45×45 起始群塊 | 20／90 |
| `carcasses` | 25、50、100；密集個體競逐 48 具既有屍體，浮游食物置於遠處 | 0／90，保留短暫的分食壓力 |
| 合成可擴充性 | 500、1,000、2,000、5,000 均勻；群聚至 2,000、密集至 1,000 | 均勻／群聚 5／16，5,000 為 5／10；密集 3／12 |
| 格寬敏感度 | 100 與 1,000 均勻，另測 64、256；不同格寬組使用其各自相同刻數 | 100 時 15／60；1,000 時 5／16 |

擴大人口時面積固定，人口與密度同步提高。本輪最高量測至 5,000；密集較早截斷以保留公平重複，不能從本輪外推 10,000 的結果。群聚位置與單格是起始條件，魚可在量測中移動；CSV 記錄直至最後一刻的格子最大占用。V2 的 worker 欄只含池中的背景執行緒，主執行緒另處理序列階段、派工及同步。

```sh
cmake --preset headless-release
cmake --build --preset headless-release --target abyss_benchmark
python3 benchmarks/run_suite.py ./build/headless-release/abyss_benchmark ./build/phase4-results
```

單點重跑：`./build/headless-release/abyss_benchmark grid uniform 100 0 128 20 90 5 42`。最後加 `profile` 另跑診斷；勿把它加入正式計時的統計。

## 原始欄位與計算

- `trials.csv` 一列為一個完整 trial，保留所有結果；`timing` 才是速度比較，`profile` 另記候選與各階段奈秒（不納入速度）。`requested_agents=0` 表示正式開局。`scavenges` 為計時期間實際攝食事件數。
- `mean_ns`、`p95_ns` 為每 trial 的 tick 平均及最接近秩次（nearest rank）P95；`ticks_per_second=1e9/mean_ns`。`summary.csv` 以五個試次各自的指標取中位數，另保留平均時間全距。`speedup_vs_brute=V0/Vx`，`speedup_vs_grid=V1/Vx`，`efficiency=(V1/V2)/workers`；分母均為相同情境的時間。短窗的 P95 對單一慢 tick 敏感。
- `neighbor_candidates`／`threat_candidates` 是送入窄階段的個體候選（含後續排除者）；前者只計確實求群游的魚。`forage_candidates` 是游向決策的浮游及屍體候選，`contact_candidates` 是移動後接觸階段的個體候選，包含屍體多輪競爭。同一候選因不同查詢被檢查多次就各計一次。
- `steering_ns` 包含 `threat_ns`、`boids_ns`、`forage_ns`（要算純 steering 須扣除這三項）。`index_ns` 是重建，`movement_ns` 是寫入 next／代謝，`combat_ns` 是掃掠與傷害，`plankton_ns` 與 `carcass_ns` 是接觸與資源分配；`population_ns` 含治療、出生、淘汰、補充，`other_ns` 含輸入／發布。V2 的 steering 與 movement 加總主執行緒與各工作者的經過時間，彼此可重疊；`dispatch_ns` 是整個野生批次的牆鐘區間（含工作、派工與等待），不是額外可相加的同步成本。
- `digest` 記錄刻數、完整提交世界、事件及未來 RNG 等欄位。執行腳本對每個情境的 trial、後端及診斷模式核對相同摘要；正式等價性另由 CTest 逐刻逐欄位檢查，不靠雜湊作唯一證據。
