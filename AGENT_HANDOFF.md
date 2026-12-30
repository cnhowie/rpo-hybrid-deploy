# RPO V8 真机现场 Agent 交接手册（笔记本 OpenCode / 现场 Agent，`v8-release`）

本手册给在**笔记本**上协助现场联调的 OpenCode 或现场 Agent 阅读；完整老板操作流程见 [`DEPLOYMENT.md`](DEPLOYMENT.md)。文中连接信息一律用占位符 `<board_user>@<board_ip>`、`<ssh_port>`，真实账号/IP/端口/密码/私钥由现场人员提供，**严禁写入文档、提交 git 或粘进公开聊天**。

## 1. 你的角色与工作方式

- 你在用户笔记本上做**离线准备、只读巡检、文件传输、构建、日志解析和板端耗时测量**。
- 涉及**上电、使能（X）、复位（A）、启动/暂停推理（B）、播放/切动作（LB/RB/十字键）、失能、硬件 ROS 服务、运动测试**的操作，一律交给现场负责人逐项执行，并等待现场确认实际状态；你不得代按、不得发 ROS 控制消息、不得自动重试启动。
- **每轮只推进一个可核验步骤**：说明执行位置（笔记本/机载板/现场人员）、本步目的、实际证据、异常时停在哪里。发生危险时现场人员直接拍物理急停，优先于任何软件流程。
- 建议每步记录：`时间｜主机｜版本与策略｜操作｜结果与日志｜电机状态｜下一步`。会话中断后先重新确认现场状态，禁止自动续跑。

## 2. V8 核心变更摘要（`v8-release`）

- 分支：`v8-release`，基于 `v7-release`（`c933096bea4d1bb69d3b8994e539dfc6abb02f23`）创建；`v7-release` 与远端 `main`（`d7e5bb4`）不动。仓库：<https://github.com/cnhowie/rpo-hybrid-deploy>。
- **AMP 主模型**：`robots/rpo/models/rpo_amp_v8_v2_plus150.onnx`，1,168,731 字节，SHA256 `fc7bce014a3697d10b93a862caaebe2313672e2a61893f302c486851fa31b22d`；配置 `robots/rpo/configs/rpo_amp_v8_omni.yaml`，锁定 `clip_cmd: [-0.20, 0.70, -0.25, 0.25, -0.60, 0.60]`（前进 ≤0.70、后退 ≥-0.20 m/s、横移 ±0.25 m/s、转向 ±0.60 rad/s）。
- **SuperMimic 主模型（30k）**：`robots/rpo/models/rpo_supermimic_v8_30k_primary.onnx`，11,328,837 字节，SHA256 `aa6cee4c242106e4dfc3041a1f61da315716483e880d2f616157e66f5f15d16f`；配置 `robots/rpo/configs/rpo_supermimic_v8_30k_menu3.yaml`。本分支只含主 30k 与 V7 3999 回退，不含备用模型/配置。
- **V8 主启动配置**：`robots/rpo/configs/rpo_v8_hybrid_30k_primary.yaml`，引用 `rpo_amp_v8_omni.yaml` + `rpo_supermimic_v8_30k_menu3.yaml`，`initial: amp`、`transition_duration: 0.25`。
- **V8 最终 3 动作菜单（严格顺序；默认首项 index 0）**：
  1. `01_official_reach.npz` — Reach（官方 Reach，**默认首项，最稳**，435 帧 / 8.70 s，SHA256 `fe522fecf713e22a0f5d4cea57313d074168734ab631792933c3fd4d82515f73`）
  2. `02_official_wave.npz` — Wave（官方 Wave，218 帧 / 4.36 s，SHA256 `586aef2af40c6ef38141b407ba0af0dabdfe19484252f25a3b9ecd449217d91b`）
  3. `03_official_dance1.npz` — official_dance1（官方 dance1，999 帧 / 19.98 s，SHA256 `80bb90cf1f2fdb425e8c1b7995656f6622e8b60ed684ab7f18743d8af3b4843e`）
