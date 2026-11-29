# Design and debugging record

## Class responsibilities

## Strategy choice

## Namespace boundaries

## State transitions

## Debugging evidence

本节记录题面 Q4（`src/debug/main.cpp`，可执行目标 `debug_task`）的复现、根因、修复
与边界验证。该调试程序独立于 Q1 核心库；修复只调整 `LegacyDispatcher::submit`
的校验与写入顺序，未改动类结构、公开方法签名或 `main()` 的事件序列。

### 复现输入

`main()` 中的固定事件序列（原始顺序，未改动）：

```cpp
debug::LegacyDispatcher dispatcher({{"S1", 3}, {"S2", 5}});  // 两台均 idle
const auto first = dispatcher.submit("O1", 2);       // 应接受：S1 库存 3 -> 1，busy
const auto rejected = dispatcher.submit("O2", 6);    // 应拒绝：仅 S2 空闲，库存 5 < 6
dispatcher.complete(first.station_id);               // S1 回到 idle，库存保持 1
const auto after_failure = dispatcher.submit("O3", 1);  // 应接受：S1 库存 1 恰好够
```

输出五个字段依次为：`first.station_id`、`rejected.accepted`、`stock("S2")`、
`after_failure.accepted`、`stock("S1")`。

### 修复前 / 修复后输出

```text
$ ./build/debug_task        # 修复前（修改前的原始实现，实测）
S1 no -1 yes 0

$ ./build/debug_task        # 修复后
S1 no 5 yes 0
```

| 字段 | 修复前 | 修复后 | 含义 |
| --- | --- | --- | --- |
| 1 | S1 | S1 | O1（数量 2）成功派单后分配到的站点 |
| 2 | no | no | O2（数量 6）的派单结果（yes 接受，no 拒绝） |
| 3 | -1 | 5 | 拒绝 O2 后 S2 的剩余库存 |
| 4 | yes | yes | O3（数量 1）的派单结果 |
| 5 | 0 | 0 | 接受 O3 后 S1 的剩余库存（3 - 2 - 1 = 0） |

### 根因分析

旧实现在 `LegacyDispatcher::submit` 中**先扣减候选站点库存、后检查库存是否充足**：

```cpp
if (!busy_[station_id]) {
    item.second -= quantity;                       // 先写入
    if (item.second < 0) {
        return {false, "", "insufficient stock"};  // 再校验，失败时不回滚
    }
    ...
}
```

拒绝 O2 时，S2 的库存已经被写成 `5 - 6 = -1`，随后直接返回失败，没有恢复原值，
因此失败派单产生了副作用，第三个输出字段变成 `-1`。

同一函数还缺少数量合法性校验：当 `quantity <= 0` 时，`item.second -= quantity`
反而会**增加**库存，并且订单会被接受、站点被置为 busy，同样破坏事务一致性。

### 修复内容

```cpp
Decision submit(const std::string& order_id, int quantity) {
    if (quantity <= 0) {
        return {false, "", "invalid quantity"};    // 非法数量：直接拒绝
    }
    for (auto& item : stock_) {
        const std::string& station_id = item.first;
        if (!busy_[station_id]) {
            if (item.second < quantity) {          // 先校验库存是否充足
                return {false, "", "insufficient stock"};
            }
            item.second -= quantity;               // 全部条件满足后才写入
            busy_[station_id] = true;
            orders_[station_id] = order_id;
            return {true, station_id, "accepted"};
        }
    }
    return {false, "", "no available station"};
}
```

保留的原有行为：按站点 ID 顺序扫描、跳过 busy 站点、命中第一个空闲站点后若库存
不足立即拒绝而不继续扫描后续站点、`complete` 只恢复 idle 状态而不恢复库存、五个
输出字段的打印格式与事件序列均未改动。修复后输出完全由调度状态计算，没有硬编码。

### 边界验证记录

验证方式：沿用 `src/debug/main.cpp` 中的 `LegacyDispatcher`，把 `main()` 的事件序列
替换为下表中的场景后用 `g++ -std=c++17` 单独编译运行（与题面隐藏测试替换事件序列
的做法一致）。下表给出每条记录的输入与预期，完整实际输出见随后的运行记录。

| # | 场景 | 输入 | 预期结果 | 实际记录 |
| --- | --- | --- | --- | --- |
| 1 | 库存不足 | S1=3、S2=5，均 idle；`submit("O2", 6)` | 拒绝；库存/状态不变：S1=3/idle、S2=5/idle，不得出现负库存 | `case1_insufficient` |
| 2 | 库存恰好等于订单数量 | S1=3、S2=5；`submit("O1", 3)`，再 `complete("S1")` | 接受 S1 且 S1=0/busy；完成后 S1=0/idle | `case2_exact`、`case2_after_complete` |
| 3 | 忙碌站点被跳过 | S1=1、S2=5；`submit("O1", 1)` 后 `submit("O2", 1)` | 第一次由 S1 接受；第二次跳过 busy 的 S1，由 S2 接受且 S2=4/busy | `case3_first`、`case3_skip_busy` |
| 4 | 非法数量（补充） | S1=3、S2=5；`submit("O5", 0)`、`submit("O6", -1)` | 均拒绝；库存/状态不变 | `case4_zero`、`case4_negative` |
| 5 | 失败后继续派单（补充） | S1=1、S2=1；`submit("O7", 2)` 后 `submit("O8", 1)` | 前者拒绝且无副作用；后者由 S1 接受 | `case5_reject`、`case5_retry` |

实际运行输出（`accepted`/`station`/`reason` 为派单结果，`Sx=库存/状态` 为派单后的
站点状态）：

```text
case1_insufficient accepted=no station=- reason=insufficient stock | S1=3/idle S2=5/idle
case2_exact accepted=yes station=S1 reason=accepted | S1=0/busy S2=5/idle
case2_after_complete S1=0/idle S2=5/idle
case3_first accepted=yes station=S1 reason=accepted | S1=0/busy S2=5/idle
case3_skip_busy accepted=yes station=S2 reason=accepted | S1=0/busy S2=4/busy
case4_zero accepted=no station=- reason=invalid quantity | S1=3/idle S2=5/idle
case4_negative accepted=no station=- reason=invalid quantity | S1=3/idle S2=5/idle
case5_reject accepted=no station=- reason=insufficient stock | S1=1/idle S2=1/idle
case5_retry accepted=yes station=S1 reason=accepted | S1=0/busy S2=1/idle
```

所有场景均未出现负库存，被拒绝的派单没有修改任何站点的库存、忙碌状态或当前订单。
