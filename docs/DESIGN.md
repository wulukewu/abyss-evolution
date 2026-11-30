# Design specification

Derived from the submitted proposal and approved discussion recorded in ai-memory. The game-wide sections describe the target design; the Phase 2 section records what the current prototype implements. Numeric values remain provisional.

## Phase 2 原型設計

- **活動範圍：** `2400 × 1500` 世界單位，一隻玩家魚、四群各十隻的同種 NPC、160 個食物槽。以 960×600 視窗起步，玩家開局可看見魚群與食物，且仍有數個視窗寬度可探索。個體位置是中心點，碰到邊界時只消去向外的法向速度，保留沿牆速度；繪圖相機可露出牆外留白，讓邊界旁的魚不被視窗裁切。
- **操作：** 滑鼠死區 7、減速區到 85 世界單位；轉向先調整目標速度，再限制每刻的加速度與速度。玩家上限 230 單位／秒、520 單位／秒²；靠近食物可減速以提高操作精度。相機平滑跟隨且維持固定縮放，Esc 退出。
- **群游：** 只查同種 NPC，感知半徑含邊界為 135；34 以內另外計算短距離分離。分離隨距離縮小而加強，對齊追向平均速度，凝聚追向平均鄰居中心。合成後加入巡航與近牆轉向，再限加速度 310、速度 155。沒有鄰居仍能巡航；完全重疊依 ID 給相反分離方向。
- **攝食：** 魚與食物中心距離不超過 `body_size + 4` 即可競爭。用移動後、成長前的狀態裁決；最近的魚勝出，精確同距取最低 ID。每份食物給 18 能量與 1.6 體型，4 秒後在種子決定的新位置重生。每秒自然消耗玩家 2.4、NPC 1.2 能量；能量限於 0–100，玩家體型 14 起步、上限 30，NPC 10 起步、上限 17。數值用來讓第一口攝食的效果明顯，尚未平衡。
- **呈現與界線：** 深藍至青綠是連續繪圖漸層；身體輪廓、魚尾擺動、琥珀色食物及 HUD 都由基元繪製。可玩循環為移動、攝食及成長；能量耗盡不停止移動。繁殖、掠食、深度生態、演化及結局留待後續階段。

## Gameplay

A finite, continuous 2D side-view ocean with three ecological depth zones: Sunlight (abundant food, recovery), Twilight (more competition/predators), Midnight (rare valuable resources, higher stress, special predators). No level selection or hard gates. Player and NPCs freely move horizontally and vertically across boundaries. Depth-dependent gradients/light/particles, brief non-blocking zone introductions. Depth preference and tolerance guide NPC distributions; no scientific accuracy claim.

The player starts as one aquatic organism, steering the leader with a mouse using smooth acceleration and turning. Other members autonomously follow, forage, avoid predators and maintain separation. Foraging spreads the colony; regrouping increases cohesion/leader-following. Tentative controls: mouse direction, Space or left click boost (energy cost), hold right mouse to regroup, release to forage, Esc pause. Camera follows leader and smoothly zooms out with colony size, within limits. Leader death transfers control to a surviving member; only extinction ends the run.

Core loop: explore → feed → grow/reproduce → evolve → adapt/survive → deeper exploration. Each organism has independent energy and size. Food replenishes energy; metabolism, movement, stress, growth and reproduction consume it. Reproduction is autonomous when eligible; player can pause/resume own colony reproduction. Shared evolution points earned by feeding allow three-choice colony-wide upgrades, retained throughout a run and inherited by new members. Candidate upgrade families: mobility, metabolism, reproduction, defense, perception, depth adaptation. Implement simple meaningful upgrades first; expand after playtesting. Bigger population is not always better because food demand increases. No predefined classes; player choices can favor exploration, expansion or survival.

Deeper regions offer higher-value resources and risk. Adaptation reduces depth-related energy cost rather than unlocking access. Players can retreat to shallow water and recover. Main objective: sustained survival of a viable colony in Midnight Zone; define duration, population and resource/energy criteria after playtest. Continue playing after achievement. Non-linear milestones such as first reproduction, first entry into a zone, evolution and deep survival. No required boss. Avoid extra modes and multiplayer until core is complete.

