# 演算法比較結果

資料：`experiments/results/`，程式版本 `dec7042`，測試種子 4000–4029。方法與預先登記見
[BENCHMARK_PROTOCOL.md](BENCHMARK_PROTOCOL.md)。完整表格（次要指標、對兩種 Teacher
變體的改善幅度、勝出次數）在 [experiments/results/tables.md](../experiments/results/tables.md)。
除特別註明外為 30 個種子的平均，時間單位為模擬 tick。

**本報告中的 Teacher 一律指明變體**：

- **Teacher or_unloading**（`designated_or_unloading`，預設）：非指定車在 1F 有人下車時，
  開門瞬間可同時載客。
- **Teacher designated_only**：只有指定車能在 1F 載客（上一輪的唯一行為）。

「改善 X%」永遠寫成「相對哪一種變體」。

## 1. 結論摘要

1. AI 審查（claude.ai 上的另一個 Claude 對話，非人類審查）的意見成立。五個壅塞情境中，B3 占兩個基準差距的 **97%～100%**（預先登記的判定
   全部為「支持」）。
2. **相對 Teacher or_unloading，壅塞情境下其他策略幾乎沒有優勢**：normal、lunch、
   overload 中除 FCFS（normal、overload 約 +9.5%）外都沒有實質改善；morning、failure
   中 FCFS 以外的改善在 3.4% 以內（FCFS 在 failure +7.8%、在 morning −29.8%）。
3. 相對 Teacher or_unloading 的明顯改善只出現在非壅塞情境：evening 與 low 的
   LOOK／Cost／Predictive／Adaptive 約 +33%～+37%，event 約 +9%～+10%。
4. 相對 Teacher designated_only，7 策略 × 8 情境 56 格全部改善 23.5%～57.8%。這個數字
   主要反映該 1F 解讀的代價，**不能當作調度演算法的優劣**。

## 2. 主要指標：平均候梯時間（含未完成）

![平均候梯](../experiments/results/charts/mean_wait.svg)

| 策略 | normal | morning | evening | lunch | event | low | overload | failure |
|---|---|---|---|---|---|---|---|---|
| **Teacher or_unloading** | 117.9 | 34.4 | 12.7 | 96.8 | 30.8 | 9.6 | 120.3 | 129.4 |
| **Teacher designated_only** | 183.5 | 77.2 | 18.1 | 145.2 | 49.5 | 14.4 | 185.0 | 194.7 |
| FCFS | 106.7 | 44.6 | 13.3 | 95.9 | 36.0 | 11.0 | 108.9 | 119.3 |
| Nearest | 117.5 | 33.7 | 10.3 | 97.0 | 29.4 | 7.6 | 119.9 | 127.6 |
| SCAN | 120.1 | 35.1 | 11.0 | 100.8 | 31.6 | 7.4 | 122.9 | 131.2 |
| LOOK | 117.7 | 33.5 | 8.5 | 97.6 | 28.1 | 6.1 | 120.5 | 127.4 |
| Cost-Based | 117.8 | 33.5 | 8.6 | 97.3 | 27.7 | 6.2 | 120.3 | 127.8 |
| Predictive | 118.0 | 33.2 | 8.5 | 97.1 | 27.8 | 6.1 | 119.9 | 127.7 |
| Adaptive | 118.0 | 33.3 | 8.5 | 97.4 | 27.7 | 6.1 | 120.1 | 127.7 |

95% 信賴區間半寬見 tables.md（非 Teacher designated_only 各格皆小於 0.7）。

### 相對 Teacher or_unloading 的改善幅度

`~`：配對差異的 95% CI 包含 0。依登記規則，另將絕對值小於 1% 視為無實質差異。

