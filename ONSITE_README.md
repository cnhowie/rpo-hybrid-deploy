# RPO V6 现场速查卡（并排副本 `roboparty_inference_v6`）

> 官方原目录 `/home/hunnit/workspace1/roboparty_inference` 保持未修改。本副本仅供带安全守卫的现场版本使用；`ONSITE_README.md` 不替代现场安全评审。

## 1. 上电前现场必须确认（现场负责人确认）
1. **既有标定/零点方向与并联踝**：沿用现场既有标定基线，由现场确认各关节零点方向、并联踝机构映射与限位，不在本流程内重新标定或清零。
2. **IMU 有效性及时间戳**：确认 IMU 型号/安装方向/extrinsic、数据有效性与时间戳链路正常，确认无冻结/过期数据。
3. **驱动看门狗/断联行为**：确认电机驱动看门狗、断联动作、失能态与制动/保持特性已由现场验证，并明确异常时不会产生非预期力矩。
4. **独立物理急停 + 防摔吊架支撑**：必须有独立于本程序的物理急停；首次测试必须在防摔吊架/保护支撑下进行，人员远离运动包络。
5. **机载仅运行单一控制进程**：确认机载计算机只有一个 `inference_node` 控制进程占用 CAN/IMU/执行器，无其他遥操作或测试进程并行；确认原官方目录与启动命令可用作回退。

## 2. 三份配置与适用阶段（严格按阶段，不混用）
| 顺序 | 配置 | 限幅/用途 | 不可达工况 |
|---|---|---|---|
| 1 先 | `robots/rpo/configs/rpo_amp_v6_fwd_only.yaml` | AMP-only；`clip_cmd=[0.0,0.6,0.0,0.0,0.0,0.0]`，`gravity_z_upper=-0.3`，真实 URDF 限位；仅正向走/停 | 0 后退、0 转向 |
| 2 再 | `robots/rpo/configs/rpo_amp_v6_turn_only.yaml` | AMP-only；`clip_cmd=[0.0,0.0,0.0,0.0,-0.6,0.6]`，`gravity_z_upper=-0.3`；仅原地 ±0.6 rad/s 转向 | 0 前后平移 |
| 3 最后 | `robots/rpo/configs/rpo_v6_hybrid_display_fwd_only.yaml` | 串联 `rpo_amp_v6_fwd_only` + `rpo_supermimic_v6_safe`（`wave/reach/dance0`，`gravity_z_upper=-0.3`，无 dance1）；仅站立展示 + 正向再走 | 0 后退、0 转向叠加；全链路不可达前进叠转 |

`rpo_supermimic_v6_safe.yaml` 的 `clip_cmd` 同为 `[0.0,0.6,0.0,0.0,0.0,0.0]`，确保混合阶段无后退/转向路径。已移除旧 `rpo_amp_v6_safe.yaml` 与 `rpo_v6_hybrid_safe.yaml`，避免误启动。`verify_v6_hashes.sh` 会核验模型/动作/配置哈希并确认旧配置和 `official_dance1_mjlab.npz` 不存在。

## 3. 目录与构建运行
- 源码改动：`src/robot_interface.cpp`（`sample_imu()` 归一化前原始有限/范数预检，坏样本抛异常不替换四元数）；`src/inference_node.cpp/.hpp`（每拍单次采样新鲜快照→更新站稳计时→`process_switch` 当拍准入→目标策略安全检查；Return/Stop 优先于 Play 永不拦；二次有限/范数校验）。
- 旁路资产：`robots/rpo/models/{rpo_amp_v6_unified.onnx, policy_supermimic_v6_packed.onnx}`、`robots/rpo/motions/official_{wave,reach,dance0}_mjlab.npz`、`robots/rpo/configs/{rpo_amp_v6_fwd_only.yaml, rpo_amp_v6_turn_only.yaml, rpo_supermimic_v6_safe.yaml, rpo_v6_hybrid_display_fwd_only.yaml}`；官方原文件保留不动。
- **并排编译（正式首测路径）**：在独立 overlay 工作区构建本副本，避免覆盖原官方安装：
```bash
source /opt/ros/<distro>/setup.bash
cd /home/hunnit/workspace1/roboparty_inference_v6
colcon build --paths . --packages-select roboparty_inference --symlink-install
source install/setup.bash
ros2 pkg prefix roboparty_inference   # 必须指向 v6 overlay
# 阶段1：
ros2 launch roboparty_inference inference.launch.py robot:=rpo policy:=rpo_amp_v6_fwd_only joy:=xbox_xinput
# 阶段2：
ros2 launch roboparty_inference inference.launch.py robot:=rpo policy:=rpo_amp_v6_turn_only joy:=xbox_xinput
# 阶段3：
ros2 launch roboparty_inference inference.launch.py robot:=rpo policy:=rpo_v6_hybrid_display_fwd_only joy:=xbox_xinput
```
- **0 编译仅拷模型/配置**：把 `robots/rpo/models/`、`motions/`、`configs/` 中对应文件拷入现场已有部署的包 share 对应目录后按原启动命令加载；该方式不包含本次 v6 C++ 守卫，**不作为正式首测路径，不支持 Play/混合展示/异常安全验证**，仅用于在受控支撑下确认模型与配置文件路径可用；正式首测与切换必须使用上面的并排编译 v6 overlay。

