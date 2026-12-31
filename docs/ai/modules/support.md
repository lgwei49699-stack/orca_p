# 普通、树状与有机支撑

<!-- module-review
{
  "id": "support",
  "source_fingerprint": "sha256:ebce43e794a1bf3bb0e83b8bb66e065fbbef16390c00759ea87f835ff8cd3c95",
  "reason": "2026-12-31 核对 A 包补连轮廓与支撑占位的处理顺序，普通和树状支撑仍独立生成。"
}
-->

## 职责与边界

本模块负责普通、树状与有机支撑。归属以[模块清单](../modules.json)的 `support` 为准。

## 入口与调用

- [SupportMaterial.cpp](../../../src/libslic3r/Support/SupportMaterial.cpp)：`PrintObjectSupportMaterial::generate` 组织普通支撑的接触层、中间层和筏层生成。
- [TreeSupport.cpp](../../../src/libslic3r/Support/TreeSupport.cpp)：`TreeSupport::generate` 组织悬垂检测和树生成，`generate_toolpaths` 转为挤出路径。
- [TreeSupport3D.cpp](../../../src/libslic3r/Support/TreeSupport3D.cpp)：有机树生成的初始承托区域、树尖／分支和碰撞处理；与二维树路径分别核对。
- [SupportCommon.cpp](../../../src/libslic3r/Support/SupportCommon.cpp)：`generate_raft_base`／`generate_support_toolpaths` 提供筏层与普通支撑共用的路径生成。

## 核心流程

PrintObject::generate_support_material 根据支撑类型分派普通和树状实现。普通生成接触、界面和中间支撑层，树状／有机路径构建节点、体积及工具路径；SupportCommon 汇合公共层和路径处理。

CuraV1 中间／顶部的 ZigZag 在 `fill_expolygon_generate_paths` 中使用垫层包围盒中心作为共同原点，
生成后将路径移回并恢复填充器包围盒。所有岛和层使用同一参考系，覆盖有墙填充和最后接触层；
避免模型部分薄片被采样忽略后，偏心垫层漏掉整层或只剩局部扫描线。Rectilinear、旧版垫层和
模型填充不走该转换，已居中的 RaftMerge 路径不重复偏移。首层采样、物理 Z、气隙与告警规则保持。

未启用支撑时的 `TreeSupport::detect_overhangs(true)` 用于告警。仅在周长墙和填充均已完成时，对无下层承托的几何尖尾候选追加实际挤出线宽覆盖检查：perimeters/fills（含 GapFill）完全无交集才排除。小面积本身不豁免；中心线在外但线宽相交仍告警。路径未完成时保留几何判断，支撑生成的 `false` 调用不做这项筛选，不能借此声称网格形状或打印可行性通过。

并行层检测只写本层结果，结束后归并尖尾/悬臂与降级标志。超过 100 悬垂区域或 30 秒仍可跳过该层详细检测，并保守停用后续尖尾延伸；日志明确 region_budget/time_budget，不能将无告警等同完整检测。

## 配置与约束

[TreeModelVolumes.cpp](../../../src/libslic3r/Support/TreeModelVolumes.cpp) 在 Cura V1 有效重叠、独立支撑层高、模型等层高且允许落在模型上时，用实际模型顶面和候选支撑底面核对底部 Z 距离。只有提前一层后所有非首层仍满足净空、且下方至少保留一层碰撞检查时才提前。存在支撑阻挡体则沿用旧边界。各半径的下方碰撞检查与零半径的可落脚面使用同一边界。模型首层不提前，若首两级台阶同时可达则保留两者的外露区域。顶部距离和支撑排层不变。[底部间距对照](../validation/2026-12-21-organic-raft-gap.md)

Cura V1 的普通支撑以 `raft_contact_top_z` 为起点排层。同步层高时，零气隙不插层，大气隙按支撑最大层高拆分。普通与有机支撑在 `generate_raft_base` 中收集筏顶上方接触截面，保留合入筏顶的低悬挑原始区域，去掉筏层内的支撑柱。跨越筏顶的支撑保留出料 Z，只调整底部和厚度。落在模型上的底部接触层不计入筏底。最后一层沿用 `TopContact` 的顶部出线路径。

有机支撑在 `InterfacePlacer::add_roof_unguarded` 将正好落在最后一层 Cura 筏顶的真实接触面另存到 `overhang_polygons`。树枝避让继续使用包含模型首层的完整区域。`generate_raft_contact` 传入的模型轮廓已经外扩，不得再当作低悬挑传入。用实际筏层数定位顶层，树状支撑排层表还可能包含气隙内的层。

