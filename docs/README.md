# 运行、验收与排查手册（Q5 / docs/README.md）

本文档面向第一次接手本仓库的维护者：按下列命令可从干净仓库复现 Q1、Q3、Q4 的本地结果，并在 Ubuntu 24.04 + ROS 2 Jazzy 上复现 Q2 的事件驱动演示。类职责、策略差异、状态转换表与 Q4 缺陷分析见 [DESIGN.md](DESIGN.md)。

> 验证环境：本地 C++ 部分已在 Windows 10 + MinGW-w64 g++ 8.1.0 + CMake 3.31.6 上逐条执行；ROS 2 部分依赖 Ubuntu 24.04 + ROS 2 Jazzy，命令与预期输出见第 3、4 节。

## 0. 前置条件

| 用途 | 要求 |
|---|---|
| 本地核心库（Q1/Q3/Q4） | 支持 C++17 的编译器、CMake ≥ 3.16、Python 3（仅结构校验需要） |
| ROS 2 演示（Q2） | Ubuntu 24.04 + ROS 2 Jazzy（Base 即可），不需要硬件、图形界面或外部网络 |
| 可选 | bash（`tools/check.sh`）、`colcon` 与 `ros2` 命令行（随 ROS 2 安装） |

除第 3 节的 ROS 2 命令外，其余命令均默认从仓库根目录执行。仓库没有第三方 C++ 依赖。

## 1. 本地构建与测试（Q1/Q3）

### 1.1 从干净目录配置并构建

```bash
rm -rf build
cmake -S . -B build
cmake --build build
```

预期：CMake 配置成功，编译无警告、无错误，生成 `build/` 下的静态库 `aim_oop_core` 以及 `core_demo`、`dispatch_cli`、`public_tests`、`debug_task` 四个可执行目标。

### 1.2 运行公开测试

```bash
./build/public_tests
```

预期输出（退出码 0）：

```text
PUBLIC 2/2
```

### 1.3 运行核心库演示程序

```bash
./build/core_demo
```

预期输出（退出码 0）：

```text
AIM OOP CW2 1.0
Q1 core demo: priority policy, S1=3, S2=2
ORDER O1 SKU-A 1
  -> DISPATCH O1 S1
S1(2, busy, O1) S2(2, idle, -)
ORDER O2 SKU-A 1
  -> DISPATCH O2 S2
S1(2, busy, O1) S2(1, busy, O2)
ORDER O3 SKU-A 2
  -> REJECT O3 (no eligible station)
S1(2, busy, O1) S2(1, busy, O2)
COMPLETE O1
S1(2, idle, -) S2(1, busy, O2)
ORDER O4 SKU-A 3
  -> REJECT O4 (no eligible station)
S1(2, idle, -) S2(1, busy, O2)
trace (3 events)
  DISPATCH O1 S1
  DISPATCH O2 S2
  COMPLETE O1 S1
core demo OK
```

该输出与题面 §1.3 的状态表逐项一致：O1 由 S1 承接、O2 由 S2 承接、O3 因无空闲站被拒绝、`COMPLETE O1` 后库存不恢复、O4 因库存不足被拒绝；`Trace` 恰好只有三条成功记录。

### 1.4 运行结构校验（Q3）

```bash
python3 tools/validate_structure.py
```

预期输出（退出码 0）：

```text
Structure OK
```

该脚本检查必需文件是否齐全、每个头文件是否有完整 include guard、头文件中是否出现 `using namespace`、`warehouse/domain.hpp` 是否反向依赖 `dispatch/` 或 ROS，以及 ROS 2 包是否复用核心库源文件。

### 1.5 一键检查（可选）

```bash
bash tools/check.sh
```

等价于依次执行 `cmake -S . -B build`、`cmake --build build --parallel 4` 与 `ctest --test-dir build --output-on-failure`。如果只想运行测试而不重新配置，也可直接执行：

```bash
ctest --test-dir build --output-on-failure
```

预期（退出码 0）：

```text
    Start 1: public_tests
1/2 Test #1: public_tests .....................   Passed
    Start 2: debug_task
2/2 Test #2: debug_task .......................   Passed

100% tests passed, 0 tests failed out of 2
```

## 2. Q4 调试程序运行说明

### 2.1 运行命令

