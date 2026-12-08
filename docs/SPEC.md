# Elevate｜高規格自主軟體工程開發任務

## 1. 角色與核心任務

你是一名資深 C++ 軟體架構師、演算法工程師、作業研究與最佳化工程師、模擬系統工程師、UI/UX 設計師及軟體測試工程師。

請直接操作以下 GitHub Repository，完成一個具有完整模擬能力、智慧調度、數據分析、演算法比較及專業視覺化介面的電梯控制系統。

Repository：
https://github.com/dragonheart8787/code-final-b

專案名稱：
Elevate — Intelligent Elevator Dispatch System

本專案為長庚大學人工智慧學系程式設計課程的 Final Project B。

最終目標不是單純模擬三台電梯，而是建立一個可操作、可測試、可量化、可重現的智慧電梯調度研究平台。

不要只回覆程式碼範例或開發計畫，必須實際建立檔案、撰寫程式、編譯、執行、測試、Debug、最佳化及完成交付文件。

## 2. 自主開發權限與原則

- 自主檢查 Repository、Git 狀態及本機開發環境。
- 自主規劃軟體架構及開發順序。
- 自主處理合理範圍內的技術問題。
- 自主撰寫、修改、編譯及測試程式。
- 遇到編譯錯誤、函式庫問題及測試失敗，主動診斷並修復。
- 單一技術方案失敗時，嘗試其他合理替代方案。
- 不得因為進階功能困難而犧牲基本規格。
- 不得捏造測試結果、效能數據、AI 模型能力或未完成的功能。
- 不得強制推送、刪除既有使用者檔案或破壞 Git 歷史。
- 不得提交密碼、Token、API Key 或其他敏感資料。
- 需要破壞性操作、額外權限或重要系統設定變更時才要求使用者確認。

## 3. 老師要求的強制規格

### 3.1 大樓環境

- 大樓共 12 層。
- 樓層顯示為 1F、2F、3F、4F、5F、6F、7F、8F、9F、AF、BF、CF。
- 大樓具有三台電梯。
- 每台電梯最多搭載十人。
- 電梯每兩個時間單位可以移動一層樓。
- 整個系統最多出現 150 人。
- 達到人數上限後，1F 停止新增乘客。

### 3.2 乘客生成與行為

- 每個時間單位，1F 隨機出現 0～2 人。
- 乘客具有目的樓層。
- 在螢幕上顯示乘客時，以目的樓層作為符號。
- 乘客抵達目的樓層後，隨機停留 20～100 個時間單位。
- 停留時間結束後，有 80% 機率返回 1F。
- 返回 1F 後離開系統。
- 有 20% 機率前往 2F～BF 的其他樓層。
- 到達新樓層後，再次隨機停留 20～100 個時間單位。

注意：老師原始投影片將二次目的地寫為 2F～BF，不得擅自改成 2F～CF。

### 3.3 電梯運作

- 電梯必須具有樓層位置、載客數量、移動方向及運作狀態。
- 有人需要搭乘或離開電梯時，電梯必須停留。
- 最短停留時間為兩個時間單位。
- 停留時間為進出總人數乘以 0.7。
- 老師原始規格為無條件進入，不得直接改成只能搭乘同方向電梯。
- 電梯客滿時，不停留接載新乘客。
- 電梯客滿但有人需要下車時，仍必須停車。
- 乘客下車後，若有剩餘容量，可以依原始規格接載等待乘客。
- 電梯應顯示目前載客數量。
- 載客數量 0～9 以數字表示，10 人顯示為 A。

### 3.4 中央控制系統

當乘客不在 1F 時：

- 派遣最近且具備服務資格的電梯前往。

當乘客位於 1F 時：

- 依老師要求，由使用量最低的電梯開門。
- 必須處理電梯尚未抵達 1F 的情況。

電梯使用量：

- 老師原始公式為（人數＋3）×樓層。
- 即使電梯沒有乘客，移動也會產生使用量。
- 必須記錄每台電梯的累計使用量。

### 3.5 強制統計項目

- 總等待時間。
- 每個人平均等待時間。
- 每一台電梯的使用量。

