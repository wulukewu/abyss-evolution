# 期末 Demo 腳本（3 分鐘，其中實際遊玩 2 分鐘）

課程要求（L10 p.6）：5 分鐘報告後接 3 分鐘 demo，其中要實際玩 2 分鐘並錄影，還要提供能加速測試的後門鍵。本腳本依目前的遊戲（main `39d47fd` 之後）撰寫，取代已過時的 `docs/delivery/DEMO.md`。

## 事前準備

1. 依 README 建置 Release：`cmake --preset desktop-release`、`cmake --build --preset desktop-release --parallel 4`。
2. 試跑一次：`./build/desktop-release/abyss --demo-mode`。確認：
   - 畫面底部中央有 DEMO 標籤與按鍵列，右上有開發者面板（後端、工作者數、生物數、FPS、每刻耗時）。
   - 有聲音；如果現場不能放聲音，加 `--no-audio`。
3. 錄影：用 macOS 內建的 Shift-Cmd-5 錄整個螢幕或視窗。先錄一次完整的 3 分鐘，現場出問題時可以改播錄影。

## 操作一覽

| 輸入 | 作用 |
|---|---|
| 滑鼠 | 魚群跟著游標移動 |
| 左鍵或 Space | 衝刺（耗體力；Frenzy 期間免費） |
| 右鍵或 Tab | 散開隊形 |
| F2，再按 1 到 6 | 選示範場景：1 Opening、2 Twilight swarm、3 About to evolve、4 Leviathan battle、5 Extinction、6 Status effects |
| F4 | 即時切換後端：brute、grid、parallel |
| F5 | 補滿成長條，立刻升一級（不暫停），下方出現食物鏈更新橫幅 |
| F6 | 加最多 5 隻魚（受目前等級的魚群上限限制） |
| F7 | 跳到下一個深度帶 |
| F | 切換全螢幕 |
| H / M | 顯示碰撞範圍 / 靜音 |
| Q | 結束遊戲；對局進行中會先跳確認框（再按 Q 或 Enter 離開，Esc 返回） |

後門鍵只在 `--demo-mode` 下有效，不影響正式開局與 benchmark。

## 時間分配

| 時間 | 動作 | 要說的重點 |
|---|---|---|
| 0:00-0:30 | F2 → 1 Opening。帶魚群吃浮游生物和小魚，示範衝刺。 | 玩家操控整群魚。綠色光邊表示可吞食，金色表示可以圍攻，紅色表示要逃。 |
| 0:30-1:00 | F2 → 2 Twilight swarm。躲開梭魚的衝刺預警虛線，再回頭圍攻。 | 掠食者先蓄力、畫出預警線再衝刺；連續進食會觸發 Frenzy。 |
| 1:00-1:20 | 按 F5：立刻升級，下方橫幅顯示食物鏈變化；按 Esc 看暫停頁的 Food chain 三列，再按 Esc 繼續。 | 升級不暫停，特質固定自動套用；體型變大後，原本紅色的物種變金色、金色變綠色。 |
| 1:20-2:00 | F2 → 4 Leviathan battle。閃過衝刺，在它恢復時反擊。 | 最終目標是吃掉深淵裡的巨獸。 |
| 2:00-2:40 | 留在同一場景，看右上面板，按 F4 依序切換 brute、grid、parallel。 | 三個後端結果完全相同，只有每刻耗時不同。注意：簡報上的數字來自 8 vCPU 的 VM，不是這台筆電。 |
| 2:40-3:00 | F2 → 5 Extinction（選做）。 | 全部魚死亡會進入 Game Over，按 R 重新開始。 |

## 備援

- 現場程式無法啟動或畫面異常：改播事先錄好的影片。
- 時間不夠：省略 Extinction，F4 的後端切換一定要保留，它直接對應報告的效能章節。
- 被問到效能數字：VM 上的正式世界每刻耗時為 brute 46.1 ms、grid 8.33 ms、grid 加 8 個工作者 2.91 ms。生物數少的時候 grid 和多執行緒反而比較慢（見簡報第 7 頁註腳）。
