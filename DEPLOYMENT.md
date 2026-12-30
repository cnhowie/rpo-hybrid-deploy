# RPO V8 真机现场部署与操作手册（`v8-release`）

本手册给老板/现场负责人直接照着执行，适用于 `https://github.com/cnhowie/rpo-hybrid-deploy` 的 `v8-release` 分支。核心原则：**在独立隔离目录部署，绝不覆盖机器人原版代码、原工作空间和现场 `robot.yaml` 标定；全程吊架保护 + 物理急停可用**。

> 现场账号、IP、SSH 端口、密码/私钥由现场人员提供，本文只用占位符 `<board_user>@<board_ip>`、`<ssh_port>`，**不要把真实凭据写入仓库或聊天记录**。

## 0. 版本与安全边界（先读）

- **主启动配置**：`rpo_v8_hybrid_30k_primary.yaml`（AMP v2_plus150 + SuperMimic V8 30k 3 动作，`initial: amp`，切换过渡 0.25 s）。
- **纯 AMP 配置**：`rpo_amp_v8_omni.yaml`（锁定 AMP `rpo_amp_v8_v2_plus150.onnx` + 中档安全速度框 `[-0.20, 0.70, -0.25, 0.25, -0.60, 0.60]`）。
- **纯 3 动作配置**：`rpo_supermimic_v8_30k_menu3.yaml`（SuperMimic 30k + 3 动作）。
- **模型与指纹**：
  - AMP 主模型 `robots/rpo/models/rpo_amp_v8_v2_plus150.onnx`（1,168,731 字节，SHA256 `fc7bce014a3697d10b93a862caaebe2313672e2a61893f302c486851fa31b22d`）。
  - SuperMimic 主模型 `robots/rpo/models/rpo_supermimic_v8_30k_primary.onnx`（11,328,837 字节，SHA256 `aa6cee4c242106e4dfc3041a1f61da315716483e880d2f616157e66f5f15d16f`）。
  - V7 既有 3999 回退模型 `robots/rpo/models/rpo_amp_v6_unified.onnx`（SHA256 `691571c7e82f07a9833f5a61b4ae3e632eb52cbd0de81970e3d1fc82ec336214`，仅用于 `rpo_amp_v7_omni.yaml` 一键回退）。
- **3 动作菜单（严格顺序；手柄默认首项 index 0）**：
  1. `01_official_reach.npz` — **Reach**（官方 Reach，默认首项，最稳，优先测试；435 帧 / 8.70 s）。
  2. `02_official_wave.npz` — **Wave**（官方挥手；218 帧 / 4.36 s）。
  3. `03_official_dance1.npz` — **official_dance1**（官方舞蹈 1；999 帧 / 19.98 s，前两条稳定后再测）。
- **安全边界**：
  - 仅 Joint 1/2/7/8 四个髋轴的部署端软件限位为 `±0.35 rad`（与 V7 相同），其余 19 轴维持官方 URDF/RPO 严限位；Gazebo/URDF 物理关节范围仍是 `±0.2 rad`。软件限位不是机械/自碰撞安全边界，实机必须靠**承重吊架/保护绳 + 物理急停**受控验证。
  - 动态平滑默认关闭：`RPO_BLEND_IN_S=0`、`RPO_PD_MAX_ACCEL=0`；未经验证不要开启。
  - 250 ms 速度源看门狗保留：超时/暂停恢复/换源/无效速度后必须回中一次（全零指令）才重新接收非零速度；`B` 只是启动/暂停推理，不是失能或急停。
- **原版保留**：机器人原工作空间（默认示例 `~/roboparty_deploy`）、原 `robot.yaml` 标定、原策略和原启动方式不改；V8 只放进新的隔离工作空间。
- **本分支只含主 30k 与 V7 既有 3999 回退资产，不包含备用模型/配置**；`v7-release` 与远端 `main` 保持不动。

## 1. 笔记本克隆与完整性检查

在笔记本 Linux/WSL/Git Bash 的新目录执行：