| 策略 | normal | morning | evening | lunch | event | low | overload | failure |
|---|---|---|---|---|---|---|---|---|
| FCFS | +9.5% | −29.8% | −4.1% | +1.0% | −16.9% | −14.6% | +9.5% | +7.8% |
| Nearest | +0.4% ~ | +2.0% | +19.4% | −0.2% ~ | +4.5% | +20.7% | +0.4% ~ | +1.4% |
| SCAN | −1.9% | −2.2% | +13.3% | −4.2% | −2.4% | +22.7% | −2.1% | −1.4% |
| LOOK | +0.1% ~ | +2.5% | +33.5% | −0.8% | +8.8% | +36.7% | −0.1% ~ | +1.5% |
| Cost-Based | +0.0% ~ | +2.6% | +32.9% | −0.5% ~ | +10.0% | +35.9% | +0.0% ~ | +1.2% |
| Predictive | −0.1% ~ | +3.4% | +33.5% | −0.3% ~ | +9.9% | +36.1% | +0.4% ~ | +1.3% |
| Adaptive | −0.1% ~ | +3.0% | +33.6% | −0.6% | +10.0% | +36.4% | +0.2% ~ | +1.3% |

lunch 的 FCFS 未四捨五入時小於 1%。56 格中：實質較好 30、實質較差 10、無實質差異 16。

### 相對 Teacher designated_only 的改善幅度

| 策略 | normal | morning | evening | lunch | event | low | overload | failure |
|---|---|---|---|---|---|---|---|---|
| FCFS | +41.8% | +42.2% | +26.9% | +34.0% | +27.2% | +23.5% | +41.1% | +38.8% |
| Nearest | +36.0% | +56.4% | +43.4% | +33.2% | +40.5% | +47.0% | +35.2% | +34.5% |
| SCAN | +34.5% | +54.5% | +39.1% | +30.6% | +36.2% | +48.4% | +33.5% | +32.6% |
| LOOK | +35.9% | +56.6% | +53.3% | +32.8% | +43.2% | +57.8% | +34.9% | +34.6% |
| Cost-Based | +35.8% | +56.7% | +52.9% | +33.0% | +44.0% | +57.2% | +35.0% | +34.4% |
| Predictive | +35.7% | +57.0% | +53.3% | +33.1% | +43.9% | +57.4% | +35.2% | +34.4% |
| Adaptive | +35.7% | +56.8% | +53.4% | +32.9% | +43.9% | +57.5% | +35.1% | +34.4% |

## 3. B3 的影響與預先登記的判定

Teacher or_unloading 相對 Teacher designated_only，主要指標配對差異（負值＝等待變短），
八個情境的 95% CI 都不含 0：

| | normal | morning | evening | lunch | event | low | overload | failure |
|---|---|---|---|---|---|---|---|---|
| 差異 | −65.6 | −42.9 | −5.4 | −48.4 | −18.7 | −4.8 | −64.6 | −65.3 |
| 改善 | +35.8% | +55.5% | +29.7% | +33.3% | +37.7% | +33.2% | +34.9% | +33.6% |

判定：占比 = (W_designated_only − W_or_unloading) / (W_designated_only − W_參照)。

| 情境（* 壅塞） | 占比（參照 Nearest，判定用） | 占比（參照 LOOK，僅列出） | 判定 |
|---|---|---|---|
| normal * | 99% | 100% | 支持 |
| morning * | 98% | 98% | 支持 |
| lunch * | 100% | 102% | 支持 |
| overload * | 99% | 100% | 支持 |
| failure * | 97% | 97% | 支持 |
| evening | 69% | 56% | 非壅塞，不判定 |
| event | 93% | 87% | 非壅塞，不判定 |
| low | 71% | 58% | 非壅塞，不判定 |

非壅塞情境中 Teacher or_unloading 仍落後 LOOK 一段（low 9.6 對 6.1）。這部分在新規則下
依然存在，推測與 1F 指定車的選擇與等待（B4、B5）有關，本次沒有檢驗。

壅塞時新規則幾乎等同取消 1F 的專屬限制，推測是因為抵達 1F 的電梯多半載有返回的乘客；
沒有另外量測符合條件的停靠比例。Normal 情境的平均載客率由 designated_only 的 58% 回到
or_unloading 的 90%（與 Nearest 相同），空車移動由 399 層降到 15 層。

