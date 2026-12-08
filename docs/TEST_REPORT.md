# 測試報告

以下都是實際執行的結果（2026-12-09，修改 1F 同分處理之後重跑；個別列另有註明者除外）。

## 環境與結果

| 建置 | 工具 | 結果 |
|---|---|---|
| Windows 11、Release、`/W4`（開發時另開 `/WX`） | MSVC 19.51、CMake 4.4.2、PDCurses 3.9 | 6/6 套件通過 |
| Windows、MSVC AddressSanitizer | 同上 | 83/83，無 ASan 訊息 |
| Linux（WSL Ubuntu）、`-Werror` | g++ 15.2、CMake 4.2.3、ncurses 6.6 | 6/6 套件通過 |
| Linux、ASan + UBSan（含 LeakSanitizer） | 同上 | 6/6 套件通過，無 sanitizer 訊息 |
| GitHub Actions | ubuntu-latest、windows-latest、無 curses、sanitizers | 見 repo 的 Actions 頁面 |

合計 **83 個測試、118,285 項檢查，0 失敗**（部分檢查數隨模擬軌跡而變）。

| 套件 | 測試數 | 檢查數 | 內容 |
|---|---|---|---|
| basics | 21 | 19,427 | 老師基本規格、統計公式、設定驗證 |
| dispatch | 20 | 96,390 | 派車規則、各演算法、故障、無停滯與無遺漏呼叫 |
| system | 17 | 1,978 | 重現性、干預、存讀檔、state hash、壓力、400 組隨機設定 |
| ui | 11 | 263 | 版面（多種尺寸）、按鍵、暫停／速度不影響結果 |
| experiments | 10 | 223 | 情境、需求公平性、兩種 Teacher 比較、統計量、最佳化器、匯出 |
| golden | 4 | 4 | 黃金軌跡（Claude Code 事先推導期望值） |

## 黃金軌跡（期望值由 Claude Code 推導，不是人類手算）

期望值由 Claude Code 依規則推導（不是人類手算），在執行程式之前寫在
`tests/test_golden.cpp` 的註解中，於 `de61e86` 提交後才第一次執行。測試輸出與註解中的
`hand` 指的就是這組事先推導的值。

| 軌跡 | 比對項數 | 提交後首次執行（舊 1F 規則） | 實作新規則後 |
|---|---|---|---|
| 1 單一乘客完整生命週期 | 23 | 全部相符 | 全部相符 |
| 2 三台車同距的指派 | 17 | 全部相符 | 全部相符 |
| 3 非指定車在 1F 下客後順便載客 | 19 | 11 項不符（新規則尚未實作；實際值等於同一註解中事先推導的 `designated_only`） | 全部相符 |

期望值沒有修改過。`de61e86` 的 CI 因軌跡 3 而失敗，屬預期。主要推導值（實際值相同）：

| 軌跡 | 事先推導值 |
|---|---|
| 1 | 登梯 t2、進入車廂 t4、抵達 4F t10、再次請求並登梯 t30、離開系統 t38；候梯 2、搭乘 16、E1 使用量 24 |
| 2(a) | 指派 E2（同距、使用量低、編號小），t5 登梯、t17 離開；使用量 30／36／10 |
| 2(b) | 使用量全 0 時指派 E1，t5 登梯 |
| 3 | 非指定的 E1 於 t7 下客並接走 L1、L2；開門中到達的 L3 由指定的 E2 在 t25 接走；候梯總和 32、使用量 128／57／50 |
| 3（`designated_only`） | L1～L3 都在 t23 由 E2 接走；候梯總和 62、使用量 108／65／50 |

## 規格 16 對照

