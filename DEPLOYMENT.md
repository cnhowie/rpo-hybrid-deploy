# RPO V7 真机现场部署与操作手册（`v7-release`）

本手册给老板/现场负责人直接照着执行，适用于 `https://github.com/cnhowie/rpo-hybrid-deploy` 的 `v7-release` 分支。核心原则：**在独立隔离目录部署，绝不覆盖机器人原版代码、原工作空间和现场 `robot.yaml` 标定；全程吊架保护 + 物理急停可用**。

> 现场账号、IP、SSH 端口、密码/私钥由现场人员提供，本文只用占位符 `<board_user>@<board_ip>`、`<ssh_port>`，**不要把真实凭据写入仓库或聊天记录**。

## 0. 版本与安全边界（先读）

- **主入口**：`rpo_v7_hybrid_omni_display.yaml`（AMP + 3 动作 SuperMimic，`initial: amp`，切换过渡 0.25 s）。
- **纯 AMP 兜底**：`rpo_amp_v7_omni.yaml`。
- **纯 3 动作入口**：`rpo_supermimic_v7_safe5.yaml`（文件名保留兼容既有命令，实际 3 条精选官方原生动作）。
- **模型**：`policy_supermimic_v7_17k_packed.onnx`（11.33 MB，SHA256 `33c80a0db0d20ab80196b3b7741fab8851dca3bd3230a1e58f6c40e5deaeb518`）+ `rpo_amp_v6_unified.onnx`（SHA256 `691571c7e82f07a9833f5a61b4ae3e632eb52cbd0de81970e3d1fc82ec336214`）。
- **3 动作菜单（由稳到难，手柄默认首项 index 0）**：
  1. `official_reach_mjlab`（官方 Reach，**默认首项，最稳**）
  2. `yundong0_mjlab`（综合律动，双脚全程贴地）
  3. `official_wave_mjlab`（官方 Wave 挥手打招呼，前两条稳后再测）
- **安全边界**：仅 Joint 1/2/7/8 四个髋轴内侧软限位放宽至 `±0.35 rad`，**仅是部署端软件熔断边界**；其余 19 轴（含并联踝、手肘、膝、臂）维持官方 URDF 严限位；Gazebo/URDF 物理关节范围仍是 `±0.2 rad`。软件边界不等于机械/自碰撞安全验证，实机表现与机械安全边界必须靠**承重吊架/保护绳 + 物理急停**受控验证。
- **原版保留**：机器人原有工作空间（默认示例 `~/roboparty_deploy`，以现场实际为准）、原 `robot.yaml` 标定、原策略文件和原启动方式均不改；V7 只放进新的隔离工作空间。
- **V7 关键保护**：原版 5 秒黑匣子环形缓存保留；速度源/遥控 250 ms 超时自动清零三轴速度，超时/暂停恢复/换源/无效速度后需回零一次才重新接收非零指令；动态平滑默认关闭（`RPO_BLEND_IN_S=0`、`RPO_PD_MAX_ACCEL=0`）。

## 1. 笔记本克隆与完整性检查

在笔记本 Linux/WSL/Git Bash 的新目录执行：

```bash
git clone --recursive --branch v7-release https://github.com/cnhowie/rpo-hybrid-deploy.git
cd rpo-hybrid-deploy

git rev-parse HEAD
git status --short
git submodule status --recursive
ls -l thirdparty/cnpy/cnpy.h thirdparty/cnpy/cnpy.cpp
sha256sum robots/rpo/models/policy_supermimic_v7_17k_packed.onnx \
          robots/rpo/models/rpo_amp_v6_unified.onnx
grep '^motions:' robots/rpo/configs/rpo_supermimic_v7_safe5.yaml
```

确认：

- `thirdparty/cnpy` 行首无 `-`，提交为 `4e8810b1a8637695171ed346ce68f6984e585ef4`，`cnpy.h`/`cnpy.cpp` 非空；
- V7 模型 SHA256 = `33c80a0db0d20ab80196b3b7741fab8851dca3bd3230a1e58f6c40e5deaeb518`；
- AMP 模型 SHA256 = `691571c7e82f07a9833f5a61b4ae3e632eb52cbd0de81970e3d1fc82ec336214`；
- `motions:` 顺序为 `official_reach_mjlab.npz, yundong0_mjlab.npz, official_wave_mjlab.npz`。

