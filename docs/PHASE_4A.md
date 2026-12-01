# Phase 4A：最佳化前基準檢查（Baseline Preflight）

來源：`05951db`（只補文件，程式與作者測試的 `f93c695` 相同）。修正與測試碼：`bb72a4717738e139184ef0a8e147d0ee406c8fc9`。延續 [Draft PR #3](https://github.com/wulukewu/abyss-evolution/pull/3)。

## 兩條回歸在哪裡失敗

作者在 macOS 重跑 `normal_playthrough`／`alternate_playthrough` 的日誌顯示，兩條路線都通過早期繁殖、兩輪演化、實際咬擊及至少兩隻分食，也進入午夜帶的操控階段，但未取得深海目標即全族滅絕。不是逾時、確認升級失敗，或缺少狩獵／分食資格。

| 原種子／走廊 X | macOS 原版結果（作者提供） | 第一個可從事件日誌辨識的分岔 |
|---|---|---|
| `20261130 / 2100` | 第 5,475 刻滅絕；實際咬中 2 隻、分食 3 隻 | 同樣在 963 刻指定 ID 93。Linux 在 978 刻多生一隻、994 刻咬死獵物；Mac 在 1,019 刻才咬死。 |
| `73 / 1550` | 第 6,973 刻滅絕；實際咬中 2 隻、分食 4 隻 | 到 1,853 刻人口降至 6 的紀錄仍與 Linux 相符；Mac 在 1,868 刻再少一隻，Linux 則維持 6 隻直到第 2,283 刻獲勝。 |

這只是文字事件的首次分岔，浮點座標更早就不同。原策略對距離、能量、食物接觸及領頭是否受到近身威脅均有離散決策；微小位置差可經覓食、繁殖、逃離與族群跟隨逐刻放大，兩條路線也未必在同一階段失去勝算。原版 Mac 日誌沒有逐刻死亡原因，不能逐隻歸因於飢餓或咬擊。

## 隔離實驗：融合乘加（FMA）

- **只換標準函式庫。** Ubuntu 24.04.5 x86_64、Clang 18.1.3、`-O0`，各用 libstdc++ 13／libc++ 18 建置。對兩個原種子各比對 2,048 次引擎整數與浮點映射；比對全部初始魚的座標／速度、各食物座標、以及同刻強制再生的三個深度食物槽，兩邊輸出相同，兩條路線均勝利。
- **只切換編譯浮點政策。** 同一 AArch64 Linux 目標、Clang 18.1.3、QEMU 8.2，分別以 libstdc++／`-O0`、libc++／`-O2` 做兩組對照。每組的 `-ffp-contract=on` 都重現兩份 Mac 事件軌跡與第 5,475／6,973 刻滅絕；`off` 都在第 2,485／2,283 刻通關。另用 x86_64 Clang／libc++ `-mavx -mfma -ffp-contract=on` 與 `qemu-x86_64 -cpu max` 重現相同兩份事件輸出。
- **縮小至一次抽樣轉座標。** ARM64 Clang／libc++ 探針只切換 `on`／`off`：兩個種子的 `std::mt19937` 整數指紋均相同，浮點映射指紋則不同。預設種子尚未步進時，食物第 11 槽（從 0 起算）的 X 在 `on` 是 `0x1.72ec28p+9`、`off` 是 `0x1.72ec2ap+9`；同一再生測試的暮光帶 X 在 `on` 是 `0x1.739aacp+10`、`off` 是 `0x1.739aaap+10`。`simulation.cpp` 的 ARM 反組譯看到融合乘加類指令由 14 處降至 0；相同函式庫與整數亂數不能阻止浮點映射因融合而分岔。`seeded_sampling` 用同一實際入口驗證上述邊界：融合開時 exit 1，關時 exit 0。

修正為在 GCC、Clang、AppleClang 上共用 `-ffp-contract=off`，適用核心與呼叫端使用的內嵌數學及操控輸入。保留既有 `mt19937` 與分布，因為單獨換函式庫沒有重現此錯誤，只換取樣器也未必能處理步進中其他融合運算。遊戲規則、數值、固定步長、原兩個種子與操控策略都未改。此政策會改變原先有融合的平台的捨入；未量化其效能成本。

要重做只切換浮點政策的通關對照，在**原版**獨立檢出 `05951db`，在可產生 FMA 的 ARM64 工具鏈使用下列命令（新版 CMake 已固定 `off`，原版則沒有新增的 `seeded_sampling`）：

```sh
for mode in on off; do
  dir="build/phase4a-$mode"
  cmake --preset headless-debug -B "$dir" -DCMAKE_CXX_FLAGS="-ffp-contract=$mode" || break
  cmake --build "$dir" --parallel 4 || break
  ctest --test-dir "$dir" -R '_playthrough$' --output-on-failure
done
```

要單獨重做座標哨點，在**新版**檢出 `bb72a47`，以 `ctest --test-dir <build-dir> -R '^seeded_sampling$' -V` 走正常組態。負向對照可在 ARM64 原生以 `clang++ -std=c++20 -O0 -ffp-contract=on -I include` 直接編譯核心九個 `.cpp` 與 `tests/simulation_test.cpp`，執行測試程式並傳入 `seeded_sampling`；改成 `off` 再比較，避開 CMake 強制設定。整數與 2,048 次抽樣指紋由暫存探針取得，探針不隨專案發行。

## 修正後的驗證

| 環境 | CTest |
|---|---|
| Ubuntu 22.04.5 x86_64 VM，GCC 11.4.0／CMake 3.22.6／Ninja 1.13.0 | Headless Debug、Release、ASan／UBSan（含 leak detection）各 **29/29** |
| Ubuntu 24.04.5 x86_64 容器，GCC 13.3.0／CMake 3.28.3／Ninja 1.11.1 | Desktop Debug 編譯、CTest **29/29** |
| Ubuntu 24.04.5 AArch64 目標，Clang 18.1.3／libc++ 18，QEMU 8.2 在 x86_64 執行 | Release，`cmake` 交叉建置後 CTest **29/29**；兩條原路線分別在第 2,485／2,283 刻勝利，皆再存活 120 刻 |
| GitHub hosted CI，提交 `51451a0` | [同次工作流程](https://github.com/wulukewu/abyss-evolution/actions/runs/46558876524) Ubuntu 24.04／GCC 13.3 Headless Debug **29/29**；原生 macOS 15.8.2 arm64／AppleClang 17.0.0 Desktop Debug **29/29**，兩條原通關路線均實際通過，執行檔為 Mach-O arm64。CI 沒有啟動遊戲視窗。 |
| 作者 Apple Silicon 本機 | 新版在作者機器上的 CTest **DEFERRED**（作者同意先推進 Phase 4，並未實測）。 |

Linux 指令：對 `headless-debug` 與 `headless-release` 分別執行 `cmake --preset <preset>`、`cmake --build --preset <preset> --parallel 4`、`ctest --preset <preset> --output-on-failure`。消毒器見 [DEVELOPMENT](DEVELOPMENT.md#linux-無圖形消毒器sanitizers)。容器桌面版沿用 `desktop-debug` 的快取，執行 `cmake --build "$desktop_build" --parallel 4` 與 `ctest --test-dir "$desktop_build" --output-on-failure`。

ARM64 交叉組態（Ubuntu 24.04）：工具為 `clang-18`、`g++-aarch64-linux-gnu`、`libc++-18-dev`（編譯標頭）、`qemu-user`。`arm_lib` 指向解開的 ARM64 `libc++-18-dev`、`libc++1-18`、`libc++abi-18-dev`、`libc++abi1-18`、`libunwind-18` 的 `usr/lib/aarch64-linux-gnu` 目錄；`unwind_link` 另放 `libunwind.so` 連到該套件的 `libunwind.so.1`（也可取得 ARM64 dev 套件的連結）。用交叉套件提供的 GNU sysroot：

```sh
CXX=clang++-18 cmake --preset headless-release -B build/arm64-preflight \
  -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
  -DCMAKE_CXX_COMPILER_TARGET=aarch64-linux-gnu -DCMAKE_CXX_FLAGS=-stdlib=libc++ \
  "-DCMAKE_EXE_LINKER_FLAGS=-L$arm_lib -L$unwind_link -Wl,-rpath-link,$arm_lib -lc++abi" \
  "-DCMAKE_CROSSCOMPILING_EMULATOR=qemu-aarch64;-L;/usr/aarch64-linux-gnu;-E;LD_LIBRARY_PATH=$arm_lib"
cmake --build build/arm64-preflight --parallel 4
ctest --test-dir build/arm64-preflight --no-tests=error --output-on-failure
```

模擬器結果用於隔離變因與功能驗證；原生 macOS 結果以獨立 hosted CI 工作為準。兩者均未用於效能比較。

同一 Linux Release 執行檔以 `cmp` 確認預設路線兩次輸出相同。用 `abyss_playthrough <seed> <corridor-x>` 另重跑原有探索點：`42/1680` 第 2,135 刻勝利；`20261130/1900`、`20261130/600` 分別在第 4,370／8,515 刻滅絕，最長合格深海連續時間分別為 428／604 刻（門檻 720）。探索結果和正式回歸分開報告。

循序對照也做了負向測試：在獨立 Release 副本只略過刻初將舊目標加入保留表的步驟，再跑 `ctest --test-dir <build-dir> -R '^forage_reservations$' --output-on-failure`。新增的順序斷言如預期失敗（CTest exit 8），正式版通過。

功能、同平台重播、完整通關、探索性測試各自的驗證契約見 [DEVELOPMENT](DEVELOPMENT.md#測試與跨平台重現契約)。[設計的 Phase 4A 盤點](DESIGN.md#phase-4a循序參考與平行化順序約束) 記錄循序搜尋、裁決及軟保留的相依關係；沒有實作 Uniform Grid 或 Thread Pool。作者於 2026-12-01 同意以原生 macOS hosted CI 與其他驗證作為基準，先進入 Phase 4；個人 Mac 重測延後，仍可依 [README 的 Mac 步驟](../README.md#apple-silicon-macos原生建置與試玩) 進行。
