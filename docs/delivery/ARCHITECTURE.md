# Phase 6C：程式架構與關鍵函式

> **歷史快照（Phase 6 改版前原型）：** 內容不代表目前的遊戲，見 [交付資料說明](README.md)。

**遊戲端將操作轉成命令及 `PlayerInput`；模擬核心以固定步長提交整個世界；畫面只讀提交後的狀態與事件。** 循序暴力搜尋（brute force）是正確性參考。另兩個後端替換候選來源，`parallel` 再將野生魚更新交給工作池，三者共用事件裁決。Phase 6 的場景選單只在桌面入口，沿用 `16e0794` 的核心。提案差異與驗證狀態另見[提案對照](PROPOSAL.md)。

下列六張圖的 Mermaid 區塊可直接編輯；已用 Mermaid 12.4.0 在 Chromium 解析並渲染。類別圖省略和資料流無關的欄位，函式表連到實際宣告或實作。

## 1. 整體架構：誰提供輸入、誰擁有狀態

```mermaid
flowchart LR
    User["玩家：滑鼠／鍵盤"] --> App["abyss：main.cpp / ui.cpp"]
    Ray["raylib：視窗、輸入、繪圖"] --> App
    App -->|"PlayerInput、狩獵／繁殖／演化命令"| Core["abyss_core：abyss::Simulation"]
    Core -->|"world()、progress()、last_*()"| View["feedback.cpp / renderer.cpp"]
    App -->|"Camera2D、ViewState、畫布與視區"| View
    View -->|"繪圖呼叫"| Ray
    Tests["CTest：功能、重播、通關、最佳化"] -->|"公開介面／測試配置"| Core
    Bench["abyss_benchmark：固定輸入、計時、CSV"] --> Core
    Core --> Spatial["SpatialGrid：候選索引"]
    Core --> Pool["ThreadPool：野生魚更新"]
```

[`CMakeLists.txt`](../../CMakeLists.txt) 將 `abyss_core` 建成 C++20 靜態函式庫，使用標準執行緒；無圖形（headless）測試及效能程式不連結 raylib。啟用 `ABYSS_BUILD_GAME` 才建立桌面 `abyss`，連結固定版本 raylib 5.5。固定 1/60 秒由 `Simulation::step_seconds` 定義；核心不使用幀耗時來算規則。`TickProfile` 非空時，`PhaseTimer` 才讀單調時鐘做診斷，數值只寫出，不影響模擬；桌面 F3 的單刻計時另在 `main` 包住一次 `step()`，和渲染 FPS 各自表示不同量。

### 命名空間（namespace）與檔案

| 範圍 | 檔案及責任 |
|---|---|
| `abyss`：核心公開介面及值型別 | `include/abyss/simulation.hpp`（`Simulation`、`World`、`Agent`、資源、輸入、演化、進度與事件）；`execution.hpp`（`Backend`、`Execution`、`Phase`、`TickProfile`）；`vec2.hpp`、`ocean.hpp`、`geometry.hpp`、`boids.hpp`、`spatial_grid.hpp` 分別提供數學、海域、命中幾何、群游、候選索引。 |
| `abyss`：核心實作與內部介面 | `src/simulation.cpp` 管世界、步進、人口與命令；`steering.*` 的 `Steering`、`SteeringGrids` 和轉向函式供核心使用。`boids.cpp`、`ocean.cpp`、`geometry.cpp`、`combat.cpp`、`resources.cpp`、`evolution.cpp`、`progress.cpp`、`state.cpp` 各負責相應規則、狀態等價或摘要；`thread_pool.*` 與 `profiling.hpp` 提供 `ThreadPool`、`PhaseTimer`。 |
| `abyss`：桌面呈現介面 | `src/ui.*` 有 `Menu`、`UiAction`、`Demo`、`DemoScenario`、`Button`、`UiLayout` 與命中測試；`feedback.*` 有 `Cue`、`Feedback`、`CombatFeedback`；`renderer.*` 有 `ViewState`、`draw_frame`。桌面與核心共享 `abyss` 命名空間，實際相依由 CMake 與標頭決定。 |
| 匿名命名空間與全域入口 | `src/main.cpp` 的 `GameWindow`、`GameCanvas`、`start_run`、相機與鍵盤輔助函式只在該翻譯單元內可見；`main` 為全域入口。部分核心／桌面檔也用匿名命名空間封裝參數表、繪圖或幾何輔助函式（如 `CombatTraits`、`draw_fish`）。測試和 benchmark 各有獨立的全域 `main`；不共享桌面流程。 |

