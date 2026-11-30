# Design specification

Derived from the submitted proposal and approved discussion recorded in ai-memory. Phase 3.1 below records the current playable rules; Phase 2 is historical. Numeric values remain provisional.

## Phase 3.1 核心玩法

- **族群：** 正常開局一隻礁魚（體型 14、53 HP、62 能量）。能量至少 86、HP 至少一半、體型比初始值多 2 且冷卻結束才可繁殖；消耗 36 能量，其中 32 交給後代。父母與新生個體各有 5 秒冷卻。己方上限 12，全世界上限 100。領頭死亡時取存活同族最低 ID；HP 或能量歸零即死亡，全族滅絕才結束。
- **海域：** 世界 `2400 × 1800`；日照帶 `[0%, 38%)`、暮光帶 `[38%, 70%)`、午夜帶 `[70%, 100%]`。三帶食物槽為 115／75／45，分別提供 18／25／38 能量，4 秒後在原區再生。深度壓力連續增加，超出物種耐受範圍再加額外成本。每 8 秒嘗試補充偏好海域中低於下限的野生物種，出生點離己方至少 310 單位。
- **咬擊：** 以身體膠囊（capsule）和前方嘴圓定義命中，魚尾與鰭是裝飾。嘴圓掃掠（sweep）需要接觸另一隻魚的身體；同族免疫。雙方傷害同批結算，可互殺。成長只增加最大 HP；脫戰 120 刻且能量 >40 才以每秒 2.2 HP 緩慢恢復，每恢復 1 HP 消耗 0.65 能量。
- **食性與體型：** 最大 HP 為物種常數加上體型乘數，礁魚 `25 + 2×體型`，群游魚 `18 + 1.65×體型`，獵魚 `41 + 2×體型`，頂級掠食者 `59 + 2.4×體型`。有效咬擊傷害為物種基值 `6／10／15` 加 `1.05×攻擊者體型`，分別耗能 `3／4／5` 並冷卻 `31／46／63` 刻；未命中不扣費。礁魚按指令狩獵非同族，群游魚以逃離為主且不咬，獵魚攻擊礁魚與群游魚，頂級掠食者還攻擊獵魚。野生掠食者依飢餓與近來受傷選擇追捕；受重傷也可能撤離。
- **協作：** 以穩定 ID 記錄狩獵對象，超過領頭 720 單位或目標死亡即清除。領頭手動操控；跟隨魚按位置與 ID 選接近方向，稍作速度預測並保持間距，咬後拉開再切回。未被選中的近距離威脅可打斷狩獵；低於 34% HP 或 16 能量的成員撤離交戰距離，短暫延後重新追擊。右鍵立即撤回指令；集結仍讓位給逃生。
- **食物／屍體：** 浮游食物由移動後接觸身體的最近魚取得，同距以 ID 決勝；跟隨魚用距離、飢餓、原目標及軟保留（soft reservation）分散。咬死的野生魚留下 `12 + 3×體型` 能量，下一刻起可食，池上限 48、壽命 720 刻。身體接觸屍體且能量 <96 才可取食，按較低能量、距離、ID 依序裁決；每口最多 14 能量，間隔 27 刻，不超過剩餘或個體容量。同族不能取食、玩家魚與飢餓死亡不產屍體。
- **演化：** 每份己方浮游食物及每具由己方實際取食的屍體各給 1 EP。每輪花 4 EP，共兩次三選一；最多保留剩餘輪次所需點數。第一輪：機動（速度 ×1.18、加速度 ×1.12）、代謝（基本消耗 ×0.72）、感知（跟隨魚半徑 ×1.35）。第二輪：繁殖（門檻 76、能量消耗 30）、防禦（咬擊傷害 ×0.75）、深海適應（深度壓力 ×0.45）。效果屬全族群，接管與新生個體均適用。
- **控制與目標：** Space 加速花 7 能量、長 0.3 秒、間隔至少 0.8 秒；左鍵選敵或清除，右鍵撤回並集結。畫面一般縮放 0.76–1.0、午夜帶至少 0.85。讓領頭在內至少 3 隻成員留在午夜帶、各有 ≥26 能量，連續 720 刻；未完成前失去資格歸零，達成後可繼續遊玩。