所有統計結果必須來自實際模擬，而非隨機生成的展示數據。

## 4. 原始規格未明定的工程決策

以下為暫定實作假設，不是老師正式規定。

建立 docs/ASSUMPTIONS.md，逐項記錄，並將相關行為集中管理，方便日後修改。

- 150 人暫定為系統同時存在的人數上限，而非歷史累計生成數量。
- 初次從 1F 進入大樓的乘客，目的地暫定為隨機選擇 2F～CF。
- 乘客不可將目前所在樓層設定為目的地。
- 開門停留時間使用 max(2, ceil(進出總人數 × 0.7))。
- 電梯使用量暫定為每移動一層累加當時載客數＋3。
- 最近電梯暫以樓層距離判定。
- 距離相同時，依序比較累計使用量及固定電梯編號。
- 不得忽略車內乘客已登記的目的樓層。
- 電梯未載客且沒有工作時，進入 IDLE 狀態。
- 每次乘客開始候梯時記錄開始時間。
- 乘客登上電梯時，該次候梯事件結束。
- 額外區分每次候梯事件平均時間與每位乘客累計平均等待時間。
- 同一乘客不得同時存在於不同樓層、候梯佇列或電梯中。
- 同一樓層呼叫不得被無意義地重複派遣多台電梯。
- 每一個時間單位的事件處理順序必須固定並記錄。

不得將上述假設宣稱為老師已確認的要求。

## 5. 多模式系統架構

### Classic Mode

完整實作老師原始規格。

不得因為進階演算法、方向限制、特殊人流或最佳化機制改變原始行為。

必須可以獨立執行、驗收及測試。

### Advanced Mode

提供：

- 多種電梯調度演算法。
- 智慧最佳化策略。
- 不同大樓人流情境。
- 即時參數調整。
- 故障與維護模擬。
- 專業數據儀表板。

### Benchmark Mode

提供不依賴視覺介面的高速批次模擬，用於公平比較不同調度演算法。

### Sandbox Mode

允許使用者自由調整環境、乘客需求、電梯數量、容量、速度及各項參數。

所有偏離老師原始規格的設定必須明確標示。

## 6. 核心架構：離散時間模擬引擎

實作 Discrete-Time Simulation Engine。

每個時間單位按照明確且固定的順序處理：

1. 生成新的乘客。
2. 更新樓層內乘客的停留時間。
3. 產生新的乘梯請求。
4. 更新候梯佇列。
5. 更新電梯移動與開門狀態。
6. 處理乘客上下車。
7. 執行中央調度決策。
8. 更新統計數據。
9. 驗證系統不變量。
10. 更新畫面。

允許調整事件順序，但必須有明確文件及對應測試。

核心模擬時間不得依賴實際電腦執行速度。

暫停、加速及減速只能影響顯示速度，不能在相同設定與種子下改變模擬結果。

## 7. 資料結構與狀態機

### 7.1 Passenger

每個乘客至少具有：

- Unique ID。
- Current Floor。
- Destination Floor。
- Passenger State。
- Arrival Tick。
- Waiting Start Tick。
- Boarding Tick。
- Arrival at Destination Tick。
- Remaining Stay Time。
- Total Waiting Time。
- Total Travel Time。
- Assigned Elevator。
- Completed Trip Count。

### 7.2 乘客狀態

使用 Enum 與有限狀態機：

- WAITING
- BOARDING
- IN_ELEVATOR
- STAYING
- EXITED

如有必要，可增加其他明確定義的狀態。

### 7.3 Elevator

每台電梯至少具有：

- Elevator ID。
- Current Floor。
- Direction。
- Elevator State。
- Capacity。
- Onboard Passengers。
- Pending Stops。
- Assigned Requests。
- Remaining Movement Time。
- Remaining Door Time。
- Total Travel Distance。
- Total Usage。
- Completed Trips。
- Idle Time。
- Door Open Time。

### 7.4 電梯狀態

- IDLE
- MOVING_UP
- MOVING_DOWN
- DOOR_OPEN
- OUT_OF_SERVICE