```bash
git clone --recursive --branch v8-release https://github.com/cnhowie/rpo-hybrid-deploy.git
cd rpo-hybrid-deploy

git rev-parse HEAD
git status --short
git submodule status --recursive
ls -l thirdparty/cnpy/cnpy.h thirdparty/cnpy/cnpy.cpp
sha256sum robots/rpo/models/rpo_amp_v8_v2_plus150.onnx \
          robots/rpo/models/rpo_supermimic_v8_30k_primary.onnx \
          robots/rpo/models/rpo_amp_v6_unified.onnx
sha256sum robots/rpo/motions/01_official_reach.npz \
          robots/rpo/motions/02_official_wave.npz \
          robots/rpo/motions/03_official_dance1.npz
grep '^motions:' robots/rpo/configs/rpo_supermimic_v8_30k_menu3.yaml
grep '^clip_cmd:' robots/rpo/configs/rpo_amp_v8_omni.yaml
cat robots/rpo/configs/rpo_v8_hybrid_30k_primary.yaml
```

确认：

- 分支 `v8-release`；`thirdparty/cnpy` 行首无 `-`，提交为 `4e8810b1a8637695171ed346ce68f6984e585ef4`，`cnpy.h`/`cnpy.cpp` 非空；
- AMP V8 模型 SHA256 = `fc7bce014a3697d10b93a862caaebe2313672e2a61893f302c486851fa31b22d`；
- SuperMimic 30k SHA256 = `aa6cee4c242106e4dfc3041a1f61da315716483e880d2f616157e66f5f15d16f`；
- 3999 回退模型 SHA256 = `691571c7e82f07a9833f5a61b4ae3e632eb52cbd0de81970e3d1fc82ec336214`；
- 3 动作 SHA256 分别为 `fe522fec...`、`586aef2a...`、`80bb90cf...`（完整值见 README.md）；
- `motions:` 严格为 `[01_official_reach.npz, 02_official_wave.npz, 03_official_dance1.npz]`；
- `clip_cmd:` 为 `[-0.20, 0.70, -0.25, 0.25, -0.60, 0.60]`；
- 主入口 `policies` 为 `amp`（`rpo_amp_v8_omni.yaml`）+ `supermimic`（`rpo_supermimic_v8_30k_menu3.yaml`），`initial: amp`，`transition_duration: 0.25`。

如果 clone 时漏了 `--recursive`：

```bash
git submodule update --init --recursive
```

## 2. SSH 登录机载板并 SCP 上传到独立隔离目录

先把占位符替换为现场提供的真实信息；密码/私钥只在本地终端输入：

```bash
ssh -p <ssh_port> <board_user>@<board_ip> 'hostname && uname -m && df -h ~'
```

首次连接请与现场核对主机指纹。确认空间充足后，在笔记本把干净克隆上传到板端新目录（不覆盖任何已有目录）：

```bash
ssh -p <ssh_port> <board_user>@<board_ip> 'mkdir -p ~/rpo_transfer_v8'
scp -P <ssh_port> -r ./rpo-hybrid-deploy <board_user>@<board_ip>:~/rpo_transfer_v8/
ssh -p <ssh_port> <board_user>@<board_ip>
```

也可在笔记本打包后 SCP，到板端再解压；只要保留 `.git` 与 `thirdparty/cnpy` 实体文件且目标目录是全新的即可。若板端 SFTP 不可用，现场确认后可用 `scp -O`。SSH 端口非 22 时对应使用 `-p` / `-P`。

## 3. 检查并处理板端原有自启动/残留进程（先记录，不要直接杀）

在机载板 Bash 上先只读检查原系统；发现多个节点或自启动项时先记录并确保原控制权已安全释放，不要直接 `kill -9` 或覆盖原目录：

```bash
screen -ls
pgrep -af '[i]nference_node|[j]oy_node'
ros2 node list
ros2 param get /inference_node robot_config
ros2 param get /inference_node policy_config
ros2 param get /inference_node joy_config
systemctl list-units --type=service --state=running | grep -Ei 'roboparty|inference|joy|ros' || true
systemctl --user list-units --type=service --state=running | grep -Ei 'roboparty|inference|joy|ros' || true
crontab -l 2>/dev/null | grep -Ei 'roboparty|inference|start_robot' || true
```

- 原版正在运行且需要让出控制权时，先确保吊架承重、机器人安全，再按正常顺序停止（禁止只杀 `screen` 代替失能）：

```bash
ros2 service call /stop_inference std_srvs/srv/Trigger
ros2 service call /deinit_motors std_srvs/srv/Trigger
# 确认服务 success=True、电机灯变红后，再退出旧会话：
screen -S inference_session -X quit
screen -S joy_session -X quit
```

