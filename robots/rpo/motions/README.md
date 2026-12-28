# RPO 展示动作 NPZ 说明（V7 发布默认 7 动作与历史文件）

本目录存放 SuperMimic 展示动作数据 `.npz`。**NPZ 内部只有数值数组，没有内嵌动作名称/中文标注/逐帧语义标签**；动作名称由文件名与策略 YAML 的 `motions:` 顺序决定。本文件是仓库内对动作 NPZ 的正式备注。

## 1. V7 发布默认配置（`robots/rpo/configs/rpo_supermimic_v7_safe5.yaml`）

V7 发布默认使用 `policy_supermimic_v7_17k_packed.onnx`（SHA256 `33c80a0db0d20ab80196b3b7741fab8851dca3bd3230a1e58f6c40e5deaeb518`），`motions:` 共 **7 条**（索引 `0..6`），顺序按由稳到难/由简到繁排列，**`index 0` 默认首项为最稳的 CMU 鞠躬 `cmu_bow_113_02.npz`**。配置文件名保留 `rpo_supermimic_v7_safe5.yaml` 以兼容既有启动命令（实际含 7 条动作）。C++ `/action` 播放时每条对应播放表 entry 名 `supermimic/motion/<文件名去扩展名>`（`index 0 = supermimic/motion/cmu_bow_113_02`）。

| index | 动作文件 | 动作说明/来源 | fps | frames | 时长 |
|---:|---|---|---:|---:|---:|
| 0 | `cmu_bow_113_02.npz` | CMU 113_02 Bow（温和鞠躬致意），**默认首项，最稳/最简单开场**；CMU MoCap 重定向部署件（四重体检通过） | 50 | 220 | 4.40 s |
| 1 | `yundong0_mjlab.npz` | 综合律动/运动片段 0（yundong0） | 50 | 435 | 8.70 s |
| 2 | `cmu_stretch_111_32.npz` | CMU 111_32 Stretch and Yawn（高举/扩胸舒展）；CMU MoCap 重定向部署件（四重体检通过） | 50 | 312 | 6.24 s |
| 3 | `official_reach_mjlab.npz` | 官方伸手/前伸动作（reach） | 50 | 435 | 8.70 s |
| 4 | `official_wave_mjlab.npz` | 官方挥手（wave） | 50 | 218 | 4.36 s |
| 5 | `dance2_subject5_hl.npz` | LAFAN1 `dance2_subject5` 舞蹈高光片段（源帧 205..954） | 50 | 750 | 15.00 s |
| 6 | `dance2_subject3_hl.npz` | LAFAN1 `dance2_subject3` 舞蹈高光片段（源帧 121..845） | 50 | 725 | 14.50 s |

**新增 CMU 动作来源与校验**：`cmu_bow_113_02.npz` 与 `cmu_stretch_111_32.npz` 来自 `rpo_v7_new_motions_auto/approved_motions/` 的部署用 NPZ（已通过四重体检；与 Gazebo 跨引擎快筛副本逐字节一致）。SHA256：`cmu_bow_113_02.npz` = `f32a188e65fec852ed7764a0d9dd5b5fc8eddc87bd7e36d8bfeec3af5f1b2a80`；`cmu_stretch_111_32.npz` = `4ef40ad95ad7cb6b06f596acb81369b1012c2a886af8f2c4e1bae40a6c2a9937`。二者均为完整 7 字段 schema（`fps` / `joint_pos` / `joint_vel` / `body_pos_w` / `body_quat_w` / `body_lin_vel_w` / `body_ang_vel_w`），50 Hz、23 关节；CMU 动作首尾均有 0.60 s smoothstep 混合至 RPO 默认站姿，首末帧为默认站姿/静止；其中 `cmu_bow_113_02` 的手臂保持 RPO 默认自然垂放站姿（避免原始 IK 折入躯干，原始 STL 0 穿透）。

### 为什么从 V7 默认展示列表移出以下动作（文件均保留，未删除）

V7 发布默认列表不是 V6 的 9 条全集；原 5 条经官方 9634c8b 动力学 + v7-guard d9061ef 生产桥接 + 官方并联踝解耦链 `decouple_rpo.cpp` + 原始机械 STL 自碰撞复核筛出，本版再合入 2 条已通过四重体检与 Gazebo 跨引擎快筛的 CMU 稳站动作（`cmu_bow_113_02`、`cmu_stretch_111_32`），共 7 条。未收录动作的移出原因逐条透明记录如下：