如果 clone 时漏了 `--recursive`：

```bash
git submodule update --init --recursive
```

## 2. SSH 登录机载板并 SCP 上传到独立隔离目录

先把占位符替换为现场提供的真实信息；密码/私钥只在本地终端输入：

```bash
# 只读确认连接的是机载板
ssh -p <ssh_port> <board_user>@<board_ip> 'hostname && uname -m && df -h ~'
```

首次连接请与现场核对主机指纹。确认空间充足后，在笔记本把干净克隆上传到板端新目录（不覆盖任何已有目录）：

```bash
ssh -p <ssh_port> <board_user>@<board_ip> 'mkdir -p ~/rpo_transfer_v7'
scp -P <ssh_port> -r ./rpo-hybrid-deploy <board_user>@<board_ip>:~/rpo_transfer_v7/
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

- 如果发现系统服务/开机自启动会自动拉起旧 `inference_node`，由现场负责人确认临时停用或使用独立 ROS 域隔离；**不要卸载、删除或改写原版工作空间**。启动 V7 前必须确认只剩 V7 一套控制节点。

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

**绝对不要覆盖/改写原 `CALIB` 或原工作空间任何文件**；V7 仓库自带的 `robot.yaml` 是默认零位模板，不能直接当作现场标定使用。

### 4.2 并排建立隔离 V7 工作空间

以官方 `roboparty_deploy` 工作空间为例（保留其 `tools/start_robot.sh`，让启动命令零变化；如果现场只有独立的 V7 源码目录，见 4.4 的 `ros2 launch` 兜底）：

```bash
mkdir -p "$HOME/roboparty_deploy_v7"
rsync -a \
  --exclude=build \
  --exclude=install \
  --exclude=log \
  --exclude=src/inference \
  "$ORIG_WS/" "$HOME/roboparty_deploy_v7/"

# 放入 V7 发布仓库（来自传输目录）
cp -a "$HOME/rpo_transfer_v7/rpo-hybrid-deploy" \
      "$HOME/roboparty_deploy_v7/src/inference"

