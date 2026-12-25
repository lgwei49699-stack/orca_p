# Cura V1 筏层轮廓与支撑落脚

## 当前执行状态

2026-12-25，master 基于 8e43ea2443 及已有的轮廓、分盘、共享与分块改动。已修复有机树状支撑在筏顶丢失低位悬挑接触面的问题。arm64 Release 构建、自动化、CLI 台阶及 EPONE 复切通过。未提交、未做 Linux 打包、GUI 和实机验证。

## 筏顶同高接触面修复

在 20 × 20 × 0.2 mm 底座上方叠加 50 × 50 mm 台阶。开启默认自动树状支撑后，悬挑检测成功，底座上方没有独立支撑柱，承托区域和模型首层外扩区域都写在旧筏顶的 polygons 中。重建筏层时原流程只保留 overhang_polygons，导致切片成功但漏打承托区域。增加筏层数仍会复现。

在原有写入锁范围内，为同高的真实 TopContact 累积保留接触面。显式跳过已外扩的模型轮廓。保留原 polygons 供树枝避让。重建时使用原有的各阶段外扩、裁剪与分块流程。未改分盘间距、合并距离、支撑高度、传统模式及配置。GUI 和 CLI 均使用这一实现。

### 自动化和切片结果

- 构建前新增 [LowContact]。首次验证发现无支撑时分块重建的路径不一定保留分类标记，测试改用实际出料范围。重测未修复版本，仅启用支撑的两组在台阶下缺料，开关分块均失败。修复后 4 组共 68 条断言通过。
- 仓库根目录运行 `cmake --build build/arm64 --config Release --target OrcaSlicer fff_print_tests libslic3r_tests --parallel 8`，退出 0。resources 目录下运行 Release 的 libslic3r_tests '[Arrange]' 和 fff_print_tests '[Raft],[SupportMaterial],[TreeSupport]'，均退出 0。45 个分盘用例和 120 个筏层及支撑用例通过。
- 48 组 CLI 对照包含当前版 36 组和只换回 HEAD 支撑实现的 12 组。6 套层数设置、两种底座高度，分别检查支撑开启、支撑关闭、分块关闭及 HEAD 支撑对照。3、5、10 层分块样件，0.2 mm 底座开启支撑的筏顶标称出料跨度从 23.19 mm 恢复到 53.20 mm，基底 62 mm。关闭分块时筏顶从 24.72 mm 恢复到 54.04 mm。关闭支撑、1 mm 底座对照的各阶段测量值未变。筏顶宽度包括工艺外扩，不代表分块缝也会出料。
- 用本地 EPONE 线上输入快照重跑自动分盘，保留原朝向，开启分块，不传间距和共享开关。80 组均成功，输出 84 盘。检查打印层内 9,527,669 条正向 XY 挤出段，按标称线宽未见超出 120 × 100 mm 平台。比较前五层出料走线，82 盘一致。变形支架没有开启支撑，第 5 层一处转弯局部路径有差异，同版重切三次一致。越野车同版重切三次仍有走线波动。两盘均未发现越界，差异原因未确定。此轮未重测强制 2 mm 间距或其他机型禁区。

### GUI 验证交接

选择 EPONE、0.4 mm 喷嘴、0.2 mm 层高、自动树状默认样式、顶部接触层 2 层、顶部 Z 距离 0.3 mm、独立支撑层高。开启 Cura V1，Orca 轮廓，气隙 0.22 mm，起始重叠 0.1 mm。筏层为 1 / 2 / 2 层，外扩为 6 / 2.5 / 2 mm，关闭平滑。将台阶样件的小底座朝下。

| 操作 | 预期 | GUI 结果 |
| --- | --- | --- |
| 开启分块，尺寸 40 mm、缝宽 0.8 mm | 第 5 层应在台阶两侧下方出料，保留分块缝，第 6 层模型宽 20 mm，第 7 层模型宽 50 mm | 待验证 |
| 关闭分块重切 | 两侧承托保留，切缝消失 | 待验证 |
| 关闭支撑重切，再恢复后保存重开 | 仅保留首层模型外扩，恢复后两侧重新有出料 | 待验证 |
| 将模型底座改为 1 mm，保持支撑开启 | 筏顶上方存在独立支撑，另核对实物底面质量 | 待验证 |

