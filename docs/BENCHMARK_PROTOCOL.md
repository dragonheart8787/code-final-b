# 公平比較與實驗規範

## 條件

- 相同初始狀態：三台車在 1F、使用量 0；情境的預置人口由種子決定。
- 相同模擬時間：每次 10,000 時間單位。
- 相同外部需求：對每個 (情境, 種子)，到達時間、人數、目的地、停留長度與返回偏好
  與演算法無關（見 ARCHITECTURE「隨機性與公平性」）。測試
  `experiments.offered_demand_is_identical_for_all_algorithms` 檢查此性質。
- 演算法本身不使用隨機數。

## 不完全公平之處（解讀時必須考慮）

1. **150 人上限**：吞吐低的演算法較常滿員，拒絕更多外部到訪者。`offered` 相同，
   `admitted`／`rejected` 不同，兩者都記錄。
2. **內生需求**：乘客抵達樓層後才開始停留，送得快的演算法會更早產生下一趟請求。
3. **存活偏差**：只看「已完成」的候梯時間會偏袒讓人一直等的策略，因此主要指標採
   `mean_wait_with_pending`（含結束時仍在等的人），並一併報告完成趟次與未完成請求。

## 種子分配

| 用途 | 種子 |
|---|---|
| 權重搜尋訓練 | 1000–1005 |
| 權重搜尋驗證 | 2000–2009 |
| 最終測試／主實驗 | 3000–3029 |

預設權重沒有依測試種子調整。

## 實驗組

| 目錄（`experiments/results/`） | 內容 |
|---|---|
| `main/` | 8 演算法 × 8 情境 × 30 種子 × 10,000 |
| `drain/` | normal、morning、overload；結束後停止到達，清空剩餘請求（上限 20,000） |
| `load_sweep/` | normal，到達機率 10%～100%，各 10 種子 |
| `optimize_cost/` | Cost-Based 權重搜尋（normal、low、lunch，各 5,000 單位，149 個候選） |

`custom` 情境的預設值與 normal 相同，主實驗不重複列入。

## 統計方法

- 每組：平均、標準差、最小、P25、中位數、P75、最大、平均的 95% 信賴區間（Student t）。
- 與 Teacher Baseline：同種子配對差異及其 95% 信賴區間、勝出種子數、
  改善百分比（正值代表較好）。
- 多重比較沒有做校正；差距小於 1% 的結果不應當作實質差異。

## 重現

```
cmake -S . -B build
cmake --build build --config Release
python scripts/run_experiments.py build/bin/Release/elevate_cli.exe   # Linux: build/bin/elevate_cli
python scripts/make_charts.py
```

每筆結果的 `commit` 欄是 CMake 設定當下的版本。在同一版程式上重跑，主實驗的 1920 筆
除 `commit` 欄外完全相同（已實際驗證）。另以 Linux g++ 15 重跑主實驗，1920 筆也與
Windows MSVC 的結果完全相同。這是本次兩組工具鏈的實測，不保證任何編譯器或最佳化旗標
（例如啟用 FMA 時 Cost 系列的浮點運算可能不同）都一致。