## 4. 次要指標

### P95 候梯（相對 Teacher or_unloading）

- morning：**所有其他策略的 P95 都比 Teacher or_unloading 差**（−6.6%～−16.7%）：
  Teacher or_unloading 104，其他 111～121。
- lunch：SCAN、LOOK、Cost、Predictive、Adaptive 較差（−3.3%～−9.4%）；Nearest −1.5% 但
  CI 含 0；只有 FCFS 較好（+23.1%）。
- evening、low：LOOK 系列好約 35%～37%；event 好約 8%～12%。
- normal、overload：除 FCFS（約 +25%）與 SCAN（約 −1.7%）外沒有實質差異。

### 完成趟次與拒絕人數

相對 Teacher or_unloading，壅塞情境中 FCFS 以外各策略的趟次差異在 −2.9%～+0.8%；
FCFS 在 normal／overload／failure 多 4%～6%，在 morning 少 7.3%。相對
Teacher designated_only，壅塞情境趟次多 14.7%～40.2%，拒絕人數也較少。

### 使用量（越小越省）

| 策略 | normal | morning | evening | lunch | event | low | overload | failure |
|---|---|---|---|---|---|---|---|---|
| Teacher or_unloading | 92813 | 89178 | 41673 | 92421 | 74062 | 42034 | 93004 | 84544 |
| Teacher designated_only | 70560 | 76981 | 37223 | 77116 | 71675 | 37991 | 70904 | 65666 |
| LOOK | 93117 | 89766 | 44842 | 92209 | 74945 | 44994 | 92916 | 85465 |
| Cost-Based | 93073 | 89890 | 45153 | 92164 | 74541 | 45500 | 93196 | 85342 |
| FCFS | 106230 | 100874 | 47156 | 95777 | 80950 | 47536 | 106383 | 96170 |

- 相對 Teacher or_unloading：壅塞情境中 LOOK／Cost 使用量幾乎相同（±1.1% 內）；
  evening、low 多 7%～8%；FCFS 多 3.6%～14.5%。
- 相對 Teacher designated_only：其他策略都用得更多（它運得少，總量也低）。

每完成一趟的使用量（描述性）：

| 策略 | normal | morning | evening | lunch | event | low | overload | failure |
|---|---|---|---|---|---|---|---|---|
| Teacher or_unloading | 11.88 | 10.43 | 19.20 | 10.12 | 13.64 | 18.74 | 11.88 | 11.93 |
| Teacher designated_only | 12.01 | 11.14 | 17.18 | 10.87 | 13.26 | 16.97 | 11.98 | 12.08 |
| LOOK | 11.91 | 10.43 | 20.64 | 10.16 | 13.81 | 20.05 | 11.88 | 11.97 |

使用量公式只是能耗代理指標（energy proxy），不能換算成實際耗電量。

## 5. 老師的人流超過運能

![負載與候梯時間](../experiments/results/charts/load_mean_wait.svg)

到達機率 25% 時沒有人被拒絕，40% 時已開始拒絕（Teacher or_unloading 平均每次 427 人、
Teacher designated_only 1,272 人）。超過約 40% 後曲線趨平：候梯時間由 150 人上限與運能
決定。在 25% 時 Teacher designated_only 已明顯偏高（48.3，Teacher or_unloading 16.0、
LOOK 14.8）。

## 6. 其他觀察

### FCFS

normal／overload／failure 中平均候梯最短（相對 Teacher or_unloading +7.8%～+9.5%），
但 morning、event、low 明顯較差（−14.6%～−29.8%），使用量最高。它不順路停靠，停靠次數
少（normal 開門 3,589 次，Nearest 4,404 次）、載客率 98%。原因由指標推得，沒有做消去實驗。

### Cost-Based、Predictive、Adaptive

