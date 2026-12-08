# 使用手冊

建置方式見 [README](../README.md)。

## 啟動

```
elevate [--seed N] [--classic] [--load 檔案] [--save 檔案] [--no-color]
```

主選單以方向鍵 + `ENTER` 或數字選擇，`Q` 離開。

| 項目 | 說明 |
|---|---|
| Classic Mode | 老師規格。可用 `1`–`C`、`-`、`R` 等操作，不能換演算法、情境或製造故障 |
| Advanced Mode | 先選演算法與情境，執行中可再切換 |
| Algorithm Benchmark | 選情境、種子數、回合數，比較全部演算法；結果另存 `elevate_benchmark_runs.csv` |
| Sandbox Mode | 左右鍵調整參數（含各樓層目的地權重），不合法的值不會套用 |
| Load Simulation | 讀取存檔（預設 `elevate.sav`），載入後暫停 |
| Settings | 亂數種子、起始速度、彩色開關 |
| Help | 按鍵與符號說明 |

## 建築畫面

```
 ELEVATE CLASSIC | Teacher Baseline | Normal Traffic        T=294 PAUSED  100/s
FLR DEM  WAITING (destinations)           WAIT STAY CALL   |E1    |E2    |E3
CF  :::  13                                  2    3 E3     | .    | .    | *
BF  :::  1                                   1    0 E3     | *    |[vA]  | .
...
7F  :::                                      0    2        |[^6]  | .    |<5 >
...
1F  ###  AA559B29BC3BA66228B7A7A767327C2+  105    0 E3     | *    | *    | *
```

| 符號 | 意義 |
|---|---|
| `[^6]` / `[v6]` | 上行／下行，車內 6 人 |
| `<5 >` | 開門中，5 人 |
| `[-0]` | 閒置 |
| `[XX]` | 故障 |
| `A`（在電梯內） | 10 人 |
| `*` | 車內有人要到該層 |
| WAITING 欄 | 每個字元是一位候梯者的**目的樓層**；`+` 表示還有更多 |
| DEM | 近期呼叫熱度：空白 < `.` < `:` < `=` < `#` |
| CALL | 負責該層呼叫的電梯 |

下方依序是各電梯詳情（樓層、方向、載客率、目標、使用量、距離、完成數、車內目的地）
與儀表板。`[MANUAL]` 表示本次執行有人工干預；`[NOT TEACHER RULES]` 表示設定偏離老師規格。

118 欄以上右側多出候梯人數趨勢圖與使用量長條。小於 80×24 顯示折疊版，再小只顯示尺寸提示。
超過 3 台電梯時建築頁只列得下部分詳情，到檢視頁看全部。

## 按鍵

| 按鍵 | 功能 |
|---|---|
| `1`–`9`、`A` `B` `C`（大小寫皆可） | 在 1F–CF 新增一位要搭電梯的人 |
| `-` | 移除一人：最新的候梯者優先，其次停留者、車內乘客 |
| `R` | 所有電梯瞬間回 1F（車內乘客留在車內，不計使用量） |
| `SPACE` / `N` | 暫停、繼續／執行一回合 |
| `+`、`=`、`]` / `[` | 加速／減速（1～500 回合/秒） |
| `TAB` | 建築 → 統計 → 檢視 |
| `I` | 開／關檢視頁；`↑` `↓` 瀏覽乘客 |
| `M` | 下一個調度演算法 |
| `F` | 下一個人流情境（只改之後的到達方式，不補預置人口） |
| `E` 然後 `1`–`8` | 讓該電梯故障／恢復 |
| `S` / `L` | 存檔／讀檔 |
| `X` | 匯出 `elevate_export_metrics.csv`、`.json`、`elevate_export_events.csv`（最近 500 筆事件） |
| `H`、`?` | 說明（任意鍵返回） |
| `Q` | 回主選單 |

暫停與速度只影響顯示，不改變模擬結果。

## 命令列工具

