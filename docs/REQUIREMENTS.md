# 老師規格與驗收對照

狀態：✔ 已實作且有自動測試；△ 已實作但依賴解讀或驗證有限（見備註）。

## 3.1 大樓環境

| 規格 | 狀態 | 實作 | 驗收 |
|---|---|---|---|
| 12 層 | ✔ | `core/types.hpp` | `basics.floor_labels…` |
| 顯示 1F～9F、AF、BF、CF | ✔ | `floorLabel` | 同上、`ui.building_screen…` |
| 三台電梯 | ✔ | `BuildingConfig` | `basics.classic_configuration…` |
| 每台最多十人 | ✔ | `transferPassengers` | `basics.capacity_never_exceeds_ten…` |
| 兩時間單位移動一層 | ✔ | `updateElevators` | `basics.elevator_takes_two_ticks…` |
| 最多 150 人 | △ | `spawnWaiting` | `basics.population_cap…`（解讀 A1：同時人數） |
| 達上限停止新增 | ✔ | 同上 | 同上 |

## 3.2 乘客

| 規格 | 狀態 | 驗收 |
|---|---|---|
| 每時間單位 1F 隨機 0～2 人 | ✔ | `basics.arrivals_are_zero_to_two…` |
| 有目的樓層 | △ | `basics.initial_destinations…`（解讀 A2：2F～CF） |
| 以目的樓層為符號 | ✔ | `ui.riders_and_waiting_destinations…` |
| 停留 20～100 | ✔ | `basics.stay_time…` |
| 80% 返回 1F | ✔ | `basics.eighty_percent…` |
| 返回 1F 離開 | ✔ | `basics.returning_to_lobby…` |
| 20% 前往 2F～BF 其他樓層 | ✔ | `basics.eighty_percent…`（不含 CF） |
| 到新樓層再停留 20～100 | ✔ | `system.single_passenger…`、`basics.stay_time…` |

## 3.3 電梯運作

| 規格 | 狀態 | 驗收／備註 |
|---|---|---|
| 具樓層、載客、方向、狀態 | ✔ | `entities/elevator.hpp` |
| 有人上下時停留 | ✔ | `basics.door_stays_open…` |
| 最短停留 2 | ✔ | `basics.door_time…` |
| 停留 = 人數 × 0.7 | △ | 同上（解讀 A4：無條件進位） |
| 無條件進入 | ✔ | `basics.passengers_board_regardless…` |
| 客滿不停留接客 | ✔ | `basics.full_car_passes…` |
| 客滿有人下車仍停 | ✔ | 同上 |
| 下車後有空位可接載 | △ | 非 1F 成立；1F 在預設 `designated_or_unloading` 下，非指定車於開門瞬間可接載（解讀 B3）：`golden.undesignated_car…`、`dispatch.unloading_car_takes…` |
| 顯示載客數 | ✔ | `ui.riders…` |
| 0～9 數字、10 為 A | ✔ | `basics.load_symbol_ten_is_A` |

## 3.4 中央控制

| 規格 | 狀態 | 驗收／備註 |
|---|---|---|
| 非 1F 派最近且具資格電梯 | ✔ | `dispatch.nearest…`、`dispatch.equal_distance…`、`dispatch.full_nearest_car…` |
| 1F 由使用量最低電梯開門 | △ | `dispatch.lobby_uses_lowest_usage…`（解讀 B3～B5；另一解讀以 `lobbyBoardingRule=designated_only` 提供） |
| 處理尚未抵達 1F | △ | 派往 1F 並等待它（解讀 B5） |
| 使用量 =（人數+3）× 樓層 | △ | `basics.usage_adds…`（解讀 A5：每移動一層累加） |
| 空車移動也產生使用量 | ✔ | 同上 |
| 記錄各電梯累計使用量 | ✔ | 畫面、匯出 |

## 3.5 強制統計

| 項目 | 狀態 | 位置 |
|---|---|---|
| 總等待時間 | ✔ | 儀表板 `total`、匯出 `total_waiting_time` |
| 每人平均等待時間 | ✔ | `per person`、`mean_wait_per_passenger`（另有每次事件平均） |
| 每台電梯使用量 | ✔ | 各電梯列 `use`、`usage_elevator_N` |

驗收：`basics.waiting_time_totals_and_means`。

## 老師的選用操作

| 操作 | 狀態 | 驗收 |
|---|---|---|
| `1`–`9`、`A`–`C` 新增乘客 | ✔ | `ui.classic_mode_accepts…` |
| `-` 移除乘客 | ✔ | 同上、`system.interventions…` |
| `R` 電梯瞬間回 1F | ✔ | 同上 |

## 報告繳交項目

| 項目 | 狀態 |
|---|---|
| 實作內容 | README、ARCHITECTURE |
| 問題與解法 | DEVELOPMENT_LOG |
| 學到的知識 | **待組員撰寫** |
| 組員分工 | **待組員撰寫** |
| 完整 AI 對話紀錄 | **待組員匯出**（見 AI_DISCLOSURE） |
| 程式碼 | 本 repo |
| Demo 錄影 | **待組員錄製**（講稿 DEMO_SCRIPT） |

## 任務規格的延伸功能

| 功能 | 狀態 |
|---|---|
| Classic／Advanced／Benchmark／Sandbox 模式 | ✔（Benchmark、Sandbox 選單驗證有限，見 TEST_REPORT） |
| Teacher、FCFS、Nearest、SCAN、LOOK、Cost-Based、Predictive、Adaptive | ✔ |
| 權重自動最佳化 | ✔ 隨機搜尋 + 座標搜尋；基因演算法未做 |
| 9 種人流情境 | ✔（含 Custom） |
| 故障與恢復 | ✔ |
| 即時儀表板、ASCII 折線圖、熱度、等待分布 | ✔ |
| CSV、JSON、事件紀錄 | ✔ |
| 30 種子 × 10,000 實驗與統計 | ✔（對兩種 Teacher 變體分別比較） |
| 存讀檔 | ✔ |
| Windows + PDCurses、Linux + ncurses、無 curses 建置 | ✔ |
| CI | ✔ |
| 強化學習 | ✘ 未實作（理由見 ALGORITHMS） |
