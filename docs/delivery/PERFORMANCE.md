# 效能研究證據與圖表

> **歷史快照（Phase 6 改版前原型）：** 內容不代表目前的遊戲，見 [交付資料說明](README.md)。

這裡重用歷史數據，不以 Phase 6 候選版冒充任何歷史受測版。所有縱軸都是無圖形模擬刻時間（simulation tick time）或其比值，不含 raylib 繪圖、垂直同步或幀率（FPS）。

| 資料集 | 程式版本與環境 | 可以支持的結論 |
|---|---|---|
| Phase 4 歷史受控實驗 | 受測 `1f8bc41abf88310cb1a90e1abc5c87fb2c1c0483`；Ubuntu 22.04.5 x86_64 KVM、Xeon E5-2660 v2、8 vCPU／15 GiB、GCC 11.4.0 Release | 同版本、同起始配置、固定輸入下的三種後端、不同分布及工作者規模對照。 |
| Phase 5 效能抽查 | 同一 KVM 客體，Ubuntu 24.04 容器／GCC 13.3 Release；用 Phase 4 接受後 `1ae626d` 與 Phase 5 核心 `cb16939` 比較 | 各版本內後端摘要相符。正式開局跨版本工作量不同、摘要不同，不能因果歸因；兩組合成抽查跨版本摘要相同。 |
| Phase 6 候選版 | 新的桌面建置及正確性證據見 [候選版](RELEASE_CANDIDATE.md) | 沒有重跑 Phase 4 效能矩陣，也沒有量測新版桌面 FPS 改善。F3 的 FPS 與單次 tick 計時只供演示與診斷。 |

## 可編輯圖表

| 圖 | 怎麼讀 |
|---|---|
| [Population vs. Tick Time](figures/population-tick.svg) | Phase 4 均勻**合成負載**，25 到 5,000 初始個體，時間軸為毫秒對數；人口刻度為等距類別，量測窗隨規模縮短。 |
| [Population vs. Speedup](figures/population-speedup.svg) | Phase 4 同一人口的暴力版中位數除以各後端；5,000 隻的 `Parallel / 8` 約為 **21.20×**（相對暴力）或 **4.01×**（相對循序網格）。此點的 P95 中位數仍約 19.39 ms，不能當作穩定 60 FPS。 |
| [Spatial Distribution](figures/spatial-distribution.svg) | Phase 4 100 隻、均勻／群聚／單格密集／48 具屍體。密集時循序網格 424.7 µs，暴力 339.5 µs；個體集中於近鄰範圍使候選接近全量，仍付索引成本。 |
| [Worker Scaling](figures/worker-scaling.svg) | Phase 4 改用循序網格為分母；工作者只計背景工作執行緒。小規模 `normal` 及均勻 100 低於 1×；均勻 500 的 4-worker 優於 8-worker。觀測反映計算、索引、循序裁決及同步的合成，沒有分別量到純同步或快取成本。 |
| [Profiling Breakdown](figures/profiling-breakdown.svg) | Phase 4 正式起始世界、暴力版的**獨立單次診斷**；以 180 刻攤分。steering 扣除 threat、Boids、forage 子階段，圖不重複加總。該試次主要成本是浮游資源接觸與分配；診斷不能當作正式計時。 |
| [Actual Gameplay Backend Comparison](figures/gameplay-backends.svg) | 正式種子 42 的初始世界，展示的是無圖形固定輸入的開局片段，不是人手實玩。左為 Phase 4 歷史實驗；中、右為 GCC 13.3 下的 Phase 5 抽查。每根柱是五個 trial 平均的中位數、鬚線為五個平均全距、黑點為五個 P95 的中位數。 |

例：Phase 5 抽查的正式開局 Grid 為 87.7 → 109.2 µs，五次平均全距 85.0–142.0 與 74.3–119.4 µs 重疊，P95 中位數約 119.0 → 128.1 µs。這不是跨版本速度退化的受控因果證據。兩組合成負載的 Grid 中位數分別為 948.9 → 945.9 µs（均勻 500）、500.3 → 482.8 µs（屍體壓力 100）。Phase 4 歷史性能證據獨立保存。

## 重生圖表、核對數據

```sh
out=$(mktemp -d)
python3 benchmarks/delivery_charts.py "$out"
diff -r docs/delivery/figures "$out"
```

生成器只用 Python 標準函式庫，逐組核對 Phase 4 的 790 筆正式試次、158 筆獨立診斷及 158 筆摘要，另核對 Phase 5 的 90 筆試次和各版本內同情境的摘要指紋（digest）。`mean_ns` 為每次計時窗的平均，每組再取中位數；`p95_ns` 先在各窗按最接近秩次（nearest rank）求百分位數，再跨 trial 取中位數，不是將所有刻併在一起求 P95。摘要比對不是逐刻等價的替代，逐刻測試另見 [正確性](CORRECTNESS.md)。

- Phase 4：[完整實驗](../PERFORMANCE.md) · [原始 CSV](../evidence/phase-4/trials.csv) · [摘要](../evidence/phase-4/summary.csv) · [環境快照](../evidence/phase-4/environment.json) · [原有加速圖表](../evidence/phase-4/speedup.svg) · [收集器](../../benchmarks/run_suite.py)。
- Phase 5：[抽查方法與負面結果](../PHASE_5.md#release-效能抽查) · [原始 CSV](../evidence/phase-5/release.csv) · [收集器](../../benchmarks/phase5_compare.py)。

靜態切片遇到局部密度差異可能負載不均，單台共享虛擬機、單一種子、短量測窗都限制外推。以循序網格為遊戲預設的依據是原始開局及遊戲人口範圍的歷史比較；不要把合成極端值套用到一般遊戲。