```bash
cmake -S . -B build    # 若 1.1 已完成可跳过
cmake --build build
./build/debug_task
```

修复后的目标输出（单行，末尾无多余空格，退出码 0）：

```text
S1 no 5 yes 0
```

### 2.2 五个输出字段的含义

| 字段 | 修复后取值 | 含义 |
|---|---|---|
| 第 1 字段 | `S1` | 订单 O1（数量 2）成功派单后分配到的站点 ID |
| 第 2 字段 | `no` | 订单 O2（数量 6）的派单结果（`yes` 接受 / `no` 拒绝） |
| 第 3 字段 | `5` | 处理完被拒绝的 O2 后 S2 的剩余库存；失败必须无副作用 |
| 第 4 字段 | `yes` | 完成 O1 后订单 O3（数量 1）的派单结果（由 S1 接受） |
| 第 5 字段 | `0` | 接受 O3 后 S1 的最终剩余库存（3 − 2 − 1 = 0） |

### 2.3 修复前的错误输出与复现方法

修复前同一程序输出：

```text
S1 no -1 yes 0
```

修复前的原始版本仍保存在 Git 历史中（初始提交与 Q4 修复前的 `src/debug/main.cpp`），可按下列命令独立编译复现：

```bash
git show 70c420c:src/debug/main.cpp > /tmp/debug_before.cpp
g++ -std=c++17 /tmp/debug_before.cpp -o /tmp/debug_before
/tmp/debug_before
```

实测输出为 `S1 no -1 yes 0`（退出码 0）。错误原因（`submit` 先扣库存后校验、失败不回滚）与修复前后代码差异见 [DESIGN.md](DESIGN.md) 第 4 节。

### 2.4 验收对照

- 构建后从仓库根目录运行 `./build/debug_task`，终端只输出一行 `S1 no 5 yes 0`，退出码 0。
- 隐藏测试会替换 `src/debug/main.cpp` 的事件序列重新编译；修复后的实现保证任何失败派单都不修改库存与机器人状态。

## 3. ROS 2 构建与运行（Ubuntu 24.04 + ROS 2 Jazzy）

以下命令均从仓库根目录开始。ROS 2 部分必须在 Ubuntu 24.04 + ROS 2 Jazzy（Base 即可）中执行，Windows 原生环境不支持。

### 3.1 加载 ROS 2 环境

```bash
source /opt/ros/jazzy/setup.bash
```

### 3.2 构建工作区

```bash
cd ros2_ws
colcon build --symlink-install
source install/setup.bash
```

构建成功会生成 `warehouse_dispatch` 包的两个可执行文件：`dispatcher` 与 `simulator`。

### 3.3 运行演示

```bash
ros2 launch warehouse_dispatch warehouse_demo.launch.py
```

启动后无需任何交互：`warehouse_simulator` 每 300 ms 向 `/warehouse_events` 发布一条事件，`warehouse_dispatcher` 调用同一套 `aim_oop_core` 决策并向 `/dispatch_results` 发布结果。六条事件处理完毕后两个节点自动退出，`ros2 launch` 自动返回 shell 提示符。

### 3.4 预期运行结果

终端会按顺序出现且仅出现以下六条核心调度输出：

```text
ACCEPT O1 S1
ACCEPT O2 S2
REJECT O3
COMPLETE O1
REJECT O4
WAITED 1
```

- `ros2 launch` 自身会插入 `[INFO]` 启动/日志行，进行比较时按行去除首尾空白后只对照上述六行核心输出。
- 六条输出均由 `warehouse_dispatcher` 在回调中调用核心库后产生（`publish_result()` 同时发布到 `/dispatch_results` 并打印到 stdout），不是硬编码结果。
- 结束后应无后台残留节点，可用 `ros2 node list` 确认输出为空。

## 4. ROS 2 事件与预期输出对照表

话题类型：`/warehouse_events` 与 `/dispatch_results` 均为 `std_msgs/String`。

