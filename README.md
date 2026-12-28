# RPO V7 Hybrid Deploy（`v7-release`）

RPO 人形机器人 V7 运控发布仓库：AMP（`rpo_amp_v6_unified.onnx`）+ SuperMimic V7_17k（`policy_supermimic_v7_17k_packed.onnx`）混合部署，保留原版 5 秒黑匣子与已验收默认配置。

- GitHub：<https://github.com/cnhowie/rpo-hybrid-deploy>
- 发布分支：`v7-release`
- 远端 `main`：保留 `d7e5bb4`（V6 回退基线，不动）
- 许可证：GPL-3.0（见 `LICENSE`）

## 现场文档导航

- **真机现场操作手册（老板/现场负责人直接照做）**：[`DEPLOYMENT.md`](DEPLOYMENT.md)（克隆、SSH/SCP、隔离部署、`robot.yaml` 标定保留、编译启动、手柄按键、分步测试、黑匣子、RDK X5 排查、秒级回退）
- **现场 Agent 执行手册（笔记本 OpenCode/现场 Agent）**：[`AGENT_HANDOFF.md`](AGENT_HANDOFF.md)（V7 变更摘要、Agent 可做操作、红线、故障速查与汇报格式）

## 克隆（必须带 `--recursive`）

`thirdparty/cnpy` 是 git 子模块（`https://github.com/rogersce/cnpy`，提交 `4e8810b1a8637695171ed346ce68f6984e585ef4`），编译依赖其中的 `cnpy.h` / `cnpy.cpp`：

```bash
git clone --recursive --branch v7-release https://github.com/cnhowie/rpo-hybrid-deploy.git
cd rpo-hybrid-deploy
```

如果已经做过普通克隆，补拉子模块：

```bash
git submodule update --init --recursive
```

## 编译与启动

### 1. 离线守卫/黑匣子单元测试（不依赖 ROS 2 或模型）

```bash
cd rpo-hybrid-deploy
g++ -std=c++17 -Wall -Wextra -Werror -Isrc tests/v7_guard_test.cpp -o /tmp/v7_guard_test
/tmp/v7_guard_test
mkdir -p /tmp/v7_guard_log
RPO_LOG_DIR=/tmp/v7_guard_log /tmp/v7_guard_test abrupt
```

### 2. ROS 2 完整编译

需要本机 ROS 2 环境及 `roboparty_motors`、`roboparty_imu`、`ament_cmake`、`rclcpp`、Eigen3、spdlog、fmt、pybind11、yaml-cpp 等依赖（`thirdparty/` 已带 x64/aarch64 ONNX Runtime 1.21.0 归档和 yaml-cpp 回退包，CMake 会校验哈希并解压）：

```bash
source /opt/ros/${ROS_DISTRO:-humble}/setup.bash
colcon build --symlink-install --packages-select roboparty_inference
source install/setup.bash
```

### 3. 启动入口

主入口（默认 V7 Hybrid：AMP + 3 动作 SuperMimic）：

```bash
ros2 launch roboparty_inference inference.launch.py \
  robot:=rpo policy:=rpo_v7_hybrid_omni_display joy:=xbox_xinput
```

纯 AMP 入口：

```bash
ros2 launch roboparty_inference inference.launch.py \
  robot:=rpo policy:=rpo_amp_v7_omni joy:=xbox_xinput
```

纯 3 动作入口（SuperMimic V7_17k）：

```bash
ros2 launch roboparty_inference inference.launch.py \
  robot:=rpo policy:=rpo_supermimic_v7_safe5 joy:=xbox_xinput
```

对应配置文件位于 `robots/rpo/configs/`：

- 主入口 `robots/rpo/configs/rpo_v7_hybrid_omni_display.yaml`（引用 `rpo_amp_v7_omni.yaml` 与 `rpo_supermimic_v7_safe5.yaml`，初始策略 `amp`）
- 纯 AMP `robots/rpo/configs/rpo_amp_v7_omni.yaml`
- 纯 3 动作 `robots/rpo/configs/rpo_supermimic_v7_safe5.yaml`（保留原文件名以兼容既有启动命令，默认含 3 条精选官方原生动作）

### AMP 全向速度框与 Xbox 手柄死区

- 纯 AMP `robots/rpo/configs/rpo_amp_v7_omni.yaml` 的统一定稿速度框：`clip_cmd: [-0.2, 0.6, -0.15, 0.15, -0.5, 0.5]`（`vx` 前进 ≤ 0.60 m/s、后退 ≥ -0.20 m/s；`vy` 左右横移 ±0.15 m/s；`vyaw` 原地转向 ±0.50 rad/s）。该框已在官方 9634c8b + 并联踝解耦链 250 Hz 全向矩阵（纯轴 + 8 个三轴打满角点 + 急停/反向/越框，0/8/12 ms 共 99 runs）100% 通过：0 fault、0 越限、0 跌倒、0 电机饱和，最大踝电机力矩 22.953 N·m。
- 默认 Xbox 手柄配置 `configs/joy/xbox_xinput.yaml`：三轴 `vx/vy/vyaw` 的 `deadzone` 均为 **0.08**（消除实体手柄回零漂移导致的原地踏步），`scale` 保持 **1.0**。`JoyMapper::compute_cmd_vel` 的计算式为 `clamp((raw * scale) * clip_hi, clip_lo, clip_hi)`，因此 `scale=1.0` 时摇杆/扳机满行程线性映射到定稿框正向上限 `vx=0.60`、`vy=0.15`、`vyaw=0.50`；偏移 ≤ 0.08 时输出为 0，反向请求由 `clip_cmd` 下限裁剪，松手回中应停止，仍需遵守 250 ms 断联清零保护。（注意：若把 `scale` 写成 0.60/0.15/0.50 会与 `clip_hi` 二次相乘，满行程只剩 0.36/0.0225/0.25，反而降低速度。）