# 仅把现场标定复制到新工作空间的 V7 副本（-L 解引用软链接）
cp -L "$CALIB" "$HOME/roboparty_deploy_v7/src/inference/robots/rpo/robot.yaml"
cmp "$CALIB" "$HOME/roboparty_deploy_v7/src/inference/robots/rpo/robot.yaml"
sha256sum "$HOME/roboparty_deploy_v7/src/inference/robots/rpo/robot.yaml"
```

确认 `cmp` 无输出且两者 SHA256 一致；新目录中不能有指回原工作空间的软链接。若 `rsync` 不可用，先确认原目录结构后改用 `tar --exclude` 复制，效果相同。

### 4.3 编译（板端 ROS 2 环境）

```bash
cd "$HOME/roboparty_deploy_v7"
source "/opt/ros/${ROS_DISTRO:?请确认现场 ROS 发行版，不要猜}/setup.bash"
colcon build --symlink-install --packages-select roboparty_inference
source install/setup.bash
```

查看第一条实际编译错误；缺依赖时记录包名与版本，不要盲改系统或提权。V7 上线前可在新工作空间再验证一次离线守卫测试（可选）：

```bash
cd src/inference
g++ -std=c++17 -Wall -Wextra -Werror -Isrc tests/v7_guard_test.cpp -o /tmp/v7_guard_test
/tmp/v7_guard_test
mkdir -p /tmp/v7_guard_log && RPO_LOG_DIR=/tmp/v7_guard_log /tmp/v7_guard_test abrupt
```

### 4.4 隔离部署启动命令

每次启动前确认吊架已承重、机器人周围清场、物理急停可及、原控制节点已完全退出、只有一套 `/inference_node`。

**主启动（默认 V7 Hybrid：AMP + 3 动作）**：

```bash
cd "$HOME/roboparty_deploy_v7"
./tools/start_robot.sh rpo rpo_v7_hybrid_omni_display
```

**纯 AMP 兜底启动**（主入口异常时先用纯 AMP；默认稳站/全向行走）：

```bash
cd "$HOME/roboparty_deploy_v7"
./tools/start_robot.sh rpo rpo_amp_v7_omni
```

- **纯 AMP 全向速度框**：`rpo_amp_v7_omni.yaml` 定稿 `clip_cmd: [-0.2, 0.6, -0.15, 0.15, -0.5, 0.5]`（前进上限 0.60 m/s、后退 -0.20 m/s、横移 ±0.15 m/s、转向 ±0.50 rad/s）；已通过官方 9634c8b + 并联踝 250 Hz 全向矩阵 99/99（0/8/12 ms，0 fault / 0 越限 / 0 跌倒 / 0 饱和，最大踝电机力矩 22.953 N·m）。
- **Xbox 手柄映射/死区**：默认 `configs/joy/xbox_xinput.yaml` 三轴 `deadzone=0.08`，`scale` 保持 **1.0**。`JoyMapper::compute_cmd_vel` 按 `(raw * scale) * clip_hi` 再裁剪计算，故 `scale=1.0` 即让摇杆/扳机满行程线性映射到正向上限 `vx=0.60`、`vy=0.15`、`vyaw=0.50`；偏移 ≤0.08 时输出为 0（消除实体手柄回零漂移导致的原地踏步），反向请求受 `clip_cmd` 下限裁剪，松手回中应停止；250 ms 断联清零保护仍有效。（不要把 `scale` 写成 0.60/0.15/0.50，否则会二次乘 `clip_hi` 导致满行程仅 0.36/0.0225/0.25。）

说明：

- `tools/start_robot.sh` 来自现场原官方 `roboparty_deploy` 工作空间，随 4.2 并排复制保留；它负责检测 ROS、配置 FastDDS、启动 `joy_node` 与 `inference_node`（并可能自动编译）。若该脚本不存在或现场不使用该脚本，只能用 ROS 2 兜底（先完成 4.3 的 `colcon build` 与 `source install/setup.bash`）：
  ```bash
  ros2 launch roboparty_inference inference.launch.py \
    robot:=rpo policy:=rpo_v7_hybrid_omni_display joy:=xbox_xinput
  # 或纯 AMP：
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
  确认路径指向 `roboparty_deploy_v7`，`robot_config` 为现场标定副本，`policy_config` 为 `rpo_v7_hybrid_omni_display`，且只有一套 `/inference_node` 在控电机。查看节点日志可 `screen -r inference_session`（`Ctrl+A` 再 `D` 脱离，**不要直接杀会话代替失能**）。

## 5. 上电自检与 Xbox 手柄操作

### 5.1 上电流程（对齐官方安全指南）

1. 检查**承重防摔移动吊架**已挂好、周围清场、确认总电源**物理急停**位置；电池电压 **低于 50 V 停止测试先充电**；检查脚踝连杆与关键紧固件无松动。
2. 如需，先用原版策略确认电池、电机、IMU、手柄和急停正常，再按第 3 节安全停机、释放控制权。
3. 启动 V7 节点并完成 4.4 参数/节点核验；闭合主电源确认全身电机灯为**红色（失能）**。
4. **使能/失能自检**：按手柄 **`X`** 使能（红→绿）→ 再按 **`X`** 失能（绿→红）→ 确认正常后再按 **`X`** 使能。
5. 吊架承重下按 **`A`** 平滑复位到默认站姿（约 4 秒），确认无异常偏移；保持吊架护绳保护，让双脚平稳落地。
6. **确认摇杆/扳机全部回中**；按 **`B`** 启动推理，先验证 AMP 原地静止站稳，再进行后续动作。

### 5.2 完整 Xbox 手柄按键表（默认 XInput）