| 項目 | 測試 |
|---|---|
| 樓層索引與顯示 | `basics.floor_labels_and_index_conversion` |
| 三台電梯初始化 | `basics.classic_configuration_matches_assignment` |
| 兩時間單位一層 | `basics.elevator_takes_two_ticks_per_floor` |
| 容量 10、滿載不收但可卸 | `basics.capacity_never_exceeds_ten…`、`basics.full_car_passes…` |
| 停留 20～100 | `basics.stay_time_is_between_20_and_100` |
| 80/20 與 2F～BF | `basics.eighty_percent_return…` |
| 返回 1F 離開 | `basics.returning_to_lobby_leaves_the_system` |
| 150 人上限 | `basics.population_cap_of_150_stops_arrivals` |
| 開門時間、使用量、等待統計 | `basics.door_time…`、`basics.usage_adds…`、`basics.waiting_time…` |
| 調度情境（16.2） | `dispatch.*` |
| 1F 使用量同分時，停在 1F 的車優先 | `dispatch.lobby_usage_tie_prefers_car_standing_at_lobby` |
| 系統不變量（16.3） | 每個 `step()` 內檢查；違反即拋例外使測試失敗 |
| 零乘客、完整生命週期、150 人 | `system.zero_passengers`、`system.single_passenger…`、`system.full_house…` |
| 重現性、存讀檔 | `system.same_seed…`、`system.save_and_load_continue_identically` |
| Classic 不受 Advanced 影響 | `system.classic_mode_is_not_affected…`、`system.classic_run_regression` |
| 1F 規則：行為、存檔、驗證、state hash | `dispatch.unloading_car_takes…`、`system.lobby_rule_is_saved…`、`system.lobby_rule_changes_the_state_hash…`、`basics.invalid_configurations_are_rejected` |
| Headless 與 UI 一致 | `ui.rendering_does_not_change_the_simulation`、`ui.pause_step_and_speed…` |
| 終端尺寸變動 | `ui.every_page_renders_at_many_sizes`、`ui.small_terminals…`、下方 tmux 操作 |
| 無永久等待 | `dispatch.long_waiting_calls_are_not_starved`、`experiments.drain_phase…`、`system.random_configurations…` |

## 介面實測

- **Windows PDCurses**：`elevate --smoke-test report.txt` 在新的主控台視窗（120×30）執行，
  畫出建築、統計、檢視、說明頁後由螢幕讀回比對文字，結果 `SMOKE PASS`。
  這是自動比對，**沒有人工目視檢查 Windows 版的配色與外觀**。
- **Linux ncurses**：用 tmux 在 80×24 實際操作主選單、Classic、新增乘客、召回、
  在 Classic 按 `M` 被拒、統計／檢視／說明頁、Benchmark、Sandbox、讀檔、匯出，
  並動態改成 60×20、30×10、130×30，程式正常結束（exit 0）。
  本次修改後以同一腳本重跑一次（含兩列 Teacher 的 Benchmark 畫面），exit 0。
  `I` 鍵由單元測試驗證，腳本沒有按到它。

## 其他檢查

| 檢查 | 方法 | 結果 |
|---|---|---|
| 存檔讀取器穩健性 | 1,500 個隨機突變的存檔，用 ASan+UBSan 版重播 | 無崩潰、無 sanitizer 訊息；1,493 拒絕、7 通過雜湊驗證 |
| 記憶體成長 | 10⁵／10⁶／10⁷ 回合峰值 RSS | 約 12 MB，未成長 |
| 跨平台一致性 | 主實驗 2,160 次，MSVC 對 g++（`3a2025e`） | 除 commit 欄外完全相同 |
| 重跑一致性 | 同一版程式重跑主實驗（`dec7042`） | 完全相同 |
| 舊行為等價性（1F 同分修改前） | 種子 3000–3029：`designated_only` 1,920 次；其他策略新預設 1,680 次 | 與上一輪逐筆相同 |
| 命令列錯誤輸入 | 非數字、超出範圍、未知名稱、不存在的檔案 | 皆回報錯誤訊息並以非 0 結束 |

突變測試與量測腳本是一次性工具，沒有收進 repo。

## 開發中出現過的失敗

| 失敗 | 原因 | 處理 |
|---|---|---|
| 容量、使用量測試 | 測試沒考慮乘客停留後會再搭乘 | 修正測試設定 |
| 生命週期測試 | 電梯剛好在同層時，乘客同回合登梯，看不到 WAITING | 修正期望值並記入 ASSUMPTIONS B9 |
| FCFS 指派檢查 | 門開著、保留已清空呼叫的車仍算忙碌 | 修正期望值 |
| 1F 同分重現測試（Classic、seed 1、tick 19） | 1F 比較鍵只比車號，任務給了剛離開 1F 的 E2（預期 E3） | 先確認失敗，再改 `TeacherStrategy::assign`；其他期望值未修改 |

