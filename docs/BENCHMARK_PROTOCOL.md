# 公平比較與實驗規範

## 預先登記：Teacher 1F 規則敏感度（2026-12-08）

本節在實作新規則與執行任何新實驗**之前**提交。看到結果後不得再修改下列規則、指標、
種子或判定方式；不論結果如何都照實保留。本節以下的舊內容描述上一輪實驗（種子
3000–3029），待本輪完成後更新。

### 起因

審查意見：壅塞情境中 Teacher 與其他策略的差距主要來自 ASSUMPTIONS B3（非指定車在 1F
一律不載客）。上一輪結果已經看過；本輪檢驗這個說法。

### 兩種 Teacher 變體（設定 `lobbyBoardingRule`）

| 值 | 結果中的標籤 | 1F 行為 |
|---|---|---|
| `designated_or_unloading`（新預設） | `teacher_or_unloading` | 指定車照常。非指定車**本次停靠 1F 有人下車**時，開門瞬間可依容量與 FIFO 載客；沒有人下車就不開門。開門期間後到的人只有指定車能收。 |
| `designated_only` | `teacher_designated_only` | 上一輪的行為：只有指定車能在 1F 載客。 |

此設定只影響 Teacher 策略在 1F 的行為。指定車的選擇方式與其他策略完全不變。

### 指標

- **主要指標**：`mean_wait_with_pending`。
- 次要指標：`p95_wait`、`completed_trips`、`total_usage`、`rejected`。
- 其他欄位僅供描述，不作為結論依據。

### 種子與實驗

| 實驗 | 內容 | 種子 |
|---|---|---|
| 主實驗 | 8 情境 × （2 種 Teacher 變體 + 7 種其他策略）× 30 種子 × 10,000 | **4000–4029** |
| drain | normal、morning、overload，清空上限 20,000 | 4000–4029 |
| load sweep | normal，到達機率 10、25、40、55、70、85、100% | 4000–4009 |
| 權重最佳化最終測試 | normal、low、lunch，5,000 單位 | 4000–4029 |
| 權重最佳化訓練／驗證 | 不變 | 1000–1005／2000–2009 |

3000–3029 已經看過，不再作為測試集。唯一例外：可用它做**程式等價性檢查**（確認其他策略
與 `designated_only` 的輸出和上一輪逐筆相同），不用於任何結論。

權重最佳化的目標函數以 Teacher 做正規化，本輪使用新預設
（`designated_or_unloading`），因此選出的權重可能與上一輪不同。

### 比較與判定

- 每個非 Teacher 策略**分別**對兩種 Teacher 變體計算改善幅度。
  越小越好的指標：(基準平均 − 策略平均) / 基準平均；完成趟次反向。正值代表策略較好。
- 同種子配對差異與其 95% t 信賴區間；區間不含 0 才稱有差異。改善幅度絕對值小於 1%
  不視為實質差異。不做多重比較校正。
- 審查說法的檢驗：壅塞情境定義為 normal、morning、lunch、overload、failure。
  以 Nearest 為參照，計算主要指標的
  `B3 占比 = (W_designated_only − W_or_unloading) / (W_designated_only − W_nearest)`。
  占比大於 50% 視為支持「主要來自 B3」。LOOK 作為參照的占比一併列出，但不用於判定。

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