## 2. 專案執行流程圖：一個桌面畫格

```mermaid
flowchart TD
    Open["main：解析 CLI，建立 GameWindow／GameCanvas／Simulation"] --> Poll["每幀：讀焦點、滑鼠、鍵盤與關窗"]
    Poll -->|"關窗或退出"| Exit["結束，由解構函式釋放畫布及視窗"]
    Poll -->|"繼續"| Input["換算 960×600 邏輯座標，按共同 UiLayout 命中"]
    Input --> Menu{"本幀可步進？<br/>playing、有焦點、無 UI 動作"}
    Menu -->|"否"| Action["處理選單／失焦：開始、選卡、暫停、重開、Demo 換場；清空欠步"]
    Menu -->|"是"| Command["游向／Space 加速；選敵、覓食或集結"]
    Command --> Tick{"累加器滿一刻，且無演化／滅絕？"}
    Tick -->|"是，本幀最多八刻"| Step["step(input)；收集該刻已提交事件"]
    Step --> Tick
    Tick -->|"否或已達上限"| Frame["更新相機／分區提示，組合 ViewState"]
    Action --> Frame
    Frame --> Draw["draw_frame：世界、HUD、選單、事件提示"]
    Draw --> Poll
```

- **輸入與座標。** `viewport_for_window` 以 960×600 等比置中，留黑區不當成水域。視窗座標先反推邏輯畫布，再用顯示用的 `Camera2D` 反推世界座標。`layout`／`UiLayout::hovered` 讓按鈕命中與繪製用同一矩形；HUD、提示與按鈕不穿透到游向。滑鼠近距離鎖定世界目的地，遠距離巡游持續換算，176／144 邏輯像素的不同門檻提供遲滯（hysteresis）。指標離開水域時傳領頭當前位置作減速目標。
- **操作與狀態。** `main` 的 `current_menu` 依序判斷 `demo_picker`、`title`、`extinct`、`restart`、`paused`、`evolution` 或 `playing`；核心也自行拒絕在滅絕或待選演化時推進。左鍵由選單優先接收；水中點魚透過 `order_attack` 鎖定 ID，空水或 Forage 清除，Attack 先進入選敵。兩種集結合成同一輸入、優先撤回狩獵；失焦暫停並清除狩獵、集結、加速與欠步。只有 `--demo-mode` 開放 F2；`demo_scenarios` 共用於選單及直接旗標，選擇後 `load_scene` 用 `start_run` 替換整個 `Simulation` 並清空舊命令／提示／相機狀態，保留 seed 與 `Execution`。Esc 只關選單；重開回正常 seeded world。
- **步進與畫面。** `GetFrameTime()` 只在桌面進累加器，每幀最多補八次固定步進；長幀限縮其時間貢獻，暫停、選卡等不累積欠步。相機平滑追隨當前領頭，人口越多越拉遠並受海域與邊界限制。`CombatFeedback::record` 在每一個實際步進後讀 `last_*()`，避免一幀推進多刻時跳過中間事件。`draw_frame` 把可見海域、魚、食物與屍體畫到邏輯畫布，加入 HUD、選單、情境或事件提示後再等比呈現。`draw_fish` 以物種、朝向、體型和刻數／ID 決定鰭尾與紋路等，只讀狀態；渲染裁切不影響全世界步進。見 [`main.cpp`](../../src/main.cpp)、[`ui.cpp`](../../src/ui.cpp)、[`renderer.cpp`](../../src/renderer.cpp)。

## 3. 類別圖：實際型別、欄位及所有權

圖以資料流相關的實際欄位為主；`World`／`Agent`／`Food`／`Carcass`／`Progress`／`ViewState` 為 `struct`，沒有抽象基底或虛擬物種階層。`Simulation`、`SpatialGrid`、`ThreadPool`、`CombatFeedback` 為 `class`；連線區分成員所有權及只讀使用。