## Visual style

Minimalist bioluminescent procedural graphics: deep blue/teal/purple palette, warm danger colors, clear silhouettes, readable player/food/threat markers. Parameterized geometry (body dimensions, fins, glow, color), speed-dependent sinusoidal swimming animations, phase differences per agent, smooth depth palettes and particles. Growth changes size; upgrades may change outline or glow. Basic HUD: energy, population, evolution, depth/zone, instructions. Functional graphics first, procedural polish second, shader/bloom/audio optional. Render only visible agents, simulate whole world. Proposal Fig. 1 is a concept illustration, not a screenshot or performance measurement.

## Simulation

Fixed timestep independent of render FPS; entire bounded world simulated. Agent data: stable ID, species/colony IDs, position, velocity, energy, body size, behavior state; optional age. Shared species parameters for speed, acceleration, perception, metabolism, reproduction, preferred depth/tolerance and steering weights. Begin with contiguous AoS storage (std::vector); no full ECS. Four ecological roles: plankton, schooling organisms, hunters, apex predators. NPCs grow, reproduce and die but no full NPC evolution required.

Boids separation, alignment, cohesion use local compatible neighbors; extend with food attraction, predator avoidance, leader following and depth preference. FSM selects intent (wander, forage/hunt, flee, follow/regroup); threat priority must prevent contradictory weighted vectors cancelling escape. Bound speed/acceleration; handle zero-distance vectors. Energy accounting and resource regeneration, controlled NPC spawning, reproduction costs and population limits maintain playability without pretending to model a scientific ecosystem. Never respawn an extinct player colony. Define interaction geometry and exact ordering explicitly in code/tests.

## Architecture and optimization

Separate portable simulation core from raylib app/renderer and headless CLI. CMake builds tests and benchmarks without graphics dependencies. Initial baseline uses exhaustive neighbor search O(N²). Uniform Grid indexes current positions and checks all relevant cells then exact distance and relationship; grid neighbor sets must match brute force. Expected O(N+Nk) only under linear index build, bounded cell visits and efficient access; dense cases remain quadratic. Keep brute-force mode for verification and benchmarks. Consider spatial hashing only when evidence warrants.

Reusable std-library worker pool; no per-tick thread creation. Each tick: capture input/current immutable state → build grid → compute disjoint next slots and per-worker interaction events → barrier → validate/order/resolve events → commit and swap buffers. Workers cannot resize shared containers or mutate other agents. One prey can be consumed at most once; rejected predators receive no energy. Define birth/death/feeding ordering and stable ID handling, including leader succession. Renderer consumes only committed state on the main thread initially. Deterministic event ordering and RNG independent of worker scheduling; compare same-environment results with explicit tolerance policy. Cross-platform bitwise equality not promised.

Developer overlay: FPS, agent count, worker count, tick time; optional phase times and memory. Optional profiling-driven SoA/SIMD/cache tuning, not necessary for first playable build. No Linux kernel modifications, dedicated server, GPU compute or network protocol needed. User-space performance analysis is a learning goal.

## Evaluation

Functional tests plus manual playtesting; invariant checks (unique IDs, bounds, finite values, valid live energy, population accounting, single predation, leader succession). Compare brute-force and grid neighbor sets across edge cases; compare sequential/parallel execution with fixed seeds/inputs and documented float policy. Use ASan/UBSan and TSan separately where supported. Retain evidence; limitations explicit.

Headless benchmark V0 brute force sequential, V1 grid sequential, V2 grid parallel, optional V3 layout/SIMD. Candidate agent counts 100/500/1000/2000/5000/10000, optional 50000+; uniform/clustered/dense distributions, 1/2/4/8 workers as hardware permits. Fixed workload, warmup, repeat trials, release flags, same machine and comparable conditions. Report mean/P95 tick time and speedup, optionally parallel efficiency, CPU/RAM and phase timing. No promised FPS/population/speedup before measurements. Do not compare VM x86 vs Mac ARM as if differences were attributable only to algorithms.