## 4. 现场 5 项核验（不主动制造异常/误切工况）
1. 资产与配置：`bash verify_v6_hashes.sh` 全部 OK；确认旧 `rpo_amp_v6_safe.yaml`/`rpo_v6_hybrid_safe.yaml` 与 `official_dance1_mjlab.npz` 不存在。
2. 原目录与回退：确认 `/home/hunnit/workspace1/roboparty_inference` 未改；记录原官方启动命令与安装环境。
3. 阶段1（fwd_only）静态支撑：零指令站立 ≥1 s，确认 IMU 有效无异常日志；随后小幅正向 `vx=0.4→0` 测试走/停。
4. 阶段2（turn_only）静态支撑：仅原地 `wz=+0.5→0`、`wz=-0.5→0` 小幅测试（确认无前后平移指令）。
5. 阶段3（hybrid_display_fwd_only）静态支撑：零指令站稳 ≥0.4 s 后 Play 依次测试 `wave`、`reach`、`dance0` 完整周期与 Stop 回 AMP 再走；确认无异常/无跌倒/无越限，动作中随时 Stop 应切回 AMP。

## 5. 分步首测顺序（先 fwd_only → 再 turn_only → 最后 hybrid_display_fwd_only）
1. 完成上电前 5 项确认、挂好防摔吊架、确认物理急停有效；运行 `verify_v6_hashes.sh`。
2. 启动 v6 overlay 的 `rpo_amp_v6_fwd_only`；零指令站立，确认无 fault/异常；小正向 `vx=0.4→0`，确认停稳；不发送转向/后退指令。
3. 停止当前节点并确认退出，启动 `rpo_amp_v6_turn_only`；仅原地 `wz=±0.5→0` 小角度验证；不发送平移指令。
4. 停止当前节点并确认退出，启动 `rpo_v6_hybrid_display_fwd_only`；零指令站稳 ≥0.4 s 后 Play 测试 `wave`、`reach`、`dance0`；播放中按 Stop 立即回 AMP，再走使用正向 `vx=0.4`。
5. 若出现抖动、异常日志、保护触发或人员判断风险，立即按下独立物理急停并结束测试。

## 6. 回退原官方目录（原目录未修改，不承诺固定时间）
发生异常或需结束验证时：**先停止当前进程**（Ctrl-C；确认 `inference_node` 已完全退出、CAN/IMU 无残留控制进程），然后在干净环境 source 原官方安装/工作区，按原官方启动命令重启原官方目录的 launch/节点（原 `/home/hunnit/workspace1/roboparty_inference` 未修改，内容与哈希保持官方基线）。
```bash
# 1) 停止当前 v6 进程并确认退出
# 2) 新开干净 shell，source <原官方工作区>/install/setup.bash
# 3) 按原官方命令启动原目录（示例）：
ros2 launch roboparty_inference inference.launch.py robot:=rpo policy:=amp joy:=xbox_xinput
```
> 若现场使用不同的原官方启动入口，请以现场既有官方流程为准；本卡不规定固定回退耗时，务必确认进程切换完成且机载仅单一控制进程后再继续。