- 如果发现系统服务/开机自启动会自动拉起旧 `inference_node`，由现场负责人确认临时停用或使用独立 ROS 域隔离；**不要卸载、删除或改写原版工作空间**。启动 V8 前必须确认只剩 V8 一套控制节点。

## 4. 核对并复用现场 `robot.yaml` 标定，隔离部署编译

### 4.1 找到实际生效的标定

优先从原 ROS 会话读取实际参数路径，或检查原工作空间中的 `robots/rpo/robot.yaml`（注意软链接）：

```bash
# 如果原节点仍可查询参数，记录实际路径：
ros2 param get /inference_node robot_config

# 或者按默认原工作空间定位（现场路径不同则改 ORIG_WS）：
ORIG_WS="$HOME/roboparty_deploy"
CALIB=$(realpath -e "$ORIG_WS/src/inference/robots/rpo/robot.yaml")
echo "$CALIB"
sha256sum "$CALIB"
```

**绝对不要覆盖/改写原 `CALIB` 或原工作空间任何文件**；仓库自带的 `robots/rpo/robot.yaml` 是默认零位模板，不能直接当作现场标定使用，也绝不提交现场标定到 git。

### 4.2 并排建立隔离 V8 工作空间

以官方 `roboparty_deploy` 工作空间为例（保留其 `tools/start_robot.sh`，让启动命令零变化；如果现场只有独立的 V8 源码目录，见 4.4 的 `ros2 launch` 兜底）：

```bash
mkdir -p "$HOME/roboparty_deploy_v8"
rsync -a \
  --exclude=build \
  --exclude=install \
  --exclude=log \
  --exclude=src/inference \
  "$ORIG_WS/" "$HOME/roboparty_deploy_v8/"

# 放入 V8 发布仓库（来自传输目录）
cp -a "$HOME/rpo_transfer_v8/rpo-hybrid-deploy" \
      "$HOME/roboparty_deploy_v8/src/inference"

# 仅把现场标定复制到新工作空间的 V8 副本（-L 解引用软链接）
cp -L "$CALIB" "$HOME/roboparty_deploy_v8/src/inference/robots/rpo/robot.yaml"
cmp "$CALIB" "$HOME/roboparty_deploy_v8/src/inference/robots/rpo/robot.yaml"
sha256sum "$HOME/roboparty_deploy_v8/src/inference/robots/rpo/robot.yaml"
```

确认 `cmp` 无输出且两者 SHA256 与 `$CALIB` 一致；新目录中不能有指回原工作空间的软链接。**仓库内原 `robots/rpo/robot.yaml` 模板保持原样，不要修改/提交它；现场标定只存在于隔离工作空间且保留原始副本。**

### 4.3 编译（板端 ROS 2 环境）

```bash
cd "$HOME/roboparty_deploy_v8"
source "/opt/ros/${ROS_DISTRO:?请确认现场 ROS 发行版，不要猜}/setup.bash"
colcon build --symlink-install --packages-select roboparty_inference
source install/setup.bash
```

查看第一条实际编译错误；缺依赖时记录包名与版本，不要盲改系统或提权。V8 上线前可在新工作空间再验证一次离线守卫测试（可选）：

```bash
cd src/inference
g++ -std=c++17 -Wall -Wextra -Werror -Isrc tests/v7_guard_test.cpp -o /tmp/v7_guard_test
/tmp/v7_guard_test
mkdir -p /tmp/v7_guard_log && RPO_LOG_DIR=/tmp/v7_guard_log /tmp/v7_guard_test abrupt
```

### 4.4 隔离部署启动命令

每次启动前确认吊架已承重、机器人周围清场、物理急停可及、原控制节点已完全退出、只有一套 `/inference_node`。

**主启动（V8 Hybrid：AMP + SuperMimic 30k 3 动作）**：

```bash
cd "$HOME/roboparty_deploy_v8"
./tools/start_robot.sh rpo rpo_v8_hybrid_30k_primary
```

**纯 AMP 启动**（主入口异常时先用纯 AMP；默认稳站/全向行走）：

```bash
cd "$HOME/roboparty_deploy_v8"
./tools/start_robot.sh rpo rpo_amp_v8_omni
```

**纯 3 动作 SuperMimic 启动**：

```bash
cd "$HOME/roboparty_deploy_v8"
./tools/start_robot.sh rpo rpo_supermimic_v8_30k_menu3
```

**一键回退 3999 纯 AMP（保留原 V7 配置/旧安全速度框）**：