確保狀態轉換具有明確條件，避免移動與開門同時發生。

### 7.5 Central Controller

建立獨立中央控制模組。

負責：

- 乘客請求管理。
- 電梯選擇。
- 請求分配。
- 重複派遣防止。
- 路線規劃。
- 電梯狀態監控。
- 公平性與長時間等待控制。
- 故障重新分配。
- 調度策略切換。

## 8. 多種電梯調度演算法

建立統一的調度策略介面，例如 IDispatchStrategy。

所有演算法共用相同的模擬環境與統計架構。

### 8.1 Teacher Baseline

完全遵循老師規則。

此演算法必須作為其他進階演算法的比較基準。

### 8.2 FCFS

First Come First Served。

依乘梯呼叫的先後順序分配服務。

### 8.3 Nearest Elevator

根據電梯距離選擇最近的可服務電梯。

必須處理容量及目前狀態。

### 8.4 SCAN

類似電梯式掃描演算法。

電梯沿目前方向服務符合條件的請求，到達端點後必要時反向。

### 8.5 LOOK

與 SCAN 類似，但只移動至當前方向最遠的有效請求樓層，避免不必要地移動至大樓端點。

### 8.6 Cost-Based Dispatch

設計可設定權重的多目標成本函數。

至少考慮：

- Estimated Time of Arrival。
- Passenger Load Ratio。
- Direction Conflict。
- Current Pending Stops。
- Cumulative Usage。
- Additional Travel Distance。
- Passenger Waiting Duration。

所有成本應經適當標準化，避免某一個量綱不合理地支配結果。

選擇具備服務資格且綜合成本最低的電梯。

加入 Aging Mechanism，避免低優先級乘客長時間無法獲得服務。

### 8.7 Predictive Dispatch

基於歷史乘客需求，預測未來短時間內各樓層的呼叫需求。

可使用：

- Moving Average。
- Exponential Moving Average。
- 滑動視窗。
- 樓層需求熱度。
- 時段需求分布。
- 上行及下行需求比例。

允許閒置電梯提前移動至預測需求較高的樓層。

必須將預測移動產生的額外成本納入統計。

不得將簡單統計預測誤稱為深度學習模型。

### 8.8 Adaptive Dispatch

根據系統目前狀況動態調整成本函數權重：

- 乘客大量排隊時，優先降低等待時間。
- 低需求時，優先降低不必要的移動。
- 電梯負載不均衡時，優先平衡使用量。
- 特定乘客等待過久時，提高服務優先級。

### 8.9 Reinforcement Learning（研究型延伸）

只有在核心功能及上述演算法穩定完成後才考慮實作。

可使用簡化的 Q-Learning。

明確定義：

- State Space。
- Action Space。
- Reward Function。
- Training Process。
- Exploration Strategy。
- Evaluation Protocol。

不得使用測試資料作為訓練資料。

不得在沒有實際訓練與驗證的情況下宣稱具有強化學習能力。

如果研究成本過高，可不實作，並如實說明原因。

## 9. 自動參數最佳化

建立成本函數權重的最佳化功能。

可採用：

- Grid Search。
- Random Search。
- Coordinate Search。
- Genetic Algorithm（選用）。

最佳化目標應綜合考慮：

- 平均候梯時間。
- P95 候梯時間。
- 最大候梯時間。
- 電梯累計使用量。
- 完成運送人數。
- 電梯工作量平衡程度。

使用獨立的訓練種子、驗證種子與最終測試種子。

不得只針對單一隨機種子調整權重後，宣稱演算法具有普遍優勢。

不得以降低完成運送人數的方式，製造較低平均等待時間的假象。

## 10. 人流與壓力測試情境

### Normal Traffic

按照老師規格隨機產生乘客。

### Morning Rush

大量乘客由 1F 前往高樓層。

### Evening Rush

大量乘客由高樓層返回 1F。

### Lunch Traffic

多個樓層之間產生交錯需求。

### Event Traffic

短時間內大量乘客集中於特定樓層。

### Low Traffic

低需求環境，主要測試移動效率。

### Overload

系統接近 150 人上限，測試等待時間、吞吐量及穩定性。

