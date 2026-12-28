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

主入口（默认 V7 Hybrid：AMP + 7 动作 SuperMimic）：

```bash
ros2 launch roboparty_inference inference.launch.py \
  robot:=rpo policy:=rpo_v7_hybrid_omni_display joy:=xbox_xinput
```

纯 AMP 入口：

```bash
ros2 launch roboparty_inference inference.launch.py \
  robot:=rpo policy:=rpo_amp_v7_omni joy:=xbox_xinput
```

纯 7 动作入口（SuperMimic V7_17k）：

```bash
ros2 launch roboparty_inference inference.launch.py \
  robot:=rpo policy:=rpo_supermimic_v7_safe5 joy:=xbox_xinput
```

对应配置文件位于 `robots/rpo/configs/`：

- 主入口 `robots/rpo/configs/rpo_v7_hybrid_omni_display.yaml`（引用 `rpo_amp_v7_omni.yaml` 与 `rpo_supermimic_v7_safe5.yaml`，初始策略 `amp`）
- 纯 AMP `robots/rpo/configs/rpo_amp_v7_omni.yaml`
- 纯 7 动作 `robots/rpo/configs/rpo_supermimic_v7_safe5.yaml`（保留原文件名以兼容既有启动命令，默认含 7 条动作）

## 默认 7 动作菜单与现场验证顺序（由稳到难）

默认入口 `rpo_v7_hybrid_omni_display.yaml` 加载以下 7 条已验收动作（配置顺序即菜单顺序，按由稳到难/由简到繁排列；未集成候选动作不替换默认入口）。**手柄默认首项为最稳的 `cmu_bow_113_02` 鞠躬**：

| 菜单顺序 | 动作 | 文件 | 说明/来源 |
|---:|---|---|---|
| 1（默认首项） | cmu_bow_113_02（鞠躬） | `cmu_bow_113_02.npz` | CMU 113_02 Bow，最稳/最简单开场；CMU MoCap 重定向部署件（四重体检通过） |
| 2 | yundong0 | `yundong0_mjlab.npz` | 综合律动/运动片段 0 |
| 3 | cmu_stretch_111_32（舒展） | `cmu_stretch_111_32.npz` | CMU 111_32 Stretch and Yawn，高举/扩胸舒展；CMU MoCap 重定向部署件（四重体检通过） |
| 4 | Reach | `official_reach_mjlab.npz` | 官方伸手/前伸动作 |
| 5 | Wave | `official_wave_mjlab.npz` | 官方挥手（Wave） |
| 6 | dance2_subject5 | `dance2_subject5_hl.npz` | LAFAN1 `dance2_subject5` 舞蹈高光片段 |
| 7 | dance2_subject3 | `dance2_subject3_hl.npz` | LAFAN1 `dance2_subject3` 舞蹈高光片段 |

推荐现场验证顺序：**AMP 站稳 → cmu_bow_113_02 → yundong0 → cmu_stretch_111_32 → Reach → Wave → dances（dance2_subject5 / dance2_subject3）**（即菜单由稳到难顺序）；每次动作播完先 Return 回 AMP，再选下一条。

新增两条 CMU 动作来自 `rpo_v7_new_motions_auto/approved_motions/` 的部署用 NPZ（已通过四重体检，且与 Gazebo 跨引擎快筛副本逐字节一致），SHA256：`cmu_bow_113_02.npz` = `f32a188e65fec852ed7764a0d9dd5b5fc8eddc87bd7e36d8bfeec3af5f1b2a80`；`cmu_stretch_111_32.npz` = `4ef40ad95ad7cb6b06f596acb81369b1012c2a886af8f2c4e1bae40a6c2a9937`。动作字段与来源详见 `robots/rpo/motions/README.md`。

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
- **模型与配置指纹**：`policy_supermimic_v7_17k_packed.onnx` SHA256 `33c80a0db0d20ab80196b3b7741fab8851dca3bd3230a1e58f6c40e5deaeb518`；默认配置 7 动作列表（首项 `cmu_bow_113_02`）与 `±0.35` 髋软限位见 `rpo_supermimic_v7_safe5.yaml` / `rpo_amp_v7_omni.yaml`。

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
