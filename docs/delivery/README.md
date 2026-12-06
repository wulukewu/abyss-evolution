# Phase 6A–6C 交付資料

> **歷史快照：** 本資料夾是 Phase 6 改版前原型（`16e0794`）的交付候選資料，2026-12-02 封存。裡面的規則、展示場景、測試數（37 項）與「沒有音訊」等描述都不代表目前的遊戲。現行資料見 [README](../../README.md)、[ROADMAP 目前狀態](../ROADMAP.md#目前狀態2026-12-06)、[PHASE_7](../PHASE_7.md) 與[專案網站](https://wulukewu.github.io/abyss-evolution/)。期末交付（6D–6F）待 Phase 7 玩法定案後依現行規則重做。效能圖表（`figures/`）是 Phase 4 的歷史實驗，圖下的版本與環境說明仍然有效。

這是展示用候選版（release candidate）和研究素材，供作者驗收、排練及準備報告。正式簡報、IEEE 報告、作者原生錄影與課程繳交尚待確認。

| 從這裡開始 | 內容 |
|---|---|
| [候選版建置、離線驗證與人工驗收](RELEASE_CANDIDATE.md) | Linux／Apple Silicon、發行形式、精確指令、驗證紀錄與清單。 |
| [三分鐘展示、快捷鍵、錄影與備援](DEMO.md) | 兩分鐘實際操作，接著解說；明示場景切換與 Linux 參考影片。 |
| [提案到實作追溯](PROPOSAL.md) | 以正式提案各節及圖對照完成項、差異與證據。 |
| [架構、六張可編輯圖與關鍵函式](ARCHITECTURE.md) | 命名空間、類別、時間步進、網格、同步及操作入口。 |
| [研究圖表與原始數據](PERFORMANCE.md) | 六張 SVG、重生指令、Phase 4 歷史與 Phase 5 抽查、負面結果。 |
| [正確性、浮點案例與限制](CORRECTNESS.md) | 37 項測試、逐刻等價、兩條通關、消毒器、FMA、旋轉接觸。 |
| [來源、授權與 AI 協助](../REFERENCES.md) | 使用的概念、依賴與工具，及作者親自完成的驗證界線。 |

課程規格：C／C++；5–7 張簡報、5 分鐘報告（Project Goal、Flowchart、Namespace、Class、Key Functions）；3 分鐘展示（其中 2 分鐘遊玩）並錄影；2 分鐘問答；4–8 頁 IEEE Conference Format。簡報或報告引用效能圖時，保留圖下方的版本、環境和負載說明。