| 按键 | 功能 | 安全注意 |
|---|---|---|
| **X** | 电机使能 / 失能切换（红/绿灯） | 物理急停优先于软件失能；切换前确认吊架承重 |
| **A** | 关节平滑 Reset 到默认站姿（约 4 s） | 必须在吊架承重下执行，确认周围无障碍 |
| **B** | 启动 / 暂停推理 | **B 不是电机失能**；暂停不自动清空旧速度指令。V7 暂停/断联恢复后须**松手回中一次**（全零指令）才重新接收非零速度 |
| **Y** | 切换手柄与 `/cmd_vel` 速度源 | 换源后同样先松手回中一次，确认速度源在线 |
| **右摇杆** | 前进 / 后退 / 横移（`vx` / `vy`；上下满行程 `vx=+0.60/-0.60`→框裁剪至 `+0.60/-0.20`，左右满行程 `vy=±0.15`；`deadzone=0.08`） | 偏移 ≤0.08 不输出，需推过死区才动；小幅度点动；手离开摇杆回中停止 |
| **LT / RT** | 左 / 右转向（`vyaw=±0.50`；`deadzone=0.08`，`scale=1.0`） | 扳机偏移 ≤0.08 不输出，满行程映射 ±0.50 rad/s；转向时保持吊架保护，避免大幅连续转动 |
| **十字键左 / 右** | 选择上一条 / 下一条动作（终端显示 `Selected ...`） | 仅在 AMP 站稳状态下选择；首次从默认首项 index 0 开始 |
| **LB** | 播放选中的动作（Play） | 需 AMP 站稳约 0.4 s（三轴速度 <0.05、`g_z < -0.990`、角速度 <0.15、关节速度 RMS <0.25） |
| **RB** | 回 AMP（Return） | 请求优先，但不保证任意大倾角姿态都能安全接管；动作播完停在末帧，须手动按 RB 回 AMP |

**特别提醒（V7 看门狗与手柄死区）**：速度源/遥控断联超过 **250 ms** 会自动清零三轴速度；超时、暂停恢复、换源或收到无效速度后，必须先让摇杆/扳机回到全零中位一次，才会重新接受非零指令。**暂停/断联恢复后须松手回中一次**再动。**默认手柄死区 `deadzone=0.08`**：摇杆/扳机偏移 ≤0.08 输出为 0（消除实体手柄回零漂移导致的原地踏步），超过后按 `scale=1.0` 线性映射到定稿框上限（`(raw*scale)*clip_hi`：`vx=0.60`、`vy=0.15`、`vyaw=0.50`），反向由 `clip_cmd` 下限裁剪；若仍原地踏步，先确认已用最新 `xbox_xinput.yaml` 并让摇杆彻底回中。B 只是暂停推理，不是急停，也不等于电机失能；出现失稳、异响、手柄失控立即拍**总电源物理急停**（吊架同步兜住）。

## 6. 吊架保护下分步测试顺序

每次只推进一步，前一步完全稳定再继续；动作结束停在尾帧，**必须按 `RB` 回到 AMP 并确认站稳**后再选下一条。

### 6.1 AMP 基础（先站稳、再全向行走）

1. 吊架承重、双脚落地、按 `B` 启动推理，确认纯 AMP 原地站稳，无异常抖动/倾角。
2. 小幅度右摇杆前进/后退、左右横移，确认全向速度响应和停车（`deadzone=0.08`，需轻推过死区；速度框 `vx∈[-0.20,0.60] m/s`、`vy∈[-0.15,0.15] m/s`）；再轻点 `LT`/`RT` 左右转向（`vyaw∈[-0.50,0.50] rad/s`，同样有 0.08 死区）。
3. 确认松手回中后速度归零/停下；如果速度残留或异常，停止运动测试，按 `X` 失能/急停排查。

### 6.2 3 动作严格按菜单顺序 1→3 测试

先确认 AMP 站稳（0.4 s 条件满足），用十字键左/右选择对应项、按 `LB` 播放；观察动作、用吊架保护，结束或异常时按 `RB` 回 AMP；**1–2 优先测稳，3 确认前面稳定后再测**：

