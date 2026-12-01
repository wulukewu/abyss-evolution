# Phase 5.1：讓玩家讀得懂戰鬥與進食

基底 `984aa3e100f4901789f3462e857a05e4bbb2c40c`，延續 Draft PR #5。作者試玩評為操作與相機、族群、成長、探索各 4/5；狩獵／分食和美術各 3/5，介面 2/5。這輪聚焦於「何時會吃、何時會被吃」。

## 5.1A：盤點與實際修正

用原版 raylib 視窗重跑 `grow`、`combat`、`orders`；原版確有多成員咬擊和分食，並非觸碰必然無效。施咬提示只顯示冷卻、低能量或方向，沒有揭露魚的食性、目前追擊對象或屍體的取食限制。原方向亮線超過真正嘴圈，不應當作命中位置。

| 對象 | 實際裁決 |
|---|---|
| 浮游食物 | 活魚身體接觸即可競爭；較近者優先，同距低 ID 優先。不需指令、不用嘴圈、沒有屍體冷卻。接近滿能量仍能獲得體型，但不會超過能量上限。 |
| 活魚 | 必須有攻擊目標、真正嘴圈接觸對方身體、冷卻已結束，並有超過咬擊成本的能量。同族與食性決定能否攻擊；群游魚不咬、獵魚及頂級掠食者可咬玩家，但有此能力不意味已開始追擊。 |
| 屍體 | 戰鬥造成的合格屍體下一刻可吃。身體接觸、非同族、未到期、仍有資源、能量低於 96、分食冷卻歸零；較缺能者先分，接著按距離和 ID。近期取食的同伴可先等待；資源最多分到總量用盡。飢餓與玩家成員死亡不會產生可食資源。 |

**已確認的碰撞錯誤：** 原旋轉掃掠把每段獵物朝向取中點，在最後一小段可漏掉精確末刻接觸。新測例在原版 `bite_geometry` 重現失敗；補查兩端真正姿態後通過，沒有放大範圍。核心集中回傳狩獵／分食狀態，以及實際食物、咬擊、分食和死亡事件。新增 `interaction_feedback` 覆蓋狀態和實際裁決一致；本階段 Release 37/37。

## 5.1B：情境提示與命令

- HUD 保留領頭血量／能量、族群平均能量、演化、深度與目標。獵物血量與咬擊狀態跟著獵物；實際嘴圈以顏色區分接近、對準、恢復與能量不足。游標停在浮游生物或屍體上時，提示實際取食方式與剩餘份額。紅色小箭頭標的是正在追擊己方的掠食者；單純有食性的魚只在指向時說明。
- 可直接點魚；也可按 **Attack** 再選魚、按 **Forage** 清除狩獵，或點 **Regroup** 開關持續集結。從水域按住右鍵有優先權，滑過 HUD 仍有效，放開後回到點擊選定的集結或覓食。開始集結就撤銷狩獵，沒有自動復原舊目標。失焦清除命令，滑鼠仍使用相同邏輯畫布。740×540 的命令／暫停、原滑鼠狩獵／撤回與正常開局均已重跑。
- X11 原本的全螢幕模式曾保留視窗邏輯尺寸，造成畫面放大後點擊偏移；主選單改為 raylib 的無邊框全螢幕，沿用視窗縮放回呼。已測 960×600 視窗和 1200×800 全螢幕之間往返、全螢幕開始遊戲及暫停／繼續。原生 macOS Retina 比例待驗。

## 5.1C／D：命中、進食與死亡

桌面於每個模擬步進後讀取已提交的咬擊、浮游攝食、屍體分食與死亡事件。咬擊顯示扣血；被攻擊的己方魚有傷害提示，領頭面板也會短暫提示領頭或隊友受擊。浮游攝食提示按實際增加的能量顯示；屍體每格代表最多一口（14 能量），分食顯示實際增加量。死亡分受傷與飢餓，有接管時會標出新領頭。`F` 保留給幾何檢視。

同一對象短時間內的同類事件會合併；較晚的新事件更新同一標籤。畫面最多顯示六個事件標籤，依接管、死亡、受擊、攝食等優先排位，避開其他標籤與情境提示。事件的所有權與有效狀態由核心裁決，畫面只累計與呈現；渲染幀不重新觸發。這輪不加選用音效。