```mermaid
classDiagram
    direction LR
    class Simulation {
        -World world_
        -Execution execution_
        -vector~Agent~ next_agents_
        -vector~unsigned~ reservations_
        -AgentId leader_id_
        -AgentId attack_target_
        -EvolutionEffects colony_effects_
        -Progress progress_
        +step(input, profile) void
        +world() World
        +order_attack(target) bool
        +choose_upgrade(upgrade) bool
    }
    class World {
        +Vec2 size
        +vector~Agent~ agents
        +vector~Food~ food
        +bool replenish_npcs
        +vector~Carcass~ carcasses
    }
    class Agent {
        +AgentId id
        +Species species
        +ColonyId colony
        +Vec2 position
        +Vec2 velocity
        +Vec2 facing
        +float energy
        +float health
        +float body_size
        +Behavior behavior
        +AgentId bite_target
        +optional~FoodTarget~ food_target
    }
    class Food {
        +Vec2 position
        +uint32_t cooldown_ticks
        +uint64_t generation
    }
    class Carcass {
        +AgentId source
        +ColonyId colony
        +Vec2 position
        +float radius
        +float energy
        +uint32_t ticks_left
        +bool rewarded
    }
    class Progress {
        +unsigned milestones
        +uint32_t midnight_ticks
        +optional~Milestone~ latest
    }
    class SpatialGrid {
        -float cell_size_
        -size_t columns_
        -size_t rows_
        -vector~size_t~ offsets_
        -vector~size_t~ write_
        -vector~size_t~ indices_
        +configure(world, cell_size) void
        +rebuild(objects) void
        +query(center, radius, scratch) Candidates
    }
    class ThreadPool {
        -mutex caller_
        -mutex mutex_
        -condition_variable ready_
        -condition_variable complete_
        -Task task_
        -exception_ptr error_
        -size_t generation_
        -size_t count_
        -size_t active_
        -size_t remaining_
        -bool stopped_
        -vector~thread~ workers_
        +run(count, task) void
    }
    class CombatFeedback {
        -array cues_
        -size_t next_
        +record(simulation, previous_leader, previous_target) void
        +entries()
    }
    class ViewState {
        +Menu menu
        +optional~Zone~ notice
        +AgentId hover
        +bool demo
        +bool demo_mode
        +span~Feedback~ feedback
    }
    Simulation *-- World : world_
    Simulation *-- Agent : next_agents_
    Simulation *-- Progress : progress_
    Simulation *-- SpatialGrid : four grid members
    Simulation *-- ThreadPool : pool_ unique_ptr
    World *-- Agent : agents
    World *-- Food : food
    World *-- Carcass : carcasses
    SpatialGrid ..> World : indices only
    CombatFeedback ..> Simulation : reads committed events
    ViewState ..> CombatFeedback : borrows entries
```