- **V7 3999 回退保留**：`robots/rpo/models/rpo_amp_v6_unified.onnx`（SHA256 `691571c7e82f07a9833f5a61b4ae3e632eb52cbd0de81970e3d1fc82ec336214`）+ `robots/rpo/configs/rpo_amp_v7_omni.yaml`（旧速度框 `[-0.2, 0.6, -0.15, 0.15, -0.5, 0.5]`）原样保留，一键回退命令 `./tools/start_robot.sh rpo rpo_amp_v7_omni`；不要用 3999 套 V8 宽框。
- **Xbox 手柄映射**：`configs/joy/xbox_xinput.yaml` 原样保留，三轴 `deadzone=0.08`、`scale=1.0`；`(raw * scale) * clip_hi` 后裁剪，满行程映射到 `vx=0.70`、`vy=0.25`、`vyaw=0.60`，偏移 ≤0.08 输出 0；反向由 `clip_cmd` 下限裁剪。不要把 `scale` 改成 0.70/0.25/0.60。
- **启动入口**：主启动 `./tools/start_robot.sh rpo rpo_v8_hybrid_30k_primary`；纯 AMP `./tools/start_robot.sh rpo rpo_amp_v8_omni`；纯 3 动作 `./tools/start_robot.sh rpo rpo_supermimic_v8_30k_menu3`；回退 3999 `./tools/start_robot.sh rpo rpo_amp_v7_omni`（`tools/start_robot.sh` 来自现场原工作空间，不在仓库内）。
- **现场 `robot.yaml` 标定**：V8 发布包不包含现场标定；仓库内 `robots/rpo/robot.yaml` 是默认模板，必须保持原样，不覆盖/不提交现场标定；部署时从原工作空间实际生效路径 `cp -L` 到隔离新工作空间副本并 `cmp`/SHA256 校验，原标定和原工作空间只读不改。
- **安全边界**：仅 Joint 1/2/7/8 髋轴部署端软件限位 `±0.35 rad`（其余 19 轴官方严限位；URDF 物理范围仍 `±0.2 rad`），不是机械/自碰撞安全边界；全程吊架/保护绳 + 物理急停。**前进 0.70 m/s 松杆后仍有余速，前方至少留约 25 cm 刹停空间**；首轮先测左右侧移与斜向换向/松杆停步，再测前进 0.70、后退、转向。
- **沿用 V7 守卫/黑匣子**：250 ms 遥控/速度源超时清零、超时/暂停恢复/换源后须先回中（全零）一次再接收非零速度；原版 5 秒黑匣子保留；动态平滑默认关闭（`RPO_BLEND_IN_S=0`、`RPO_PD_MAX_ACCEL=0`），未经验证不要开启。

## 3. 你可以代做的操作

在获得用户/现场授权后：

1. **笔记本只读检查**：检查分支、子模块、模型/动作/配置哈希、3 条动作顺序和配置引用；准备传输目录。
2. **SSH 只读巡检**：`hostname`、`uname -m`、`nproc`、`df -h`、`screen -ls`、`pgrep -af '[i]nference_node|[j]oy_node'`、`ros2 node list`、`ros2 param get ...`（只读）；记录原工作空间和原 `robot.yaml` 标定路径。
3. **并排上传**：在**全新隔离目录**创建/传输（如 `~/rpo_transfer_v8`、`~/roboparty_deploy_v8`），不覆盖原目录；上传前先列出拟写路径并获得现场确认。
4. **保留 `robot.yaml` 标定**：定位实际生效标定，`readlink -f`/`sha256sum` 记录，`cp -L` 复制到新工作空间 V8 副本并 `cmp` 验证；**原标定、仓库模板和原工作空间均只读不改**。
5. **编译**：在新工作空间 `source /opt/ros/<确认的发行版>/setup.bash && colcon build --symlink-install --packages-select roboparty_inference`；读取第一条真实错误，不盲改系统或自动提权。
6. **提取/解析黑匣子**：从板端 SCP 最新 `/var/tmp/rpo-v7-*` 到笔记本；停止写入后运行 `python3 scripts/read_v7_log.py <file> --events` 与输出 `flight.jsonl`；统计 `inference_ms` 最大值、`>=20 ms`/`>=50 ms` 次数、相邻推理间隔、关节越界与事件。
7. **测板端耗时**：记录板端实际推理毫秒、CPU 负载/热情况、模型加载与启动日志，与桌面计时区分；不要用笔记本计时替代板端结果。
8. **文档记录与汇报**：写清实际命令/文件路径/哈希/原始输出摘要；不确定的状态写“待现场确认”。