### 复核身份

- 修复前 src、tests、localization 差异 SHA-256 为 f79250dcd53515063c3c79dbf88d4fe542bcd2d9a0e29ac7a5c8f01f94016d3b，修复后为 02a968418d6c214f28404df5bee760c2721103990edb04b60dfbebe5a2eeae24。
- 修复前 CLI 为 c0383285cd41ae943b92f1702e54b46969bce917fd532ab9b421d3f4dc3bc788，修复后为 a5d58c3ddfff858b541b4a218ddbb63082b4607f59f533732dfd1f269666846a。修复后 fff_print_tests 为 418d2d666a46b397dc4d4edf426a50acd1db2bd473ac50030493f5eca6a849a4，libslic3r_tests 为 e05212ebd3efd4f7abfdc2e965052b8ab8fa6a93e6cfa816c0bc1639f123f97c。
- 日志在 /private/tmp/epone-low.kmPE8jqZ，含 repro.log、fixbuild.log、fix.log、arrange.log、fff.log、low.jsonl、qa.jsonl、bounds.jsonl、cmp.jsonl 和 lines.log。原始 CLI 和台阶样本留在 /private/tmp/epone-gate.toT9GouR。


## 12 月 24 日轮廓验证

本地 `master` 基于 `8e43ea2443`。arm64 Release 编译、103 个回归用例和 14 组 CLI 切片通过。普通与树状支撑在样件第四层筏顶落脚。用户回传的 3DBenchy 已核对 GUI 截图、两次切片日志及两份导出。原悬挑件的 GUI 清单、保存重开和实机打印仍待验证。传统普通支撑在上部接触面有一次路径差异，见下方复测记录。

## 改动与身份

模型首层切片和支撑在筏顶的接触区域形成同一份原始轮廓。基底、中间、顶部各自外扩，保留阶段线宽、角度、流量、分块、平滑、平台裁剪和共享合并规则。普通与有机支撑在筏层内不再单独出线。不同工艺的筏层在 Z 范围重叠时也避让圆形线端。没有改动分盘、模型位置、模型抬高、气隙参数和传统模式的设置。

- 仓库基准为 `8e43ea2443c3448ec61b24dcfc81e1d266c93ea7`。`git diff HEAD -- src/libslic3r tests/fff_print/test_support_material.cpp localization/i18n/zh_CN/OrcaSlicer_zh_CN.po` 的 SHA-256 为 `818110e9e186fdaec7f5cb0efe144d761b24b78e8e56dd5152bfc5d18f35e5e5`。
- 本机使用 `build/arm64` 的 Ninja Multi-Config Release。应用为 `src/Release/OrcaSlicer.app/Contents/MacOS/OrcaSlicer`，重编基线 SHA-256 为 `eb489d62afe928a6577edf14220a16f8db20449db80cb52518783946d06132ec`，最终为 `8b4af4184aa0b59b199d5b07cd971802111bd2631a581379eb1dd144e46bfe71`。
- 同目录下的 `tests/fff_print/Release/fff_print_tests.app/Contents/MacOS/fff_print_tests` SHA-256 为 `27c8e30f21820f719802821e93afab45507b15ef64a6c24f42f03c3c0d2c28ec`。应用引用的简中 `OrcaSlicer.mo` SHA-256 为 `56fbc230631c4966a1a0c22a6d63c8f7a806fe20e26232e1898c810e87a40dea`。
- 本机临时证据目录 `/private/tmp/orca-raft-footprint.TWmqhZ` 中的 `baseline.log`、`height.log`、`releasebuild.log` 为构建日志。`release-tests.log`、`release-cli.log`、`release-measure.log`、`checked.log` 为测试与导出结果。`old`、`verified` 和 `repeat1` 至 `repeat4` 子目录保存分组日志及 `plate_1.gcode`。临时文件不随仓库分发。

