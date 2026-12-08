# 後續 AI 開發規範

## 專案

Elevate：C++17 離散時間電梯模擬。原始規格在 `docs/SPEC.md`（不得改寫或摘要取代）。

## 建置與驗證

```
cmake -S . -B build -DELEVATE_WERROR=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Linux 另跑 `-DELEVATE_SANITIZE=address,undefined`。測試二進位可指定套件：
`elevate_tests basics|dispatch|system|ui|experiments`。

## 必須維持的性質

1. **Classic Mode = 老師規格**。任何進階功能不得改變 `classicConfig()` 加 Teacher 策略的行為；
   `system.classic_run_regression` 有固定基準值，改動它必須有明確理由並寫進開發日誌。
2. **模擬時間與牆鐘無關**。速度、暫停、繪圖不得影響結果。
3. **隨機性**：只用 `core/rng.hpp` 的 `(seed, stream, a, b)` 純函式（外部需求不可依呼叫順序改變）。
   不要用 `std::*_distribution`（各平台結果不同）。
4. **乘客不得憑空消失**：每回合的 `checkInvariants()` 必須通過。新增狀態時同步更新它與 `stateHash()`。
5. **存檔是重播**：任何會改變模擬的使用者操作都要是 `Intervention`，否則存讀檔會失真。
6. `core`／`simulation`／`dispatcher`／`algorithms` 不得依賴 curses 或檔案 UI。
7. 未明定的規則寫進 `docs/ASSUMPTIONS.md`，不得宣稱是老師要求。
8. 文件中的數字只能來自實際執行結果；重跑實驗用 `scripts/run_experiments.py`
   （先重新 cmake configure，輸出才會記到正確的 commit）。

## 新增調度策略

實作 `IDispatchStrategy`，在 `algorithms/factory.cpp` 註冊，擴充 `AlgorithmId`、
`kAlgorithmCount` 與名稱表。現有測試會自動以「無停滯、無遺漏呼叫、可清空」檢查所有策略。

## 網頁版

JavaScript 不得實作任何模擬、調度或統計邏輯；需要新資料就從 `web/bridge.cpp` 提供。
改動引擎或橋接層後，`web/test/consistency.mjs` 必須逐行一致，不得放寬比較。
剖面圖（`web/site/building.js`）只能畫引擎狀態：畫面停下時必須與快照一致，不得為重設、讀檔、
召回或手動操作播放移動過程。
模擬頁的圖形全部由程式繪製，不引用外部圖片、字型、圖示庫；漸層、陰影、圓角只在 `sim.css`、
`pixel.js`、`building.js` 放寬。使用者提供的參考圖不得提交到 repo。
`scripts/check_site.py` 檢查頁面的設計與隱私限制。部署只從 `main`，由 `pages.yml` 執行。

## Git

在 `dev` 開發；不 force push、不改寫歷史；合併到 `main` 需使用者同意。
不提交建置產物、本機路徑、對話紀錄、學號或任何憑證（這是 public repo）。
程式命名用英文，README 與報告用繁體中文。
