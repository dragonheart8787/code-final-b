# 系統架構

## 模組

```
include/elevate/ + src/
  core/          型別、設定（唯一的參數清單）、計數式亂數
  entities/      Passenger、Elevator（純資料）
  simulation/    離散時間引擎、人工干預、不變量與狀態雜湊、存讀檔
  dispatcher/    CentralController、IDispatchStrategy 介面、路線輔助函式
  algorithms/    8 種策略
  prediction/    DemandPredictor（指數移動平均）
  optimization/  成本權重搜尋
  analytics/     直方圖統計、指標、匯出、批次實驗
  ui/            Canvas、畫面繪製、按鍵處理（不依賴 curses）、curses 前端
src/main.cpp     elevate（curses 介面）
src/cli_main.cpp elevate_cli（headless）
benchmarks/      elevate_perf（效能量測）
tests/           CTest 五個套件
```

相依方向：`ui` → `analytics` → `simulation` ⇄ `dispatcher/algorithms` → `core`。
CMake 目標：`elevate_core`（無終端依賴）、`elevate_screens`（繪圖與按鍵，無 curses）、
`elevate_curses`（PDCurses 或系統 ncurses）。

原規格建議的 `scenarios/` 目錄沒有獨立出來：情境只是一組 `TrafficConfig` 參數，
放在 `core/config.cpp` 的 `trafficFor()`。

## 一個時間單位的處理順序

`Simulation::step()`：

| 順序 | 動作 | 函式 |
|---|---|---|
| 0 | 排程的故障與恢復 | `applyFailureSchedule` |
| 1 | 生成新乘客（1F；Event 情境另有爆量） | `spawnArrivals` |
| 2–3 | 停留到期的乘客發出新請求 | `expireStays` |
| 4 | 候梯佇列更新（併在 1、3 中） | `startWaiting` |
| 5 | 電梯移動計時、門計時 | `updateElevators` |
| 6 | 下車、上車、開門 | `transferPassengers` |
| 7 | 中央調度指派呼叫，再決定移動方向 | `dispatch`、`planMovement` |
| 8 | 統計與需求預測更新 | `updateStatistics` |
| 9 | 驗證不變量 | `checkInvariants` |
| 10 | 繪圖（在引擎外，由呼叫端決定） | — |

時間語意：在第 t 回合決定移動的電梯，於 t+2 抵達下一層；第 t 回合開門、停留 d 的電梯，
於 t+d 關門且同回合即可出發。

## 資料結構

| 用途 | 結構 | 說明 |
|---|---|---|
| 乘客 | `std::vector<Passenger>` 槽位池 + 空槽清單 | 以槽號直接定位；大小不超過同時在場人數 |
| 候梯佇列 | `std::array<std::deque<int>, 12>` | FIFO，隊首即該層最久的請求 |
| 停留到期 | `std::priority_queue`（最小堆） | 每回合只看到期者，不掃描全部；移除採延遲刪除 |
| 車內乘客 | 各電梯的 `std::vector<int>` | ≤ 容量 |
| 呼叫指派 | `std::array<int, 12>` | 一層樓一台車，天然避免重複派遣 |
| 目的樓層集合 | 32 位元遮罩 `FloorMask` | |
| 等待／搭乘時間 | 整數直方圖 | 百分位數精確且不需保存每筆樣本 |
| 事件與趨勢 | 固定上限的 `std::deque` | 500 筆事件、512 筆趨勢 |

## 中央控制器

`CentralController` 持有指派表與目前策略。每回合先釋放「已服務、電梯客滿或故障」的呼叫，
再呼叫 `strategy->assign()`；`route()` 決定停著的電梯往哪走。策略可覆寫四件事：
指派、是否允許某車在某層載客、是否順路停靠、下一個方向與閒置停靠樓層。

乘客行為（無條件進入、客滿不停、到目的地必停）屬於**引擎**，所有策略相同；
策略只能決定車往哪裡開、停不停。例外是 Teacher 策略的 1F 開門規則（`lobbyBoardingRule`，
`allowsBoarding` 會得知這次開門是否因為有人下車）。

## 隨機性與公平性

沒有共享的亂數狀態。每個決定是 `(seed, stream, a, b)` 的純函式（splitmix64）：

- 第 t 回合到幾人：`(seed, arrivals, t)`
- 第 t 回合第 i 位乘客的金鑰：`(seed, passenger, t, i)`，決定其目的地、每次停留長度、是否返回

因此即使某演算法讓部分乘客因 150 人上限被拒，其他乘客的屬性不受影響。
唯一使用 `std::mt19937` 的地方是權重搜尋產生候選（自行轉成浮點數以跨平台一致）。

## 存讀檔

存檔內容：初始設定、使用者操作清單（含回合）、目前回合、狀態雜湊。讀檔時重播並比對雜湊，
不符即拒絕。好處是策略內部狀態、統計、預測器都不需要另外序列化；限制是讀檔時間與回合數成正比
（上限 1000 萬回合），且只保證同一版程式可還原。

## 介面

畫面先寫入 `Canvas`（字元格），curses 端用 `erase()` + `refresh()` 只傳送變動格以避免閃爍。
按鍵處理在 `ui::Session`，因此版面與按鍵規則都能在沒有終端機的 CI 中測試。

## 網頁版

```
web/bridge.cpp    C 介面：轉呼叫 ui::Session、引擎、指標、存讀檔，組出 JSON
web/site/         HTML、CSS、JavaScript（只畫面與轉送操作）
  building.js     由快照畫大樓剖面圖與過場（SVG，疊在 canvas 場景上）
  pixel.js        用程式畫的像素素材：人物、表情、圖示、天空與室內場景
  app.js          載入引擎、轉送操作、更新頂部列與面板
  sim.css         模擬頁樣式（比較頁與條款頁用 style.css）
web/CMakeLists    獨立的建置：emcmake 產生 WASM；原生建置產生重播程式
web/test/         原生與 WASM 一致性比對
```

- 編入的原始碼是引擎、策略、指標、存讀檔與 `ui/session.cpp`；**不含** `benchmark.cpp` 與
  `optimizer.cpp`（使用 `std::thread`；GitHub Pages 無法設定跨來源隔離標頭，不能用 pthreads）。
- Classic Mode 的限制只有一份實作：網頁與終端機都經過 `ui::Session`。
- 桌面版的 CMake 專案沒有改動。
- 剖面圖需要的唯讀欄位：`ticksPerFloor`、`starvationThreshold`、`metrics.utilization`；每層候梯者
  編號、已等候 tick 數與停留者編號；每台車的乘客編號與目的地、`moveRemaining`、
  `doorRemaining`、`doorElapsed`。
- 圖形全部由程式產生，不載入圖片、字型或圖示檔。像素圖用於場景與人物；樓層、目的樓層、
  人數等資訊用向量文字，縮放後仍清楚。人物外觀只由乘客編號決定（固定 96 種，圖片快取有上限）。
- 場景使用固定的格線座標，再依視窗高寬整體縮放。畫面上與模擬有關的元素是 SVG，帶有資料
  屬性，可以讀回來和快照比對。
- `building.js` 不呼叫引擎。車廂位置由 `floor`、`direction`、`moveRemaining` 算出；只有兩份
  快照剛好差一個回合、而且是同一次執行時才播過場，其餘直接顯示新狀態。誰走進或走出車廂
  由乘客編號在兩份快照間的變化決定。
- wasm32 的 `long`、`size_t` 是 32 位元；引擎的亂數、tick、統計皆用固定寬度或 `long long`。
  CI 以全 64 位元的種子比對。

