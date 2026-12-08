# 規格歧義與暫定工程決策

本文件列出的內容**都不是老師確認過的規定**，而是為了讓程式可以執行所做的暫定選擇。
若老師的解讀不同，每一項都標出了修改位置。

## A. 任務規格指定的暫定假設

| # | 假設 | 修改位置 |
|---|------|----------|
| A1 | 150 人是「系統中同時存在」的上限，不是歷史累計生成數。達上限時新到的人直接放棄（計入 `rejected`），不排隊等名額。 | `BuildingConfig::populationCap`、`Simulation::spawnWaiting` |
| A2 | 從 1F 進入的乘客，第一個目的地在 2F～CF 均勻隨機。 | `TrafficConfig::destinationWeight` |
| A3 | 目的樓層不等於目前樓層。 | `Simulation::expireStays`、`manualDestination` |
| A4 | 開門時間 = max(2, ceil(進出總人數 × 0.7))，以整數運算。 | `Simulation::doorTicksFor` |
| A5 | 使用量：每移動一層累加「當時載客數 + 3」。瞬間召回（R 鍵）不產生使用量。 | `Simulation::updateElevators` |
| A6 | 「最近」指樓層距離；距離相同依序比較累計使用量、電梯編號。 | `algorithms/teacher.cpp` |
| A7 | 車內乘客登記的目的樓層一定會被服務（路線採集合控制）。 | `dispatcher/strategy.cpp` |
| A8 | 沒有乘客也沒有任務的電梯進入 IDLE。 | `Simulation::planMovement` |
| A9 | 候梯時間從開始候梯起算，到登梯為止。 | `Simulation::transferPassengers` |
| A10 | 同時報告「每次候梯事件平均」與「每位乘客累計平均」。 | `analytics/metrics.cpp` |
| A11 | 同一樓層呼叫只由一台電梯負責。 | `dispatcher/controller.cpp` |

## B. 本專案另外做的決定

| # | 決定 | 理由 | 修改位置 |
|---|------|------|----------|
| B1 | 路線規劃：目前方向前方還有工作就繼續，沒有才反向（LOOK 式集合控制）。老師只規定派車，未規定路線。 | 避免車內乘客被忽略。 | `lookDirection` |
| B2 | 非 1F 樓層：任何有空位、經過或停在該層的電梯都停下來載客（「有人需要搭乘時必須停留」＋「無條件進入」）。 | 依字面解讀 3.3。 | `IDispatchStrategy::stopsOpportunistically` |
| B3 | 1F 由被指定（使用量最低）的電梯開門載客。**預設 `designated_or_unloading`**：非指定車若本次停靠 1F 有人下車，開門瞬間可依容量與 FIFO 載客；沒有人下車就不開門；開門期間後到的人只有指定車能收。另一解讀 `designated_only`：非指定車一律不載客。 | 預設值兼顧 3.4 的 1F 規則與 3.3「下車後若有剩餘容量可接載」。兩者都**未經老師確認**，而且結果差很大（BENCHMARK_REPORT 第 3 節）。 | `lobbyBoardingRule`、`TeacherStrategy::allowsBoarding` |
| B4 | 1F 指定一旦做出就維持到服務完成，或該電梯客滿／故障。若每回合重選，移動中的電梯使用量上升可能立刻被換掉，造成電梯互相交接（推論，未實測）。 | 防止活鎖。 | `TeacherStrategy::assign` |
| B5 | 指定的電梯尚未到 1F 時，乘客持續等待它；別台停在 1F 的車不會為了他們開門（`designated_or_unloading` 下，剛好有人下車而開門的車除外）。 | 依 3.4。 | 同 B3 |
| B6 | 「具備服務資格」＝在服務中且未滿載。全部不具資格時呼叫保留，下回合再派。 | | 各策略 `assign` |
| B7 | 開門期間新到的乘客可直接進入，停留時間依新的總人數重新計算（不縮短）。上車人數受容量限制，所以門不會永遠開著。 | | `transferPassengers` |
| B8 | 電梯在門關閉後、同一回合即可開始移動；移動一層固定 2 個時間單位。 | | `planMovement` |
| B9 | 電梯停在乘客所在樓層時，乘客可能在發出請求的同一回合登梯（候梯時間 0）。 | 事件順序的結果。 | |
| B10 | 手動新增乘客：在 1F 目的地同 A2；其他樓層 80% 回 1F、20% 前往 2F～BF 其他樓層。 | | `manualDestination` |
| B11 | `-` 鍵移除順序：最新的候梯者 → 最新的停留者 → 最新的車內乘客。 | | `removePassenger` |
| B12 | `R` 鍵：所有電梯（含故障者）位置瞬間改為 1F，車內乘客留在車內。 | 乘客不得憑空消失。 | `recallElevators` |
| B13 | 故障：電梯停在最後抵達的樓層（樓層間的進度捨棄），車內乘客安全離開；已到目的地者視為抵達，其餘在該層重新候梯（新的候梯事件）。 | 不刪除乘客。 | `failCar` |
| B14 | 二次目的地為 2F～BF（不含 CF），即使乘客目前在 CF。 | 依投影片原文。 | `expireStays` |
| B15 | 外部人流是 (seed, tick) 的純函式；每位乘客的停留與後續目的地由自己的固定金鑰決定。 | 讓不同演算法面對相同需求。 | `core/rng.hpp` |
| B16 | 執行中切換情境只改變之後的到達方式，不補上該情境的預置人口。 | | `setScenario` |
| B17 | 存檔以重播還原，只保證同一版程式；上限 1000 萬回合。 | 內部狀態不必另外序列化。 | `simulation/persistence.cpp` |
| B18 | 手動新增的乘客有獨立的金鑰空間，不影響之後的外部需求。 | | `addPassenger` |
| B19 | 沒有 `lobbyBoardingRule` 行的舊存檔以 `designated_only` 讀取。 | 那是產生它們時的行為。 | `simulation/persistence.cpp` |

## C. 待向老師確認的問題

1. 150 人上限是同時人數還是累計人數？
2. 使用量公式的「樓層」是移動層數（本實作）還是目前樓層編號？
3. 二次目的地是否確實為 2F～BF（不含 CF）？
4. 1F「使用量最低的電梯開門」時，其他電梯能否載客？完全不行（`designated_only`），還是它因為有人下車而開門時可以順便載（本專案預設）？或是任何停在 1F 的車都可以？
5. 停留時間 0.7 × 人數是否應無條件進位？
