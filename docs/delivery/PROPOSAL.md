# Phase 6C：提案與實作對照

> **歷史快照（Phase 6 改版前原型）：** 內容不代表目前的遊戲，見 [交付資料說明](README.md)。

**核心成果：** 從單魚開局、繁殖與演化，到讓族群在深海持續存活，已由遊戲程式與兩條正式開局回歸覆蓋。三個模擬後端保留同一套遊戲規則；提案圖 5 的執行緒分工有一項實質調整：工作者只更新野生魚的下一刻狀態，跨個體事件集中產生與裁決。效能及試玩結果以下均按受測階段標示；本次新結果見 [Phase 6 候選版紀錄](RELEASE_CANDIDATE.md)。

依據為[已繳交的兩頁提案](../proposal.pdf)；頁碼是 PDF 的實際頁序，實作查核以 Phase 6 基底 `16e07944a989578f380ff3c13898ed07443682cf` 為準。遊戲門檻和操作細節由後續實作定義，不能倒推成提案原本承諾的數值。「已實作」表示可追到程式；「歷史證據」表示過去的指定版本曾驗到所述行為。本文件未執行新的遊戲、消毒器或計時實驗。

## 逐節追溯

| 提案章節／頁碼 | 實作與差異 | 可檢驗的證據 |
|---|---|---|
| 摘要、I Introduction，p.1，圖 1 | 正式開局建立一隻玩家礁魚和可自主行動的野生生態；從攝食、成長、繁殖、演化到深海生存。桌面入口使用實際模擬，不是重播腳本；野生魚以當前局部狀態決策。見 [`seeded_world`](../../src/simulation.cpp#L84)、[`autonomous_steering`](../../src/steering.cpp#L57) 與[桌面入口](../../src/main.cpp)。圖 1 明標概念圖，畫面數字不是人口上限、實測資料或成品畫面。 | [`abyss_playthrough`](../../tests/playthrough.cpp#L65) 以公開命令及正式種子操控，兩條路線均有出生、演化、狩獵、分食、深海勝利及續玩斷言；成品畫面見 [Phase 5](../PHASE_5.md#5f整合驗證) 與 [Phase 5.1](../PHASE_5_1.md#實際畫面與紀錄)。 |
| II.A Open-World Ocean，p.1，圖 2 左 | `2400 × 1800` 有限連續世界，深度 `y / height` 在 38%、70% 分帶；由淺入深食物槽為 115／75／45，每份提供 18／25／38 能量。`depth_stress` 將深度和耐受換成消耗，沒有等級或過區檢查；`draw_water` 依可見世界深度插色，區域提示每區首次顯示、不停止步進。見 [`ocean.cpp`](../../src/ocean.cpp)、[世界生成／壓力](../../src/simulation.cpp#L84)、[`draw_water`](../../src/renderer.cpp#L31) 與 `main.cpp` 的 `introduced`。 | [`ocean_zones`](../../tests/simulation_test.cpp#L484) 查分帶、再生、環境成本與補充；Phase 5 Linux `explore` 以正式世界穿越三帶，[日照、暮光、午夜畫面](../PHASE_5.md#5f整合驗證)有留存。 |
| II.B Player Control and Progression，p.1，圖 2 右 | 滑鼠導引領頭並限制加速度、速度；Space 加速花能量，跟隨魚自行覓食、避敵、集結或協作狩獵。`follow_player` 依人口平滑縮放，深海另設縮放下限。各魚有獨立能量與體型；符合條件才繁殖，玩家可切換。己方每份浮游食物／每具首次由己方分食的屍體各提供 1 EP；每輪花 4 EP，兩輪各三選一，六個選項分屬機動／代謝／感知、繁殖／防禦／深海適應。`effects_for` 依族群提供同一份效果，後代與接任領頭不用重選。見 [`steering.cpp`](../../src/steering.cpp)、[`update_population`](../../src/simulation.cpp#L356)、[`evolution.cpp`](../../src/evolution.cpp)、[`resources.cpp`](../../src/resources.cpp) 與[桌面入口](../../src/main.cpp)。 | [`player_movement`](../../tests/simulation_test.cpp#L150)、[`colony_lifecycle`](../../tests/simulation_test.cpp#L430)、[`shared_evolution`](../../tests/simulation_test.cpp#L882)、[`colony_controls`](../../tests/simulation_test.cpp#L977)；Phase 5／5.1 的 Linux 正式開局 `grow` 查實際繁殖與點卡。 |
| II.C Survival and Visual Design，pp.1–2 | 日照低速脫戰恢復較快；包含領頭在內至少三隻己方魚同在午夜帶且各有至少 26 能量，連續 720 刻才記錄勝利。勝利繼續遊玩，領頭死亡由存活同族最低 ID 接手，全族滅絕才進 Game Over。圖形以物種、體型、速度、刻數、ID 與演化效果產生輪廓、擺尾、光暈、深度色及視差，無外加圖像／字型。見 [`recover_health`](../../src/combat.cpp#L107)、[`update_progress`](../../src/progress.cpp#L30)、[`update_leader`](../../src/simulation.cpp#L669)、[`draw_water`／`draw_fish`](../../src/renderer.cpp#L31)。 | [`leader_succession`](../../tests/simulation_test.cpp#L468)、[`deep_survival`](../../tests/simulation_test.cpp#L1037) 與正式開局通關斷言；Phase 5.1 [實際畫面、事件及錄影](../PHASE_5_1.md#實際畫面與紀錄)有死亡、接管、捕食回饋；Phase 5 的桌面深海達成使用明示 Demo。 |
| III Agent-Based Ecosystem Simulation，p.2，圖 3 | `Agent` 是魚的個體值；浮游生物實作為可再生的 `Food` 槽，並非另一個自行移動的 `Agent`。四個魚類 `Species` 是礁魚、群游魚、獵魚與頂級掠食者；共享種別移動／代謝／深度參數，繁殖規則以基礎門檻、物種體型與人口限制調整。`Behavior` 記錄優先分支選出的意圖，轉向組合 Boids（分離、對齊、凝聚）、覓食、跟隨及偏好水深；逃生分支優先返回。咬擊、死亡、有限分食、再生及野生補充構成遊戲化的族群變動。見 [`simulation.hpp`](../../include/abyss/simulation.hpp)、[`boids.cpp`](../../src/boids.cpp)、[`steering.cpp`](../../src/steering.cpp)、[`combat.cpp`](../../src/combat.cpp)、[`resources.cpp`](../../src/resources.cpp) 與 [`replenish_population`](../../src/simulation.cpp#L405)。 | `boids_separation`／`alignment`／`cohesion`、`schooling_tick`、`hunting_and_fleeing`、`predation_contention`、`cooperative_combat`、`shared_resources`、`long_running_world` 等[功能測試](../../CMakeLists.txt#L30)。驗證遊戲規則與不變條件，沒有對真實海洋生態的預測。 |
| IV.A Architecture and Data Layout，p.2 | C++20 `abyss_core` 每刻固定 1/60 秒，針對整個世界工作；`std::vector<Agent>` 採結構陣列（array of structures, AoS），魚資料使用雙緩衝（double buffering）。桌面 `abyss` 才連結 raylib 5.5，負責視窗、繪圖、輸入；目前無音訊功能。設定 `ABYSS_BUILD_GAME=OFF` 時不取得 raylib。診斷時鐘只提供觀察，時間不回流為核心輸入。見 [`CMakeLists.txt`](../../CMakeLists.txt)、[`World`／`Simulation`](../../include/abyss/simulation.hpp#L171) 和[架構](ARCHITECTURE.md)。 | [`simulation_tick`](../../tests/simulation_test.cpp#L50)、[`seeded_world`](../../tests/simulation_test.cpp#L80)；[驗收紀錄](../ROADMAP.md)有 Linux 無圖形／桌面與 macOS 原生建置／核心測試，沒有用 CI 代替 Mac 視窗試玩。 |
| IV.B Spatial Partitioning，p.2，圖 4 | `brute` 保留全掃描；`grid` 與 `parallel` 共用均勻網格（uniform grid），由包住半徑的矩形格範圍取保守候選，再按距離、關係或膠囊幾何精確過濾。查詢恢復原索引順序，維持浮點累加與同分結果。實作還建食物、屍體和移動後魚中心索引；並非只有 Boids 用網格。重建 `O(C+N)`，多格查詢可能排序 `O(k log k)`，所以提案的 `O(N+Nk)` 是有條件的理想候選掃描成本，密集仍可能平方級。見 [`SpatialGrid`](../../include/abyss/spatial_grid.hpp) 與 [`find_neighbors`](../../src/boids.cpp#L12)。 | CTest `optimization_grid` 檢查同序鄰居、格線、端點、重疊、世界邊緣與動態重建；`optimization_equivalence` 檢查完整狀態及事件，詳見 [測試程式](../../tests/optimization_test.cpp)。 |
| IV.C Parallel Simulation，p.2，圖 5 | 已實作持久工作池、同一份當前魚狀態、每魚唯一的 `next` 槽、等待整批完成及交換緩衝；**工作者只處理野生魚，沒有各自的跨魚事件緩衝**。玩家族群的軟保留依序處理，主執行緒在同步後產生並裁決互動。見[下節](#圖-5-的調整平行更新與中央裁決)及 [`Simulation::step`](../../src/simulation.cpp#L440)、[`ThreadPool`](../../src/thread_pool.cpp)。 | `forage_reservations`、`predation_contention`、`shared_resources` 查決定順序；`optimization_equivalence` 與 `optimization_pool` 查等價和工作池空批次、分段、失敗後續跑；歷史 TSan 覆蓋這三個 `optimization` 案例。 |
| V Evaluation and Expected Outcomes，p.2 | 三後端各有兩條正式通關。無圖形 `abyss_benchmark` 比較整個模擬刻，輸出平均、P95 與狀態摘要，由腳本彙整試次與加速倍率；桌面 F3 顯示 FPS、總魚數、最近一次實際步進耗時、後端與背景工作者數。路徑見 [`benchmark.cpp`](../../benchmarks/benchmark.cpp)、[`run_suite.py`](../../benchmarks/run_suite.py)、[`draw_frame`](../../src/renderer.cpp#L599)。 | [歷史驗證與數據](#歷史結果與本次驗證界線)；`same_state` 逐欄位比對已提交世界、控制、事件與 RNG，`digest` 供摘要核對。[建置與重現指令](../DEVELOPMENT.md)齊備；交付核對仍待本輪候選版。 |
| References，p.2 | Reynolds 的三項群游概念、Nystrom 的空間分割概念各對應專案內的 C++ 實作；raylib 提供平台視窗、輸入與繪圖基元。 | [來源、授權與 AI 協助紀錄](../REFERENCES.md)。報告應區分專案內實作、外部函式庫及作者實際完成的試玩與理解驗證。 |

## 圖 5 的調整：平行更新與中央裁決

1. **提案：** 所有可分派個體讀同一份唯讀 `current` 與索引，各寫自己的 `next`，在工作者局部事件緩衝記錄捕食、出生與死亡，等同步點再蒐集並裁決。**實作：** `parallel` 先由主執行緒依 ID 更新玩家族群（最多 12 隻），再用 `wild_indices_` 派野生魚；工作者讀相同的當前世界及網格，寫各自的 `next_agents_[i]` 和 `WorkerScratch`（`neighbors`、`candidates`、選用 `profile`）。`Agent::bite_target` 是意圖，不是已命中的事件。
2. **軟保留（soft reservation）有刻內順序。** 刻初將所有仍有效的己方 `(slot, generation)` 舊目標計入 `reservations_`。逐魚先扣自己的舊保留再選擇，若選到浮游食物才加回；領頭、逃生、集結、狩獵及改選屍體也須扣掉舊目標。當前處理者看見的是前面魚的**新**選擇與後面魚的**舊**選擇。全刻凍結計數、靠鎖的取得順序，或事後合併，皆不能直接保證這個語意。保留只影響游向，並不鎖定實際接觸時誰能吃到。
3. **事件需要較晚才知道的狀態。** 等齊 `next` 後才可做雙方前後姿態的相對掃掠。有效咬擊按攻擊者 ID 累加，整批後才扣 HP，允許多魚咬同一獵物及互殺；合格死亡只建立一具屍體，沒有多次擊殺獎勵。浮游食物在扣血後由活魚競爭，各槽先全數定贏家才成長；屍體隨後按當時體型、能量、距離及 ID 裁決，共享有限能量且新屍體隔刻才可吃。最後集中處理回復、死亡、出生、野生補充、亂數與 ID，再交換陣列並結算接管／進度。
4. **取捨：** 由同一套循序邏輯產生、裁決並輸出事件，就不必讓工作者對尚未結算的幾何或生命狀態作承諾，也不必設計合併順序。代價是玩家分配、碰撞、資源、人口與派工等待限制平行收益；網格保留獨立循序版本，以量測區分空間索引收益及多執行緒收益。這是對提案 IV.C 的明確縮限，並未把中央產出的 `last_*()` 視為工作者事件。

主要程式落點：[`step` 的保留與派工](../../src/simulation.cpp#L440)、[同步後提交](../../src/simulation.cpp#L588)、[咬擊](../../src/combat.cpp#L69)、[浮游分配](../../src/simulation.cpp#L292)、[屍體](../../src/resources.cpp#L27)；設計推演見 [Phase 4A 順序約束](../DESIGN.md#phase-4a循序參考與平行化順序約束)。[Phase 4A 負向測試](../PHASE_4A.md#修正後的驗證)曾只略過刻初舊保留計數，已觀察到 `forage_reservations` 失敗；保留語意有可反證的測試依據。

## 歷史結果與本次驗證界線

| 證據 | 可據此說明 | 限制 |
|---|---|---|
| [Phase 4 功能／CI](../ROADMAP.md#phase-4-驗證紀錄) | Linux Debug／Release／桌面及 ASan／UBSan 各 36/36；獨立 TSan 3/3；[歷史 Linux／macOS arm64 CI](https://github.com/wulukewu/abyss-evolution/actions/runs/46598337261)各 36/36。 | 歷史提交；消毒器只涵蓋當時執行的案例。 |
| [Phase 4 效能](../PERFORMANCE.md#2026-12-01-實測) | `1f8bc41`，Ubuntu 22.04 x86_64 KVM／GCC 11.4 Release。29 組負載、790 次計時、158 次獨立診斷；正式開局每刻平均的試次中位數 `brute` 170.6 µs、`grid` 74.0 µs、4-worker `parallel` 121.5 µs，循序網格是此負載的最佳設定；均勻合成 5,000 隻時，8-worker 平行相對同一網格約 4.01 倍。原始 [trials](../evidence/phase-4/trials.csv)／[summary](../evidence/phase-4/summary.csv) 包含 P95。 | 密集退化與排程開銷仍在；5,000 只是合成壓力測試，正式世界上限 100。單一 VM 的資料不代表 Mac、桌面 FPS 或 Phase 6。 |
| [Phase 5 Release 抽查](../PHASE_5.md#release-效能抽查) | 同 KVM 客體上以 GCC 13.3 Release，對照 `1ae626d` 與 `cb16939`，90 次計時；正式開局的 Grid 平均刻時間中位數 87.7 → 109.2 µs，P95 中位數 119.0 → 128.1 µs。 | 正式生態規則變更且摘要不同，五次範圍重疊；兩個合成負載的摘要跨版本相同，Grid 中位數未見同方向退化。不可把抽查當 Phase 4 全矩陣重測，或歸因於單一改動。 |
| [Phase 5.1 功能／操作](../PHASE_5_1.md#51e驗證) | Ubuntu 24.04 x86_64／GCC 13.3，Linux Debug／Release／桌面與 ASan／UBSan 各 37/37，獨立 TSan 3/3，Xvfb 17 組；[PR #5 Linux／macOS arm64 CI](https://github.com/wulukewu/abyss-evolution/actions/runs/46707351070)於 `baa97c7` 各 37/37。兩條 Linux Release 正式種子／走廊在三後端都達標：`20261130 / 2100` 第 2,794 刻、`73 / 1550` 第 2,310 刻，均續玩 120 刻。 | 完整正式路線是無圖形測試；歷史桌面完整勝利及戰鬥情境使用明示 Demo。兩條路線不證明所有種子／策略都平衡；[Phase 5 探索性結果](../PHASE_5.md#5f整合驗證)也包含滅絕。 |

## 選配、未完成與報告界線

- **選配未實作：** 多人連線、替代記憶體布局（如 SoA）、SIMD、進階 shader／bloom 與遊戲音訊。提案允許進一步剖析（profiling）；專案已提供候選計數及分階段診斷，未量化硬體快取、記憶體頻寬或執行緒負載不均各自的因果影響。提案未承諾特定人口、FPS 或加速倍數。
- **保留的簡化：** 浮游食物是有世代的再生槽；野生魚有成長、繁殖與死亡，但沒有玩家式升級；戰鬥旋轉掃掠在區間內仍是八段近似。固定步進及 `-ffp-contract=off` 支援可重現驗證；同一執行檔的等價測試不保證跨平台逐位元相同。見 [Phase 4A 的浮點隔離實驗](../PHASE_4A.md)。
- **Phase 6A–6C 候選版待作者驗收。** 最新原生 Mac 離線啟動、Retina 命中、全螢幕往返和實際手感仍須記錄；歷史 CI 與 Linux Xvfb 不充當個人 Mac 試玩。正式簡報、作者錄影、報告與繳交狀態以 [路線圖](../ROADMAP.md) 為準。