| 菜单序号 | index | 动作 | 说明 | 测试建议 |
|---:|---:|---|---|---|
| 1 | 0 | `official_reach_mjlab`（Reach） | 默认首项，最稳，双脚贴地 | **优先测试**；确认前伸、回 AMP 平稳 |
| 2 | 1 | `yundong0_mjlab` | 综合律动，双脚贴地 | **优先测试**；确认节奏动作与回 AMP |
| 3 | 2 | `official_wave_mjlab`（Wave） | 官方挥手打招呼（有抬脚/右髋调整） | 1–2 均稳后再测 |

**不要中途强行按 `RB` 切入极端姿态**；如动作异常，优先拍物理急停/确保吊架，而不是争抢按键。全程不允许离开急停人员。

## 7. 现场提取 5 秒黑匣子与快速检查

### 7.1 日志位置与提取

V7 节点启动日志会打印路径，默认 `/var/tmp/rpo-v7-XXXXXX`；黑匣子约 1.21 MB（250 Hz 最近 1250 行控制 + 50 Hz 最近 250 行推理 + 32 个事件，约 5 秒环形）。若默认目录不可写，可在启动前指定已有可写目录（先 `mkdir -p`）：

```bash
mkdir -p "$HOME/rpo_v7_logs"
export RPO_LOG_DIR="$HOME/rpo_v7_logs"
cd "$HOME/roboparty_deploy_v7"
./tools/start_robot.sh rpo rpo_v7_hybrid_omni_display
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
# 相邻推理 ns 采样间隔，用于发现掉拍/卡顿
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
  cd "$HOME/roboparty_deploy_v7"
  ./tools/start_robot.sh rpo rpo_v7_hybrid_omni_display
  ```
  注意启动脚本或 `sudo` 可能丢弃环境变量，启动后确认进程环境确实带入；这两个开关仅作离线/现场实验选项，存在首帧保持、跟踪滞后、反向制动超调风险，不能替代物理限位/急停；未经验证不要在正式展示中开启。恢复默认双关：
  ```bash
  unset RPO_BLEND_IN_S RPO_PD_MAX_ACCEL
  ```
- 如抖动无法通过确认热/负载/进程/日志解释，停止动态测试，保留黑匣子与终端日志交技术负责人分析；不要现场改 C++ 源码、模型权重、YAML 限位或 NPZ。

## 9. 正常停止与 1 秒无损回退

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

### 9.2 回退原版工作空间 / `main`（`d7e5bb4`）

**方式 A：秒级回退原版工作空间（首选，原工作空间从未改动）**

```bash
# 先按 9.1 确认 V7 已安全停止且电机灯变红；另开干净终端加载原环境：
cd "$HOME/roboparty_deploy"
# 执行现场原来的启动命令，例如（<原策略> 用现场记录的原始策略名）：
./tools/start_robot.sh rpo <现场原策略>
```

回退后复核 `ros2 pkg prefix roboparty_inference`、节点列表、`robot_config`、`policy_config` 和手柄状态，确认 V7 会话已退出，原目录/原 `robot.yaml` 完整未改。

**方式 B：回到远端 `main` V6 基线 `d7e5bb4`**

远端 `main` 固定保留 `d7e5bb404f5eacd9265e4c731f8447bf9d331bea`。不要覆盖现有目录；需要拉取 main 时放到新目录：

```bash
git clone --recursive --branch main https://github.com/cnhowie/rpo-hybrid-deploy.git "$HOME/rpo-hybrid-main-d7e5bb4"
cd "$HOME/rpo-hybrid-main-d7e5bb4"
git rev-parse HEAD
# 应输出 d7e5bb404f5eacd9265e4c731f8447bf9d331bea
```

原版工作空间（方式 A）无需重新克隆、无需重新编译，确认 V7 停机后即可秒级切回。

## 10. 现场记录建议

每步记一行：`时间｜主机｜版本/分支与策略｜操作｜实际结果｜电机灯状态｜黑匣子/终端路径｜下一步`。若中断，重新确认现场状态后再继续，禁止从上次的运动命令自动续跑。