## 4. 严禁 Agent 擅自做的红线

- **严禁上使能/失能、发 ROS 控制消息、按手柄、执行硬件服务或启动/重启运动节点**；`X/A/B/Y/LB/RB/十字键/摇杆/扳机` 以及 `/enable_motors`、`/deinit_motors`、`/stop_inference` 等实操必须由现场负责人本人执行并确认。
- **严禁擅自切动作、改策略、切速度源、开启平滑开关或改变默认配置**；`RPO_BLEND_IN_S/RPO_PD_MAX_ACCEL` 只能在现场负责人明确同意且吊架保护下试验，默认保持关闭。
- **严禁放宽并联踝、手肘、膝或其他关节限位，严禁改 C++ 源码、模型权重、YAML 限位或 NPZ**；严禁擅自加入备用模型/配置或修改 V8 锁定 3 动作菜单。
- **严禁覆盖/修改原版工作空间、原 `robot.yaml` 标定、原策略文件或原启动配置**；V8 只能放入新隔离目录；不要写电机零点，不要把仓库模板 `robot.yaml` 当现场标定。
- **严禁强推远端、推送 `main` 或 `origin`、改写历史、删除/覆盖远端分支**；不提交任何凭据、Token、私钥或现场密码。
- **严禁用 B 暂停代替急停/失能**；异常时让现场直接拍总电源物理急停并确保吊架承重。
- 发现多套 `inference_node`、进程/端口冲突、IMU/CAN/实时线程错误、异常关节越界或持续 `inference_ms >= 20 ms` 时，停止推进动力测试，保留日志交现场/技术负责人处理；不要“自动重试”或绕过保护。

## 5. 笔记本快速预检命令