## 5.1E：驗證

| 驗證 | 結果 |
|---|---|
| Linux x86_64，Ubuntu 24.04／GCC 13.3，Debug／Release／桌面 Debug | 各 37/37；保留 Phase 5 的 36 項並新增 `interaction_feedback` |
| 位址與未定義行為消毒器（ASan／UBSan），含 leak detection | 37/37 |
| 執行緒消毒器（TSan），獨立 `optimization` 套件 | 3/3：網格、等價與工作池 |
| 兩條正式開局在三後端 | 各三次通關；Release 種子 `20261130 / X=2100` 第 2,794 刻達標，`73 / X=1550` 第 2,310 刻達標，兩者均再存活 120 刻。每條路線的 Grid、Parallel 均逐刻與 Brute 對照 |
| Linux 桌面操作 | 17 組通過：使用 Linux raylib 視窗、Xvfb（X11）與實際滑鼠鍵盤事件；見下列情境 |
| GitHub Actions | [Draft PR #5 Checks](https://github.com/wulukewu/abyss-evolution/pull/5/checks) 包含 Linux 無圖形、macOS arm64 桌面建置與核心測試 |
| 原生 Mac 操作 | **PENDING**：Retina、全螢幕切回、手感與作者驗收，依 [README](../README.md#apple-silicon-macos原生建置與試玩) 重跑 |

Linux 重跑配置及精確旗標見 [DEVELOPMENT](DEVELOPMENT.md#linux-無圖形消毒器sanitizers)。一般建置對 `headless-debug`、`headless-release`、`desktop-debug` 分別執行 `cmake --preset <preset>`、`cmake --build --preset <preset> --parallel 4`、`ctest --preset <preset> --no-tests=error --output-on-failure`。通關詳細輸出：`ctest --preset headless-release --no-tests=error -V -L '^playthrough$'`。

[桌面測試重現指令](DEVELOPMENT.md#linux-真實滑鼠驗證)使用真實滑鼠，另以 `normal --backend=brute --seed=73` 和 `normal --backend=parallel --workers=4` 重跑正式開局；以 Xvfb `-dpi 192` 再跑 `commands`。X11 的 192 DPI 不代表 Retina 的 2× framebuffer。正式世界實跑開局、成長與三帶探索；完整正式通關是無圖形測試，桌面完整勝利及戰鬥邊界使用明示演示。

### 實際畫面與紀錄

| 情境 | 實際畫面 |
|---|---|
| 正式開局游過浮游食物 | [Plankton +energy](evidence/phase-5.1/normal-feeding.png) |
| 單魚靠近群游、未下令不咬；低能量下令仍不可咬 | [群游食性](evidence/phase-5.1/school-hover.png) · [能量不足](evidence/phase-5.1/school-low-energy.png) |
| 下令但尚未接觸、有效命中、重疊仍冷卻 | [Phase 5 舊畫面](evidence/phase-5.1/before-combat-hunt.png) · [接近](evidence/phase-5.1/combat-hunt.png) · [命中後冷卻](evidence/phase-5.1/school-cooldown.png) |
| 掠食者主動追擊；受傷死亡與接管、飢餓死亡 | [追咬](evidence/phase-5.1/danger-pursuit.png) · [受傷與接管](evidence/phase-5.1/danger-succession.png) · [飢餓結局](evidence/phase-5.1/game-over.png) |
| 合作擊殺、隊友受擊、有限分食 | [合作咬擊](evidence/phase-5.1/combat-bites.png) · [份額與消化](evidence/phase-5.1/combat-feeding.png) · [即時錄影 MP4](evidence/phase-5.1/combat.mp4) |
| 選擇、撤銷、集結、縮放後按鈕 | [縮小視窗選敵](evidence/phase-5.1/picking.png) · [全螢幕暫停](evidence/phase-5.1/fullscreen-pause.png) |

[桌面事件摘錄、各組通過紀錄與正式路線結果](evidence/phase-5.1/events.txt)。碰撞區間內仍用分段近似；游向與時機仍由玩家控制。沒有新增效能主張；[Phase 4 歷史實驗](PERFORMANCE.md)沿用原提交與資料。