## 两端接入与输入

GUI 工艺高级模式的“筏层”与 CLI 加载 3MF 后的有效工艺均进入 `Print::validate` 和 `Print::process`。普通与有机支撑经 `generate_raft_base`，其他树状支撑经 `TreeSupport::generate_toolpaths`，共用 `make_cura_raft_outlines`。检查对象覆盖和重切结果，避免复用旧预览。

悬挑件由居中的 20 × 20 × 8 mm 方柱与 60 × 60 × 1 mm 顶板组成。`[Raft][Footprint]` 内直接构造同一模型。CLI 复用本机 `raft-xmaker-comparison/matched-{off,normal,tree}/overhang.3mf`，依次为无支撑、普通自动和树状自动。项目 SHA-256 前 16 位依次为 `2ef1ded34a503f50`、`bfd20c7431afd4b7`、`6b9b8a9e60cec123`。模型位置与原项目保持一致。

使用 Cura V1、Orca 风格、分块 40 mm、缝宽 0.8 mm、平滑 0、气隙 0.26 mm、独立支撑层高。基底、中间、顶部层数为 1/1/2，外扩 3.5/3/3 mm，层厚 0.32/0.30/0.22 mm，线宽 1.6/0.8/0.5 mm。以下命令在构建目录下执行，`PROJECT` 和 `OUT` 分别指单组输入文件及独立输出目录。

```sh
cmake --build . --config Release --target fff_print_tests OrcaSlicer --parallel 5
tests/fff_print/Release/fff_print_tests.app/Contents/MacOS/fff_print_tests '[Raft],[SupportMaterial],[TreeSupport]' --reporter compact
src/Release/OrcaSlicer.app/Contents/MacOS/OrcaSlicer --debug 4 --outputdir "$OUT" --slice 0 --arrange 0 --auto-plate 0 --allow-multicolor-oneplate "$PROJECT"
```

## 自动化与 CLI 结果

最终构建退出码 0。103 个用例、165524 条断言通过。`msgfmt --check-format` 通过，用英文源串读取应用实际引用的 MO 文件，轮廓及三个外扩提示均命中简中译文。编译中存在既有类型转换警告。样件的 CLI 共 14 组，退出码均为 0 并导出 G-code。

| 悬挑件 | 第 4 层外接尺寸，改前 → 改后，mm | 首次独立支撑所在层，改前 → 改后 | 整单耗材长度，改前 → 改后，mm | 整单预估时间，改前 → 改后 |
| --- | --- | --- | --- | --- |
| 关闭支撑 | 28.69 × 28.69 → 25.50 × 25.50 | 无 | 2258.80 → 2183.78 | 53 分 14 秒 → 51 分 47 秒 |
| 普通 | 28.69 × 28.69 → 69.27 × 69.27 | 2 → 5 | 4888.45 → 5999.70 | 1 小时 44 分 28 秒 → 2 小时 6 分 22 秒 |
| 树状 | 25.50 × 25.50 → 69.20 × 68.01 | 2 → 5 | 5366.25 → 6252.79 | 3 小时 7 分 35 秒 → 3 小时 24 分 37 秒 |

按打印层从 1 开始计数。尺寸按正挤出 XY 线段的外接范围加该层线宽估算，分块、路径内缩会影响结果。测试另核对了未分块的名义几何和路径来源。样件中支撑线宽 0.42 mm，可与前三种筏层线宽分辨。两组带支撑样件的四层 Z 分别为 0.32、0.62、0.84、1.06 mm，每层 8 个分块区域，均无独立支撑线。普通支撑首层计划 Z 1.33414 mm、厚 0.274138 mm，树状为 1.32 mm、厚 0.26 mm。两者的起始面均为 1.06 mm。实际 G1 的 Z 保留三位小数。时间与耗材只代表本组切片的估计。

