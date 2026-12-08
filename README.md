# Elevate — Intelligent Elevator Dispatch System

12 層樓、三台電梯的離散時間模擬與調度研究平台（C++17、PDCurses / ncurses）。
程式設計課程 Final Project B。

![各情境平均候梯時間](experiments/results/charts/mean_wait.svg)

## 網頁版

<https://dragonheart8787.github.io/code-final-b/>（由 `main` 分支部署到 GitHub Pages）

同一套 C++ 引擎以 Emscripten 編成 WebAssembly；JavaScript 只負責畫面與轉送操作。
含模擬頁、已提交實驗資料的比較頁、使用條款與隱私說明。可用手機與平板操作。
原生版與 WASM 版的 `stateHash` 在 CI 中逐一比對，不一致就不部署。

## 功能

- **Classic Mode**：老師的原始規格（Teacher Baseline 調度、Normal 人流）。
- **Advanced Mode**：8 種調度策略、8 種人流情境、電梯故障、即時切換。
- **Algorithm Benchmark**：同一份外部需求下比較所有演算法（介面內快速版與 `elevate_cli bench`）。
- **Sandbox Mode**：電梯數、容量、速度、人流、停留時間、故障率等皆可調，偏離老師規格會標示。
- 儲存／載入、CSV 與 JSON 匯出、事件紀錄、統計頁、乘客與電梯檢視頁。
- 成本函數權重最佳化（訓練／驗證／測試種子分離）。

調度策略：Teacher Baseline、FCFS、Nearest、SCAN、LOOK、Cost-Based、Predictive、Adaptive。
Predictive 使用指數移動平均做**統計預測**，不是機器學習模型。強化學習未實作（理由見
[docs/ALGORITHMS.md](docs/ALGORITHMS.md)）。

## 需求

| 項目 | Windows | Linux |
|---|---|---|
| 編譯器 | Visual Studio 2022 以上（MSVC） | g++ 或 clang（C++17） |
| 建置 | CMake 3.16 以上 | CMake 3.16 以上 |
| curses | PDCurses 3.9，CMake 設定時自動下載（固定 SHA256） | `libncurses-dev` |

沒有 curses 也能建置 `elevate_cli` 與測試（`-DELEVATE_BUILD_UI=OFF`）。
無法連網時可用 `-DPDCURSES_DIR=<PDCurses 原始碼目錄>` 指定本機版本。

## 建置、測試、執行

Windows（PowerShell）：

```powershell
cmake -S . -B build
```

```powershell
cmake --build build --config Release
```

```powershell
ctest --test-dir build -C Release --output-on-failure
```

```powershell
.\build\bin\Release\elevate.exe
```

Linux：

```bash
sudo apt-get install -y cmake g++ libncurses-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/bin/elevate
```

終端機建議至少 80×24；較小時顯示折疊畫面，118 欄以上多顯示趨勢圖與使用量長條。

## 建置網頁版

需要 [emsdk](https://github.com/emscripten-core/emsdk) 6.0.13（裝在 repo 以外）、CMake、Python 3。

```bash
source <emsdk 目錄>/emsdk_env.sh
emcmake cmake -S web -B build-wasm
cmake --build build-wasm --parallel
cmake -S web -B build-web-native && cmake --build build-web-native --parallel
"$EMSDK_NODE" web/test/consistency.mjs --wasm build-wasm --native build-web-native/elevate_web_replay
python3 scripts/build_site.py --wasm build-wasm --out site
python3 -m http.server --directory site 8000
```

## 主要按鍵

| 按鍵 | 功能 | 按鍵 | 功能 |
|---|---|---|---|
| `1`–`9` `A` `B` `C` | 在 1F–CF 新增一人 | `SPACE` / `N` | 暫停／單步 |
| `-` | 移除一人 | `+` `]` / `[` | 加速／減速 |
| `R` | 所有電梯瞬間回 1F | `TAB` / `I` | 換頁／檢視 |
| `M` / `F` | 換演算法／情境 | `E` + 編號 | 故障／恢復 |
| `S` / `L` | 存檔／讀檔 | `X` / `H` / `Q` | 匯出／說明／返回 |

`M`、`F`、`E` 在 Classic Mode 停用。完整說明見 [docs/USER_MANUAL.md](docs/USER_MANUAL.md)。

## Headless 工具

```powershell
.\build\bin\Release\elevate_cli.exe run --algorithm look --scenario morning --seed 5 --ticks 10000 --out results\run1 --events
```

```powershell
.\build\bin\Release\elevate_cli.exe bench --algorithms all --scenarios normal,low --runs 30 --ticks 10000 --out results\bench
```

```powershell
python scripts\run_experiments.py build\bin\Release\elevate_cli.exe
```

```powershell
python scripts\make_charts.py
```

（Linux 路徑為 `build/bin/elevate_cli`。`elevate_cli --help` 列出所有選項。）

## 實驗結果摘要

30 個種子（4000–4029）× 10,000 時間單位，詳見 [docs/BENCHMARK_REPORT.md](docs/BENCHMARK_REPORT.md)。
Teacher 有兩種對 1F 規則的解讀（設定 `lobbyBoardingRule`，見
[docs/ASSUMPTIONS.md](docs/ASSUMPTIONS.md) B3），**兩者都未經老師確認**：
`designated_or_unloading`（預設）與 `designated_only`。

Normal 情境，含未完成的平均候梯時間：

| 策略 | 平均候梯 | 相對 Teacher or_unloading | 相對 Teacher designated_only |
|---|---|---|---|
| Teacher or_unloading | 117.9 | — | 改善 35.8% |
| Teacher designated_only | 183.5 | — | — |
| FCFS | 106.7 | 改善 9.5% | 改善 41.8% |
| LOOK | 117.7 | 改善 0.1%（無差異） | 改善 35.9% |
| Cost-Based | 117.8 | 改善 0.0%（無差異） | 改善 35.8% |

- 壅塞情境中，與 Teacher designated_only 的差距 97%～100% 來自該 1F 解讀。
- 相對 Teacher or_unloading，LOOK／Cost 等只在非壅塞情境明顯較好（evening、low 約
  +33%～+37%，event 約 +9%～+10%）；morning、lunch 的 P95 反而較差。
- 老師的 Normal 人流**超過三台電梯的運能**：系統長期頂在 150 人上限。
- Predictive 在低流量多花使用量卻沒有降低候梯時間；權重最佳化沒有改善主要指標。

## 文件

[需求對照](docs/REQUIREMENTS.md) ·
[假設](docs/ASSUMPTIONS.md) ·
[架構](docs/ARCHITECTURE.md) ·
[狀態機](docs/STATE_MACHINES.md) ·
[演算法](docs/ALGORITHMS.md) ·
[實驗規範](docs/BENCHMARK_PROTOCOL.md) ·
[實驗報告](docs/BENCHMARK_REPORT.md) ·
[測試報告](docs/TEST_REPORT.md) ·
[開發日誌](docs/DEVELOPMENT_LOG.md) ·
[使用手冊](docs/USER_MANUAL.md) ·
[AI 使用揭露](docs/AI_DISCLOSURE.md) ·
[Demo 腳本](docs/DEMO_SCRIPT.md) ·
[原始任務規格](docs/SPEC.md)

## 第三方元件

Windows 版連結 [PDCurses](https://github.com/wmcbrine/PDCurses) 3.9（公有領域），原始碼不收錄在本 repo。