### Elevator Failure

其中一台電梯停止服務，重新分配其未完成請求。

故障處理需明確定義車內乘客如何安全轉移或等待恢復，禁止無故刪除乘客。

### Custom Scenario

使用者自行設定：

- 電梯數量。
- 乘客上限。
- 乘客生成率。
- 樓層需求分布。
- 電梯速度。
- 電梯容量。
- 開門時間。
- 停留時間分布。
- 故障機率。

進階情境不得影響 Classic Mode 的基本規格。

## 11. UI/UX 設計

使用 PDCurses 或 ncurses 建立專業的 Terminal User Interface。

雖然 Project B 投影片沒有明確指定必須使用 curses，但建議與 Project A 維持一致的終端機技術。

禁止只使用 cout 不斷輸出大量文字作為最終介面。

### 11.1 主選單

- Classic Mode
- Advanced Mode
- Algorithm Benchmark
- Sandbox Mode
- Load Simulation
- Settings
- Help
- Exit

### 11.2 大樓視覺化

至少呈現：

- 12 層樓的垂直結構。
- 三台電梯的獨立井道。
- 電梯即時位置。
- 電梯移動方向。
- 電梯開門及關門狀態。
- 電梯目前載客數量。
- 電梯目前目標樓層。
- 電梯內乘客目的地。
- 各樓層等待乘客。
- 各樓層停留人數。
- 各樓層需求熱度。

使用不同符號或顏色表示不同狀態。

### 11.3 即時 Dashboard

顯示：

- Simulation Tick。
- Active Passengers。
- Waiting Passengers。
- Average Waiting Time。
- P95 Waiting Time。
- Maximum Waiting Time。
- Completed Trips。
- Throughput。
- Total Usage。
- Elevator Utilization。
- Current Dispatch Algorithm。
- Traffic Scenario。

### 11.4 電梯詳細資訊

分別顯示三台電梯的：

- 現在樓層。
- 目標樓層。
- 載客率。
- 行進方向。
- 累計移動距離。
- 累計使用量。
- 完成運送數量。
- 目前工作佇列。

### 11.5 視覺風格

採用智慧大樓控制中心、機場營運中心或工業監控系統的設計風格。

- 深色背景。
- 清楚的資訊階層。
- 即時更新。
- 避免畫面閃爍。
- 避免文字重疊。
- 支援終端機尺寸變化。
- 提供緊湊模式。
- 支援無色終端機。
- 不依賴可能造成字元寬度錯誤的 Emoji。
- 在終端機尺寸不足時提供合理的分頁或資訊折疊。

## 12. 即時互動控制

保留老師提出的選用操作：

- 1～9、A～C：在對應樓層新增一個需要使用電梯的人。
- -：移除一名乘客。
- R：所有電梯瞬間返回 1F。

進一步支援：

- SPACE：暫停及繼續。
- N：單回合執行。
- +：加速。
- M：切換調度演算法。
- F：切換人流情境。
- E：觸發電梯故障。
- I：檢視乘客或電梯資訊。
- S：儲存模擬狀態。
- L：載入模擬狀態。
- H：顯示操作說明。
- Q：退出。

避免按鍵功能衝突，例如 A、B、C 必須保留作為樓層輸入。

對於移除乘客及瞬間返回 1F 等人工干預操作，必須：

- 維持乘客資料一致性。
- 正確清除或重新分配相關請求。
- 不造成乘客重複或憑空消失。
- 記錄事件及統計影響。
- 明確標記包含人工干預的實驗結果。

## 13. 即時數據分析

建立完整統計模組。

至少記錄：

- Total Waiting Time。
- Mean Waiting Time。
- Median Waiting Time。
- P90 Waiting Time。
- P95 Waiting Time。
- P99 Waiting Time。
- Maximum Waiting Time。
- Mean Travel Time。
- Completed Trips。
- Completed Passengers。
- Unfinished Requests。
- Throughput。
- Elevator Utilization。
- Average Load Factor。
- Total Travel Distance。
- Empty Travel Distance。
- Door Operation Count。
- Cumulative Usage。
- Load Balance。
- Request Starvation。
- Queue Length。