```bash
cd "$HOME/roboparty_deploy_v8"
./tools/start_robot.sh rpo rpo_amp_v7_omni
```

- **V8 纯 AMP 速度框**：`rpo_amp_v8_omni.yaml` 锁定 `clip_cmd: [-0.20, 0.70, -0.25, 0.25, -0.60, 0.60]`（前进上限 0.70 m/s、后退 -0.20 m/s、横移 ±0.25 m/s、转向 ±0.60 rad/s）。
- **推荐启动/复测后顺序**：先纯 AMP 站稳；若出现速度/跟踪异常可一键回退 3999；不要混用 3999 与 V8 宽框。
- **Xbox 手柄映射/死区**：默认 `configs/joy/xbox_xinput.yaml` 三轴 `deadzone=0.08`，`scale` 保持 **1.0**。`JoyMapper::compute_cmd_vel` 按 `(raw * scale) * clip_hi` 再裁剪计算，故 `scale=1.0` 即让摇杆/扳机满行程线性映射到正向上限 `vx=0.70`、`vy=0.25`、`vyaw=0.60`；偏移 ≤0.08 时输出为 0（消除实体手柄回零漂移导致的原地踏步），反向请求受 `clip_cmd` 下限裁剪，松手回中应停止；250 ms 断联清零保护仍有效。（不要把 `scale` 写成 0.70/0.25/0.60，否则会二次乘 `clip_hi` 导致满行程大幅降低。）

说明：

- `tools/start_robot.sh` 来自现场原官方 `roboparty_deploy` 工作空间，随 4.2 并排复制保留；它负责检测 ROS、配置 FastDDS、启动 `joy_node` 与 `inference_node`（并可能自动编译）。若该脚本不存在或现场不使用该脚本，只能用 ROS 2 兜底（先完成 4.3 的 `colcon build` 与 `source install/setup.bash`）：
  ```bash
  ros2 launch roboparty_inference inference.launch.py \
    robot:=rpo policy:=rpo_v8_hybrid_30k_primary joy:=xbox_xinput
  # 纯 AMP：
  ros2 launch roboparty_inference inference.launch.py \
    robot:=rpo policy:=rpo_amp_v8_omni joy:=xbox_xinput
  # 纯 3 动作：
  ros2 launch roboparty_inference inference.launch.py \
    robot:=rpo policy:=rpo_supermimic_v8_30k_menu3 joy:=xbox_xinput
  # 一键回退 3999：
  ros2 launch roboparty_inference inference.launch.py \
    robot:=rpo policy:=rpo_amp_v7_omni joy:=xbox_xinput
  ```
  此兜底需要自行确认 `joy_node` 已启动、`/joy` 有输出以及 FastDDS/CPU 隔离配置与现场一致。
- 启动后在新终端（加载一致的 ROS/DDS 环境）复核：
  ```bash
  ros2 node list
  ros2 param get /inference_node policy_config
  ros2 param get /inference_node robot_config
  ros2 param get /inference_node joy_controls
  ros2 topic echo /joy --once
  ```
  确认路径指向 `roboparty_deploy_v8`，`robot_config` 为现场标定副本，`policy_config` 为 `rpo_v8_hybrid_30k_primary`（或所选配置），且只有一套 `/inference_node` 在控电机。查看节点日志可 `screen -r inference_session`（`Ctrl+A` 再 `D` 脱离，**不要直接杀会话代替失能**）。

## 5. 上电自检与 Xbox 手柄操作

### 5.1 上电流程（对齐官方安全指南）

1. 检查**承重防摔移动吊架**已挂好、周围清场、确认总电源**物理急停**位置；电池电压 **低于 50 V 停止测试先充电**；检查脚踝连杆与关键紧固件无松动。
2. 如需，先用原版策略确认电池、电机、IMU、手柄和急停正常，再按第 3 节安全停机、释放控制权。
3. 启动 V8 节点并完成 4.4 参数/节点核验；闭合主电源确认全身电机灯为**红色（失能）**。
4. **使能/失能自检**：按手柄 **`X`** 使能（红→绿）→ 再按 **`X`** 失能（绿→红）→ 确认正常后再按 **`X`** 使能。
5. 吊架承重下按 **`A`** 平滑复位到默认站姿（约 4 秒），确认无异常偏移；保持吊架护绳保护，让双脚平稳落地。
6. **确认摇杆/扳机全部回中**；按 **`B`** 启动推理，先验证 AMP 原地静止站稳，再进行后续动作。