```
elevate_cli list
elevate_cli run --algorithm cost --scenario lunch --seed 7 --ticks 10000 --out results/a --events
elevate_cli run --set elevators=4 --set capacity=8 --ticks 5000
elevate_cli bench --algorithms teacher,look,cost --scenarios all --runs 30 --out results/b
elevate_cli optimize --algorithm cost --candidates 60 --out results/c
elevate_cli snapshot --ticks 300 --width 80 --height 24 --page statistics
elevate_cli replay elevate.sav
```

| 輸出 | 內容 |
|---|---|
| `run --out` | `metrics.csv`、`metrics.json`（含等待時間直方圖）、`timeseries.csv`；`--events` 另出完整 `events.csv` |
| `bench --out` | `runs.csv`（每次執行）、`summary.csv`、`comparison.csv`、`summary.json` |
| `optimize --out` | `candidates.csv`、`test_default.csv`、`test_selected.csv`、`result.json` |

`--set` 可用的鍵與老師規格的預設值由 `elevate_cli list` 列出。

Teacher 的 1F 行為可用 `--set lobbyBoardingRule=designated_only` 改回舊解讀（預設
`designated_or_unloading`，見 ASSUMPTIONS B3）。Sandbox 選單沒有這個切換。
`bench` 在未指定此鍵時會把 Teacher 的兩種變體都跑一遍。

## 常見問題

| 狀況 | 處理 |
|---|---|
| 設定時下載 PDCurses 失敗 | 檢查網路，或用 `-DPDCURSES_DIR=` 指定本機原始碼，或 `-DELEVATE_BUILD_UI=OFF` |
| 畫面顯示 `too small` | 放大視窗或縮小字型至少到 80×24 |
| 顏色難以辨識 | `--no-color` 或 Settings 關閉彩色 |
| 讀檔顯示 replay does not match | 存檔來自不同版本的程式 |
| 候梯人數一直很高 | 老師的人流超過運能，屬正常現象（見實驗報告第 1 節） |

## 網頁版

網址：<https://dragonheart8787.github.io/code-final-b/>。需要支援 WebAssembly 的瀏覽器。

| 區塊 | 內容 |
|---|---|
| 上方 | 模式、演算法、情境、seed、1F 規則；「含人工干預」「偏離老師規格」標示與偏離項目 |
| 播放 | 暫停／繼續、單步、減速、加速（1 到 500 回合每秒）、重設 |
| 大樓 | 各層候梯者（目的樓層符號）、候梯與停留人數、三個井道；格內上方是載客數（10 顯示 A），下方是狀態 |
| 電梯 | 樓層、狀態、載客、車內目的地、待停樓層、使用量、移動層數、完成趟次 |
| 數據 | tick、在場與候梯人數、平均／P95／最大候梯、完成趟次、總使用量等 |
| 操作 | 12 個樓層新增按鈕、移除、召回、各電梯故障與復原 |
| 設定 | 「套用並重新開始」建立新的一次；「切換目前這次」在執行中換演算法與情境（記為人工干預） |
| 存檔 | 下載與上傳，格式與桌面版相同（桌面版用 `--load` 或 `elevate_cli replay`） |

- Classic Mode 的限制與終端機版相同：不能換演算法、情境、1F 規則，也不能製造故障。
- 鍵盤與終端機版相同（`H`、`Q`、`X`、`TAB` 除外，網頁沒有對應功能）；`S`、`L` 是下載與上傳。
- 上傳的存檔依內容決定模式（符合老師規格為 Classic），載入後暫停。上限 5 MB。
- 讀檔是依紀錄重播，回合數很多時畫面會暫時沒有反應。
- 網頁版沒有 Sandbox 的參數調整、匯出 CSV／JSON、即時 benchmark 與權重最佳化。
- 分頁在背景時瀏覽器會暫停畫面更新，模擬也隨之暫停推進。

「比較結果」頁讀取 repo 內已提交的實驗資料，不在瀏覽器執行 benchmark。

