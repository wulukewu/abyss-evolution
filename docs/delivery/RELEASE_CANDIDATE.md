# 6A：候選版建置與驗收

> **歷史快照（Phase 6 改版前原型）：** 內容不代表目前的遊戲，見 [交付資料說明](README.md)。

## 建置與離線交付

使用所審查 Draft PR 的提交，從乾淨工作目錄執行。第一次設定桌面組態需要取得 CMake 固定的 raylib 原始碼；安裝工具、取得來源與執行遊戲是三件不同的事。

| 平台 | 建置工具與執行需求 |
|---|---|
| Apple Silicon macOS | 原生 arm64 終端機，`xcode-select --install` 安裝 AppleClang，`brew install cmake ninja` 補工具。桌面遊戲需要登入圖形工作階段。 |
| Ubuntu 22.04／24.04 | `sudo apt install build-essential cmake ninja-build git libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev`。執行需相容的 C++ 系統函式庫與 X11/OpenGL；Ubuntu 24.04 的執行檔不保證能跨版本搬到其他發行版。 |

```sh
git rev-parse HEAD
cmake --preset desktop-release
cmake --build --preset desktop-release --parallel 4
ctest --preset desktop-release --no-tests=error --output-on-failure
./build/desktop-release/abyss --help
./build/desktop-release/abyss --demo-mode
```

其他組態：`headless-debug`、`headless-release`、`desktop-debug` 都以同名 configure／build／test preset 即可。無圖形組態不下載 raylib；Desktop Release 保留 37 項核心測試。使用已驗證的 raylib 來源快取離線重建桌面組態時，可額外傳 `-DFETCHCONTENT_SOURCE_DIR_RAYLIB=<解開的固定版本來源目錄>`；此覆寫會繞過 FetchContent 的首次下載驗雜湊，請只用先前已校驗的同一來源。

**發行方式：同平台直接執行 `abyss`。** 預設靜態連結 raylib，魚、背景、UI 都由程式產生或由 raylib 內建提供，不必隨遊戲拷貝資產目錄。純終端的候選版指令比 `.app` 容易傳入 Demo 及後端旗標；`.app` 的圖示、簽署、Gatekeeper、公證與跨機搬移這次未實作或驗證。原生 Mac 按下列方式核對架構及連結（desktop-release preset 現為 universal2：`x86_64;arm64`、最低 macOS 11；若你在特定架構重建，`lipo -thin` 後的切片可個別核對）：

```sh
test "$(uname -m)" = arm64
lipo -info build/desktop-release/abyss | grep -F 'x86_64 arm64'
otool -L build/desktop-release/abyss
```

離線排練：先準備同一部電腦的 Release 執行檔，再複製到沒有原始碼／素材的本機資料夾，**此時**關閉網路，從該目錄啟動。裝置的視窗／顯示環境仍須可用。Ubuntu 可用 `ldd` 檢查系統連結。

```sh
stage=$(mktemp -d)
install -m 755 build/desktop-release/abyss "$stage/abyss"
(cd "$stage" && ./abyss --demo-mode --backend=grid)
```

## 候選版驗證紀錄

Linux 使用 Ubuntu 24.04 x86_64 容器、GCC 13.3、CMake 3.28.3、Ninja 1.11.1；容器用 `--network none`、桌面重用固定版本 raylib 來源。見[實際輸出摘錄](evidence/validation.txt)。完整正式通關為無圖形測試；以 [正確性摘要](CORRECTNESS.md) 區分可證明的範圍。

| 驗證 | 命令或結果 |
|---|---|
| Headless Debug／Release、Desktop Debug／Release | 各 37/37。用上述四個 preset 的 configure／build／CTest；容器另依組態指定 `-B`。 |
| ASan／UBSan 與 TSan | 37/37（含 leak detection）；另建 TSan `-L '^optimization$'` 3/3。旗標及重跑命令見 [開發流程](../DEVELOPMENT.md#linux-無圖形消毒器sanitizers)。 |
| Linux 窗口 | `tests/linux_gui.sh`：Release 下 15 種模式，Brute／Parallel 再跑新模式各一次；Debug 在 X11 192 DPI 跑 `commands`。Xvfb 1200×800，真實 X11 滑鼠鍵盤。不是 Retina 測試。 |
| 離線執行、長時間及釋放 | 124 秒，空目錄中的單一 Release 執行檔、不掛載原始碼、無網路。八次以同一視窗重建正常世界，保留四個背景工作者；每輪 903–920 刻，程序取樣均 23 條執行緒（含圖形等執行緒），RSS 約 127,476–127,632 KiB。正常退出碼 0，畫布及視窗皆正常釋放。這是失控資源增長的抽查；核心另測單一世界連續 3,600 刻。 |
| Hosted CI | 查看 [Phase 6 分支工作流程](https://github.com/wulukewu/abyss-evolution/actions/workflows/build.yml?query=branch%3Afeature%2Fphase-6-delivery) 對應候選 SHA。macOS job 編譯原生 arm64 Release、核對連結並跑核心，不啟動畫面。 |

GUI 重跑：先裝 `xvfb xauth xdotool x11-apps x11-utils`，在儲存庫根目錄：

```sh
out=$(mktemp -d)
for case in normal grow explore resize fullscreen midnight extinction combat school school-bite danger orders commands quick demo-mode; do
  xvfb-run -a -s '-screen 0 1200x800x24 -noreset' \
    bash tests/linux_gui.sh "$PWD/build/desktop-release/abyss" "$out/$case" "$case" || exit $?
done
xvfb-run -a -s '-screen 0 1200x800x24 -noreset' \
  bash tests/linux_gui.sh "$PWD/build/desktop-release/abyss" "$out/demo-parallel" demo-mode --backend=parallel --workers=4
```

另以 `--backend=brute --seed=73` 重跑 `demo-mode`，以 `-dpi 192` 的 Xvfb 與 `desktop-debug/abyss` 重跑 `commands`；Linux trace 由腳本存於 `out`。

## 作者原生 Mac 人工驗收：PENDING

以下項目請在作者自己的設備完成；記錄 SHA、`sw_vers`、`uname -m`、`c++ --version`、CTest 最後一行、視窗／顯示模式與任何異常。以前版本或 CI 不代填這張清單。

- [ ] 同一候選 SHA 的 Desktop Release／原生 arm64，37/37 CTest，並用 `file`／`otool -L` 核對。
- [ ] 複製執行檔到只有一個檔案的資料夾，斷網後啟動。以 **Q** 及原生關窗各正常退出；重開確認回到單魚、零 EP。
- [ ] Retina 與接投影機時的視窗縮放、留黑區、全螢幕來回、實際按鈕／魚的滑鼠命中。
- [ ] 無 Demo 旗標時 **F2** 不開選單；啟用後能用鍵盤和滑鼠切換；取消保持原刻與狀態。重開不復原舊攻擊、集結或事件提示。
- [ ] 試 Brute／Grid／Parallel，按 **F3** 看後端及工作者；按 **F** 核對幾何，關掉後能正常試玩。切出視窗確認暫停及狩獵清除。
- [ ] 正常攝食／成長、演化、追擊／分食、三層海域；`midnight` 真倒數 12 秒、`danger` 領頭接管、`extinction` 回正常世界。
- [ ] 在同一裝置按[展示腳本](DEMO.md)完整排練與錄影，確認影片可離線播放、尺寸清楚且時長符合課程。