### 5.2 完整 Xbox 手柄按键表（默认 XInput）

| 按键 | 功能 | 安全注意 |
|---|---|---|
| **X** | 电机使能 / 失能切换（红/绿灯） | 物理急停优先于软件失能；切换前确认吊架承重 |
| **A** | 关节平滑 Reset 到默认站姿（约 4 s） | 必须在吊架承重下执行，确认周围无障碍 |
| **B** | 启动 / 暂停推理 | **B 不是电机失能**；暂停不自动清空旧速度指令。暂停/断联恢复后须**松手回中一次**（全零指令）才重新接收非零速度 |
| **Y** | 切换手柄与 `/cmd_vel` 速度源 | 换源后同样先松手回中一次，确认速度源在线 |
| **右摇杆** | 前进 / 后退 / 横移（`vx` / `vy`；上下满行程映射到 `vx=+0.70/-0.20`，左右满行程 `vy=±0.25`；`deadzone=0.08`） | 偏移 ≤0.08 不输出，需推过死区才动；前后已由 `clip_cmd` 限幅；小幅度点动，手离开摇杆回中停止；**前进 0.70 m/s 松杆后仍有余速，前方至少留约 25 cm 刹停空间** |
| **LT / RT** | 左 / 右转向（`vyaw=±0.60`；`deadzone=0.08`，`scale=1.0`） | 扳机偏移 ≤0.08 不输出，满行程映射 ±0.60 rad/s；转向时保持吊架保护，避免大幅连续转动 |
| **十字键左 / 右** | 选择上一条 / 下一条动作（终端显示 `Selected ...`） | 仅在 AMP 站稳状态下选择；首次从默认首项 index 0 开始 |
| **LB** | 播放选中的动作（Play） | 需 AMP 站稳约 0.4 s（三轴速度 <0.05、`g_z < -0.990`、角速度 <0.15、关节速度 RMS <0.25） |
| **RB** | 回 AMP（Return） | 请求优先，但不保证任意大倾角姿态都能安全接管；动作播完停在末帧，须手动按 RB 回 AMP |

**特别提醒**：速度源/遥控断联超过 **250 ms** 会自动清零三轴速度；超时、暂停恢复、换源或无效速度后，必须先让摇杆/扳机回到全零中位一次，才会重新接受非零指令。**默认手柄死区 `deadzone=0.08`**：偏移 ≤0.08 输出为 0，超过后按 `scale=1.0` 线性映射到定稿框上限；若仍原地踏步，先确认已用最新 `xbox_xinput.yaml` 并让摇杆彻底回中。B 只是暂停推理，不是急停，也不等于电机失能；出现失稳、异响、手柄失控立即拍**总电源物理急停**（吊架同步兜住）。

## 6. 吊架保护下分步测试顺序

每次只推进一步，前一步完全稳定再继续；动作结束停在尾帧，**必须按 `RB` 回到 AMP 并确认站稳**后再选下一条。

### 6.1 AMP 基础（先站稳、再侧移/斜向换向、再全向行走）

1. 吊架承重、双脚落地、按 `B` 启动推理，确认纯 AMP 原地站稳，无异常抖动/倾角。
2. **首轮先测左右侧移与斜向换向**：小幅度缓慢推右摇杆左右测试 `vy`（限幅 ±0.25 m/s），再做前进/侧移/转向组合与斜向换向，确认不贴限位、不抖动、松杆能停；全段保持吊架保护。
3. 再测前进：从低速逐步推到 `vx=0.70`；**前进 0.70 m/s 松杆后仍有余速，前方至少留约 25 cm 刹停空间**（建议更大余量），不要让人或障碍贴近脚前；后退为 -0.20 m/s，横移 ±0.25 m/s，转向 ±0.60 rad/s（均有 0.08 死区）。
4. 确认松手回中后速度归零/停下；如果速度残留或异常，停止运动测试，按 `X` 失能/急停排查。

### 6.2 3 动作严格按菜单顺序 1→3 测试

先确认 AMP 站稳（0.4 s 条件满足），用十字键左/右选择对应项、按 `LB` 播放；观察动作、用吊架保护，结束或异常时按 `RB` 回 AMP；**1–2 优先测稳，3 确认前面稳定后再测**：