### 後續調整（Polish Backlog）

優先以 macOS 試玩校準群體跟隨、咬擊辨識、切換集結的手感、能量密度及掠食壓力。兩輪演化及命中近似保留簡單可解釋的規則；不同下潛路線仍可能滅絕。

## Phase 2 原型設計

- **活動範圍：** `2400 × 1500` 世界單位，一隻玩家魚、四群各十隻的同種 NPC、160 個食物槽。以 960×600 視窗起步，玩家開局可看見魚群與食物，且仍有數個視窗寬度可探索。個體位置是中心點，碰到邊界時只消去向外的法向速度，保留沿牆速度；繪圖相機可露出牆外留白，讓邊界旁的魚不被視窗裁切。
- **操作：** 滑鼠死區 7、減速區到 85 世界單位；轉向先調整目標速度，再限制每刻的加速度與速度。玩家上限 230 單位／秒、520 單位／秒²；靠近食物可減速以提高操作精度。相機平滑跟隨且維持固定縮放，Esc 退出。
- **群游：** 只查同種 NPC，感知半徑含邊界為 135；34 以內另外計算短距離分離。分離隨距離縮小而加強，對齊追向平均速度，凝聚追向平均鄰居中心。合成後加入巡航與近牆轉向，再限加速度 310、速度 155。沒有鄰居仍能巡航；完全重疊依 ID 給相反分離方向。
- **攝食：** 魚與食物中心距離不超過 `body_size + 4` 即可競爭。用移動後、成長前的狀態裁決；最近的魚勝出，精確同距取最低 ID。每份食物給 18 能量與 1.6 體型，4 秒後在種子決定的新位置重生。每秒自然消耗玩家 2.4、NPC 1.2 能量；能量限於 0–100，玩家體型 14 起步、上限 30，NPC 10 起步、上限 17。數值用來讓第一口攝食的效果明顯，尚未平衡。
- **呈現與界線：** 深藍至青綠是連續繪圖漸層；身體輪廓、魚尾擺動、琥珀色食物及 HUD 都由基元繪製。可玩循環為移動、攝食及成長；能量耗盡不停止移動。繁殖、掠食、深度生態、演化及結局留待後續階段。

## Gameplay

A finite, continuous 2D side-view ocean with three ecological depth zones: Sunlight (abundant food, recovery), Twilight (more competition/predators), Midnight (rare valuable resources, higher stress, special predators). No level selection or hard gates. Player and NPCs freely move horizontally and vertically across boundaries. Depth-dependent gradients/light/particles, brief non-blocking zone introductions. Depth preference and tolerance guide NPC distributions; no scientific accuracy claim.

The player starts as one aquatic organism and steers the leader with the mouse. Other members follow, forage, hunt, avoid predators and maintain separation. The camera follows the leader and smoothly zooms out with colony size. See the current control and combat rules above.

Core loop: explore → feed → grow/reproduce → evolve → adapt/survive → deeper exploration. Each organism has independent energy and size. Food replenishes energy; metabolism, movement, stress, growth and reproduction consume it. Reproduction is autonomous when eligible; player can pause/resume own colony reproduction. Shared evolution points earned by feeding allow three-choice colony-wide upgrades, retained throughout a run and inherited by new members. Candidate upgrade families: mobility, metabolism, reproduction, defense, perception, depth adaptation. Implement simple meaningful upgrades first; expand after playtesting. Bigger population is not always better because food demand increases. No predefined classes; player choices can favor exploration, expansion or survival.

Deeper regions offer higher-value resources and risk. Adaptation reduces depth-related energy cost rather than unlocking access. Players can retreat to shallow water and recover. Main objective: sustained survival of a viable colony in Midnight Zone; define duration, population and resource/energy criteria after playtest. Continue playing after achievement. Non-linear milestones such as first reproduction, first entry into a zone, evolution and deep survival. No required boss. Avoid extra modes and multiplayer until core is complete.