| 步骤 | 输入事件（`/warehouse_events`） | 调度逻辑 | 预期输出（`/dispatch_results`） | 状态变化 |
|---|---|---|---|---|
| 1 | `ORDER O1 SKU-A 1` | S1(3, idle)、S2(2, idle) 均合格；`priority` 选字典序最小的 S1 | `ACCEPT O1 S1` | S1：库存 3 → 2，busy，持有 O1；S2 不变 |
| 2 | `ORDER O2 SKU-A 1` | S1 为 busy 被排除；仅 S2(2, idle) 合格，选 S2 | `ACCEPT O2 S2` | S2：库存 2 → 1，busy，持有 O2；S1 不变 |
| 3 | `ORDER O3 SKU-A 2` | S1、S2 均 busy，候选站为空 | `REJECT O3` | 无变化，`Trace` 不追加记录 |
| 4 | `COMPLETE O1` | 匹配到处于 busy 且持有 O1 的 S1 | `COMPLETE O1` | S1：busy → idle，清空当前订单；库存保持 2（不恢复） |
| 5 | `ORDER O4 SKU-A 3` | S1 虽 idle 但库存 2 < 3；S2 为 busy；候选站为空 | `REJECT O4` | 无变化 |
| 6 | `WAIT 1` | 等待控制指令，不修改任何仓库状态；随后两节点退出 | `WAITED 1` | 无变化；`ros2 launch` 返回命令行 |

## 5. 故障排查

### 5.1 `ros2: command not found`

原因：当前 shell 没有加载 ROS 2 环境（每个新终端都必须重新加载），或 ROS 2 未安装。

```bash
source /opt/ros/jazzy/setup.bash
which ros2        # 应输出 /opt/ros/jazzy/bin/ros2
ros2 --version
```

若 `source` 提示文件不存在，检查是否安装了 `ros-jazzy-ros-base`，并确认系统是 Ubuntu 24.04。

### 5.2 `Package 'warehouse_dispatch' not found` 或 `executable 'dispatcher' not found`

原因：没有构建，或构建后没有加载工作区安装环境。

```bash
cd ros2_ws
colcon build --symlink-install
source install/setup.bash
ros2 pkg executables warehouse_dispatch   # 应列出 dispatcher 与 simulator
```

注意：`ros2_ws` 中的 `warehouse_core` 直接编译仓库根目录的 `src/` 与 `include/`，必须整仓克隆并在根目录执行构建，不要只拷贝 `ros2_ws/`。若 `colcon` 报找不到 `../../src/warehouse/domain.cpp`，说明仓库目录结构不完整。

### 5.3 `ros2 launch` 结束后仍有节点残留，或无法返回 shell

排查步骤：

```bash
ros2 node list                         # 正常应在演示结束后为空
ros2 topic list | grep warehouse       # 应看到 /warehouse_events 与 /dispatch_results
ros2 topic echo /dispatch_results --once
```

- 六条事件中最后一条必须是 `WAIT 1`：`warehouse_dispatcher` 收到后发布 `WAITED 1`，并在 200 ms 后调用 `rclcpp::shutdown()`；`warehouse_simulator` 发完脚本后自行退出。
- 若 `ros2 node list` 仍列出 `warehouse_simulator` / `warehouse_dispatcher`，先用 `Ctrl+C` 结束 `ros2 launch`，再执行 `ros2 daemon stop` 清理发现缓存后重跑；必要时用 `pkill -f warehouse_dispatch` 清理残留进程。
- 刚启动就按 `Ctrl+C`、或 DDS 发现尚未完成时，可能出现只打印部分结果的情况。`warehouse_simulator` 最多等待 5 秒以等待订阅者，请等待演示自然结束。

### 5.4 输出行数多于六条、顺序错乱或重复

- `ros2 launch` 会打印节点启动、进程退出等日志行，这些不是调度结果；只看 `ACCEPT/REJECT/COMPLETE/WAITED` 开头的六行，或直接看 `/dispatch_results` 消息。
- 顺序由 `warehouse_simulator` 的 300 ms 定时器固定，不应乱序。出现重复输出通常是有上一次演示的残留节点仍在运行，按 5.3 清理后重跑。

## 6. 提交前检查清单

```bash
rm -rf build
cmake -S . -B build
cmake --build build
./build/public_tests        # PUBLIC 2/2
./build/core_demo           # core demo OK
./build/debug_task          # S1 no 5 yes 0
python3 tools/validate_structure.py   # Structure OK
```

ROS 2 侧再按第 3 节执行一次 `colcon build --symlink-install` 与 `ros2 launch warehouse_dispatch warehouse_demo.launch.py`，确认六条输出与第 3.4 节完全一致且进程自动退出。