其余 11 组在原命令的项目参数前增加下列选项。

| 选项 | 输入与核对 |
| --- | --- |
| `--raft-outline-type cura` 或 `--raft-outline-type rectangle` | 普通、树状各 2 组，导出配置正确，均自筏顶起印。 |
| `--raft-segmented 0` | 普通、树状各 1 组，支撑落脚高度不变。 |
| `--raft-base-margin 3 --raft-interface-margin 3 --raft-surface-margin 3` | 普通支撑 1 组，等外扩通过校验。 |
| `--independent-support-layer-height 0` 配合 `--raft-airgap 0.6` 或 `--raft-airgap 0 --raft-layer-0-z-overlap 0` | 普通支撑 2 组，前者跨气隙分 3 层各 0.2 mm，后者在 Z 1.36 mm 与模型首层同层出线。 |
| `--raft-mode legacy --raft-layers 3` | 普通、树状各 1 组。对比去掉注释后的 G0 至 G3，树状 379904 条一致。普通支撑首轮的前 5333 条一致，首次差异在 Z 8.11345 mm 的上部支撑界面，耗材差 0.13 mm，预估时间差 5 秒。用最终程序连续再切 4 次，每次 9026 条均与改前一致。未确认触发差异的原因。 |

## 开发与复测记录

- 仅截短已生成支撑曾留下约 0.052 mm 的首层。将普通支撑的分层起点移到筏顶后，样件首层约 0.274 mm。同步大气隙曾出现 0.6 mm 单层，改为按支撑最大层高拆分，Grid 和 Snug 回归通过。
- 旧共享测试用方角估算时在注入支撑位置报 0.00182 mm² 交叠。按带圆角和圆头的实际挤出覆盖复核，保留整线宽平台检查，并修复不同填充方向时线端避让不足。合并、取消与恢复用例通过。
- 旧无筏层用例在 InfiniteBed 摆放时提前失败。固定原带孔件位置，使用当前配置键并确认实际生成支撑，保留原有层高断言。生产摆盘流程未修改。

## GUI 操作清单

打开本次构建的应用，每组从原始工程重新切片。不要覆盖输入文件。预览按线宽着色，拖动层滑块到单层，支撑与筏层可能共用同一角色名称。

| 场景 | 操作顺序 | 预期结果 | CLI 证据 | GUI 状态 |
| --- | --- | --- | --- | --- |
| 普通和树状 | 依次打开两个带支撑的工程，切片后逐层查看第 1 至 5 层 | 前四层覆盖模型和支撑落脚区并保留分块，第五层起出现独立支撑 | `normal`、`tree` | 待验证 |
| 轮廓与回切 | 在高级工艺的“筏层形状”切换 Cura 风格、倒角矩形、Orca 风格，每次重切。关闭分块重切后恢复 | 最终区域按选择变化。支撑起始高度保持，关闭后不再出现分块切缝 | `cura-*`、`rectangle-*`、`raw-*` | 待验证 |
| 外扩与无支撑 | 普通支撑下三阶段外扩均设 3 mm，重切，再关闭支撑重切 | 无 0.5 mm 差值报错。关闭后仅围绕 20 mm 方柱外扩 | `same-normal`、`off` | 待验证 |
| 同步层高 | 关闭独立支撑层高，设气隙 0.6 mm，重切，再将气隙和起始层 Z 重叠设为零重切 | 大气隙中有三层支撑，零气隙时模型与支撑同时从筏顶开始 | `large-normal`、`zero-normal` | 待验证 |
| 传统与恢复 | 切到传统模式设 3 层，重切。重新打开原 Cura V1 项目，再切片并另存重开 | 传统模式不套用新轮廓。原项目恢复四层、支撑位置及原工艺 | `legacy-*`、`normal` | 待验证 |
| 提示 | 在简中和英文下悬停轮廓类型和三项外扩，查看文字 | 均说明按模型首层和支撑落脚区计算 | MO 四项查译 | 待验证 |

