# RPO 展示动作 NPZ 说明（V6 动作索引与文件备注）

本目录存放 `roboparty_inference_v6` 使用的动作数据 `.npz`。**NPZ 内部只有数值数组，没有内嵌的动作名称/中文标注/逐帧语义标签**；动作名称由文件名与策略 YAML 的 `motions:` 顺序决定。本文件是仓库内对全部动作 NPZ 的正式备注。

## 1. 当前 V6 默认配置（`robots/rpo/configs/rpo_supermimic_v6_safe.yaml`）

当前 `motions:` 共 **9 条**（索引 `0..8`）。索引 `0..7` 为默认展示动作，`index 8` 为新增备选动作；**`index 0` 始终为最稳的官方挥手 `official_wave_mjlab.npz`**。C++ `/action` 播放时每条对应播放表 entry 名 `supermimic/motion/<文件名去扩展名>`。

| index | 动作文件 | 动作说明 | fps | frames | 时长 | NPZ 字段 |
|---:|---|---|---:|---:|---:|---|
| 0 | `official_wave_mjlab.npz` | 官方挥手（wave），默认首项，最稳开场动作 | 50 | 218 | 4.36 s | 完整 7 字段（24 body 含速度） |
| 1 | `official_reach_mjlab.npz` | 官方伸手/前伸动作（reach） | 50 | 435 | 8.70 s | 完整 7 字段（24 body 含速度） |
| 2 | `official_dance0_mjlab.npz` | 官方舞蹈 0（dance0） | 50 | 1033 | 20.66 s | 完整 7 字段（24 body 含速度） |
| 3 | `yundong0_mjlab.npz` | 综合律动/运动片段 0（yundong0） | 50 | 435 | 8.70 s | 完整 7 字段（24 body 含速度） |
| 4 | `dance2_subject5_hl.npz` | LAFAN1 `dance2_subject5` 舞蹈高光片段（源帧 205..954） | 50 | 750 | 15.00 s | 精简 4 字段（根 body） |
| 5 | `dance2_subject3_hl.npz` | LAFAN1 `dance2_subject3` 舞蹈高光片段（源帧 121..845） | 50 | 725 | 14.50 s | 精简 4 字段（根 body） |
| 6 | `kneel_single_l01.npz` | 单膝跪起（单膝跪下→站起，尾帧回站姿） | 50 | 2047 | 40.94 s | 精简 4 字段（根 body） |
| 7 | `kneel_double_l01.npz` | 双膝跪起（双膝跪下→站起，尾帧回站姿） | 50 | 2155 | 43.10 s | 精简 4 字段（根 body） |
| 8 | `dance2_subject4_hl.npz` | **备选**：LAFAN1 `dance2_subject4` 舞蹈高光片段（源帧 10552..11251） | 50 | 700 | 14.00 s | 精简 4 字段（根 body） |

### 字段格式说明

- **完整 7 字段**：`fps`, `joint_pos` `(T,23)`, `joint_vel` `(T,23)`, `body_pos_w` `(T,24,3)`, `body_quat_w` `(T,24,4)`, `body_lin_vel_w` `(T,24,3)`, `body_ang_vel_w` `(T,24,3)`。
- **精简 4 字段**：`fps`, `joint_pos` `(T,23)`, `body_pos_w` `(T,1,3)`, `body_quat_w` `(T,1,4)`（根 body 位姿；不含 `joint_vel` 与 body 速度）。
- 当前 V6 SuperMimic 使用 `motion_partymimic:360@0` 的 PoseWindow 观测，只读取 `fps + joint_pos + root body pos/quat`，不读取 `joint_vel/body_lin_vel_w/body_ang_vel_w`，因此以上两种 schema 均兼容。
- `dance2_subject4_hl.npz` 已按真实 C++ 250 Hz 生产桥接完成默认约束下的 **0/8/12 ms** 三档验收：完整播放 700 帧 + 尾帧保持 10 拍 + `Return` 回 AMP + 2 s 正向再走全部通过；三档最大倾角 ≤10.14°，最小 URDF 限位余量 0.0407 rad，最小 root_z 0.683 m，零 fault/零越限/无跌倒。

### 使用顺序与现场注意

- 默认首项为 `index 0: official_wave_mjlab.npz`；首次上机展示请从 `0` 开始，再按需逐步选择后续动作。
- `index 8: dance2_subject4_hl.npz` 为新增备选舞蹈，不改变 `0..7` 的原索引。
- 动作播放结束默认停在最后尾帧，需手动按 `RB`（或对应 `Return`）切回 AMP 行走。
- 单/双膝跪姿（`6`、`7`）禁止播放中途强按 `RB`，请等完整播完、站回尾帧稳定后再 `Return`。
- **不要重命名动作文件**：文件名被 `rpo_supermimic_v6_safe.yaml` 直接引用，改名必须同步改 YAML 并重新复验索引与连续切换。
- 高光动作来源与筛选记录见本地验收日志；只有文件名/YAML 顺序承担语义标识，NPZ 内没有额外标签字段。

## 2. 本目录中的历史/旧策略动作文件（不属于当前 V6 默认列表）

以下文件为兼容官方旧配置/旧策略保留，**当前 `rpo_supermimic_v6_safe.yaml` / `rpo_v6_hybrid_display_fwd_only.yaml` 不引用它们**：

| 文件 | 说明 | frames | 时长 | 字段/兼容性 |
|---|---|---:|---:|---|
| `wave.npz` | 旧版挥手动作（旧 `wave.yaml` 使用） | 218 | 4.36 s | 3 字段 `fps/joint_pos/joint_vel`；缺少 root/body 位姿，当前 SuperMimic PoseWindow 不加载 |
| `reach.npz` | 旧版伸手动作 | 435 | 8.70 s | 同上（旧 JointState 格式） |
| `dance0.npz` | 旧版舞蹈 0 | 1033 | 20.66 s | 同上（旧 JointState 格式） |
| `dance1.npz` | 旧版舞蹈 1 | 999 | 20.00 s | 同上（旧 JointState 格式） |
| `getup.npz` | 旧版起身动作 | 225 | 4.50 s | 完整 7 字段；保留给旧策略，不在当前 V6 展示列表 |

`robots/rpo/latents/*.npz` 是旧 latent 策略使用的 latent 文件，不是动作参考轨迹，当前 `rpo_v6_hybrid_display_fwd_only.yaml` 未启用。