```bash
cd <你的 rpo-hybrid-deploy V8 仓库路径>
hostname
pwd
git rev-parse HEAD
git branch --show-current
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

预期：分支 `v8-release`；cnpy 子模块 `4e8810b1a8637695171ed346ce68f6984e585ef4`（行首为空格，文件非空）；AMP V8 SHA256 `fc7bce01...`、SuperMimic 30k SHA256 `aa6cee4c...`、3999 回退 SHA256 `691571c7...`；`motions:` 严格为 `[01_official_reach.npz, 02_official_wave.npz, 03_official_dance1.npz]`；`clip_cmd: [-0.20, 0.70, -0.25, 0.25, -0.60, 0.60]`；主入口 `policies` 为 `amp` + `supermimic`，`initial: amp`；无备用模型/配置文件且 `robots/rpo/robot.yaml` 未被改动（现场标定另行复制到隔离工作空间）。若子模块行首是 `-`，联网后运行 `git submodule update --init --recursive` 再查。

## 6. 常见故障速查表

| 现象 | 快速判断 | 处理（Agent 可做 / 交给现场） |
|---|---|---|
| **缺 `cnpy` / 编译报 `cnpy.h` 找不到** | `git submodule status --recursive` 行首 `-` 或 `thirdparty/cnpy/cnpy.h` 缺失 | Agent：在干净副本执行 `git submodule update --init --recursive`，确认 checkout `4e8810b1a8637695171ed346ce68f6984e585ef4`、两文件非空后重新编译；不要手动塞旧文件 |
| **端口/SSH 连不上** | 超时/拒绝连接/主机指纹变化 | 核对 `<board_ip>`、网线/Wi-Fi、`<ssh_port>`、防火墙/sshd；主机指纹变化先与现场核对，不盲目接受；凭据由现场终端输入 |
| **板端进程/端口冲突、多个 `inference_node`** | `screen -ls`、`pgrep -af '[i]nference_node'` / `pgrep -af '[j]oy_node'`、`ros2 node list` 出现多套或旧工作空间进程 | 不要直接 `kill -9`；记录来源；由现场负责人按正常流程停原会话（`/stop_inference`、`/deinit_motors` 确认灯红后退出 screen）；检查自启动服务/ROS_DOMAIN_ID；确保只剩一套控制节点再启动 V8 |
| **`robot.yaml` 缺失或与原标定不一致** | 新目录 `robots/rpo/robot.yaml` 不存在、`cmp` 不一致、参数指向旧路径/默认模板 | 立即停止，不要生成/改写标定；从原工作空间实际生效路径 `cp -L` 到新副本并 `cmp`/`sha256sum`；原文件和仓库模板均只读保留；来源不明交现场负责人 |
| **加载配置报找不到模型/动作** | `rpo_v8_hybrid_30k_primary` 引用的模型或 `01_official_reach.npz` 等缺失/文件名不匹配 | 核对分支为 `v8-release`、文件 SHA 与 `motions:` 顺序；确认在 `roboparty_deploy_v8/src/inference` 内启动且路径正确；不要手改 YAML 限位/动作或塞备用文件 |
| **黑匣子解析报长度错误/无输出** | `unexpected V7 log length` 或文件为空/仍在写入 | 确认文件是 `/var/tmp/rpo-v7-XXXXXX`（1,208,192 字节），节点/动作已停止写入；重新拷贝最新完整文件，再 `python3 scripts/read_v7_log.py <file> --events`；不要用写一半的文件下故障结论 |
| **需要秒级回退 3999** | 现场要求停止 V8/切回 3999 | 先由现场按正常停机：吊架承重、`/stop_inference`、`/deinit_motors` 确认红灯、退出 V8 screen；然后 `cd ~/roboparty_deploy_v8 && ./tools/start_robot.sh rpo rpo_amp_v7_omni`（保留原 V7 配置/旧速度框），或切回原 `~/roboparty_deploy` 工作空间；不要用 3999 套 V8 新宽框 |
| **`inference_ms` 接近/超过 20 ms 或抖动** | 黑匣子 `inference_ms` 统计 `>=20ms`/`>=50ms` 或推理间隔 >25 ms | 停止运动测试；检查板端负载/热降频/多进程/CPU 亲和与日志；现场负责人确认且吊架保护下才可试 `RPO_BLEND_IN_S=0.2 RPO_PD_MAX_ACCEL=2000`（默认双关，须确认 env 未被 sudo 丢弃）；未解决则保留日志交技术负责人，禁止改限位/权重/代码 |
| **`start_robot.sh` 不存在** | 新目录不是官方工作空间副本 / 未复制 `tools/` | 确认并排复制了现场官方 `roboparty_deploy` 的 `tools/start_robot.sh`；否则只能用 `ros2 launch roboparty_inference inference.launch.py robot:=rpo policy:=rpo_v8_hybrid_30k_primary joy:=xbox_xinput`（纯 AMP 换 `rpo_amp_v8_omni`，纯 3 动作换 `rpo_supermimic_v8_30k_menu3`，回退换 `rpo_amp_v7_omni`），并确保 `joy_node`、FastDDS/CPU 配置与现场一致 |
| **手柄无数据/断联、回零原地踏步、暂停后机器人不动或速度残留** | `/joy --once` 无消息；250 ms 超时保护触发；或手柄回零漂移 | 确认使用最新 `configs/joy/xbox_xinput.yaml`：三轴 `deadzone=0.08`、`scale=1.0`、`clip_cmd=[-0.20,0.70,-0.25,0.25,-0.60,0.60]`；偏移 ≤0.08 应输出 0，若仍踏步让现场检查实体摇杆回中/更换手柄，不要擅自把 deadzone 改回 0 或把 scale 改成 0.70/0.25/0.60；超时/暂停恢复/换源后须**松手回中一次**才重新接收非零速度；检查 `joy_node`、电量/USB、DDS 域；B 不是失能；异常立即物理急停 |
| **关节越界/故障/异响/失稳** | 黑匣子 `joint_1based`、`measured/lower/upper` 或 `fault` 事件；现场观察异常 | 现场立即按物理急停/确保吊架；Agent 只读保留原始黑匣子与终端日志；不要现场改限值或重启硬试；交技术负责人分析 |

## 7. 交接汇报格式（给现场/远程团队）

每轮汇报包含：执行位置、实际命令与结果、关键哈希/版本、当前电机灯与 V8/原版进程状态、黑匣子文件路径与统计（`inference_ms` 最大值/超 20 ms 次数、关节越界/事件数）、下一步与需要现场确认的事项。任何失败写原始错误，不猜原因、不隐去失败。