對老師指定的使用量公式，可作為 Energy Proxy。

不得直接宣稱該公式可以準確換算實際電梯耗電量。

提供：

- ASCII 即時折線圖。
- 樓層需求熱力圖。
- 各電梯使用量比較。
- 等待時間分布。
- CSV 匯出。
- JSON 實驗結果匯出。
- 模擬事件紀錄。

## 14. Benchmark 與科學實驗

實作 Headless Simulation，不依賴 curses。

可透過命令列指定：

- Algorithm。
- Random Seed。
- Simulation Ticks。
- Scenario。
- Passenger Limit。
- Number of Runs。
- Output Directory。

建立公平且可重現的演算法比較機制。

### 14.1 公平性要求

- 使用相同初始條件。
- 使用相同模擬時間。
- 使用相同外部乘客到達事件。
- 盡可能預先生成乘客目的地、停留時間及後續行程偏好。
- 不因演算法呼叫隨機數的順序不同而改變外部需求。
- 使用多個獨立隨機種子。
- 明確區分受容量限制而拒絕或延遲生成的乘客。
- 追蹤模擬結束時尚未完成的請求。
- 如有需要，設定停止生成後的清空階段。

只使用相同亂數種子並不足以保證公平比較，應將外部人流隨機數與演算法內部隨機數分離。

### 14.2 實驗規模

建議每種主要演算法與人流情境：

- 至少 30 個獨立隨機種子。
- 每次至少 10,000 個模擬時間單位。
- 視執行效能合理調整。
- 保存實際種子、參數、Git Commit 及結果。

### 14.3 統計比較

計算：

- 平均值。
- 標準差。
- 中位數。
- 百分位數。
- 95% 信賴區間。
- 相較 Teacher Baseline 的改善幅度。
- 同一隨機種子下的配對差異。
- 不同人流情境下的穩定性。

使用實際數據繪製比較圖表。

不得預先設定 Cost-Based、Predictive 或 Adaptive 演算法必須勝出。

若進階演算法表現較差，應分析原因並保留真實結果。

## 15. 技術架構

核心語言採用 C++17。

優先使用：

- STL。
- std::vector。
- std::array。
- std::queue。
- std::deque。
- std::priority_queue。
- std::mt19937。
- std::chrono。
- RAII。
- Enum。
- Struct / Class。
- CMake。
- CTest。

如有必要，可使用 Python 進行離線數據分析與繪圖，但核心電梯模擬必須由 C++ 完成。

核心模擬引擎、調度演算法、資料統計及 UI 必須相互分離。

優先支援 Windows + PDCurses，並提供 Linux + ncurses 相容版本。

在沒有 curses 函式庫的環境，也應可以編譯 Headless Benchmark 與測試程式。

建議目錄：

    code-final-b/
    ├── src/
    │   ├── core/
    │   ├── entities/
    │   ├── simulation/
    │   ├── dispatcher/
    │   ├── algorithms/
    │   ├── prediction/
    │   ├── optimization/
    │   ├── scenarios/
    │   ├── analytics/
    │   ├── ui/
    │   └── main.cpp
    ├── include/
    ├── tests/
    ├── benchmarks/
    ├── experiments/
    ├── scripts/
    ├── docs/
    ├── .github/workflows/
    ├── CLAUDE.md
    ├── CMakeLists.txt
    ├── README.md
    └── .gitignore

允許根據實際需求調整目錄，但不得過度工程化或加入大量沒有用途的抽象層。

## 16. 測試與品質保證

建立單元測試、整合測試、壓力測試及回歸測試。

### 16.1 基礎測試

至少驗證：

- 12 層樓的索引轉換正確。
- 1F～CF 顯示正確。
- 三台電梯初始化正確。
- 電梯每兩個時間單位移動一層。
- 電梯不可超出樓層範圍。
- 電梯容量不得超過 10 人。
- 滿載時不得接收額外乘客。
- 滿載時仍能正確卸載乘客。
- 乘客可到達目的樓層。
- 乘客停留時間為 20～100。
- 80% 返回 1F、20% 前往其他樓層的機率邏輯正確。
- 二次目的地符合 2F～BF。
- 返回 1F 的乘客正確離開系統。
- 150 人上限正確執行。
- 電梯停留時間計算正確。
- 電梯使用量計算正確。
- 總等待時間及平均等待時間正確。

