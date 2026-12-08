# 測試報告

以下都是實際執行的結果（2026-12-08）。

## 環境與結果

| 建置 | 工具 | 結果 |
|---|---|---|
| Windows 11、Release、`/W4`（開發時另開 `/WX`） | MSVC 19.51、CMake 4.4.2、PDCurses 3.9 | 5/5 套件通過 |
| Windows、MSVC AddressSanitizer（不含介面） | 同上 | 75/75，無 ASan 訊息 |
| Linux（WSL Ubuntu）、`-Werror` | g++ 15.2、CMake 4.2.3、ncurses 6.6 | 5/5 套件通過 |
| Linux、ASan + UBSan（含 LeakSanitizer） | 同上 | 5/5 套件通過，無 sanitizer 訊息 |
| GitHub Actions | ubuntu-latest、windows-latest、無 curses、sanitizers | 見 repo 的 Actions 頁面 |

合計 **75 個測試、113,631 項檢查，0 失敗**。

| 套件 | 測試數 | 檢查數 | 內容 |
|---|---|---|---|
| basics | 21 | 14,932 | 老師基本規格、統計公式、設定驗證 |
| dispatch | 18 | 96,376 | 派車規則、各演算法、故障、無停滯與無遺漏呼叫 |
| system | 15 | 1,930 | 重現性、干預、存讀檔、壓力、400 組隨機設定 |
| ui | 11 | 263 | 版面（多種尺寸）、按鍵、暫停／速度不影響結果 |
| experiments | 10 | 130 | 情境、需求公平性、統計量、最佳化器、匯出 |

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
| 系統不變量（16.3） | 每個 `step()` 內檢查；違反即拋例外使測試失敗 |
| 零乘客、完整生命週期、150 人 | `system.zero_passengers`、`system.single_passenger…`、`system.full_house…` |
| 重現性、存讀檔 | `system.same_seed…`、`system.save_and_load_continue_identically` |
| Classic 不受 Advanced 影響 | `system.classic_mode_is_not_affected…`、`system.classic_run_regression` |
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
  之後修改的 `I` 鍵與趨勢圖由單元測試與 `elevate_cli snapshot` 驗證，未再重跑 tmux。

## 其他檢查

| 檢查 | 方法 | 結果 |
|---|---|---|
| 存檔讀取器穩健性 | 1,500 個隨機突變的存檔，用 ASan+UBSan 版重播 | 無崩潰、無 sanitizer 訊息；1,493 拒絕、7 通過雜湊驗證 |
| 記憶體成長 | 10⁵／10⁶／10⁷ 回合峰值 RSS | 11.8／12.0／12.0 MB |
| 跨平台一致性 | 主實驗 1,920 次，MSVC 對 g++ | 除 commit 欄外完全相同 |
| 重跑一致性 | 同一版程式重跑主實驗 | 完全相同 |
| 命令列錯誤輸入 | 非數字、超出範圍、未知名稱、不存在的檔案 | 皆回報錯誤訊息並以非 0 結束 |

突變測試與量測腳本是一次性工具，沒有收進 repo。

## 開發中出現過的失敗

| 失敗 | 原因 | 處理 |
|---|---|---|
| 容量、使用量測試 | 測試沒考慮乘客停留後會再搭乘 | 修正測試設定 |
| 生命週期測試 | 電梯剛好在同層時，乘客同回合登梯，看不到 WAITING | 修正期望值並記入 ASSUMPTIONS B9 |
| FCFS 指派檢查 | 門開著、保留已清空呼叫的車仍算忙碌 | 修正期望值 |

## 沒有涵蓋的部分

- 沒有量測程式碼覆蓋率。
- curses 前端的選單（`curses_app.cpp`）沒有自動化單元測試，只有 smoke test 與 tmux 操作；
  Sandbox 的逐欄調整、Settings、Advanced 選單只做了部分手動路徑。
- Sandbox 選單以外的超大參數組合（例如容量 40 且 8 台車）只做短時間測試。
- 未在 macOS 或 Visual Studio 2022 本機測試（Windows CI 使用的版本由 GitHub 決定）。
