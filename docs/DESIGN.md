# Design specification

Derived from the submitted proposal and approved discussion recorded in ai-memory. The document has three parts:

1. **現行設計（Phase 7）**：目前遊戲的規則摘要。完整定案規則與各輪修訂以 [PHASE_7](PHASE_7.md) 為準；同一主題以較晚的修訂為準（2026-12-03 修訂、7E、7F、7G）。
2. **原始設計方向**：依提案寫下的目標與架構原則（英文）。規則與數值和 Phase 7 不同時以 Phase 7 為準，架構、正確性與評估原則仍然適用。
3. **歷史紀錄**：改版前原型（Phase 2、3.1、5）的規則，保留作為開發過程紀錄，不再代表目前的遊戲。

Numeric values remain provisional.

## 現行設計（Phase 7）

- **控制：** 整群魚跟著滑鼠游；按住左鍵或 Space 衝刺，消耗體力條；按住右鍵或用 Tab 散開。沒有個別指揮單魚的指令。
- **食物鏈：** 以體型比判斷關係。對方體型為己方 80% 以下可直接吞；超過 80%、未達 160% 要整群合力咬；160% 以上原則上只能逃：咬擊只有小機率命中（1.6 倍時 4%，隨體型比的平方遞減，稱為「長射」），命中會喚醒休息中的掠食者。
- **成長：** 攝食填繁殖條，滿格自動出生一隻；攝食也累積等級成長（每刻最多升一級）。升級不暫停，依固定順序自動套用一項可疊加特質：Lv2 游速、Lv3 繁殖、Lv4 視野、Lv5 對大魚咬擊、Lv6 狂熱時間、Lv7 對大魚咬擊（再疊一次）。畫面下方以約 3.5 秒的「食物鏈更新」橫幅列出新特質與關係改變的物種，暫停頁依可吞／圍攻／危險三列顯示全部物種（2026-12-07 作者決定）。
- **魚群上限：** 上限隨等級成長：`school_capacity() = 30 + 10 × (等級 − 1)`，Lv1 為 30、Lv7 為 90（`Simulation::player_limit` 是儲存與驗證用的絕對上限 90）。繁殖條滿格但已達當前上限時保留滿格、不溢出；升級只提高上限，不移除魚，且升級刻的出生已先結算，故滿格的繁殖條在下一刻補一隻，之後照常。HUD 顯示 `SCHOOL 人口/當前上限`。
- **攝食、連擊與狂熱：** 攝食回復體力；兩秒內接連攝食維持連擊。連吃 15 口觸發狂熱：衝刺免費、咬擊更強，黃色掠食者避開；狂熱 5 秒，每吞一條魚延長 1 秒，剩餘時間最多 8 秒（7G）。
- **世界：** `20000 × 16000` 的海盆，日照、暮光、午夜三帶；岩壁穿過暮光帶內收，午夜帶下方的峽谷通往巨獸深淵（7G）。12 種非玩家物種（含巨獸）依深度分布，約 6,000 隻同時模擬。
- **目標：** 合力擊敗深淵巨獸（Leviathan）。巨獸有 12000 點血，每刻最多 8 口有效，未滿 7 級時只能長射；勝利後可繼續探索，之後每 60 秒會有新的巨獸浮上來，最多同時 3 隻；全群滅絕才結束。
- **模擬與後端：** 固定 1/60 秒步進；`brute`、`grid`、`parallel` 三後端規則相同，每刻提交狀態必須一致。現行 tick 順序與架構圖見[專案網站的 Architecture 頁](https://wulukewu.github.io/abyss-evolution/architecture.html)，原始碼位置見 `docs/site/architecture.md`。

## 原始設計方向（依提案）

以下各節是依提案寫下的設計目標；遊戲規則與數值已由 Phase 7 取代，架構與評估原則仍然適用。

### Gameplay

A finite, continuous 2D side-view ocean with three ecological depth zones: Sunlight (abundant food, recovery), Twilight (more competition/predators), Midnight (rare valuable resources, higher stress, special predators). No level selection or hard gates. Player and NPCs freely move horizontally and vertically across boundaries. Depth-dependent gradients/light/particles, brief non-blocking zone introductions. Depth preference and tolerance guide NPC distributions; no scientific accuracy claim.

The player starts as one aquatic organism and steers the leader with the mouse. Other members follow, forage, hunt, avoid predators and maintain separation. The camera follows the leader and smoothly zooms out with colony size. See the current control and combat rules above.

Core loop: explore → feed → grow/reproduce → evolve → adapt/survive → deeper exploration. Each organism has independent energy and size. Food replenishes energy; metabolism, movement, stress, growth and reproduction consume it. Reproduction is autonomous when eligible; player can pause/resume own colony reproduction. Shared evolution points earned by feeding allow three-choice colony-wide upgrades, retained throughout a run and inherited by new members. Candidate upgrade families: mobility, metabolism, reproduction, defense, perception, depth adaptation. Implement simple meaningful upgrades first; expand after playtesting. Bigger population is not always better because food demand increases. No predefined classes; player choices can favor exploration, expansion or survival.

Deeper regions offer higher-value resources and risk. Adaptation reduces depth-related energy cost rather than unlocking access. Players can retreat to shallow water and recover. Main objective: sustained survival of a viable colony in Midnight Zone; define duration, population and resource/energy criteria after playtest. Continue playing after achievement. Non-linear milestones such as first reproduction, first entry into a zone, evolution and deep survival. No required boss. Avoid extra modes and multiplayer until core is complete.

### Visual style

Minimalist bioluminescent procedural graphics: deep blue/teal/purple palette, warm danger colors, clear silhouettes, readable player/food/threat markers. Parameterized geometry (body dimensions, fins, glow, color), speed-dependent sinusoidal swimming animations, phase differences per agent, smooth depth palettes and particles. Growth changes size; upgrades may change outline or glow. Basic HUD: energy, population, evolution, depth/zone, instructions. Functional graphics first, procedural polish second, shader/bloom/audio optional. Render only visible agents, simulate whole world. Proposal Fig. 1 is a concept illustration, not a screenshot or performance measurement.

### Simulation

Fixed timestep independent of render FPS; entire bounded world simulated. Agent data: stable ID, species/colony IDs, position, velocity, energy, body size, behavior state; optional age. Shared species parameters for speed, acceleration, perception, metabolism, reproduction, preferred depth/tolerance and steering weights. Begin with contiguous AoS storage (std::vector); no full ECS. Four ecological roles: plankton, schooling organisms, hunters, apex predators. NPCs grow, reproduce and die but no full NPC evolution required.

Boids separation, alignment, cohesion use local compatible neighbors; extend with food attraction, predator avoidance, leader following and depth preference. FSM selects intent (wander, forage/hunt, flee, follow/regroup); threat priority must prevent contradictory weighted vectors cancelling escape. Bound speed/acceleration; handle zero-distance vectors. Energy accounting and resource regeneration, controlled NPC spawning, reproduction costs and population limits maintain playability without pretending to model a scientific ecosystem. Never respawn an extinct player colony. Define interaction geometry and exact ordering explicitly in code/tests.

### Architecture and optimization

Separate portable simulation core from raylib app/renderer and headless CLI. CMake builds tests and benchmarks without graphics dependencies. Initial baseline uses exhaustive neighbor search O(N²). Uniform Grid indexes current positions and checks all relevant cells then exact distance and relationship; grid neighbor sets must match brute force. Expected O(N+Nk) only under linear index build, bounded cell visits and efficient access; dense cases remain quadratic. Keep brute-force mode for verification and benchmarks. Consider spatial hashing only when evidence warrants.

Future optimization: reusable std-library worker pool, without per-tick thread creation. Each tick: capture input/current immutable state → build grid → compute disjoint next slots and per-worker interaction events → barrier → validate/order/resolve events → commit and swap buffers. Workers cannot resize shared containers or mutate other agents. Preserve the combat batch and unique resource identity. Same-toolchain comparisons follow the exact matching contract below; cross-platform bitwise equality is not promised.

#### Phase 4A：循序參考與平行化順序約束

以 `Simulation::step()` 的循序暴力搜尋（sequential brute-force oracle）為對照。`N` 為魚數、`F` 為浮游食物槽、`C` 為既有屍體，以下是目前的最壞成本與裁決規則：

| 階段 | 搜尋與成本 | 等價實作必須保留 |
|---|---|---|
| 移動前：威脅、獵物、群游 | `steering.cpp` 全表找威脅／獵物並累加狩獵分離；`boids.cpp` 另掃相容鄰居，皆 `O(N²)` | 威脅／獵物半徑用 `<`、同距保留低 ID；群游用 `<=`、只計同種同族，鄰居浮點累加順序仍按 ID |
| 移動前：覓食意圖 | `steering.cpp` 掃浮游槽與屍體，`O(N(F+C))` | 浮游同分取先出現的槽；屍體只有分數嚴格更低才取代，屍體同分留容器中較早者；保留只影響游向 |
| 移動後：咬擊 | `combat.cpp` 每位攻擊者最多一個目標，以 ID 二分查找再做 `geometry.cpp` 的相對掃掠；`O(N + A log N)`，`A` 為候選攻擊者 | 使用同一刻的前後姿態（1 或 8 段）；按攻擊者 ID 累加傷害，決定全批命中後才扣 HP，允許互殺 |
| 扣血後：浮游食物 | `Simulation::update_food()` 掃每槽、活躍槽掃 `N`；`O(F+F_active×N)` | 移動後、成長前、存活魚的身體接觸；按中心距離及低 ID 選贏家，裁決完所有槽才成長；重生當刻不可吃 |
| 浮游成長後：屍體 | `resources.cpp` 每次分食後重掃魚群，`O(C+N(C+B)+N)`，`B` 為當刻取食口數且 `B≤N` | 先到期再按屍體容器順序（不保證是 source ID 順序）處理，每口按能量、距離、ID 競爭；消耗同一預算，份額會改個體能量、體型與冷卻；新屍體下一刻才可食用 |

軟保留（soft reservation）是刻內的讀寫相依：先計入所有當前有效的己方舊目標，再按 ID 對每條魚扣自己的舊保留、評估新選擇，若選了有效的浮游槽才加回。當前處理者看到的是前面魚的**新**保留與後面魚的**舊**保留；中途離開覓食、選屍體或由玩家手動操控的魚也要扣舊保留。用整刻固定的計數、在工作者間鎖住計數，或先截斷成每魚前幾名，都可能選出不同目標。

後續可平行準備唯讀候選、威脅決策及與保留數無關的力量，但按 ID 以相同評分與走訪順序完成一次中央分配；再讓各工作者只寫自己的 `next[i]` 和局部聲明。移動後經同步點按原先階段收集與裁決，尤其不可在扣 HP 前定浮游贏家、在浮游成長前定屍體接觸。再生 RNG、出生分配 ID、淘汰及發布（current/next 交換）仍由中央處理；不能讓工作者保留跨刻的索引或指標。這是後續方案，本輪未拆分更新或加入網格／執行緒。

後續先逐刻比對候選集合與必要順序、有序事件及其贏家、完整提交狀態、領頭與進度。同工具鏈下要求順序、事件與狀態精確一致，不能用容差放過不同贏家。涵蓋格邊界與半徑端點、重疊／同分、失效食物世代、前後魚保留競爭、多魚咬擊／互殺、旋轉掃掠與重疊屍體。效能比較在同機 Release、相同輸入及固定推進刻數下比較 V0 循序暴力、V1 循序網格及 V2 平行網格；先量遊戲上限內 25／50／100 隻的均勻、聚集、單格極端，以及 48 具屍體壓力情境，記候選數、重掃數、平均與 P95。超過遊戲人口上限只用明示合成工作負載。Phase 4A 未量測速度。

#### Phase 4：三個執行後端

- V0 `brute` 的候選範圍仍是全體原索引；V1 `grid`、V2 `parallel` 在相同的窄階段（narrow phase）前替換候選來源。每個網格用格子偏移及連續索引陣列，重建是 `O(C+N)`（`C` 為格數）。跨格範圍查詢會將候選回復原索引順序；單格可直接讀，涵蓋全部元素時可直接走原順序。多格查詢另付候選排序成本。有限世界預設 128 單位；世界最大邊與感知半徑皆可橫跨格線。查詢半徑稍向外取整，精確距離檢查不變。密集時 `k≈N`，候選掃描仍可退化至平方級。
- 移動前對當前個體、食物槽與屍體建索引。批次咬擊後，另用 `next` 的新中心建立接觸索引。浮游食物取 54 單位、屍體取 65 的保守中心範圍，涵蓋最大體型 42 與各接觸半徑；每次裁決按當下體型與實際膠囊檢查。成長、補給與下一份屍體的裁決順序不變；咬擊用原本 ID 查找，不經網格。
- V2 重用 `std::thread` 工作池。只有玩家族群（最多 12 隻）會讀寫軟保留，因此該組依 ID 完整循序處理，含不覓食的魚扣舊目標；野生魚既不讀也不寫保留表，由工作者在同一唯讀快照上處理自己的 `next` 索引。工作者有私有查詢陣列，批次以均衡的連續數量切段；物種和局部密度仍可能造成耗時不均。主執行緒等待同步點，接手集中事件裁決、人口、亂數及發布。
- 工作池無每刻建執行緒；空批次不喚醒，工作少時只派必要數量；工作出錯等整批結束再把例外傳回呼叫端，關閉時通知並加入全部執行緒。`Simulation` 持有工作池與工作陣列，可移動；使用者在批次結束後才可移動或銷毀它。`same_state` 對照完整提交資料、事件、後續 RNG 和控制狀態，不含後端類型或可重建的暫存索引。

開發者疊層（developer overlay）分開顯示渲染 FPS 與一次實際推進的 tick 時間。效能實驗另用無圖形工具，不納入繪圖與疊層；見 [Phase 4 實驗](PERFORMANCE.md)。

### Evaluation

Functional tests plus manual playtesting; invariant checks (unique IDs, bounds, finite values, live energy and HP, population accounting, unique carcasses, leader succession). For optimization, compare brute-force and grid neighbor sets across edge cases and compare sequential/parallel execution with fixed seeds and inputs. Use ASan/UBSan and TSan separately where supported. Retain evidence and state limitations.

Headless benchmark V0 brute force sequential, V1 grid sequential, V2 grid parallel, optional V3 layout/SIMD. Candidate agent counts 100/500/1000/2000/5000/10000, optional 50000+; uniform/clustered/dense distributions, 1/2/4/8 workers as hardware permits. Fixed workload, warmup, repeat trials, release flags, same machine and comparable conditions. Report mean/P95 tick time and speedup, optionally parallel efficiency, CPU/RAM and phase timing. No promised FPS/population/speedup before measurements. Do not compare VM x86 vs Mac ARM as if differences were attributable only to algorithms.

## 歷史紀錄：改版前原型規則

以下是 Phase 7 改版前的原型規則（Phase 3.1、5 為 `fc607af` 時的原型，Phase 2 更早），只作開發紀錄。

### Phase 3.1 核心玩法

- **族群：** 正常開局一隻礁魚（體型 14、53 HP、62 能量）。能量至少 86、HP 至少一半、體型比初始值多 2 且冷卻結束才可繁殖；消耗 36 能量，其中 32 交給後代。父母與新生個體各有 5 秒冷卻。己方上限 12，全世界上限 100。領頭死亡時取存活同族最低 ID；HP 或能量歸零即死亡，全族滅絕才結束。
- **海域：** 世界 `2400 × 1800`；日照帶 `[0%, 38%)`、暮光帶 `[38%, 70%)`、午夜帶 `[70%, 100%]`。三帶食物槽為 115／75／45，分別提供 18／25／38 能量，4 秒後在原區再生。深度壓力連續增加，超出物種耐受範圍再加額外成本。每 8 秒嘗試補充偏好海域中低於下限的野生物種，出生點離己方至少 310 單位。
- **咬擊：** 以身體膠囊（capsule）和前方嘴圓定義命中，魚尾與鰭是裝飾。嘴圓掃掠（sweep）需要接觸另一隻魚的身體；同族免疫。雙方傷害同批結算，可互殺。成長只增加最大 HP；脫戰 120 刻且能量 >40 才以每秒 2.2 HP 緩慢恢復，每恢復 1 HP 消耗 0.65 能量。
- **食性與體型：** 最大 HP 為物種常數加上體型乘數，礁魚 `25 + 2×體型`，群游魚 `18 + 1.65×體型`，獵魚 `41 + 2×體型`，頂級掠食者 `59 + 2.4×體型`。有效咬擊傷害為物種基值 `6／10／15` 加 `1.05×攻擊者體型`，分別耗能 `3／4／5` 並冷卻 `31／46／63` 刻；未命中不扣費。礁魚按指令狩獵非同族，群游魚以逃離為主且不咬，獵魚攻擊礁魚與群游魚，頂級掠食者還攻擊獵魚。野生掠食者依飢餓與近來受傷選擇追捕；受重傷也可能撤離。
- **協作：** 以穩定 ID 記錄狩獵對象，超過領頭 720 單位或目標死亡即清除。領頭手動操控；跟隨魚按位置與 ID 選接近方向，稍作速度預測並保持間距，咬後拉開再切回。未被選中的近距離威脅可打斷狩獵；低於 34% HP 或 16 能量的成員撤離交戰距離，短暫延後重新追擊。右鍵立即撤回指令；集結仍讓位給逃生。
- **食物／屍體：** 浮游食物由移動後接觸身體的最近魚取得，同距以 ID 決勝；跟隨魚用距離、飢餓、原目標及軟保留（soft reservation）分散。咬死的野生魚留下 `12 + 3×體型` 能量，下一刻起可食，池上限 48、壽命 720 刻。身體接觸屍體且能量 <96 才可取食，按較低能量、距離、ID 依序裁決；每口最多 14 能量，間隔 27 刻，不超過剩餘或個體容量。同族不能取食、玩家魚與飢餓死亡不產屍體。
- **演化：** 每份己方浮游食物及每具由己方實際取食的屍體各給 1 EP。每輪花 4 EP，共兩次三選一；最多保留剩餘輪次所需點數。第一輪：機動（速度 ×1.18、加速度 ×1.12）、代謝（基本消耗 ×0.72）、感知（跟隨魚半徑 ×1.35）。第二輪：繁殖（門檻 76、能量消耗 30）、防禦（咬擊傷害 ×0.75）、深海適應（深度壓力 ×0.45）。效果屬全族群，接管與新生個體均適用。
- **控制與目標：** Space 加速花 7 能量、長 0.3 秒、間隔至少 0.8 秒；左鍵選敵或清除，右鍵撤回並集結。畫面一般縮放 0.76–1.0、午夜帶至少 0.85。讓領頭在內至少 3 隻成員留在午夜帶、各有 ≥26 能量，連續 720 刻；未完成前失去資格歸零，達成後可繼續遊玩。

#### 後續調整（Polish Backlog）

優先以 macOS 試玩校準群體跟隨、咬擊辨識、切換集結的手感、能量密度及掠食壓力。兩輪演化及命中近似保留簡單可解釋的規則；不同下潛路線仍可能滅絕。

### Phase 5 玩法精修

- 桌面游向分成近距離世界目的地與遠距離巡游。近距離滑鼠停止時，相機跟拍不再移動目的地；離開水域或在選單操作時清除。UI、相機及滑鼠共用 960×600 邏輯畫布，視窗縮放只改呈現。
- 右鍵集結可讓落後且有能量的成員短暫追趕，滿幅上限 22%，多消耗最多 2.4 能量／秒，避敵仍先發生。合作攻擊靠略深入的接觸方向及更寬的咬後側移；能量足夠且仍在冷卻的已分食成員會在有其他資源時讓出屍體，軟保留及獲獎順序維持原規則。
- 族群放慢速度留在日照帶時，符合原脫戰和能量條件的恢復從 2.2 提高至 3.3 HP／秒；能量價格不變。維持兩輪六種演化及三帶原位置、食物數、勝利門檻。鬆手覓食時，領頭可以把補給留給其他成員。
- 食物寬階段以最大物種體型 × 膠囊最遠範圍，加上食物／屍體半徑與浮點餘裕，取代 Phase 4 固定 54／65；沒有擴大窄階段。程序化繪圖、視差與粒子只讀提交狀態和刻數，與核心 RNG 無關。見 [修改與對照](PHASE_5.md)。
- [Phase 5.1](PHASE_5_1.md) 的旋轉掃掠另驗兩端的實際姿態。攻擊狀態共用食性、冷卻、能量及靜態接觸規則；畫面回報目前的對準狀態，下一刻仍按移動後的掃掠裁決。點擊命令與滑鼠右鍵使用同一個集結輸入；暫時右鍵優先，取消狩獵後不復原。

### Phase 2 原型設計

- **活動範圍：** `2400 × 1500` 世界單位，一隻玩家魚、四群各十隻的同種 NPC、160 個食物槽。以 960×600 視窗起步，玩家開局可看見魚群與食物，且仍有數個視窗寬度可探索。個體位置是中心點，碰到邊界時只消去向外的法向速度，保留沿牆速度；繪圖相機可露出牆外留白，讓邊界旁的魚不被視窗裁切。
- **操作：** 滑鼠死區 7、減速區到 85 世界單位；轉向先調整目標速度，再限制每刻的加速度與速度。玩家上限 230 單位／秒、520 單位／秒²；靠近食物可減速以提高操作精度。相機平滑跟隨且維持固定縮放，Esc 退出。
- **群游：** 只查同種 NPC，感知半徑含邊界為 135；34 以內另外計算短距離分離。分離隨距離縮小而加強，對齊追向平均速度，凝聚追向平均鄰居中心。合成後加入巡航與近牆轉向，再限加速度 310、速度 155。沒有鄰居仍能巡航；完全重疊依 ID 給相反分離方向。
- **攝食：** 魚與食物中心距離不超過 `body_size + 4` 即可競爭。用移動後、成長前的狀態裁決；最近的魚勝出，精確同距取最低 ID。每份食物給 18 能量與 1.6 體型，4 秒後在種子決定的新位置重生。每秒自然消耗玩家 2.4、NPC 1.2 能量；能量限於 0–100，玩家體型 14 起步、上限 30，NPC 10 起步、上限 17。數值用來讓第一口攝食的效果明顯，尚未平衡。
- **呈現與界線：** 深藍至青綠是連續繪圖漸層；身體輪廓、魚尾擺動、琥珀色食物及 HUD 都由基元繪製。可玩循環為移動、攝食及成長；能量耗盡不停止移動。繁殖、掠食、深度生態、演化及結局留待後續階段。
