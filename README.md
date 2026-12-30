# RPO V8 Hybrid Deploy（`v8-release`）

RPO 人形机器人 V8 运控发布仓库：锁定 AMP `v2_plus150.onnx` + SuperMimic V8-58_scratch_30k（`rpo_supermimic_v8_30k_primary.onnx`）混合部署，3 动作菜单为 **Reach / Wave / official_dance1**。本分支基于 `v7-release`（`c933096`）创建，保留 `v7-release` 与远端 `main`（V6 基线 `d7e5bb4`）不动；只包含主 30k 模型与 V7 既有 3999 回退资产，**不包含备用模型/配置**。

- GitHub：<https://github.com/cnhowie/rpo-hybrid-deploy>
- 发布分支：`v8-release`
- 基线分支：`v7-release` = `c933096bea4d1bb69d3b8994e539dfc6abb02f23`（保持不动）
- 远端 `main`：保留 `d7e5bb4`（V6 回退基线，不动）
- 许可证：GPL-3.0（见 `LICENSE`）

## 现场文档导航

- **真机现场操作手册（老板/现场负责人直接照做）**：[`DEPLOYMENT.md`](DEPLOYMENT.md)（克隆、SSH/SCP、隔离部署、`robot.yaml` 标定保留、编译启动、手柄按键、分步测试、黑匣子、RDK X5 排查、一键回退 3999）
- **现场 Agent 执行手册（笔记本 OpenCode/现场 Agent）**：[`AGENT_HANDOFF.md`](AGENT_HANDOFF.md)（V8 变更摘要、Agent 可做操作、红线、故障速查与汇报格式）
- 看门狗与黑匣子机制说明仍见 [`V7_GUARD.md`](V7_GUARD.md)（V8 沿用同一套守卫与黑匣子实现）。
- 说明：`robots/rpo/motions/README.md` 为历史 V7 动作清单说明，保留作资料；**V8 最终 3 动作严格以 `robots/rpo/configs/rpo_supermimic_v8_30k_menu3.yaml` 和本文档为准**。

## 锁定资产与指纹

| 资产 | 文件 | SHA256 |
|---|---|---|
| AMP 主模型 V8 | `robots/rpo/models/rpo_amp_v8_v2_plus150.onnx` | `fc7bce014a3697d10b93a862caaebe2313672e2a61893f302c486851fa31b22d` |
| SuperMimic 主模型 30k | `robots/rpo/models/rpo_supermimic_v8_30k_primary.onnx` | `aa6cee4c242106e4dfc3041a1f61da315716483e880d2f616157e66f5f15d16f` |
| V7 既有 3999 回退模型（保留） | `robots/rpo/models/rpo_amp_v6_unified.onnx` | `691571c7e82f07a9833f5a61b4ae3e632eb52cbd0de81970e3d1fc82ec336214` |
| Reach 动作 | `robots/rpo/motions/01_official_reach.npz` | `fe522fecf713e22a0f5d4cea57313d074168734ab631792933c3fd4d82515f73` |
| Wave 动作 | `robots/rpo/motions/02_official_wave.npz` | `586aef2af40c6ef38141b407ba0af0dabdfe19484252f25a3b9ecd449217d91b` |
| official_dance1 动作 | `robots/rpo/motions/03_official_dance1.npz` | `80bb90cf1f2fdb425e8c1b7995656f6622e8b60ed684ab7f18743d8af3b4843e` |
| V8 主启动配置 | `robots/rpo/configs/rpo_v8_hybrid_30k_primary.yaml` | `05d280383946c1e7ac16ae2fc11ef1f1e55fecf85f0eec3c4e4a8af93475f331` |
| V8 AMP 配置 | `robots/rpo/configs/rpo_amp_v8_omni.yaml` | `a5176d15513c7351b2406c946209916fb2db260fd9b9448bab215f576da44632` |
| V8 SuperMimic 3 动作配置 | `robots/rpo/configs/rpo_supermimic_v8_30k_menu3.yaml` | `05c605528dd6b191ca943358df57e93348fe16cc2903d8eda337a105f12cb938` |
| Xbox 手柄映射（原样保留） | `configs/joy/xbox_xinput.yaml` | `5c18dc422a6300a66e3dbff65f1f603f754551dc8d8355ec008235309f61fba6` |

- 现场 `robot.yaml` 标定不随仓库发布；仓库自带 `robots/rpo/robot.yaml` 为默认模板，**严禁拿它当现场标定，也绝不覆盖/改写现场标定**。部署时必须把现场实际标定复制到隔离新工作空间的 V8 副本中并核对哈希。
- V8 配置沿用 V7 真实物理/软件限位、obs_layout、frame_stack、usd2urdf、action_scale、默认角度与 kp/kd；smoothing 保持默认关闭。`rpo_amp_v7_omni.yaml`（3999 + 旧速度框）与 `rpo_amp_v6_unified.onnx` 原样保留，用于一键回退 3999。