## Visual style

Minimalist bioluminescent procedural graphics: deep blue/teal/purple palette, warm danger colors, clear silhouettes, readable player/food/threat markers. Parameterized geometry (body dimensions, fins, glow, color), speed-dependent sinusoidal swimming animations, phase differences per agent, smooth depth palettes and particles. Growth changes size; upgrades may change outline or glow. Basic HUD: energy, population, evolution, depth/zone, instructions. Functional graphics first, procedural polish second, shader/bloom/audio optional. Render only visible agents, simulate whole world. Proposal Fig. 1 is a concept illustration, not a screenshot or performance measurement.

## Simulation

Fixed timestep independent of render FPS; entire bounded world simulated. Agent data: stable ID, species/colony IDs, position, velocity, energy, body size, behavior state; optional age. Shared species parameters for speed, acceleration, perception, metabolism, reproduction, preferred depth/tolerance and steering weights. Begin with contiguous AoS storage (std::vector); no full ECS. Four ecological roles: plankton, schooling organisms, hunters, apex predators. NPCs grow, reproduce and die but no full NPC evolution required.

Boids separation, alignment, cohesion use local compatible neighbors; extend with food attraction, predator avoidance, leader following and depth preference. FSM selects intent (wander, forage/hunt, flee, follow/regroup); threat priority must prevent contradictory weighted vectors cancelling escape. Bound speed/acceleration; handle zero-distance vectors. Energy accounting and resource regeneration, controlled NPC spawning, reproduction costs and population limits maintain playability without pretending to model a scientific ecosystem. Never respawn an extinct player colony. Define interaction geometry and exact ordering explicitly in code/tests.

## Architecture and optimization

Separate portable simulation core from raylib app/renderer and headless CLI. CMake builds tests and benchmarks without graphics dependencies. Initial baseline uses exhaustive neighbor search O(N²). Uniform Grid indexes current positions and checks all relevant cells then exact distance and relationship; grid neighbor sets must match brute force. Expected O(N+Nk) only under linear index build, bounded cell visits and efficient access; dense cases remain quadratic. Keep brute-force mode for verification and benchmarks. Consider spatial hashing only when evidence warrants.

Future optimization: reusable std-library worker pool, without per-tick thread creation. Each tick: capture input/current immutable state → build grid → compute disjoint next slots and per-worker interaction events → barrier → validate/order/resolve events → commit and swap buffers. Workers cannot resize shared containers or mutate other agents. Preserve the combat batch and unique resource identity, and compare same-environment results with an explicit tolerance policy. Cross-platform bitwise equality is not promised.

Developer overlay: FPS, agent count, worker count, tick time; optional phase times and memory. Optional profiling-driven SoA/SIMD/cache tuning, not necessary for first playable build. No Linux kernel modifications, dedicated server, GPU compute or network protocol needed. User-space performance analysis is a learning goal.

## Evaluation

Functional tests plus manual playtesting; invariant checks (unique IDs, bounds, finite values, live energy and HP, population accounting, unique carcasses, leader succession). For optimization, compare brute-force and grid neighbor sets across edge cases and compare sequential/parallel execution with fixed seeds and inputs. Use ASan/UBSan and TSan separately where supported. Retain evidence and state limitations.

Headless benchmark V0 brute force sequential, V1 grid sequential, V2 grid parallel, optional V3 layout/SIMD. Candidate agent counts 100/500/1000/2000/5000/10000, optional 50000+; uniform/clustered/dense distributions, 1/2/4/8 workers as hardware permits. Fixed workload, warmup, repeat trials, release flags, same machine and comparable conditions. Report mean/P95 tick time and speedup, optionally parallel efficiency, CPU/RAM and phase timing. No promised FPS/population/speedup before measurements. Do not compare VM x86 vs Mac ARM as if differences were attributable only to algorithms.
