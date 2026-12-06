# 正確性、數值重現與限制

> **歷史快照（Phase 6 改版前原型）：** 內容不代表目前的遊戲，見 [交付資料說明](README.md)。

候選版的實跑結果與旗標見 [候選版驗證](RELEASE_CANDIDATE.md)。核心 37 項 CTest 的分組與驗證邊界：

| 入口或測試 | 可主張的結果 |
|---|---|
| `ctest --preset headless-debug -L '^functional$'` | 27 項涵蓋控制、群游、攝食競爭、生命週期、演化、深海資格、命中、分食及失效命令。`long_running_world` 用固定種子持續更新並查個體／資源不變量。 |
| `ctest --preset headless-debug -L '^replay$'` | 同一執行檔、世界種子及指令下的逐刻重播。`same_state()` 比較實際欄位與序列；digest 用於歸納核對，不是雜湊相同就接受功能。 |
| `ctest --preset headless-release -L '^optimization$'` | 三項測 Grid 候選、循序與平行逐刻等價及工作池。測試包含跨格、不同分布與 1／2／4／8 工作者；工作池也驗空批次、少於執行緒的工作、例外回傳後續跑。 |
| `ctest --preset headless-release -L '^playthrough$' -V` | 正式開局兩條路徑，各跑 Brute、Grid、Parallel，最佳化後端在公開操作與每刻對照同一執行檔的 Brute；要求成長、兩輪演化、真實狩獵／分食、720 刻深海資格和達成後存活 120 刻。Linux Release `20261130 / X=2100` 第 2,794 刻、`73 / X=1550` 第 2,310 刻勝利。 |
| ASan／UBSan；獨立 TSan | 位址／未定義行為消毒器（AddressSanitizer／UndefinedBehaviorSanitizer）包含洩漏檢查；執行緒消毒器（ThreadSanitizer）重跑 `optimization`。只對實際運行的路徑提供證據，不是無競態或無缺陷的形式化證明。 |
| Linux / macOS CI 與實際視窗 | Linux hosted CI 跑無圖形；macOS hosted CI 建原生 arm64 桌面執行檔並跑核心，但不開視窗。Linux Xvfb 真實鍵鼠驗證與原生 Retina／全螢幕手感須各自記錄。 |

## 研究案例一：FMA 改變兩條原生 Mac 生存路線

1. **問題。** Phase 3.1 作者的 Mac 在原種子兩條路線均完成早期繁殖、狩獵、分食與演化，進午夜帶後於第 5,475／6,973 刻滅絕。Linux 通關。文字事件的首次分岔不是浮點的首次分岔。
2. **控制變因。** 在 x86_64 Clang／`-O0` 只換 libc++／libstdc++，比較兩種子各 2,048 次抽樣與初始／再生座標，兩組通關且抽樣相同。對同 AArch64 Linux、Clang 18.1.3、QEMU 8.2 目標，各固定函式庫與最佳化等級，只切換 `-ffp-contract=on/off`：`on` 重現兩個滅絕刻，`off` 於 2,485／2,283 刻勝利。相同整數亂數輸出，浮點轉座標卻不同：例食物第 11 槽的 X 為 `0x1.72ec28p+9` 對 `0x1.72ec2ap+9`。
3. **修正。** CMake 對 GCC／Clang／AppleClang 的 `abyss_core` 及呼叫端使用 `-ffp-contract=off`，把乘法、加法各自捨入，保留亂數引擎、路線、勝利條件。用 `seeded_sampling` 鎖定浮點座標哨點，原始兩條通關路線繼續驗證。
4. **重現與界線。** [Phase 4A 的原版／修正版命令、交叉工具鏈和紀錄](../PHASE_4A.md#隔離實驗融合乘加fma)列出如何只改一個旗標。抑制 FMA 並未統一不同平台的函式庫分布、三角函式與所有浮點細節，不能主張跨平台位元級確定性（bitwise determinism）。QEMU 結果不當成原生效能；Phase 4A 的刻數也不是 Phase 6 的基準。

## 研究案例二：旋轉掃掠在刻末漏判

在 `bite_geometry` 中，獵物最後姿態確實與嘴圓重疊，但原版用各子段中點近似獵物朝向，可能漏掉刻末接觸。Phase 5.1 在旋轉路徑補查兩端實際姿態，不擴大半徑；`ctest --preset headless-release -R '^(bite_geometry|interaction_feedback)$' -V` 重跑幾何與畫面狀態共用規則。細節見 [Phase 5.1 負向重現及修正](../PHASE_5_1.md#51a盤點與實際修正)。旋轉區間內仍是八段近似，不聲稱精確連續碰撞。團隊咬擊批次與有限屍體的競爭，另由 `cooperative_combat`、`shared_resources` 驗證。

## 技術和交付限制

- 模型為遊戲化非科學生態；世界固定有限，沒有多人連線。人口、掠食與採食平衡仍可校準。
- 高密度網格候選接近全掃描時仍會退化；平行化負擔含同步、循序的玩家軟保留與中央裁決。見 [效能](PERFORMANCE.md) 的退化案例。
- 目前無音訊；戰鬥手感、介面與美術的後續調整仍開放。作者最新 Apple Silicon 原生 37 項、Retina、全螢幕與試玩，以及正式錄影均須另行人工驗收。
- [引用與 AI 協助](../REFERENCES.md) 區分專案程式、演算法來源、依賴及作者實績。