## 沒有涵蓋的部分

- 沒有量測程式碼覆蓋率。
- curses 前端的選單（`curses_app.cpp`）沒有自動化單元測試，只有 smoke test 與 tmux 操作；
  Sandbox 的逐欄調整、Settings、Advanced 選單只做了部分手動路徑。
- Sandbox 選單以外的超大參數組合（例如容量 40 且 8 台車）只做短時間測試。
- 未在 macOS 或 Visual Studio 2022 本機測試（Windows CI 使用的版本由 GitHub 決定）。

## 網頁版

### 原生與 WASM 一致性

`web/test/consistency.mjs`，emsdk 6.0.13。兩邊執行同一份指令腳本，逐行比對輸出。

| 組別 | 內容 | state hash 數 | 差異 |
|---|---|---|---|
| 矩陣 | 9 種策略變體（含兩種 Teacher）× 9 情境 × 3 種子（含 2^64−1）× 5,000 tick，每 1,000 tick 比一次 | 1,215 | 0 |
| 人工干預 | 9 變體 × 3 情境 + Classic 限制 + 無效輸入；含新增、移除、召回、故障、切換、存檔、重讀 | 544 | 0 |

合計 243 + 28 次執行、1,759 個 state hash；另比對 300 份畫面快照與 28 份存檔文字。
本機分別以 Linux g++ 15.2 與 Windows MSVC 19.51 的原生版比對，兩次都 0 差異。
網頁存檔可由桌面版 `elevate_cli replay` 讀取，兩邊互讀後雜湊相同。
刻意給原生端不同種子時，比對有抓出差異（確認比較本身會失敗）。

### 瀏覽器實測

本機靜態伺服器 + Microsoft Edge 無頭模式（DevTools 協定送真實滑鼠、觸控、鍵盤事件，
實際下載與上傳檔案），71 項全部通過。

- 桌面 1280×900：載入骨架、執行速度（約 5 與 50 回合每秒）、暫停、單步、加減速、鍵盤操作、
  樓層按鈕、Classic 限制、Advanced 的演算法／情境／seed／1F 規則、執行中切換與標示、
  故障與復原、偏離標示、下載與上傳、桌面版讀取下載檔、損壞檔與無效 seed 的錯誤訊息。
- 手機 375×812（觸控）：載入、無橫向捲動、按鈕高度至少 44px、觸控暫停／單步／加速／
  新增／移除／召回／套用／故障；比較頁與條款頁。平板 768 寬只檢查無橫向捲動。
- 比較頁數值與已提交資料抽查相符；所有請求同源；正常使用時 console 沒有錯誤或警告。
- 擋掉 `elevate.wasm`、`elevate.js` 或比較資料時顯示錯誤。

未測：實體手機或平板、Safari、Firefox、螢幕閱讀器。Claude 桌面版內建瀏覽器只確認了
載入與版面（面板在背景時不跑動畫幀）。瀏覽器自動化腳本是本機工具，沒有收進 repo。

CI 的 `web` job 執行一致性比對與頁面限制檢查；部署 job 依賴全部 job 通過。

### 模擬頁畫面重做（2026-12-09，本機測試）

（以下是前一版版面的紀錄，現行版面見下一節。）

無頭 Edge，桌面 1280×900 與手機 375×812（觸控模擬），畫面時鐘由測試控制。

剖面圖檢查 59 項全部通過：

- 把 SVG 上的車廂位置、門、樓層顯示器、載客數、車內乘客、各層隊伍（含 `+N` 與順序）、呼叫燈、
  負責車號、停留人數、故障標示，逐一和引擎快照比對。四組策略與情境逐步執行（桌面各 400 步、
  手機各 150 步），每步停下後都一致。
- 故意改壞車廂位置、門、隊伍、顯示器、車內乘客五種，比對都有抓到。
- 重設、讀檔、召回、新增與移除、動作中途暫停：立即與引擎一致。暫停後畫面不再變化。
- 高速時每一幀都一致；「減少動態效果」下每步立即顯示結果；有無過場的 state hash 相同。
- 版面：12 層在一個螢幕高度內；暫停、單步、速度按鈕免捲動且高 44px；沒有橫向捲動。