| 菜单序号 | index | 动作文件 | 动作 | 说明 | 测试建议 |
|---:|---:|---|---|---|---|
| 1 | 0 | `01_official_reach.npz` | Reach | 官方伸手/前伸，默认首项，最稳 | **优先测试**；确认前伸、回 AMP 平稳 |
| 2 | 1 | `02_official_wave.npz` | Wave | 官方挥手打招呼 | **优先测试**；确认挥手与回 AMP |
| 3 | 2 | `03_official_dance1.npz` | official_dance1 | 官方舞蹈 1（约 20 s） | 1–2 均稳后再测；全程吊架保护，异常立即急停 |

**不要中途强行按 `RB` 切入极端姿态**；如动作异常，优先拍物理急停/确保吊架，而不是争抢按键。全程不允许离开急停人员。

## 7. 现场提取 5 秒黑匣子与快速检查

### 7.1 日志位置与提取

V8 沿用 V7 黑匣子：节点启动日志会打印路径，默认 `/var/tmp/rpo-v7-XXXXXX`；黑匣子约 1.21 MB（250 Hz 最近 1250 行控制 + 50 Hz 最近 250 行推理 + 32 个事件，约 5 秒环形）。若默认目录不可写，可在启动前指定已有可写目录（先 `mkdir -p`）：

```bash
mkdir -p "$HOME/rpo_v8_logs"
export RPO_LOG_DIR="$HOME/rpo_v8_logs"
cd "$HOME/roboparty_deploy_v8"
./tools/start_robot.sh rpo rpo_v8_hybrid_30k_primary
```

**停止动作/停止写入后再解析**，不要在节点仍在写日志时判定故障。测试后尽快提取最新文件（失能后重新使能会新建文件，旧文件不会自动删除）：

```bash
# 板端查看最新日志
ls -lt /var/tmp/rpo-v7-* 2>/dev/null | head

# 笔记本拉取（替换最新路径与连接信息）
scp -P <ssh_port> <board_user>@<board_ip>:/var/tmp/rpo-v7-XXXXXX ./rpo-v7-XXXXXX

# 在仓库根目录执行解析（只读；不要修改日志）
python3 scripts/read_v7_log.py ./rpo-v7-XXXXXX --events
python3 scripts/read_v7_log.py ./rpo-v7-XXXXXX > flight.jsonl
```

### 7.2 快速检查 `inference_ms`（是否 <20 ms 无跳拍）与关节越界事件

50 Hz 推理周期为 20 ms（`dt=0.004` × `decimation=5`），现场看板端 `inference_ms` 应稳定 **< 20 ms** 且没有超时/跳拍：

```bash
python3 - <<'PY'
import json
rows = [json.loads(x) for x in open('flight.jsonl')]
inf = [r for r in rows if r.get('kind') == 'inference']
ms = [r['inference_ms'] for r in inf if 'inference_ms' in r]
print('inference_rows:', len(inf))
print('max_inference_ms:', max(ms) if ms else None)
print('ge_20ms_count:', sum(m >= 20 for m in ms))
print('ge_50ms_count:', sum(m >= 50 for m in ms))
gaps = [(b['ns'] - a['ns']) / 1e6 for a, b in zip(inf, inf[1:])]
if gaps:
    print('max_gap_ms:', round(max(gaps), 2), 'gaps_gt_25ms:', sum(g > 25 for g in gaps))
PY
```

快速查看关节越界/故障事件（`joint_1based`、`measured`、`lower`、`upper` 及事件文本）：

```bash
python3 scripts/read_v7_log.py ./rpo-v7-XXXXXX --events | tee events.jsonl
grep -E 'joint_1based|fault|timeout|expired|neutral|play|return|Selected|inference' events.jsonl | tail -80
```

排查提示：`read_v7_log.py` 要求文件长度精确匹配 V7 黑匣子（1,208,192 字节）；报 `unexpected V7 log length` 时先确认文件是完整 V7 日志且已停止写入。日志为小端 Linux 环形缓存，异常终止可能丢最后一拍，不能替代独立急停。

## 8. RDK X5 实板排查要点与实验开关

