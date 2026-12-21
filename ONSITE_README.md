# RPO V6 现场速查卡（并排副本 `roboparty_inference_v6`）

> 官方原目录 `/home/hunnit/workspace1/roboparty_inference` 保持未改；本目录为独立并排副本。**首测只用 AMP 保守配置**（`clip_cmd=[-0.4,0.6,0,0,-0.6,0.6]`、`vy=0`、`gravity_z_upper=-0.3`、真实 URDF 限位）；演示只带 `wave / reach / dance0`，**暂不带 `dance1`**。

## 1. 目录结构（新增旁路文件，不覆盖官方原文件）
- `src/robot_interface.cpp`：`sample_imu()` **归一化前**原始 IMU 有限值/范数预检（`raw_norm_sq > 1e-6`）；`src/inference_node.cpp/.hpp`：`sample_robot_state()` 二次有限/范数校验 + Play 站稳准入守卫（须 AMP、遥控零、直立 `gravity_b.z < -0.990`、`||ang_vel||<0.15`、`qd_rms<0.25` 连续 `0.4 s/20 拍`；`Stop` 永不拦；`gravity_z_upper>=0` 动作如 getup 不拦）。
- `robots/rpo/models/`：`rpo_amp_v6_unified.onnx`、`policy_supermimic_v6_packed.onnx`
- `robots/rpo/motions/`：`official_wave_mjlab.npz`、`official_reach_mjlab.npz`、`official_dance0_mjlab.npz`
- `robots/rpo/configs/`：`rpo_amp_v6_safe.yaml`（AMP-only 首测）、`rpo_supermimic_v6_safe.yaml`（仅 wave/reach/dance0）、`rpo_v6_hybrid_safe.yaml`（串联两策略，`initial: amp`，过渡 0.25 s）
- `verify_v6_hashes.sh`：资产/配置 SHA256 核验；`ONSITE_README.md`：本卡。
- 官方原文件（`robots/rpo/configs/{amp,wave,...}.yaml`、原模型/动作、README 等）均保留。

## 2. 两种运行方式
### A. 零编译：只拷模型/配置（首测 AMP-only 推荐）
将 V6 旁路资产/配置拷入**现场已部署**包目录（不重编 C++，也没有 Play/IMU 新守卫，故仅先跑 AMP-only、不要按 Play）：
```bash
PKG_SHARE=<已安装的 roboparty_inference>/share/roboparty_inference/robots/rpo
cp robots/rpo/models/rpo_amp_v6_unified.onnx "$PKG_SHARE/models/"
cp robots/rpo/configs/rpo_amp_v6_safe.yaml "$PKG_SHARE/configs/"
ros2 launch roboparty_inference inference.launch.py robot:=rpo policy:=rpo_amp_v6_safe joy:=xbox_xinput
```
（如果现场 launch 名/工作区不同，保持同一 `policy_config/model_dir/motion_dir/latent_dir` 参数映射即可。）

### B. 并排编译 `roboparty_inference_v6`（完整安全改动 + 站稳切换）
在独立 colcon 工作区构建本副本（不要覆盖原安装；按现场 ROS2 构建环境）：
```bash
source /opt/ros/<distro>/setup.bash
cd /home/hunnit/workspace1/roboparty_inference_v6
colcon build --paths . --packages-select roboparty_inference --symlink-install
source install/setup.bash
# AMP-only 首测：
ros2 launch roboparty_inference inference.launch.py robot:=rpo policy:=rpo_amp_v6_safe joy:=xbox_xinput
# 站立展示/切换回归（含 wave/reach/dance0 + 站稳准入）：
ros2 launch roboparty_inference inference.launch.py robot:=rpo policy:=rpo_v6_hybrid_safe joy:=xbox_xinput
```
（若现场工作区已包含同名包，请用独立 overlay 目录，避免覆盖原官方安装；启动前确认 `ros2 pkg prefix roboparty_inference` 指向 v6 overlay。）

## 3. 现场 5 项核验
1. **资产核验**：`bash verify_v6_hashes.sh` 全部 OK；确认无 `official_dance1_mjlab.npz`。
2. **原目录与回退通路**：确认 `/home/hunnit/workspace1/roboparty_inference` 未被改动；记住原官方安装/launch 命令。
3. **站立/Play 准入**：AMP 零指令站稳 ≥0.4 s 后 Play 才可进；运动中或刚停不足 0.4 s 按 Play 应被拒并继续稳走 AMP。
4. **Stop 优先**：wave/reach/dance0 播放中随时按 Stop（Return）必须立即切回 AMP，不得被站稳守卫阻塞。
5. **异常/限位/急停**：确认 IMU 非有限/零范数当拍报错停止（不替换单位四元数）、关节限位/跌倒异常停止、遥控超界被 `clip_cmd` 裁剪；发现异常立即回退。

## 4. 分步首测顺序（先 AMP，后切换）
1. 静止吊装/保护架 → 上电、电机使能/清零复位，确认 IMU 正常、无异常日志。
2. 加载 `rpo_amp_v6_safe`，**先零指令站立 ≥ 0.4 s**；记录直立/无抖动。
3. 低速小幅：`vx=+0.4 → 0`、`vx=-0.3 → 0`、原地 `wz=±0.5 → 0`，确认零越限/零跌倒/零异常（首测不扫 0.8）。
4. 站立稳定后加载 `rpo_v6_hybrid_safe`：按 Play 进 `wave` 完整周期 → Stop 回 AMP 再走；再测 `reach`、`dance0`。
5. 复测运动中/停稳不足 0.4 s 按 Play 应拒切；播放中 Stop 立即回 AMP；异常时人工急停。

## 5. 5 秒回退官方原目录
发现任何异常立即停止控制/切回官方原版（本副本未改原目录）：
```bash
# 1) 停当前 v6 节点/launch（约 1 s）：Ctrl-C 或 pkill -INT -f 'roboparty_inference.*inference_node'
# 2) 退出 v6 overlay（若 source 过）：source <原官方工作区>/install/setup.bash
# 3) 启动原官方原目录/原安装的默认策略（约 2-3 s，恢复现场默认）
ros2 launch roboparty_inference inference.launch.py robot:=rpo policy:=amp joy:=xbox_xinput
```
> 现场请按实际安装前缀替换 `<原官方工作区>`；原 `roboparty_inference` 目录、原模型/配置未覆盖，回退无需重编。若只执行了零编译拷贝（方式 A），覆盖回原 `rpo_amp_v6_safe` 之外的原 `amp.yaml` 或直接切回原 policy 即可；最稳妥仍是备份后切回原安装 launch。