與 LOOK 差距很小。low 情境 Cost-Based 的使用量分配較平均（變異係數 0.004，LOOK 0.027）。
Predictive 的預停在 low 情境沒有降低候梯時間（6.15 對 Cost-Based 6.17），卻多移動
1,094 層、使用量多 7.0%。

### 清空階段

drain（normal、morning、overload）27 組全部 30/30 次清空，平均約 390～1,120 單位。

## 7. 權重最佳化

訓練與驗證種子不變，最終測試改用 4000–4029；目標函數改以 Teacher or_unloading 正規化。
149 個候選，訓練目標值 0.8426 → 0.8205，驗證 0.8549 → 0.8453。選出：wEta 0.486、
wLoad 0.286、wDirection 0.491、wStops 0.132、wUsage 0.279、wDistance 0.761、
wWaiting 2.490、agingThreshold 166。

測試目標值：預設 0.848、選出 0.839（約 1.1%）。配對差異（選出 − 預設）：

| 情境 | 主要指標 | 95% CI | P95 | 95% CI | 使用量 | 95% CI |
|---|---|---|---|---|---|---|
| normal | −0.25 | [−0.87, 0.37] | −2.7 | [−5.7, 0.3] | +139 | [−135, 414] |
| low | +0.05 | [−0.05, 0.15] | +0.67 | [0.21, 1.12] | −620 | [−734, −506] |
| lunch | −0.54 | [−1.17, 0.09] | −11.0 | [−18.6, −3.3] | +197 | [−15, 408] |

主要指標三個情境都沒有差異。次要指標有好有壞：lunch P95 改善約 4.3%、low 使用量
約 −2.8%、low P95 略差。程式保留原預設權重。

## 8. 效能（上一輪量測，本次修改後未重新量測）

`elevate_perf 200000`，Windows、MSVC Release、單執行緒、Overload，ticks/秒：

| 演算法 | 最佳化前（含驗證） | 最佳化後（含驗證） | 關閉驗證 |
|---|---|---|---|
| teacher | 142,179 | 461,159 | 2,435,024 |
| nearest | 128,972 | 397,561 | 2,112,671 |
| look | 130,915 | 450,402 | 1,906,558 |
| cost | 120,287 | 262,267 | 818,731 |
| adaptive | 112,123 | 287,295 | 992,790 |

瓶頸是每回合的不變量檢查（原用 `std::set`）。量測有約 ±20% 起伏。本次重新量過記憶體：
10 萬～1000 萬回合峰值約 12 MB。

## 9. 與上一輪結論的差異

| 上一輪的說法 | 現在 |
|---|---|
| 非 Teacher 策略在所有情境都比 Teacher 好 23.9%～57.7% | 只對 Teacher designated_only 成立。相對 Teacher or_unloading，壅塞情境大多沒有實質差異，部分指標更差 |
| Nearest 與 Teacher 差約 36%「可粗略視為 1F 規則的代價」 | 本次直接量測：B3 占壅塞情境差距的 97%～100% |
| 壅塞時 LOOK／Cost 每趟使用量低於 Teacher | 只對 Teacher designated_only 成立；相對 Teacher or_unloading 幾乎相同 |
| 總使用量 Teacher 最低 | 只對 Teacher designated_only 成立 |
| 權重最佳化只改善目標值 0.2% | 約 1.1%，主要指標仍無差異 |
| FCFS 飽和時最好、Predictive 預停不划算、人流超過運能 | 不變 |

## 10. 限制

- 兩種變體都是**對老師規格的解讀**，哪一種正確尚未經老師確認。
- 單一建築參數（12 層、3 車、容量 10）；乘客一律無條件進入。
- 沒有多重比較校正。情境參數是自訂的，不是實測人流。
- evening、event、low 沒有人被拒絕，完成趟次主要受需求限制。
- 登記後、正式實驗前，檢查 UI 版面時看過一次小型 benchmark（seed 7 起 5 個種子 ×
  3,000）；之後沒有更改任何登記內容。