### 16.2 調度測試

- 所有電梯閒置。
- 三台電梯距離相同。
- 最近電梯已客滿。
- 同一樓層多人等待。
- 多個樓層同時呼叫。
- 1F 大量乘客排隊。
- 電梯正在移動時出現新請求。
- 電梯具有多個目的樓層。
- 電梯上行及下行的方向轉換。
- 乘客等待時間過長。
- 一台電梯故障。
- 故障恢復後重新加入系統。
- 切換演算法後不遺失既有乘客。

### 16.3 系統不變量

每個時間單位驗證：

- Active Passenger Count 不得超過上限。
- 任一電梯載客數不得超過容量。
- 每個乘客只能具有一個有效位置及狀態。
- 任一乘客不得同時存在於多台電梯。
- 乘客 ID 不得重複。
- 所有目的樓層均有效。
- 所有計時器及等待時間不得不合理地為負值。
- 系統總乘客數量符合生成、離開及人工移除紀錄。
- 乘客請求不可無故消失。
- 電梯不得同時開門與移動。

### 16.4 進階測試

- 零乘客情境。
- 單一乘客完整生命週期。
- 150 人滿載情境。
- 長時間壓力測試。
- 不同隨機種子。
- 相同種子及設定重現相同結果。
- 存檔及讀檔後結果一致。
- 終端機尺寸變動。
- 模擬暫停及恢復。
- 操作速度變化不影響核心模擬結果。
- Classic Mode 不受 Advanced Mode 影響。
- Headless 與 UI 模式在相同設定下結果一致。
- 無明顯記憶體洩漏。
- 無無限迴圈或不合理的永久等待。

在工具鏈支援時使用 AddressSanitizer、UndefinedBehaviorSanitizer 及編譯器警告。

實際執行測試及修復問題，不得只建立測試檔案卻沒有執行。

## 17. 效能最佳化

優先採取合理且可維護的最佳化方法：

- 以資料結構直接定位乘客。
- 避免每回合不必要地掃描全部物件。
- 使用明確的請求佇列。
- 避免重複計算電梯成本。
- 使用增量更新統計數據。
- 分離模擬更新及畫面更新。
- Headless Mode 不執行任何終端機繪圖。
- 避免無限制累積事件紀錄。
- 對效能瓶頸進行實際 profiling。

每項最佳化應具備實際測試依據。

不得為追求效能而破壞模擬正確性。

## 18. GitHub 與 CI/CD

- 自主檢查 Repository 狀態。
- 若 Repository 為空，建立必要的首次 Commit。
- 使用具描述性的 Git Commit Message。
- 分階段提交可驗證的程式碼。
- 建立 GitHub Actions。
- 自動執行 CMake 編譯及 CTest。
- 優先建立 Windows 與 Linux 測試矩陣。
- 不提交 build cache、暫存檔或敏感資料。
- 預設使用開發分支。
- 推送開發分支前確認 GitHub 驗證及權限。
- 直接修改或合併 main 分支前取得使用者同意。
- 完成後列出實際 Commit SHA、分支及 CI 狀態。
- 不得宣稱尚未執行的 CI 測試已經通過。

## 19. 文件與課程交付

建立：

- README.md：安裝、編譯、執行、功能及操作方式。
- CLAUDE.md：後續 AI 開發規範。
- docs/REQUIREMENTS.md：老師原始規格及驗收對照表。
- docs/ASSUMPTIONS.md：規格歧義及暫定工程決策。
- docs/ARCHITECTURE.md：系統架構及資料結構。
- docs/STATE_MACHINES.md：乘客與電梯狀態機。
- docs/ALGORITHMS.md：調度演算法原理及時間複雜度。
- docs/BENCHMARK_PROTOCOL.md：公平比較與實驗規範。
- docs/BENCHMARK_REPORT.md：實際演算法比較結果。
- docs/TEST_REPORT.md：實際測試結果。
- docs/DEVELOPMENT_LOG.md：開發問題、決策及解決方式。
- docs/USER_MANUAL.md：使用者操作指南。
- docs/AI_DISCLOSURE.md：AI 使用範圍及完整對話紀錄保存指引。
- docs/DEMO_SCRIPT.md：展示流程及錄影講稿。