其他树状支撑由 `TreeSupport::generate_toolpaths` 取筏上首层的底面、顶面和主体区域。两条路径均与模型首层合并，调用 `make_cura_raft_outlines` 独立外扩、成形和裁剪。Orca 风格在各阶段正外扩时修圆外角，支撑落脚区的收集方式不变。传统模式沿用原有的支撑柱与界面处理。

开启支撑、样式、阈值、仅平台、首层扩展、界面层和 XY/Z 间隙分别控制区域与承托。一个 SupportLayer 可包含不同实际厚度的路径，不能把整层厚度套到每根支撑线。

当前分支可检索的配置键：`enable_support`、`support_type`、`support_style`、`support_threshold_angle`、`support_on_build_plate_only`、`support_object_xy_distance`、`support_top_z_distance`。定义与默认值集中于 PrintConfig；实际生效仍要读取对象覆盖后的值。

## 失败与取消

取消、节点生成失败和空接触区域要按原分支回退／报错；不能删除来源保护来强行启用分块。相同树状输入的独立生成不一定逐点相同，恢复测试应比较同一次生成的原始路径。

共享分盘阶段使用模型的自动支撑估算或指定净距。切片根据实际支撑落脚区生成各阶段筏层轮廓。合并邻近基底不会移动支撑树，相邻支撑互相干涉时仍可触发路径冲突。 [分盘验证](../validation/2026-12-24-raft-arrange-sharing.md)

## 修改与验证

[Linux 2.3.2 合并与回归记录](../validation/2026-12-25-linux232-master.md)

无论是否开启分块，邻近基底合并均保留支撑路径来源与占位检查。验证时检查普通支撑及树状支撑的落脚、工艺和同层避让。两种模式都先平滑已连通的共享基底外轮廓，A 包在空间允许时从基底向中间层和筏顶补连接，新增部分受前一层轮廓约束。完成可选分块后，按实际 Z 区间和线宽同时从未切轮廓与最终区域扣除支撑占位。原有承托区保留，支撑路径独立生成。 [邻近筏层合并验证](../validation/2026-12-25-raft-nearby-merge.md)

共享筏层分块可逐层更换路径输出对象。混合层上仅筏层路径参与，普通支撑仍属于原对象。 [共享组逐层加速度验证](../validation/2026-12-25-raft-shared-acceleration.md)

见[筏层轮廓、支撑起始高度与逐层验证](../validation/2026-12-24-raft-footprint.md)。

支撑类型切换、普通 Grid/Snug、树状／有机／混合树都要覆盖。测试应同时核对普通支撑保留、筏层边界和重切缓存，而非只检查分块看得见。

现有测试/工具范围：`tests/fff_print/test_support_material.cpp`。测试范围与实际通过记录分开，执行要求见[验证规范](../validation.md)。

`[OffsetFill]` 以双薄片构造实际偏心垫层，检查五层路径、覆盖范围／面积与床面边界；
GUI／CLI 共享入口、真实任务对照及 GUI 待验见[偏心垫层修复](../validation/2026-10-25-cura-raft-offset-fill.md)。

[梵高模型底部承托记录](../validation/2026-10-25-cura-raft-first-layer-gap.md)保留了模型凸尖导致首层截面过小的回归样例。新旧垫层使用有机树时均出现小底座托大片支撑，旧版仍能通过高度检查。普通网格和大底面贴床两组的实际承托见该记录。本例按模型底面几何结案。

10 月 EP3Plus 45 条“开启支撑后通过”记录的逐层复核见[支撑与空层重新分类](../validation/2026-10-28-support-empty-layer-reclassification.md)。开启支撑后通过不能单独证明模型路径已恢复；应分别检查模型截面、实际挤出和垫层路径。

`[FloatingWarning]` 覆盖无挤出微区、真实周长墙、GapFill、实际线宽相交；龙模型优化前后同有效配置运动命令一致。全量支撑旧用例的摆放夹具异常与新专项结果分列，见[验证记录](../validation/2026-10-04-smart-print-engine.md#2026-10-07-悬空微区与切片包导出修正)，不将失败抹成全量通过。

Cura V1 合法首层气隙被中间普通支撑误判的问题由共享 GCode 检查修复，不改生成参数或支撑形状。
只允许有真实垫层接触路径且模型首层位于计划高度的情况；真正缺少模型首层路径的梵高对照仍报空层。
实现、自动化与 GUI 实测结果见[10-27 底部空层修复](../validation/2026-10-27-raft-bottom-empty-layers.md)。

## 关联模块

[筏层计划、合并与分块](raft.md)、[FFF 切片步骤与层状态](slicing.md)、[二维／三维几何与空间算法](geometry.md)、[填充、顶底面与窄区](fill.md)。