## 克隆（必须带 `--recursive`）

`thirdparty/cnpy` 是 git 子模块（`https://github.com/rogersce/cnpy`，提交 `4e8810b1a8637695171ed346ce68f6984e585ef4`），编译依赖其中的 `cnpy.h` / `cnpy.cpp`：

```bash
git clone --recursive --branch v8-release https://github.com/cnhowie/rpo-hybrid-deploy.git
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

### 3. 启动入口（推荐使用现场工作空间自带的 `tools/start_robot.sh`）

> `tools/start_robot.sh` 来自现场原官方 `roboparty_deploy` 工作空间（不在本仓库内）；按 `DEPLOYMENT.md` 并排复制现场工作空间后保留原启动命令不变。没有该脚本时使用下方 `ros2 launch` 兜底。

**主启动（V8 Hybrid：AMP v2_plus150 + SuperMimic 30k 3 动作）**：

```bash
cd "$HOME/roboparty_deploy_v8"
./tools/start_robot.sh rpo rpo_v8_hybrid_30k_primary
```

ROS 2 兜底：

```bash
ros2 launch roboparty_inference inference.launch.py \
  robot:=rpo policy:=rpo_v8_hybrid_30k_primary joy:=xbox_xinput
```

**纯 AMP（主锁定 v2_plus150 + 中档宽框）**：

```bash
./tools/start_robot.sh rpo rpo_amp_v8_omni
# 或 ros2 launch roboparty_inference inference.launch.py robot:=rpo policy:=rpo_amp_v8_omni joy:=xbox_xinput
```

**纯 3 动作 SuperMimic（V8 30k）**：

```bash
./tools/start_robot.sh rpo rpo_supermimic_v8_30k_menu3
# 或 ros2 launch roboparty_inference inference.launch.py robot:=rpo policy:=rpo_supermimic_v8_30k_menu3 joy:=xbox_xinput
```

**一键回退 3999（保留原 V7 纯 AMP 配置与旧安全速度框）**：

```bash
./tools/start_robot.sh rpo rpo_amp_v7_omni
```

- `rpo_amp_v7_omni.yaml` 与 `rpo_amp_v6_unified.onnx`（SHA `691571c7...`，3999 回退模型）在本分支原样保留；该配置使用原 V7 旧速度框 `[-0.2, 0.6, -0.15, 0.15, -0.5, 0.5]`。
- **不要**把 3999 回退模型套用 `rpo_amp_v8_omni.yaml` 的新宽框（新宽框只对 `v2_plus150` 完成验证）。
- 回退后复核 `ros2 param get /inference_node policy_config` 指向 `rpo_amp_v7_omni`，且原工作空间/原 `robot.yaml` 未改。

## V8 三动作菜单（由稳到难；手柄默认首项 index 0）

配置 `robots/rpo/configs/rpo_supermimic_v8_30k_menu3.yaml` 的 `motions:` 严格为：

| 菜单顺序 | index | 动作 | 文件 | 说明/来源 | 帧数 / 时长 |
|---:|---:|---|---|---|---:|
| 1（默认首项） | 0 | **Reach** | `01_official_reach.npz` | 官方伸手/前伸（`official_reach_mjlab.npz`），最稳，优先测 | 435 / 8.70 s |
| 2 | 1 | **Wave** | `02_official_wave.npz` | 官方挥手打招呼（`official_wave_mjlab.npz`） | 218 / 4.36 s |
| 3 | 2 | **official_dance1** | `03_official_dance1.npz` | 官方舞蹈 1（`official_dance1_mjlab.npz`），前两条稳后再测 | 999 / 19.98 s |

- 已剔除 Tatsia、official_dance0、a3_swing_arms、yundong0、lift_box 等；V8 最终菜单仅以上 3 条。
- 推荐现场测试顺序：**AMP 站稳 → Reach → Wave → official_dance1**（菜单 1→3）；每条动作播完停在末帧，必须按 `RB` 回 AMP 并确认站稳后再选下一条。
- 动作结束不会自动回 AMP；异常时优先拍物理急停/确保吊架，不要强行在极端姿态按 `RB`。

## AMP 全向速度框与 Xbox 手柄映射

- `rpo_amp_v8_omni.yaml` 锁定中档安全框：`clip_cmd: [-0.20, 0.70, -0.25, 0.25, -0.60, 0.60]`（`vx` 前进 ≤ **0.70** m/s、后退 ≥ **-0.20** m/s；`vy` 左右横移 **±0.25** m/s；`vyaw` 原地转向 **±0.60** rad/s）。
- 默认 Xbox 配置 `configs/joy/xbox_xinput.yaml` 与 V7 原样一致：三轴 `deadzone: 0.08`、`scale: 1.0`。`JoyMapper::compute_cmd_vel` 计算式为 `clamp((raw * scale) * clip_hi, clip_lo, clip_hi)`，满行程线性映射到正向上限 `vx=0.70`、`vy=0.25`、`vyaw=0.60`；偏移 ≤0.08 输出 0（消除回零漂移）。
- **不要把 `scale` 改成 0.70/0.25/0.60**（会与 `clip_hi` 二次相乘降低满行程速度）；不要改 `deadzone` 除非现场明确要求并重新验证。
- 保留 250 ms 速度源断联清零：超时、暂停恢复、换源或无效速度后必须先让摇杆/扳机回中一次（全零）才重新接收非零速度。`B` 只是暂停/启动推理，不是失能或急停。
- 前进 0.70 m/s 松杆后仍有余速，向前至少留 **约 25 cm 刹停空间**（建议更大安全余量）。

## 重要边界、风险与默认关闭的实验项

- **4 个髋轴软件限位 `±0.35 rad` 仅为部署端软件熔断边界**：
  - Joint 1 `left_thigh_yaw_joint`：`[-1.0, 0.35]`
  - Joint 2 `left_thigh_roll_joint`：`[-0.35, 1.0]`
  - Joint 7 `right_thigh_yaw_joint`：`[-0.35, 1.0]`
  - Joint 8 `right_thigh_roll_joint`：`[-1.0, 0.35]`
  - 其余 19 轴（含手肘、手臂、膝盖与并联踝）维持官方 URDF/RPO 严限位。Gazebo/URDF 物理关节范围仍为官方 URDF 的 `±0.2 rad`；软件限位不放宽机械/自碰撞安全边界，实机必须吊架/保护绳 + 物理急停受控验证。
- **动态平滑开关默认关闭**：`RPO_BLEND_IN_S`、`RPO_PD_MAX_ACCEL` 默认均为 0（未设置）。未经验证不要开启，详见 `V7_GUARD.md`。
- **原版 5 秒黑匣子保持不变**：250 Hz 控制环最近 1250 行 + 50 Hz 推理环最近 250 行 + 最近 32 个事件（约 1.21 MB）；默认 `/var/tmp`，可用 `RPO_LOG_DIR` 指定；用 `python3 scripts/read_v7_log.py "$LOG" --events` 解析，停止写入后再解析。黑匣子不能替代独立急停或机械限位。
- **保留现场 `robot.yaml` 标定**：V8 发布包不包含现场标定；部署时从原工作空间实际生效路径复制到全新隔离工作空间，`cmp`/SHA256 一致后再启动，原标定与原工作空间只读保留。
- **首次动态测试安全重点**：全程吊架承重 + 物理急停可及；第一轮先测左右侧移与斜向换向/松杆停步，再测前进 0.70、后退和转向；禁止在未确认安全的情况下直接满速连续运动。
- **一键回退**：现场异常时先按正常顺序停止/失能，再启动 `rpo_amp_v7_omni`（原 V7 3999 配置）或切回原现场工作空间；不要覆盖原目录/原 `robot.yaml`。

## 回退方式

1. **一键回退 3999 纯 AMP**：`./tools/start_robot.sh rpo rpo_amp_v7_omni`（原 V7 配置 + 原有 `rpo_amp_v6_unified.onnx`，旧速度框；不需要重编译）。
2. **回退原现场工作空间**：确认 V8 已安全停止且电机失能后，在原 `roboparty_deploy` 工作空间执行现场原启动命令。
3. **历史分支**：`v7-release`（`c933096`）与远端 `main`（`d7e5bb4`）保持不动；如需查看/部署 V7 发布，切到 `v7-release` 分支或原有 V7 隔离目录，不要混用 V8 配置与 V7 模型。

## 文档与安全记录

- `DEPLOYMENT.md`：V8 真机现场操作手册（含隔离部署、`robot.yaml` 标定保留、启动/回退、手柄与分步测试）。
- `AGENT_HANDOFF.md`：V8 现场 Agent 执行手册（红线、预检命令、故障速查、汇报格式）。
- `V7_GUARD.md`：速度源看门狗（250 ms 断联清零、中性重捕获）、暂停/恢复语义、原版 5 秒黑匣子、实验开关与离线验证方法（V8 沿用）。
- `scripts/read_v7_log.py`、`tests/v7_guard_test.cpp`：黑匣子解析与看门狗离线测试。
