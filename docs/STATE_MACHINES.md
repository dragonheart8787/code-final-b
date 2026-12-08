# 狀態機

## 乘客

```mermaid
stateDiagram-v2
    [*] --> WAITING : 出現（1F，或爆量事件樓層、手動新增）
    [*] --> STAYING : 情境預置的樓上人口
    WAITING --> BOARDING : 電梯開門且有空位（候梯結束）
    BOARDING --> IN_ELEVATOR : 門關閉
    IN_ELEVATOR --> STAYING : 抵達 1F 以外的目的地
    IN_ELEVATOR --> EXITED : 抵達 1F
    BOARDING --> WAITING : 電梯故障（就地換乘）
    IN_ELEVATOR --> WAITING : 電梯故障（就地換乘）
    STAYING --> WAITING : 停留 20～100 結束（80% 回 1F，20% 往 2F～BF 他層）
    EXITED --> [*]
```

另有人工移除：任何狀態 → 移出系統（計入 `removed`，不算完成）。

| 轉換 | 條件 | 記錄 |
|---|---|---|
| → WAITING | 目的地 ≠ 目前樓層 | `waitStartTick` |
| WAITING → BOARDING | 同層、電梯服務中、未滿、策略允許 | `boardingTick`、本次候梯時間 |
| → STAYING | 目的地 ≠ 1F | `stayUntilTick` |
| → EXITED | 目的地 = 1F | 累計個人候梯時間 |

## 電梯

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> MOVING_UP : 有上方任務
    IDLE --> MOVING_DOWN : 有下方任務
    IDLE --> DOOR_OPEN : 本層有人上下車
    MOVING_UP --> DOOR_OPEN : 抵達樓層且有人上下車
    MOVING_DOWN --> DOOR_OPEN : 抵達樓層且有人上下車
    MOVING_UP --> MOVING_UP : 抵達樓層、繼續
    MOVING_DOWN --> MOVING_DOWN : 抵達樓層、繼續
    MOVING_UP --> MOVING_DOWN : 抵達樓層後反向（無人上下）
    MOVING_DOWN --> MOVING_UP : 抵達樓層後反向（無人上下）
    MOVING_UP --> IDLE : 抵達樓層、無任務
    MOVING_DOWN --> IDLE : 抵達樓層、無任務
    DOOR_OPEN --> IDLE : 停留時間結束
    IDLE --> OUT_OF_SERVICE : 故障
    MOVING_UP --> OUT_OF_SERVICE : 故障
    MOVING_DOWN --> OUT_OF_SERVICE : 故障
    DOOR_OPEN --> OUT_OF_SERVICE : 故障
    OUT_OF_SERVICE --> IDLE : 恢復
```

移動方向由策略決定。關門時先回到 `IDLE`，同一回合內即可再出發。

## 保證

- 移動中（`moveRemaining > 0`）不可能開門：`doorRemaining` 必為 0。
- 只有停在樓層上的電梯可以上下客。
- 故障車內沒有乘客。

以上由 `Simulation::checkInvariants()` 每回合檢查，違反時拋出例外。完整清單：人數上限、
容量、每位乘客恰在一處、ID 不重複、目的樓層有效、計時器非負、
`生成 = 在場 + 離開 + 移除`、呼叫不指派給故障車。