| 重要成員 | 實際用法 |
|---|---|
| [`Simulation`](../../include/abyss/simulation.hpp#L268) 的 `world_.agents`／`next_agents_`、`next_id_`、`respawn_random_` | `std::vector<Agent>` 的結構陣列（array of structures, AoS）存放目前魚與下一刻魚，初始化按 ID 排序；中央移除死亡、以單調 ID 加入新生，保持排序以便二分查找。`world()` 回傳 `const World&`、`leader()`／`find_agent()` 回傳 `const Agent*`；重新步進或重開可能使索引、指標、檢視失效，畫面與命令跨刻以 ID 為準。雙緩衝只指魚陣列；食物與屍體於中央階段更新，不各保留一個 `World` 副本。 |
| `Agent`、`PlayerInput`、`FoodTarget`、`Execution` | `Agent` 另有繁殖、咬擊、恢復、受傷、撤退、分食等冷卻／刻數；`pose()` 取中心、朝向與體型，`alive()` 同時要求能量、HP 為正。`PlayerInput` 為 `target`（選用世界座標）、`boost`、`regroup`；狩獵由 `attack_target_` 另存，族群由 `colony` 與物種 `species` 分別識別。`FoodTarget` 的 `slot`、`generation` 共同識別同一份有效食物。`Execution` 設定 `backend`、`cell_size`、`workers`、`population_limit`；核心預設 `brute`、桌面預設 `grid`。 |
| `Simulation` 的暫存與輸出 | 四個索引是 `agents_grid_`、`food_grid_`、`carcass_grid_`、`moved_grid_`。`neighbors_`、`candidates_` 供中央查詢；`wild_indices_` 列野生魚原索引，`worker_scratch_` 內各含 `neighbors`、`candidates`、`profile`。`damage_`、`food_awards_`、`reservations_` 用於裁決；`bites_`、`plankton_`、`scavenges_`、`deaths_` 是中央產出的當刻事件。`pool_` 由 `std::unique_ptr` 獨佔；`Simulation` 可移動、不可複製，移動、重開或銷毀均在同步批次結束後。 |
| [桌面狀態](../../src/renderer.hpp#L11)與 [UI](../../src/ui.hpp#L21) | `GameWindow` 與 `GameCanvas` 用資源取得即初始化（resource acquisition is initialization, RAII）管理 raylib 資源，`GameCanvas::target` 為 `RenderTexture2D`；相機、目的地與旗標主要是 `main` 的區域變數。`UiLayout::buttons` 為 `demo_scenarios.size() + 1` 個 `Button` 的固定陣列，`count` 是有效項數，`Button::scene` 為選填的配置。`CombatFeedback::cues_` 有 24 項，以 `next_` 循環寫入；`ViewState::feedback` 實際為 `std::span<const Feedback>`，僅在本次繪圖使用。 |

## 4. 模擬刻（tick）：狀態與裁決的先後

```mermaid
flowchart TD
    Input["step(PlayerInput, TickProfile*)"] --> Guard{"有領頭且無待選演化？"}
    Guard -->|"否"| Return["直接返回，刻數不變"]
    Guard -->|"是"| Prep["整備狩獵／加速；next resize；計入有效的舊保留"]
    Prep --> Index["grid／parallel：建 current 魚、浮游槽、屍體三個索引"]
    Index --> Route{"後端是 parallel？"}
    Route -->|"否"| Serial["主執行緒按 ID 更新所有個體，寫 next"]
    Route -->|"是"| Colony["主執行緒按 ID 更新玩家族群，收集野生索引"]
    Colony --> Workers["工作池寫野生 next 槽，主執行緒等待"]
    Serial --> Combat["resolve_combat：對前後姿態做掃掠，整批扣 HP"]
    Workers --> Combat
    Combat --> Moved["grid／parallel：重建 moved_grid_，只索引 next 中心"]
    Moved --> Food["update_food：每槽選贏家，全部選完才成長、給 EP"]
    Food --> Carcass["update_carcasses：到期／依序分食與成長，再建立新屍體"]
    Carcass --> Pop["recover_health → update_population → replenish_population"]
    Pop --> Swap["交換魚陣列；接管、清失效命令、更新加速與刻數"]
    Swap --> Progress["update_progress；輸出可讀的提交狀態與本刻事件"]
```

1. **轉向與移動。** 領頭由 `player_steering` 算期望速度，非領頭由 `autonomous_steering` 根據 `current` 以優先分支決定有限狀態（finite state）意圖：先避敵，其次協作狩獵／低血量撤退或野生追擊，再考慮集結、遠距跟隨、覓食、近距跟隨／巡游。Boids 的分離、對齊、凝聚與巡航、近牆、水深偏好混合；逃生時提早返回，以免被其他力抵銷。步進先限加速度、更新再限速度，用新速度移動；扣基本代謝、深度壓力及適用的加速／追趕費用，並遞減冷卻。
2. **先算覓食意圖，再判誰實際吃到。** 玩家族群依 ID 先移除自己的有效舊保留再選擇，並為新浮游目標加回。`autonomous_steering` 以距離平方、舊目標折減與飢餓調整後的保留罰分評估浮游槽；同分留較早槽，屍體當且僅當評分嚴格更低才接替。保留無法排除其他魚接觸，也不預扣食物或保證進食。野生魚不讀寫保留，因而可用相同當前快照分段。
3. **咬擊及資源。** 先依食性、冷卻、能量和前後姿態判咬擊；按攻擊者 ID 累積對各受擊者的傷害，全部判完才扣 HP，允許互殺。浮游規則用移動後、未成長而且仍存活的身體接觸；各槽按最近中心、同距低 ID 選一隻，最後一次結算全部能量／成長／EP。槽同區重生時換 `generation`，重生當刻不可吃。既有屍體在浮游成長後才判接觸；逐具依容器順序、逐口按 `(能量, 距離平方, ID)` 排序規則選人，各次立刻改份額、體型與冷卻，採字典序比較而非整批預配。新合格屍體在既有屍體處理完才由死亡魚產生，下一刻才可吃。
4. **人口及發布。** 存活魚符合條件才回復 HP；先移除死亡，再由本刻存活的既有父母按 ID 嘗試繁殖，最後補充野生族群。新生魚不參與本刻早期階段。交換後依需要接管、清除失效狩獵、更新加速與刻數；`Progress` 才以正式狀態判定深海條件，達標後保留里程碑並可繼續遊玩。核心正常呼叫不從外部時鐘取種子或時間，亂數於初始化／中央再生及補充使用。

## 5. 均勻網格：寬階段與精確篩選

```mermaid
flowchart LR
    Config["configure：ceil 尺寸／格寬<br/>世界邊緣歸最後一格"]
    Build["rebuild：數量 → 前綴和 offsets_ → 散佈原索引"]
    Store["格 g 的索引範圍<br/>offsets_[g] 到 offsets_[g+1]，右端不含"]
    Query["query：中心 ± 向外取整的半徑<br/>換成保守矩形格範圍"]
    Pick{"候選來源"}
    Range["整表範圍：原索引 0 到 count-1<br/>免配置；brute 也用此型態"]
    Local["可直接讀的格或至多一筆：借用 span"]
    Sort["多格候選：寫入私有 scratch，依原索引排序<br/>全取時可走原表"]
    Exact["窄階段：精確距離、食性／同群或身體膠囊"]
    Config --> Build --> Store --> Query --> Pick
    Pick --> Range --> Exact
    Pick --> Local --> Exact
    Pick --> Sort --> Exact
```

[`SpatialGrid`](../../include/abyss/spatial_grid.hpp#L22) 以中心位置編碼列優先（row-major）格索引；不複製整個魚、食物或屍體，只保留原元素索引。`Candidates` 用 `std::span<const std::size_t>` 借用內部索引或傳入的 `scratch`，也可用空 span 加 `count` 表示原連續索引。查詢的矩形包含圓形可能落到的所有格，`std::nextafter` 向外留浮點邊界餘裕；回傳範圍不保證候選真的在圈內。`find_neighbors` 用半徑含端點與種別／族群過濾；威脅、獵物和覓食則有各自邊界及同分規則。排序保持 ID 或原槽走訪順序，避免換格後浮點累加順序改變。

`agents_grid_`、`food_grid_`、`carcass_grid_` 用目前中心做轉向候選；`moved_grid_` 在咬擊後按下一刻中心建立，用於兩類資源接觸，不用於咬擊。浮游成長和屍體分食可能在同刻增加體型，中心不變；搜尋半徑以最大物種體型 42 × `body_extent_fraction` 加上資源半徑與 0.5 單位餘裕，實際接觸再用當時的膠囊及資源大小。最靠邊的位置也合法；索引或查詢暫存的借用期只限該次資料未被重建／覆寫前。

若 `C` 為總格數、`N` 為索引元素數，單次非空重建 `O(C+N)`；一次查詢還有列範圍、候選收集與可能的 `O(k log k)` 排序，其中 `k` 是該次候選數。空或低密度區域可省去大量精確測試；固定世界人口集中時 `k` 可接近 `N`，全表路徑省排序但不省候選掃描。這項估算只解釋搜尋，不能直接當整刻複雜度或加速倍率。

## 6. 執行緒同步：野生魚批次的起點與終點

```mermaid
sequenceDiagram
    participant Main as 呼叫端／主執行緒
    participant Pool as ThreadPool::run
    participant Work as 持久 std::thread 工作者
    Main->>Main: 先配好 next、唯讀網格、軟保留和野生索引
    Main->>Pool: run(wild_indices_.size(), task)
    alt 空批次
        Pool-->>Main: 立即返回
    else 有野生魚
        Pool->>Pool: caller_ 序列化；mutex_ 下發布 task、active_、remaining_
        Pool->>Work: generation_ 加一；ready_.notify_all()
        Note over Pool: complete_.wait 釋放 mutex_ 並等待 remaining_ 等於零
        Work->>Work: 確認 generation_、依 worker ID 取連續切片
        Work->>Work: 放開 mutex_；讀 current／grid，寫自身 next 槽與 scratch
        Work->>Pool: 重新持鎖；保存例外（若有），最後一位通知 complete_
        Pool-->>Main: 等整批結束，清除 task_；若失敗則重拋
    end
    Note over Main: 成功返回才做咬擊、資源、人口與發布
```

[`ThreadPool`](../../src/thread_pool.cpp) 建構時啟動 1–64 條 `std::thread`，停止時通知並 `join`；建立途中失敗也會清理已啟動的執行緒。`caller_` 只序列化 `run` 呼叫，`mutex_` 與兩個條件變數（condition variables）保護批次發布和完成；每位工人自己的 `seen` 與 `generation_` 防止重跑。非空批次會喚醒工作池，只有 `min(count, workers_.size())` 位參與；切片長度至多相差一個工作，固定數量不等於固定時間。每位工人處理連續的 `wild_indices_` 範圍，它所寫的 `next_agents_` 原陣列槽互不重疊，期間不擴張共用容器。工作池存活期內不每刻建立執行緒；同步邊界由條件變數與計數實作，無 `std::barrier` 物件。

每位工作者的 `TickProfile` 只在開啟診斷時累計；主執行緒返回後才彙整，診斷時間可互相重疊。工作者不生成互動事件，不持有跨刻引用，不使用共用可變亂數。主執行緒在工作者返回後才開始跨魚裁決。測試確認工作池在回傳例外後可接下一批；`Simulation::step` 並未承諾在拋例外時將準備階段的控制欄位回滾。同步、中央階段、候選密度與工作量不均都可能限制加速；同機實測範圍見[歷史效能實驗](../PERFORMANCE.md)。

## 7. 關鍵函式導讀

| 函式／原始碼 | 輸入與結果 | 演算法、整合點與 C++ 取捨 |
|---|---|---|
| `main`、`viewport_for_window`、`follow_player`、`start_run`（[`main.cpp`](../../src/main.cpp)） | CLI、作業系統輸入、幀時間與提交狀態 → 執行設定、命令、`PlayerInput`、相機及畫布。`start_run` 回傳 `Simulation` 值。 | 主迴圈先攔截 UI，再把游標反算成世界目的地；固定步進與變動幀率分離。RAII 清理視窗與繪圖紋理，重開移動指派新的 `Simulation`，核心不依賴桌面或牆鐘。 |
| `load_scene`（[`main.cpp`](../../src/main.cpp#L336) 的區域 lambda） | `Demo` 場景 → 新世界、相機、暫停狀態及空回饋。 | 移動指派取代舊 `Simulation` 並析構原工作池。用相同 `Execution` 重建，清除跨世界 ID、時間累加與情境提示；測試入口、工作負載和核心 API 不接收快捷鍵。 |
| `layout`、`UiLayout::hovered`、`pick_fish`（[`ui.cpp`](../../src/ui.cpp#L7)） | 選單、模擬及標記 → `UiLayout`；邏輯滑鼠＋相機＋世界 → `AgentId`，`0` 表示未命中。 | `std::array` 容納固定上限的按鈕；選魚將 4 邏輯像素除縮放換成世界容差，加上身體膠囊後按最近中心及低 ID 選擇。UI 目前走全掃描，與核心後端的結果及計時分開。 |
| `draw_frame`、`draw_fish`（[`renderer.cpp`](../../src/renderer.cpp#L398)）及 `CombatFeedback::record`（[`feedback.cpp`](../../src/feedback.cpp#L23)） | `const Simulation&`、`Camera2D`、`ViewState`、畫布／視區 → 畫面；前一刻領頭及獵物 ID 加提交事件 → 固定陣列中的提示。 | 使用同一 `fish_geometry` 繪製身體，尾鰭與水景按位置、速度、ID 與刻數造型；畫面裁切可見物件。`record` 消費每刻資料，同類同目標在短窗合併；繪圖以優先序最多畫六則提示。`const`／`span` 不複製世界、也不讓畫面變成規則來源。 |
| `seeded_world`、兩個 `Simulation` 建構子（[`simulation.cpp`](../../src/simulation.cpp#L84)） | 正式 seed 或傳入 `World`、`Execution` → 初始可運作的模擬；非法設定或資料拋 `std::invalid_argument`。 | 固定世界、用 `std::mt19937` 建正式生態，也允許注入測試世界；驗證尺寸、ID、有限數、體型與資源，對魚和初始屍體排序後預留空間。存值、`std::vector` 與 `reserve` 讓所有權及查找順序明確，避免以裸指標長期追蹤實體。 |
| `Simulation::step`（[`simulation.cpp`](../../src/simulation.cpp#L440)） | `const PlayerInput&`、選用 `TickProfile*` → 就地提交一刻與事件，或因演化／滅絕直接返回。 | `std::optional<Vec2>` 的重載委派給同一實作。當前魚唯讀，更新寫下一刻魚；兩陣列 `swap` 供重用，網格和工作池走相同裁決鏈。`profile == nullptr` 時診斷不讀時鐘。 |
| `player_steering`、`autonomous_steering`、`approach_prey`（[`steering.cpp`](../../src/steering.cpp#L24)） | 領頭與世界目的地／當前世界、魚、領頭、命令、`SteeringGrids`、保留及查詢暫存 → `Vec2` 加速度或 `Steering` 值。 | 領頭以死區／減速區設目標速度；自主魚按優先分支回傳行為、追咬 ID、朝向、覓食意圖與追趕量。協作咬擊以 ID 奇偶分側、估計獵物位移和咬後側移，移動意圖不保證命中。傳 `const` 參考、保留 `span` 及可重用 `vector`，避免每次拷貝整個世界。 |
| `find_neighbors`、`find_neighbors_brute_force`、`boids_forces`（[`boids.cpp`](../../src/boids.cpp#L7)） | 魚 `span`、個體、半徑、候選／鄰居 → 同序鄰居索引及 `BoidsForces`。 | 同種同族才加入，排除自己；分離根據近距加權，重疊用 ID 給相反方向。平均速度差是對齊、平均相對位置是凝聚。平方距離用 `double`，原索引順序決定浮點累加次序；暴力版共用窄階段。 |
| `SpatialGrid::configure`／`rebuild`／`query`、`candidates`（[`spatial_grid.hpp`](../../include/abyss/spatial_grid.hpp#L22)） | 世界／格寬、含 `position` 的向量、查詢圓＋暫存 → 索引或候選視圖。 | 模板 `rebuild` 同時服務魚、浮游槽與屍體；前綴和、連續索引省去逐格容器，多格排序多一筆成本以換原順序；未提供格網的 `candidates` 回傳隱含全表索引。 |
| `fish_geometry`、`mouth_overlaps`、`mouth_contact`（[`geometry.cpp`](../../src/geometry.cpp#L56)） | `Pose` → `FishGeometry`；攻守靜態或前後姿態 → 是否接觸。 | 投影算點到線段距離，再以嘴半徑＋膠囊半徑判定。移動使用相對中心軌跡；無旋轉一段，有旋轉取最短角差沿八段嘴部弦線，以各段中點的獵物方向近似，最後補測原始端點。集中共用幾何，保留擦邊近似誤差；不是實體推擠或完整連續碰撞引擎。 |
| `Simulation::order_attack`／`can_order_attack`（[`simulation.cpp`](../../src/simulation.cpp#L651)）、`hunt_status`／`resolve_combat`（[`combat.cpp`](../../src/combat.cpp#L55)） | 獵物 ID／提交或前後個體 → 接受命令、`BiteStatus` 或 `BiteEvent` 與扣血。 | 有效命令須是可攻擊的活魚，且距領頭最多 720。HUD `hunt_status` 只查當前嘴圈，不預測下一刻掃掠。中央以有序 `vector` 二分找每位攻擊者的唯一目標；有效命中才扣自身能量、設冷卻與記錄事件，`damage_` 累加後整批扣 HP。 |
| `World::valid_food_target`、`Simulation::update_food`（[`resources.cpp`](../../src/resources.cpp#L9)、[`simulation.cpp`](../../src/simulation.cpp#L292)） | 食物槽、移動後活魚、資源索引與亂數 → 合法目標、槽的攝食／再生、魚的能量體型與 `PlanktonEvent`。 | 查槽與世代防舊引用誤用；每個活躍槽挑最近的合格接觸者，精確同距保留較低 ID。`food_awards_` 按魚原索引暫存所有獎勵，再一次套用，維持「成長不擴大同刻浮游攝食範圍」。 |
| `scavenge_status`、`Simulation::update_carcasses`（[`resources.cpp`](../../src/resources.cpp#L17)） | 魚、屍體及下一刻狀態 → 取食狀態、有限資源分配、`ScavengeEvent`、新屍體。 | `std::tuple` 直接做能量／距離平方／ID 的字典序比較，每口至多 14 能量並重查有效取食者；同時更新個體狀態可改後續裁決。重掃有成本但明確保留順序；合格野生死亡的 `source` 保證一具對一 ID，玩家死亡與純飢餓不產屍體。 |
| `recover_health`、`update_population`／`replenish_population`、`update_leader`（[`combat.cpp`](../../src/combat.cpp#L107)、[`simulation.cpp`](../../src/simulation.cpp#L356)） | 資源結算後的魚與世界、亂數、ID、開關 → 回血、死亡事件、出生／補充、接任或滅絕。 | 日照低速有回血優勢且仍需能量；`std::erase_if` 淘汰，父母在本批原有範圍按 ID 檢查，最後才補充野生。接任者從排序後的世界取最低同族 ID；ID 不回收，刻內複用儲存位置不意謂同一魚。 |
| `evolution_options`、`choose_upgrade`、`effects_for`、`update_progress`（[`evolution.cpp`](../../src/evolution.cpp#L29)、[`progress.cpp`](../../src/progress.cpp#L30)） | EP、輪次、指定 `Upgrade`、族群及提交世界 → 選項 view、升級是否接受、共享效果、里程碑與連續刻數。 | 固定 `std::array` 提供兩輪，`std::span` 借用選項；共享效果按族群返回，不逐魚複製。以 `Progress` 位元標記記錄一次性里程碑，深海資格失去即歸零，勝利後凍結該里程碑而不停止遊戲。 |
| `ThreadPool::run`／`work`（[`thread_pool.cpp`](../../src/thread_pool.cpp#L30)） | `count` 與 `Task(worker, begin, end)` → 同步完成批次或重拋工作者例外。 | `std::function` 傳遞各後端呼叫端的捕捉，`std::mutex`／`std::condition_variable` 管理發佈和等待；執行工作時不持全域鎖。空批次立即返回；固定切片的簡潔成本是無動態負載平衡。 |
| `Simulation::same_state`、`digest`（[`state.cpp`](../../src/state.cpp#L34)） | 兩個模擬／一個模擬 → 精確值等價或可記錄的 64 位摘要。 | `same_state` 比對世界、人口上限、控制、事件、亂數及進度；略過後端種類及可重建暫存，能讓 V1／V2 同執行檔對照 V0。`digest` 供跨試次的快速檢查，不替代逐刻值比對。`-ffp-contract=off` 為 GCC／Clang／AppleClang 固定分開捨入，不能據此宣稱不同平台逐位元確定性。 |

作者自查可沿三條路徑閱讀：從 `main` 的滑鼠座標反推追到 `step` 的加速度；從 `food_target` 追到 `reservations_` 再比較 `update_food` 的勝者；從 `pool_->run` 返回追到 `resolve_combat`、`last_bites()` 與 `CombatFeedback::record`。這三條分別解釋輸入、意圖與裁決的責任邊界。