- **`official_dance0_mjlab.npz`（移出原因：原始 STL 双肘微穿透）**：在 V7_17k 的 9 动作原始 STL 精细自碰撞复核中，参考轨迹 `left_elbow_yaw_link ↔ right_elbow_yaw_link` 最小间隙仅 +0.050 mm（8 帧 <2 mm，无穿透）；实际跟踪 0/8/12 ms 出现 **0.014 / 0.025 / 0.054 mm** 的原始 STL 三角面微穿透（各 2 个 4 ms 子步，贴边 <2 mm 连续 42/43/45 子步 ≈168–180 ms；原始 STL 三角面 SAT 相交 8/14/16 对）。虽无骨骼级风险，但为避免原始外壳擦碰，V7 默认展示不收录。
- **`kneel_single_l01.npz`、`kneel_double_l01.npz`（移出原因：官方并联踝解耦逆解奇异）**：在官方 `decouple_rpo.cpp` + DM4340P ±28 N·m 并联踝解耦链验收中，`kneel_single_l01` 在 `kneel` 姿态出现 `DecoupleRPO::inverse_kinematics` 负判别式→雅可比奇异，触发 `Non-finite ankle motor torque` 控制 fault（此前终验 entry 6 cycle 5985；V7_30k/24k/V6_30k 同样失败，非单模型问题）。V7 发布不把跪姿动作放入默认展示列表。
- **`dance2_subject4_hl.npz`（移出原因：官方并联踝解耦逆解奇异）**：在 V7 收官前 7 非跪姿动作并联踝验收中，前 6 动作全过，但 `dance2_subject4_hl` 进入后约 2.04 s 同样触发 `Negative discriminant in inverse kinematics` 警告与 `Non-finite ankle motor torque` 控制 fault（默认双关/双开 × 0/8/12 ms 全部 6 run 均失败；电机饱和=0；单动作新鲜进程复跑亦在 cycle 152 失败）。因此也从 V7 默认展示列表移出；并非普通默认（非并联踝）模式下不可播放，而是无法满足官方并联踝解耦链全通门禁。

### 字段格式说明

- **完整 7 字段**：`fps`, `joint_pos` `(T,23)`, `joint_vel` `(T,23)`, `body_pos_w` `(T,24,3)`, `body_quat_w` `(T,24,4)`, `body_lin_vel_w` `(T,24,3)`, `body_ang_vel_w` `(T,24,3)`。
- **精简 4 字段**：`fps`, `joint_pos` `(T,23)`, `body_pos_w` `(T,1,3)`, `body_quat_w` `(T,1,4)`（根 body 位姿；不含 `joint_vel` 与 body 速度）。
- 当前 SuperMimic 使用 `motion_partymimic:360@0` 的 PoseWindow 观测，只读取 `fps + joint_pos + root body pos/quat`，不读取 `joint_vel/body_lin_vel_w/body_ang_vel_w`，因此以上两种 schema 均兼容。

### V7 使用顺序与现场注意

- 默认首项为 `index 0: cmu_bow_113_02.npz`（最稳/最简单的鞠躬开场）；首次上机展示请从 `0` 开始，按由稳到难顺序（`cmu_bow_113_02 → yundong0 → cmu_stretch_111_32 → Reach → Wave → dance2_subject5 → dance2_subject3`）逐步选择后续动作。
- 默认 Hybrid 配置 `rpo_v7_hybrid_omni_display.yaml` 组合 `rpo_amp_v7_omni.yaml`（统一全向安全框 `clip_cmd: [-0.2, 0.45, -0.15, 0.15, -0.5, 0.5]`）与 `rpo_supermimic_v7_safe5.yaml`（文件名保持不变，实际 7 条动作）；`initial: amp`、`transition_duration: 0.25`。
- 动作播放结束默认停在最后尾帧，需手动按 `RB`（或对应 `Return`）切回 AMP 行走。
- **不要重命名动作文件**：文件名被 `rpo_supermimic_v7_safe5.yaml` 直接引用，改名必须同步改 YAML 并重新复验索引与连续切换。
- 高光动作来源与筛选记录见本地验收日志；只有文件名/YAML 顺序承担语义标识，NPZ 内没有额外标签字段。

## 2. 历史配置与兼容保留动作文件

以下文件为兼容 V6 旧配置、旧策略与历史审计保留；**V7 发布默认配置 `rpo_supermimic_v7_safe5.yaml` / `rpo_v7_hybrid_omni_display.yaml` 不引用它们**：

| 文件 | 说明 | frames | 时长 | V7 状态 |
|---|---|---:|---:|---|
| `official_dance0_mjlab.npz` | 官方舞蹈 0（dance0） | 1033 | 20.66 s | 文件保留；V7 默认不收录（STL 双肘 0.054 mm 微穿透） |
| `kneel_single_l01.npz` | 单膝跪起 | 2047 | 40.94 s | 文件保留；V7 默认不收录（并联踝解耦奇异） |
| `kneel_double_l01.npz` | 双膝跪起 | 2155 | 43.10 s | 文件保留；V7 默认不收录（并联踝解耦奇异） |
| `dance2_subject4_hl.npz` | LAFAN1 `dance2_subject4` 高光片段 | 700 | 14.00 s | 文件保留；V7 默认不收录（并联踝解耦奇异） |
| `wave.npz` | 旧版挥手（旧 `wave.yaml`） | 218 | 4.36 s | 历史保留；3 字段缺少 root/body 位姿，当前 PoseWindow 不加载 |
| `reach.npz` | 旧版伸手（旧策略） | 435 | 8.70 s | 同上（旧 JointState 格式） |
| `dance0.npz` | 旧版舞蹈 0 | 1033 | 20.66 s | 同上（旧 JointState 格式） |
| `dance1.npz` | 旧版舞蹈 1 | 999 | 20.00 s | 同上（旧 JointState 格式） |
| `getup.npz` | 旧版起身动作 | 225 | 4.50 s | 历史/旧策略保留；当前 V7 默认不引用 |

- 历史 V6 配置 `robots/rpo/configs/rpo_supermimic_v6_safe.yaml` 仍保留原有 9 条 `motions:` 顺序与 `policy_supermimic_v6_packed.onnx`，用于兼容旧验收，不属于 V7 发布默认配置。
- `robots/rpo/latents/*.npz` 是旧 latent 策略使用的 latent 文件，不是动作参考轨迹，V7 发布配置未启用。