README 與報告優先使用繁體中文，程式命名及技術介面採用英文。

老師要求：

- 說明實作內容。
- 說明遇到的問題及解決方式。
- 說明學到的知識。
- 說明組員分工。
- 繳交完整 AI 對話紀錄，可使用網址或 PDF。
- 繳交程式碼。
- 繳交 Demo 錄影檔。

不得捏造人類學習心得、組員分工或實際操作過程。

開發摘要不能替代完整 AI 對話紀錄。

## 20. 開發順序

### Phase 1：Foundation

環境檢查、需求文件、CMake、Git、基礎資料結構。

### Phase 2：Simulation Engine

乘客生命週期、電梯狀態機、時間引擎、統計模組。

### Phase 3：Classic Mode

完成老師全部基本規格，執行單元測試及整合測試。

### Phase 4：Terminal UI

建立大樓畫面、電梯動畫、乘客顯示、操作介面及 Dashboard。

### Phase 5：Advanced Scheduling

實作 FCFS、Nearest、SCAN、LOOK、Cost-Based 及 Predictive Dispatch。

### Phase 6：Adaptive Optimization

加入適應性調度、自動參數最佳化及不同人流情境。

### Phase 7：Benchmark

建立 Headless Mode、執行多種子公平比較、匯出實際數據及產生圖表。

### Phase 8：Quality Assurance

全面 Debug、邊界測試、壓力測試、效能最佳化及獨立自我審查。

### Phase 9：Delivery

完成 README、技術文件、Git 提交、CI 驗證、Demo 腳本與報告素材。

每個 Phase 完成後必須立即執行驗收，不得累積大量未經驗證的程式碼。

若工作階段或上下文容量不足，將真實開發狀態、未完成事項及下一步寫入開發日誌，方便後續接續。

## 21. 開發優先順序

P0：老師全部基本規格。

P1：穩定的模擬引擎、狀態機、測試、終端機介面。

P2：多演算法調度、即時統計、Headless Benchmark。

P3：預測調度、適應性策略、自動參數最佳化。

P4：高階視覺化、特殊情境及其他創新功能。

P5：強化學習等研究型延伸。

正確性及規格符合度優先於功能數量。

不得在 Classic Mode 尚未完成時，投入大量時間於研究型功能。

## 22. Definition of Done

只有在以下條件滿足時，才能宣告對應功能或專案完成：

- 老師基本規格全部具有可驗收的實作。
- Classic Mode 可以獨立執行。
- 模擬時間及乘客狀態正確。
- 電梯調度可實際運作。
- 進階演算法可獨立切換及測試。
- 核心程式可成功編譯。
- 必要測試全部通過。
- UI 可實際操作。
- 數據可匯出。
- Benchmark 結果可重現。
- 不同演算法使用公平的比較條件。
- 已知問題如實記錄。
- 安裝及操作文件完整。
- Git Commit 歷史清楚。
- 尚未完成事項明確標示。

## 23. 最終回報

以繁體中文提供：

1. 實際完成的功能。
2. 未完成的功能。
3. 老師規格符合度。
4. 工程假設與待確認事項。
5. 系統架構。
6. 各調度演算法原理。
7. 實際編譯結果。
8. 實際測試結果。
9. 實際 Benchmark 數據。
10. 相較 Teacher Baseline 的改善幅度。
11. 效能瓶頸及最佳化成果。
12. 已知問題。
13. 安裝與執行指令。
14. Git 分支、Commit SHA 及 CI 資訊。
15. AI 使用揭露及課程報告準備事項。

現在開始實際開發。不要僅回覆開發計畫，請在可用權限與工具範圍內自主執行上述任務。