## 用户回传与复核

### 2026-12-24 3DBenchy 树状支撑

本机 `OrcaSlicer/log/debug_Thu_Dec_24_18_05_14_75434.log.0` 指向本次 arm64 Release 应用资源。切片时间为 18:06:39 与 18:08:16，分别对应 `3DBenchy_PLA_2h3m.gcode.3mf` 和 `3DBenchy_PLA_2h4m.gcode.3mf`。两个文件的 SHA-256 前 16 位为 `17e754eb31b93aba` 和 `c873bdd60cfb7ff7`，归档校验及内嵌 G-code 校验均通过。截图显示前者的预览与导出。后者由日志和归档复核。未实印。

两次均使用一艘船、EPONE Plus 0.4 mm、PLA、仅构建板树状自动支撑、Cura V1、Orca 风格、平滑 6 mm、分块参考尺寸 40 mm、缝宽 0.8 mm。唯一有效工艺差异是 `raft_segmented`。两次都成功执行轮廓处理，未丢弃片段。共有 5 层筏层，依次为 1 层基底、2 层中间、2 层顶部，Z 为 0.32、0.62、0.92、1.12、1.32 mm。第 6 层支撑出料 Z 为 1.54 mm、厚 0.22 mm，底面正好是筏顶。第 7 层模型首层出料 Z 为 1.78 mm、厚 0.24 mm，距筏顶 0.22 mm。第 6 层及以上 168471 段正挤出 XY 运动的起终点、Z、角色、线宽、层高、E 和进给速度均相同。

| 分块 | 日志中各层规划区域数 | 估算耗材 | 估算时间 | 支撑脚／船底投影下方缺少顶层走线的面积占比 |
| --- | --- | --- | --- | --- |
| 关，GUI | 1/1/1/1/1 | 16.90 g | 2 小时 3 分 11 秒 | 0.02% / 0.02% |
| 40 mm，GUI | 8/8/8/9/9 | 17.01 g | 2 小时 4 分 | 9.01% / 17.73% |
| 40 mm，缝宽改 0.4 mm，CLI | 8/8/8/8/8 | 17.10 g | 2 小时 4 分 12 秒 | 6.48% / 11.18% |
| 59 mm，CLI | 2/2/2/1/1 | 16.96 g | 2 小时 3 分 23 秒 | 0.02% / 0.02% |
| 62 mm，CLI | 2/1/1/1/1 | 16.96 g | 2 小时 3 分 22 秒 | 0.02% / 0.02% |

按文件中的正挤出 XY 路径和各段标称线宽的一半做圆头扫掠，用第 6 层支撑脚、第 7 层船底的投影分别减去第 5 层的走线覆盖。面积占比只表明投影跨缝，包含路径间的细小空隙，不代表实际接触强度或失败概率。40 mm 分块时 5 个支撑脚中有 3 个明显跨缝，最明显的一处约在 X 46、Y 65 mm，约 23.8% 的落脚面积下方缺少顶层走线。两份导出的耗材差约 36.59 mm，首层分块后增加约 63.54 mm，其他筏层合计减少约 26.95 mm。

本机临时目录 `/private/tmp/benchy-raft-verify.gnwOPb` 保存复核脚本和结果。将本地 `3DBenchy_epone.3mf` 的几何与摆放和用户 2h4m 文件内四项设置文件组合为临时工程。40 mm 复切对照的前 7 层出料投影与 GUI 完全重合。其余组只改一个参数。从第 6 层起，所有复切组的正挤出运动仍一致。62 mm 在此摆放下只分基底，不能形成贯穿五层的切缝，不作为其他模型的通用默认值。

两个 GUI 文件均含 `1000C002`。该打印机预设的 `nozzle_hrc` 为 0，按黄铜喷嘴回退到 2，耗材要求为 3。该警告反映预设匹配情况，无法据此确认实物喷嘴硬度。两个文件高温板温度均设为 0，G-code 中没有 M140 或 M190。