## 默认 3 动作菜单与现场验证顺序（由稳到难）

默认入口 `rpo_v7_hybrid_omni_display.yaml` 加载以下 3 条已验收真实全身官方原生动作（均经 MuJoCo + Gazebo 闭环与 GIF 视觉复核，按由稳到难排列）。**手柄默认首项为最稳的 `official_reach_mjlab`（Reach）**：

| 菜单顺序 | 动作 | 文件 | 说明/来源 |
|---:|---|---|---|
| 1（默认首项） | Reach | `official_reach_mjlab.npz` | 官方伸手/前伸（双脚贴地，Gazebo 200ms 局部振荡最低 0.461°，V7 改善 80%） |
| 2 | yundong0 | `yundong0_mjlab.npz` | 官方综合律动 0（双脚贴地，局部振荡 0.685°） |
| 3 | Wave | `official_wave_mjlab.npz` | 官方挥手打招呼（局部振荡 0.738°，起步有抬脚与右髋调整，前两条稳后再测） |

推荐现场验证顺序：**AMP 站稳 → Reach → yundong0 → Wave**（即菜单顺序 1→3）；每次动作播完先 Return 回 AMP，再选下一条。动作字段与来源详见 `robots/rpo/motions/README.md`。

## 重要边界、风险与默认关闭的实验项

- **4 个髋轴软件限位 `±0.35 rad` 仅为部署端软件熔断边界**：
  - Joint 1 `left_thigh_yaw_joint`：`[-1.0, 0.35]`
  - Joint 2 `left_thigh_roll_joint`：`[-0.35, 1.0]`
  - Joint 7 `right_thigh_yaw_joint`：`[-0.35, 1.0]`
  - Joint 8 `right_thigh_roll_joint`：`[-1.0, 0.35]`
  - 其余 19 轴（含手肘、手臂、膝盖与并联踝）维持官方 URDF/RPO 严限位不变。
  - **Gazebo 物理关节范围仍为官方 URDF 的 `±0.2 rad`**（本仓库未改 URDF/SDF 物理限位，仅部署软件阈值放到 `±0.35 rad`）。软件限位放宽不代表机械/自碰撞安全边界，实机表现与机械安全边界仍需现场吊架/保护绳 + 急停受控验证。
- **动态平滑开关默认关闭**：`RPO_BLEND_IN_S`、`RPO_PD_MAX_ACCEL` 默认均为 0（未设置）。二者仅作为实验选项，可能引入首帧保持、跟踪滞后或反向超调风险，未经验证不要开启；详见 `V7_GUARD.md`。
- **原版 5 秒黑匣子保持不变**：250 Hz 控制环最近 1250 行 + 50 Hz 推理环最近 250 行 + 最近 32 个事件，约 1.21 MB 环形预分配；默认 `/var/tmp`，可用 `RPO_LOG_DIR` 指定已有可写目录；现场使用 `python3 scripts/read_v7_log.py "$LOG" --events`（或重定向 JSONL）解析，停止写入后再解析，详见 `V7_GUARD.md`。黑匣子不能替代独立急停或机械限位。
- **一键无损回退**：远端 `main` 分支保持 V6 基线 `d7e5bb4` 不动。现场异常或需要回退时，切回 `main` 分支（V6 基线）或直接使用机器人原有独立工作空间即可秒级回退，不影响 V7 分支与模型资产。
- **模型与配置指纹**：`policy_supermimic_v7_17k_packed.onnx` SHA256 `33c80a0db0d20ab80196b3b7741fab8851dca3bd3230a1e58f6c40e5deaeb518`；默认配置 3 动作列表（首项 `official_reach_mjlab`）与 `±0.35` 髋软限位见 `rpo_supermimic_v7_safe5.yaml` / `rpo_amp_v7_omni.yaml`。

## 回退方式

1. 切回远端 `main`（V6 基线 `d7e5bb4`）：
   ```bash
   git fetch origin main
   git checkout main
   ```
   或直接拉取 `main` 的 V6 部署包/原有独立工作空间；无需修改 V7 分支。
2. 若已在现场启动 V7，先按既有安全流程暂停/失能并确认机器人由吊架或急停保护，再切换到原 V6 工作空间或 `main` 分支部署。

## 文档与安全记录

- `V7_GUARD.md`：速度源看门狗（250 ms 断联清零、中性重捕获）、暂停/恢复语义、原版 5 秒黑匣子、两个实验开关与离线验证方法。
- `scripts/read_v7_log.py`：黑匣子离线解析工具。
- `tests/v7_guard_test.cpp`：看门狗/限速/黑匣子离线测试。