原有的操作測試（播放控制、鍵盤、Classic 限制、設定、故障、存讀檔、比較頁、條款頁、載入失敗）
配合可展開區塊調整後，78 項全部通過，另加了擋掉 `building.js` 時顯示錯誤。

原生與 WASM 一致性（新增唯讀欄位後）：243 + 28 次執行、1,759 個 state hash，Linux g++ 與
MSVC 原生版都 0 差異。`src/`、`include/`、`tests/`、`experiments/` 沒有改動，83 個測試通過。

未測：實體手機或平板、Safari、Firefox、螢幕閱讀器；動畫流暢度沒有用真人目視在實機上評估。
測試腳本是本機工具，沒有收進 repo。

### 像素風版面（2026-12-09，本機測試，`4501f24`）

無頭 Microsoft Edge（DevTools 協定送滑鼠、觸控、鍵盤事件，實際下載與上傳檔案）。畫面時鐘可由測試
控制。測試腳本是本機工具，沒有收進 repo。205 項檢查全部通過。

**版面**（1280×900、1366×650、1280×720、375×812、375×667）

- 12 層、暫停、單步、速度按鈕、表情門檻不用捲動就看得到，出現干預與偏離標示時也一樣；電腦尺寸
  整頁不捲動；手機的播放按鈕高至少 44px。
- 目的樓層字（車內與對話框同大）：15.9px、11.3px、12.7px、9.9px、9.4px。
- 滿載車廂的字沒有被任何圖形蓋住；對話框互不重疊。

**畫面與引擎核對**

- 車廂位置、門、顯示器、車內乘客與目的字、隊伍人數與順序、對話框文字、表情等級、停留人數、
  呼叫燈、負責車號、故障標示，逐一和快照比對；四組策略與情境逐步執行都一致。
- 故意改壞車廂位置、門、隊伍、顯示器、車內字、對話框六種，比對都有抓到。

**動畫規則**（1280×900 與 375×667）

- 單步中途看得到半開的門與走動；上車者起步前不消失；結束時等於引擎狀態。
- 重設、讀檔、召回、新增與移除立即顯示結果；動作中途暫停立即一致且畫面不再變化。
- 執行中是連續移動；高速時每一幀一致；「減少動態效果」下沒有過場；有無過場 state hash 相同。

**操作**

- 播放控制、鍵盤、Classic 限制、設定、策略切換、故障與復原、偏離標示、四個面板與圖例開關、
  下載與上傳（含桌面版 `elevate_cli` 讀取）、損壞檔與無效 seed、比較頁、條款頁。
- 手機兩種尺寸以觸控操作上述主要功能，面板蓋滿畫面、目標高至少 44px、沒有橫向捲動。
- 擋掉 `elevate.wasm`、`elevate.js`、`building.js`、`pixel.js` 顯示錯誤頁；擋掉 `app.js` 停在載入中，
  不顯示假資料。正常操作時沒有 console 錯誤，沒有對外部網域的請求。

**最高速 5 分鐘**（1280×900，500 tick/秒；之後只移動了手機呼叫燈位置）

| 量測 | 結果（每 30 秒取樣 10 次） |
|---|---|
| 模擬 | 跑到 150,314 tick，486 到 501 tick/秒 |
| JS heap（強制 GC 後） | 每次都是 1.6 MB |
| 頁面元素／DOM 節點 | 1,131 到 1,247／1,919 到 2,079，沒有持續增加 |
| Edge 全部行程的 working set | 746 到 778 MB，沒有持續增加 |
| 畫格 | 每秒 148 到 156（無頭模式沒有 60Hz 上限），最長間隔 17 到 25 ms |
| 結束時 | 畫面與引擎一致，沒有 console 錯誤或警告 |

WASM 線性記憶體大小沒有量（模組沒有匯出）。這是無頭瀏覽器的結果，不代表實機的畫格表現。

**其他**：原生與 WASM 一致性 243 + 28 次執行、1,759 個 state hash，0 差異；83 個 C++ 測試通過；
`src/`、`include/`、`tests/`、`experiments/` 沒有改動。

未測：實體手機或平板、Safari、Firefox、螢幕閱讀器；手機瀏覽器網址列收合時的重新縮放。

