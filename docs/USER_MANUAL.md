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

模擬頁是像素風的大樓剖面圖。整棟樓依視窗大小縮放，12 層不必捲動就看得到；視窗越小，圖與字
也越小（1366×650 時目的樓層字約 11px，375 寬的手機約 9px 到 10px）。

| 區塊（電腦） | 內容 |
|---|---|
| 頂部列 | 模擬時間、平均候梯（含仍在等）、最大候梯、候梯人數、完成趟次、忙碌比例（服役中非閒置的時間比例）；暫停／繼續、單步、減速、加速（1 到 500 tick/秒）、重設 |
| 狀態列 | 模式、演算法、情境、seed、1F 規則；「含人工干預」「偏離老師規格」標示 |
| 左側 | 三台電梯的樓層、狀態、載客數、載客條與使用量；調度策略選單（執行中切換，記為人工干預）；四個面板按鈕；偏離項目 |
| 中央 | 大樓：左邊房間是停留人員，中間走廊是候梯隊伍，右邊三個井道 |
| 大樓上方 | 表情代表的已等候 tick 數；「圖例與操作」（預設收合） |

四個面板（按一次打開、再按一次或 `Esc` 關閉）：

| 面板 | 內容 |
|---|---|
| 乘客與故障 | 12 個樓層新增按鈕、移除、召回、各電梯故障與復原、下載與上傳存檔 |
| 設定 | 模式、seed、演算法、情境、1F 規則；「套用並重新開始」與「切換目前這次」 |
| 詳細資料 | 全部數據、電梯詳細表、大樓文字表格（供螢幕閱讀器與核對） |
| 鍵盤說明 | 按鍵對照 |

手機（寬 700px 以下）：播放控制與數據在最上方，大樓在中間，電梯狀態、策略與面板按鈕往下捲動；
面板蓋滿整個畫面。小螢幕省略城市背景與室內擺設，停留人員只寫「停」加人數。

剖面圖的讀法：

| 圖案 | 意思 |
|---|---|
| 車廂上方的顯示器 | 目前樓層（最後抵達的樓層）、方向三角形、載客數（10 顯示 A） |
| 偏藍的玻璃門、中間有縫 | 關門 |
| 門片收到兩側、車內暖黃色 | 開門 |
| 車內每位乘客胸前的字 | 目的樓層（A、B、C 代表 AF、BF、CF） |
| 對話框 | 候梯方向、目的樓層、表情 |
| 表情 | 已等候 tick 數：0 到 59、60 到 150、超過 150。150 是引擎的久候門檻 `starvationThreshold`，60 是畫面自訂的 |
| `+N` | 放不下的另外 N 人 |
| 左側房間的人 | 停留中的人（只有人數有意義，站的位置沒有） |
| 樓層旁的方塊燈、`E2` | 燈亮代表該層有人候梯；`E2` 是負責該層呼叫的電梯 |
| 井道裡的小方塊 | 車內乘客要到的樓層 |
| 紅色車廂與井道、「故障」、黃色警示條 | 電梯故障 |

畫面動作的規則：

- 動作完全由引擎狀態推導。引擎一個回合只有兩種位置（樓層上、或兩層正中間），門只有開和關；
  中間的移動、開關門與走動是兩個回合之間的過場。停留人員不走動。
- 單步播放約 0.7 秒；執行中過場長度等於一個回合的時間；超過約 12 tick/秒時不播過場。
- 暫停時立即顯示引擎目前狀態並停住。重設、讀檔、召回與所有手動操作直接跳到結果。
- 系統開啟「減少動態效果」時沒有任何過場。

- Classic Mode 的限制與終端機版相同：不能換演算法、情境、1F 規則，也不能製造故障。
- 鍵盤與終端機版相同（`H`、`Q`、`X`、`TAB` 除外，網頁沒有對應功能）；`S`、`L` 是下載與上傳。
- 上傳的存檔依內容決定模式（符合老師規格為 Classic），載入後暫停。上限 5 MB。
- 讀檔是依紀錄重播，回合數很多時畫面會暫時沒有反應。
- 網頁版沒有 Sandbox 的參數調整、匯出 CSV／JSON、即時 benchmark 與權重最佳化。
- 分頁在背景時瀏覽器會暫停畫面更新，模擬也隨之暫停推進。

「比較結果」頁讀取 repo 內已提交的實驗資料，不在瀏覽器執行 benchmark。