- 先确认板端型号/架构/资源：`uname -m`（RDK X5 通常 aarch64）、`nproc`、`ros2 pkg prefix roboparty_inference`、`grep Cpus_allowed_list /proc/self/status`、查看是否只有一套 `inference_node`/`joy_node`；关闭无关重负载程序，确认 `/var/tmp` 或 `RPO_LOG_DIR` 可写且磁盘充足。
- 用同一份 5 秒黑匣子检查 `inference_ms` 最大值、`>=20 ms` 次数、相邻推理间隔，以及关节越界/IMU/CAN/超时事件；先区分板端算力/热降频/调度问题与动作本身问题，**不要靠放宽并联踝或手肘限位、改代码或盲目提权解决**。
- **若实板出现抖动且现场负责人/研发确认需要试验**：可在吊架保护下尝试打开两个实验开关（默认保持双关！）：
  ```bash
  export RPO_BLEND_IN_S=0.2
  export RPO_PD_MAX_ACCEL=2000
  cd "$HOME/roboparty_deploy_v8"
  ./tools/start_robot.sh rpo rpo_v8_hybrid_30k_primary
  ```
  注意启动脚本或 `sudo` 可能丢弃环境变量，启动后确认进程环境确实带入；这两个开关仅作离线/现场实验选项，存在首帧保持、跟踪滞后、反向制动超调风险，不能替代物理限位/急停；未经验证不要在正式展示中开启。恢复默认双关：
  ```bash
  unset RPO_BLEND_IN_S RPO_PD_MAX_ACCEL
  ```
- 如抖动无法通过确认热/负载/进程/日志解释，停止动态测试，保留黑匣子与终端日志交技术负责人分析；不要现场改 C++ 源码、模型权重、YAML 限位或 NPZ。

## 9. 正常停止与回退

### 9.1 正常停止（禁止直接杀 `screen` 代替失能）

先让吊架可靠承重，再执行：

```bash
ros2 service call /stop_inference std_srvs/srv/Trigger
ros2 service call /deinit_motors std_srvs/srv/Trigger
# 确认服务 success=True 且电机灯已变红后，再退出本次会话：
screen -S inference_session -X quit
screen -S joy_session -X quit
```

服务失败或 SSH 中断时先确保现场人员/吊架/急停安全，再核对电机和节点状态；**禁止用杀进程代替失能**。只有异常失稳/异响/失控时直接拍物理总电源急停（独立于正常停机）。

### 9.2 一键回退 3999（保留原 V7 配置/旧速度框）

```bash
cd "$HOME/roboparty_deploy_v8"
./tools/start_robot.sh rpo rpo_amp_v7_omni
```

- 该配置使用本分支保留的 `rpo_amp_v7_omni.yaml` + `rpo_amp_v6_unified.onnx`（3999，SHA `691571c7...`），旧速度框 `[-0.2, 0.6, -0.15, 0.15, -0.5, 0.5]`。
- **不要**把 3999 模型替换进 `rpo_amp_v8_omni.yaml`（新宽框只对 `v2_plus150` 验证）。
- 回退后复核 `ros2 param get /inference_node policy_config` 指向 `rpo_amp_v7_omni`，原工作空间/原 `robot.yaml` 完整未改。

### 9.3 回退原版工作空间 / 历史分支

**方式 A：秒级回退原版工作空间（首选，原工作空间从未改动）**

```bash
# 先按 9.1 确认 V8 已安全停止且电机灯变红；另开干净终端加载原环境：
cd "$HOME/roboparty_deploy"
# 执行现场原来的启动命令，例如（<原策略> 用现场记录的原始策略名）：
./tools/start_robot.sh rpo <现场原策略>
```

回退后复核 `ros2 pkg prefix roboparty_inference`、节点列表、`robot_config`、`policy_config` 和手柄状态，确认 V8 会话已退出，原目录/原 `robot.yaml` 完整未改。

**方式 B：历史分支参考**

- `v7-release`（`c933096`）与远端 `main`（`d7e5bb4`，V6 基线）保持不动。需要查看历史代码时放到新目录克隆对应分支，不要覆盖现有 V8/V7 工作空间：
  ```bash
  git clone --recursive --branch v7-release https://github.com/cnhowie/rpo-hybrid-deploy.git "$HOME/rpo-hybrid-v7-c933096"
  ```
- 原版工作空间（方式 A）无需重新克隆、无需重新编译，确认 V8 停机后即可秒级切回。

## 10. 现场记录建议

每步记一行：`时间｜主机｜版本/分支与策略｜操作｜实际结果｜电机灯状态｜黑匣子/终端路径｜下一步`。若中断，重新确认现场状态后再继续，禁止从上次的运动命令自动续跑。
