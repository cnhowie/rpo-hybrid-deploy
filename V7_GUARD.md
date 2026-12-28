# RPO V7 控制记录和离线对照

基线 d7e5bb4。仅改推理节点及其辅助工具。模型、资产、YAML、URDF 保护阈值、站稳准入与 Return 优先规则不变。没有统一裁剪目标角。当前为 `v7-release` 发布版本，入口、克隆与启动命令见 `README.md`；现场必须按发布边界受控验证。

## V7 发布边界与回退

- 克隆必须带子模块：`git clone --recursive --branch v7-release https://github.com/cnhowie/rpo-hybrid-deploy.git`（`thirdparty/cnpy` 固定在 `4e8810b1a8637695171ed346ce68f6984e585ef4`）。
- 默认入口 `robots/rpo/configs/rpo_v7_hybrid_omni_display.yaml` 加载 AMP + 7 动作菜单（配置顺序由稳到难：cmu_bow_113_02 / yundong0 / cmu_stretch_111_32 / Reach / Wave / dance2_subject5 / dance2_subject3）；默认首项为最稳的 `cmu_bow_113_02`，推荐现场验证顺序 `AMP → cmu_bow_113_02 → yundong0 → cmu_stretch_111_32 → Reach → Wave → dances`。未集成候选动作不替换默认入口。
- 4 个髋轴（Joint 1/2/7/8：`left_thigh_yaw`、`left_thigh_roll`、`right_thigh_yaw`、`right_thigh_roll`）的 `±0.35 rad` 仅为部署端软件熔断边界；其余 19 轴（含并联踝、手肘、手臂、膝盖等）保持官方 URDF 严限位。Gazebo/URDF 物理关节范围仍为 `±0.2 rad`，软件阈值不等于机械安全边界，实机需吊架/保护绳 + 急停受控验证。
- 动态平滑 `RPO_BLEND_IN_S`、`RPO_PD_MAX_ACCEL` 默认关闭（为 0）；仅作实验选项，未经验证不要开启。
- 原版 5 秒黑匣子环形缓存保持不变（1250 控制行 + 250 推理行 + 32 事件，约 1.21 MB），解析方式见下文；停止写入后再读，不能替代独立急停或机械限位。
- 回退：远端 `main` 保持 V6 基线 `d7e5bb4` 不动；异常时可切回 `main` 或机器人原有独立工作空间秒级无损回退。

## 默认行为

- 在当前速度源的回调中按 steady_clock 记接收时刻。250 ms 未收到新包时，下次推理快照前清零三轴速度。即使中断期间没有推理，下一条回调也会检查间隔。暂停时清掉速度和待处理切换，暂停中的速度包无效。超时、暂停恢复、换源、无效速度后，先收到一次经映射和裁剪的全零指令才重新接收非零速度。首次启动无需额外握手。
- 250 ms 是本版工程初值。发布端必须持续刷新，测试建议 20 Hz。只发一次的离线脚本要留意仿真时间和实际墙钟的差异。若 joy_node 仍重复发送旧值、推理线程卡死或总线失效，该机制无法识别或保证停车。清零速度不会自动退出动作，暂停保留播放进度，B 不等于失能。
- 节点初始化为黑匣子预分配约 1.21 MB。默认目录 /var/tmp，可用环境变量 RPO_LOG_DIR 指定已有可写本地目录。日志名 rpo-v7-XXXXXX 随机生成，启动时输出路径。无法预分配时拒绝启动。每次失能后重新初始化电机换新文件，旧文件不自动删除。现场检查剩余空间和启动日志。
- 250 Hz 控制环保存最近 1250 次成功下发的目标及缓存反馈，50 Hz 推理环保存最近 250 次运行及失败采样，分别约 5 秒。掉拍时覆盖的墙钟时间更长。另存最近 32 个事件。Linux MAP_SHARED 预映射，正常拍无显式写盘调用。失能成功后和关闭时同步文件。异常终止可从系统页缓存读取已提交行，断电、介质故障、外部急停未传到节点时不能保证最后一拍或事件原因。日志会增加内存及反馈锁开销，需实测板端长尾。
- 停止后在小端 Linux 上解析。不要用仍在写入中的文件判定故障。

```bash
python3 scripts/read_v7_log.py "$LOG" --events
python3 scripts/read_v7_log.py "$LOG" > flight.jsonl
```

ns 为单调时钟。policy、frame 从 0 开始，非动作帧为 -1。inference_ms 包含模式锁等待、采样、推理和发布。推理行的 target_q 为策略解码值，控制行的 target_q 为交接后目标，filtered_q 为下发给 RobotInterface 的关节目标。q、dq 按机器人关节顺序排列。effort_feedback 沿用 joint_tau_，来自带符号的电机电流反馈及踝解耦，未标定为真实 N·m。关节越界行 joint_1based 从 1 开始，measured、lower、upper 单位 rad。采样提前抛错时可能没有关节数组，结合上一控制行和事件分析。

## 两个独立实验开关

默认都为 0。启动进程前设置环境变量，确认启动脚本和 sudo 没有丢弃变量。以下数值仅作离线冒烟示例。

- RPO_BLEND_IN_S=0.2 在 AMP 切入受站稳保护的 SuperMimic 文件动作时，额外保持首帧 10 个策略周期，未来窗口重复首帧，目标由切换前 filtered_q 线性过渡到实时策略输出，然后从第 0 帧正常播。原增益过渡独立运行。Return 不受首帧等待限制。验收脚本相应延后正常播完后的 Return。
- RPO_PD_MAX_ACCEL=2000 在原 act_alpha 之后限制所有关节目标的离散二阶差分，单位 rad/s²。按标称 dt 计算，包含 AMP 及 Return，暂停和复位清步长。只约束目标序列，存在跟踪滞后和反向制动超调风险。不能代替物理限位或实测反馈保护。

## 验证

```bash
g++ -std=c++17 -Wall -Wextra -Werror -Isrc tests/v7_guard_test.cpp -o /tmp/v7_guard_test
/tmp/v7_guard_test
RPO_LOG_DIR=/tmp /tmp/v7_guard_test abrupt
```

最后一条写入超过环长的测试数据后直接 _exit，解析应得到控制帧 250..1499、推理帧 1250..1499 和 before abrupt exit。离线还需复核 R3 交错、IMU 和站稳边界、两种输入源断联和恢复、9 动作连续切换。分别跑默认、单开、双开，比较限位余量、跟踪误差、实际腿部高频角度、故障和回切。实板另测 ROS 2 调度、日志写回抖动、遥控链路与失能。未经验证不启用实验参数。
