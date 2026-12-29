# 模型检测、修复与保色

<!-- module-review
{
  "id": "model-repair",
  "source_fingerprint": "sha256:90377bf169c6630f6cb3e5c4dfa3ff66d8f324d908504dca4302f70ba1cb771f",
  "reason": "2026-12-28 完整自交检查恢复 CGAL 原始三角面枚举，核对重复面、非流形边及真实交叉的计数。保留 basic 和批量摘要，核对未启用 MeshLib 的重建测试。"
}
-->

## 多文件独立修复

批量调用沿用 [模型检查入口](cli.md#多文件模型检查与修复)。每次调用 `run_model_check_workflow` 仅持有一份输入的工作模型，basic 在一次导入内检查、按需高级修复并复检。返回与单文件共用的最终检测摘要，不再次生成初检统计。每件产物写入 `model-序号` 下独立工作目录。无法处理的输入保留位置，检测计数未知，修复无可采用文件。同名或重复输入各占一个位置。

一个进程依次完成所有输入，文件大小和内存读数均不触发分组或提前退出。每件完成后释放对应的模型及详细报告，分配器可能保留内存供后续模型复用。原有 GUI 选中对象的事务、保色和完整检查策略不变。

GUI 与 CLI 共用一次 MeshLib 原生重建，恢复 SDK 默认预细分和绕数精度；明确需要封孔时使用 HoleWindingNumber，其他情况沿用 Auto；候选先执行既有完整网格验收，通过就保留；只有精确曲面检查报告自交时，调用一次 SDK CutAndFill 局部修补（补片边长采用本次体素、mimicPatch 保持默认关闭），再完整验收。其他失败不盲目进入自交修补；不增加第二次整模重建。同步回调只传值数组给现有验收，SDK 原生候选保持原拓扑；原件 SDK 网格和输入数组先释放，避免不必要的驻留。修补不重新导入候选，不改变面序；局部修补前依据保存在 pre_cleanup_mesh_check，修补耗时位于 sdk.elapsed_ms.local_cleanup，final_mesh_check 为最后实际候选的检查。SDK API 的墙钟包含同步验收，不能与 candidate_validation 相加当总耗时。输入重复面/退化面沿用原有曲面整理，避免反向重合的内壁在绕数计算中相互抵消。网格通过、几何告警和 App 自动采用分别记录。 [当前对照与限制](../validation/2026-11-05-mac-rebuild-comparison.md)

外形双向采样距离的 CGAL 加速点按已归并的顶点 ID 去重，替代默认每个三角面重复保存其第一个顶点。辅助点位置集合、目标全部三角面、原有采样点和距离告警阈值不变；不以减少采样或粗化模型换取内存。

显式 MeshLib 重建按变换后的包围盒尺寸和所选体素计算名义格数，各轴向上取整且至少一格。超过一亿格时提示可能较慢。此计算只使用尺寸，生成与验收继续使用请求的体素和原有预算。 [Mac 实测](../validation/2026-10-31-cgal-621-upgrade.md)

显式 MeshLib 重建的输入检测保留拓扑统计，自交只需判断存在，限额 1 并如实报告数量是否完整；该限额不用于候选验收。重复面、退化面不存在时直接转给 SDK；否则沿用 `normalize_reconstruction_duplicates` 的重复/退化面清理和曲面一致定向，不补洞、不外翻内部空腔。是否走封孔路径仍结合开放边、非流形边和朝向判断。最终候选仍执行完整检查。


当单个小闭壳有较大比例的三角面相交，且每一对均接触同一个平面时，高级修复可以沿交线切开面片。只有重叠面恰为一对反向三角面，且其内部经验证完全位于保留实体内，才会移除这对面。外部薄片以及无法证明共面的交叉保留原处置。候选在实际存储精度复核闭合、自交、连通、Euler 特征和包围盒。 [Mac 验证记录](../validation/2026-10-31-cgal-621-upgrade.md)

小网格补洞时记录新三角面。如果附件的新补面与唯一相交的原闭合外壳接触，并且双方体积确实重叠且各有外露材料，CGAL 高级修复可在私有候选上合并。仅接触、多主体、内向空腔或超预算时保留分别修复的壳。转换到 STL 精度后复核实体拓扑和自交，整件仍有残留时继续报告部分修复。GUI 和 CLI 共用判断。 [Mac 扩样记录](../validation/2026-10-31-cgal-621-upgrade.md)

已完成局部修补的壳在有限残留相交时可沿交线裁剪，保留周边表面。候选须维持单壳拓扑、包围盒与先前剩余的体积预算，通过实际存储精度的自交检查后采用。 [Mac 扩样记录](../validation/2026-10-31-cgal-621-upgrade.md)


2026-11-06：在 ModelCheckWorkflow 既有几何证据与适用性判断之后，追加只读资源准入；完整健康/无依据不扫描工作量。ModelReconstruction 按当前物理网格计算名义格数，复用 InProcessReconstructionControl 的几何内存公式。未来重建进程的估算不包含高级修复进程驻留量；实际重建仅在启动前加自身驻留估算，运行中不再采样内存或按内存超限停止。默认 0.30 mm / 2 亿格 / 2048 MiB / 60 秒，可配置、不粗化或重试，不保证耗时或修复成功。GUI 手动重建没有自动准入，现有共享引擎/预算/候选验收保持；本轮仅 CLI 和原生验证，GUI 交互未重跑。详见[准入实现及交付](../validation/2026-11-06-reconstruction-admission-handoff.md)。

## 职责与边界

本模块负责模型检测、修复与保色。归属以[模块清单](../modules.json)的 `model-repair` 为准。

## 入口与调用

当前发布版的后端调用见[完整交接](../validation/2026-11-06-backend-model-repair-handoff.md)。basic/full 是检查及高级修复的检查范围，不是两套 MeshLib 重建算法；前序检查未枚举完但已明确检出缺陷可触发高级修复，重建候选仍须完整验收。交接按首检、完整高级验收、准入、重建、产物采用分别说明。

- [ModelRepair.cpp](../../../src/libslic3r/ModelRepair.cpp)：repair_model/repair_staged_model；私有候选与事务提交。
- [MeshBoolean.cpp](../../../src/libslic3r/MeshBoolean.cpp)：网格布尔、分割与 CGAL／Mcut 适配；保留全项检测及严格修复兼容入口。
- [MeshRepair.cpp](../../../src/libslic3r/MeshRepair.cpp)：固定上游 2.5.0 Beta 的单次高级修复核心，GUI/CLI 共用；与 MeshLib 重建分离。
- [FixModelByCgal.cpp](../../../src/slic3r/Utils/FixModelByCgal.cpp)：GUI 修复与工作线程/主模型之间的桥接。
- [ModelCheckWorkflow.cpp](../../../src/libslic3r/ModelCheckWorkflow.cpp)：run_model_check_workflow 与业务结果投影。
- [ModelInspection.cpp](../../../src/libslic3r/ModelInspection.cpp)：inspect_model_mesh 及受限基础清理计划。
- [ModelRepairEvidence.cpp](../../../src/libslic3r/ModelRepairEvidence.cpp)／[ModelRepairEvidence.hpp](../../../src/libslic3r/ModelRepairEvidence.hpp)：只读投影检测、修复与重建结果，并按需提供一次 Z 截面/有效区域观察；不调度修复、不生成或采用候选。
- [ModelReconstruction.cpp](../../../src/libslic3r/ModelReconstruction.cpp)：GUI/CLI 共用的 MeshLib 候选生成、物理毫米变换、源身份和单文件 CLI；接口只生成候选，不自动采用。
- [MeshReconstruction.cpp](../../../src/libslic3r/MeshReconstruction.cpp)：共享的完整浮点网格验收、双向采样距离及阶段比较；保留 CGAL 检查，不再实现 Alpha Wrap。
- [InProcessReconstructionControl.cpp](../../../src/libslic3r/InProcessReconstructionControl.cpp)：同进程计时/协作取消及启动前内存工作量估算；运行中不采样内存，不是子进程隔离或硬内存上限。

历史分块算法曾对开放穹盖附加单壳/内腔保持要求。本轮标准原生策略按 MeshInspector 对照修正该边界：未闭合三角面不能保证唯一的实体内腔或与底座连接；保留完整候选网格检查、外形边界和闭合模型的真实孔槽回归，不通过删小壳来满足壳数断言。开放穹顶对照与本轮测试身份见[当前验证](../validation/2026-11-05-mac-rebuild-comparison.md)。

## 核心流程

完整检查排除退化面后，直接用 CGAL `triangle_soup_self_intersections` 枚举有效三角面之间的相交对，再映射回原面编号。遇到非流形边也沿用同一路径，避免单个缺陷让整件改用手工候选遍历。反向重合的两面彼此只计为重复，独立的真实交叉仍计入自交。见[自交检测回归](../validation/2026-12-28-windows-model-inspection.md)。

CLI 的 `--check-model --model-inspection-mode full` 通过 `ModelCheckWorkflow` 调用 `inspect_model_mesh`。达到上限后仍尝试多找一对，以区分完整计数和下界。CLI 的 `basic` 仍按原顺序判断缺陷是否存在。GUI 的普通修复继续通过 `MeshBoolean::cgal::requires_repair` 判断，显式重建的完整检查与 CLI 共用上述枚举。

2026-11-03 入库前复核：CLI重建帮助统一为120/180/300秒和“整个进程内存”，避免把macOS physical footprint误写为RSS；同步完整简中翻译键。删除已移除Alpha Wrap函数遗留的孤立注释，不恢复CGAL重建。当前Mac构建及共享核心/CLI回归通过，GUI行为未改，完整审核与发布边界见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)。

2026-11-03 真实孔槽复核未要求新增业务规则：conduit普通路径已完整通过，应保留，不以显式重建替换；其极薄隔壁在0.1mm重建中仍有损失。radio普通／高级路径仍仅部分修复，0.1mm重建保留本批已测圆凹槽、槽底及面板空腔；手动0.075mm对照没有足够收益支持统一加细。检查有效、局部结构保持与打印质量分别记录，不互相替代。CLI七份试切片及Mac GUI采用／撤销／重开通过，尚有亚体素孔槽与85549床面STL量化限制，见[当前验证记录](../validation/2026-10-31-cgal-621-upgrade.md)。本段仅补证据，不新增自动选择或重试。

2026-11-03 显式重建报告的 `structure_preservation` 增加闭合流形拓扑对比：仅原件和候选均完成完整有效网格检查时，从现有精确几何顶点/三角面数计算 Euler 特征 V−F/2，并比较连通组件数；任一不同置 `topology_changed=true`。原件无效或检查未完成时 `topology_comparison_complete=false`、`topology_changed=null`，不推断孔道变化。相同数值不能证明局部孔槽/内腔保持，`verified`仍为false。无新增扫描、自动拒绝、重试或采用；GUI/CLI共用，不改MeshLib候选生成、体素、普通修复/切片/导出。conduit有效导入件虽采样距离未超0.25mm，仍能提示连通结构变化，见[当前验证记录](../validation/2026-10-31-cgal-621-upgrade.md)。

2026-11-03 重建坐标验收仅复用同一次调用内已经完成的完整检查：候选、本地网格及旋转缩放往返网格以已有 `mesh_identity` 核对全部顶点和三角索引的存储身份；相同才复用，不按包围盒、面数或近似距离判断相等。实际坐标发生变化仍独立完整检查，凸包检查、1e-4mm往返误差上限及取消/预算检查保持。GUI/CLI共用该私有流程，没有跨任务缓存或新增公开开关。85549的实际3MF和STL出口结果不同，不能以候选有效推断任意导出有效；验证见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)。

2026-11-02 私有输入清理副本只存活到跨SDK值数组转换完成，随后释放，再调用MeshLib；清理、坐标/面序和完整检查不变，不再让无后续用途的Orca模型副本伴随整个SDK计算。GUI/CLI共用，不引入新配置或改动普通切片。此生命周期缩短不保证进程物理峰值等量下降，实际回归和资源结果见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)。

2026-11-02 私有SDK输入构造改用`MeshBuilder::addTriangles`串行入口，按独立三角面的`6×面数`预留半边，避免`Mesh::fromTriangles`对大输入的并行分块/拼接副本。仍使用每面3个独立顶点，不焊接、不改变坐标/绕序/输入清理，保留实际载入面数、跳面数和前后取消检查；SDK构造期间仍是协作停止边界，不保证即时取消。GUI/CLI共用，普通导入/切片/高级修复不经过此私有表示。隔离199万面输入ABBA约819→522MB，构造约65→129ms；18份完整候选逐字节相同。正式构建、测试和GUI当前状态见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)，不把输入阶段节省当成简化峰值问题已解决。

2026-11-02 网格提取取消：`MeshLibAdapter` 将已有 Progress 接入 `MarchingCubesParams.cb`，补齐分块 addPart 和 finalize 内部协作停止点。采样独立报告进度，finalize 映射到 0.72–0.8；同一无异常回调继续处理取消/资源停止，返回后原有 checkpoint 区分取消与回调异常。阶段变量只在同步 SDK 调用返回后改变，回调生命周期不越过其作用域。没有新增线程、公开开关或重试；GUI/CLI共用，普通切片/分盘/高级修复不调用该路径。新回归先复现四种提取阶段停止拖到简化的失败，再验证修复；最终构建和 Mac 取消、再用、采用/撤销及几何核验见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)。这仍是协作停止，不是任意内部函数可硬中断，也不降低重建峰值内存。

2026-11-02 去除重复输出整理：SDK简化后关闭`packMesh`，继续由`copy_candidate`遍历有效面、生成紧凑顶点索引；输出面/顶点上限不变，顶点数量按有效拓扑计数，避免把简化删除的存储槽误算成输出。没有几何策略、资源预算或GUI/CLI入口变化；候选一致性、数量边界及最终构建验证见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)。这项清理没有明显内存收益，不替代尚未解决的细结构与GUI宿主内存问题。

2026-11-02 历史边界：2.5.0 Beta高级修复移植提交`c8c45c8557`没有修改MeshLib适配层；GUI由Alpha Wrap改为MeshLib、原三角面/beta4/受约束简化是后续独立变更（本批再调整为beta3）。旧MeshLib策略同条件六模型对照3份网格通过，当前6份通过，但frame/light/clubbot原本通过且现耗时更高，不能把全部额外开销视为已证明必要。两项接缝内存实验均因真实几何失败否决；详见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)。

2026-11-02 中间拓扑内存：共享适配层直接编排同一SDK距离采样和`MarchingCubesByParts`，提取三角面后释放mesher，调用SDK串行`MeshBuilder::addTriangles`并预留`3×面数`的半边容量；构造添加数必须完整，不能以漏面换取内存。固定原三角面、体素、0.5阈值、beta3、受约束简化、协作预算和最终复检保持。移除不再需要的虚拟绕数适配层，只有一条采样路径，不修改SDK快照；引擎显示名称统一为MeshLib，不再冒称直接调用rebuildMesh封装。输入网格在采样函数返回、查询引用全部销毁后立即释放，早于MarchingCubes最终提取与候选拓扑构造；mesher只使用已经持有的采样数据，不再访问输入。编号变化可影响简化，不能保证旧新STL相同。最终包252175 GUI在默认预算下三次完成，采用/撤销/保留/运行中取消及取消后复用通过，候选与已有673截面检查的诊断候选逐面一致；首次预算余量仅24.12MiB，不能外推任意工程。最终回归状态见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)。此前有接缝缺陷的分块简化/拼接方案仍未采用。

历史 2026-11-02 停止原因（运行内存停止已由2026-11-06方案取消）：`ModelReconstruction` 根据已有协作控制结果分别写取消、超时、整个应用内存超限和资源监测失败的固定英文消息，GUI沿用gettext翻译。状态键、退出码、预算、准入估算和候选算法不变。内存预算包含GUI宿主占用，CLI成功不代表GUI一定能在相同预算下完成；早期252175在0.1mm GUI超限，原件保留且同进程可继续处理radio；后续拓扑优化在最终Mac包三次完成，取消后仍能复用，但不保证任意GUI宿主占用均可运行。具体证据和未解决项见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)。

2026-11-02 分块重建：显式请求向 MeshLib 的 `MarchingCubesByParts` 提供 Z 分块距离场，原 SDK FunctionVolume 采样及绕数参数保持，交界重复一层并复用共享采样，由 SDK 合并网格。目标32MiB浮点块（至少两层XY平面，另存共享层）不是进程硬预算；保留现有协作取消、资源拒绝和完整候选复检。闭合输入也分块，以减少 SDK 每线程完整 XY 切片缓存，同时仍只在窄表面带求距离/绕数，不开启补洞远场。眼镜框0.075mm隔离对照峰值约降低35%，墙钟约增加8%；不宣称没有开销或0.05mm必然可运行，SDK仍保留全网格位集。没有添加外部开关、自动重试、粗化或模型ID特例。GUI/CLI共享适配层，普通切片/分盘和高级修复不调用此路径。开口/闭合长管贯通回归、真实模型截面和Mac验证见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)。

2026-10-31孔槽专项：`normalize_reconstruction_duplicates` 只用于显式重建的私有输入，复用 `MeshRepair.cpp` 的精确重复面清理及邻面定向；不调用高级修复的补孔/容差焊接/曲面生成。相反重复面保留一个物理面，封闭内腔保持原方向，避免frame GUI导入后孔壁抵消导致封孔。原件比较、完整候选检查与撤销保持。SDK取消预细分以修复radio人工空腔，clubbot重建耗时增加与默认预算120秒见下文；普通切片不调用此清理。当前Mac证据见[孔槽专项记录](../validation/2026-10-31-cgal-621-upgrade.md)。


### App 基础检查模式

2026-10-31 六次QA任务与四份原件的复核、当前编码及本地结果见[检查范围复核](../validation/2026-10-31-app-six-checks-review.md)。本轮补回遗漏的修复触发：非流形边不再一律跳过；基础项全阴性后再检查顶点和自交是否存在。共享修复算法未修改，不能把缺陷减少视为打印质量保证。

`--check-model --model-inspection-mode basic` 仅作用于独立检查及其高级修复组合；省略或 `full` 保持完整检查。原生导入后检查非空、有限坐标、合法索引、资源限制和五类轻量缺陷：原生未配对边、非流形边、严格零面积面、重复面及局部方向冲突。`boundary.count/method=orca_open_edges` 为原生邻接未配对边；`geometric_count` 为单面几何边界数，二者不可混称。同坐标精确归并、紧凑排序数组及过滤精确共线谓词保留，不将极窄有效面当作退化面。重复面区分同向多余面与反向重合组。

五项任一阳性写 `mesh_status=needs_repair / next_action=advanced_repair`，不再排除仅非流形边；后续顶点/自交保留 `not_requested/count=null/complete=false`。五项全阴性时，在同坐标精确归并的原面上使用 CGAL `is_polygon_soup_a_polygon_mesh` 判断顶点流形性，再使用 `does_triangle_soup_self_intersect` 判断自交。任一阳性即停止；不构建可能丢面拒面的 Surface_mesh，不枚举全部相交对或计算部件/包含关系。阴性必须完成整次搜索。阳性报告 `method=existence,count=1,count_is_lower_bound=true,complete=false`，表示至少一处缺陷而非精确总数；总体计数完整性为 false，但明确 needs_repair，不误报 unknown 或 passed。全部必要项完整阴性才通过；异常/预算拒绝仍进入原失败路径。

Slicer 继续只按引擎 `none/advanced_repair` 分流；检查、高级 volume 准入及修后复检共用该判断。`topology_statistics_ms` 和 `existence_checks_ms` 是内部检查计时，不等于文件读取/修复/网络总时间，不扩展 App DTO。修复事务用于防止新增重复/退化面的比较改调用 `inspect_model_mesh_topology`，保持原五项计数，不在 full/GUI 内增加存在性搜索。显式 basic + repair-evidence 仍遵守完整证据要求；App 不请求该组合，不能把存在性下界视为完整重建证据。 组合版本验收见[合并记录](../validation/2026-10-31-cgal-621-upgrade.md)。

App高级设置内部 `basic_repair=true`，与 full/GUI 共用 `repair_mesh`（2.5.0 Beta）。basic 只决定前后检测范围，不另维护一套修复算法。整 volume 一次清理、定向、焊接、T形连接处理、局部补洞及有界自交处理；内部保留有效闭壳，按非零绕数处理嵌套关系。不在 ModelRepair 外层拆分新 ModelVolume 或按旧2.4.2阈值删除部件；没有中间候选回退。无法形成闭合结果时该 volume 保留原件，其他独立 volume 的成功结果可在 partial 模式保留。

默认 `basic_repair=false`，GUI主动修复及 full 使用完整复检，App使用basic复检；普通分盘/切片只有原有显式修复入口会调用新核心。`allow_partial` 允许保留闭合但仍有已检测缺陷的结果，分别报告 partially_repaired 或 unresolved，不能写成全部修复。相交壳体不做强制布尔合并。数据错误、取消、worker异常与保色失败仍回滚整个事务；部分成果不代表形状或打印质量保证。

basic 的 check/advanced 阶段报告不再做整模连通部件、包围盒差异、双向距离采样和补面几何证明；`change={status:not_requested, reason:app_basic}` 如实说明范围，不输出虚构零值。保留实际产物回读与已检测三角面一致、原件/参考件/产物的路径和哈希绑定、非空/有效数据及轻量统计。Slicer 仅对请求和报告均为 basic 的 check/advanced 接受此范围；full 和 reconstruction 仍完整验收。删除已无生产调用的对应三角面顶点比较快路径及其服务判断。普通阶段报告的文件失败语义不变。

2026-10-30 App 最小交付：`basic`、STL、没有显式 stage-report/repair-evidence/格式转换时，直接检查普通导入后的内存模型，不导出 prepared、不回读中间件、不上传检查模型。业务结果在此模式增加 `next_action`、`repair_committed`、`output_file`，供 Slicer 内部消费；默认 full / 显式报告的既有字段保持不变。需要高级时仍在第二次 CLI 中加载同一本地原件，沿用共享修复核心，仅 committed 时导出 result 一次。保留修后内存网格的 basic 统计以如实报告剩余缺陷，不新增几何采用门槛、不对产物回读或比较。导出失败按原错误结果结束，服务保留原地址；无进展也返回 unresolved/committed=false。显式报告、证据、OBJ 与格式转换仍走既有完整产物路径。GUI 不提供 App basic 模式；此前最小交付改动未改变GUI，本轮共享修复核心的2.5移植同时接入GUI。普通切片和分盘不经过此入口。

Slicer 仅 basic 且重建关闭时使用这个两阶段小结果；检查零上传，高级最多一次最终上传。主服务终态当轮完成，STL 修复不再调用同步 ModelLoad 取得尺寸/预览，保留已有/default 展示信息。取消和持久化保护、App 原状态字段和部分成功保留继续使用。实测及具体 App/GUI 交接见[App 提速记录](../validation/2026-10-30-app-repair-latency.md)。配套部署需先更新引擎再更新 Slicer；旧引擎缺小结果契约时应报清晰错误并保留原件，不将旧临时文件自动当修复结果。

共享 `repair_model` 对每个选中 volume 先判断是否需要修复，需要时调用一次新核心，然后按 basic/full 检查实际候选；保留原有 GUI 检测/修复 worker、绘色验证和取消/回滚语义。没有外层拆分或候选重试，Mesh 重建仍独立；不跨任务缓存结果。

原生 GUI 没有 App basic 请求模式，默认完整检查不变；普通切片/分盘不接受该 CLI 参数，不增加对应计算。检测内部按源顶点编号复用本次精确坐标规范化结果，保留首次出现顺序、精确坐标合并及输出身份。新版 basic 报告需配套更新引擎和 Slicer，避免旧 Slicer 将有意未请求的深检误判为缺失。主服务继续传已有 `inspectionMode=basic`；App 不加新字段或状态。性能、回归和待 GUI 手测边界见[本地验证记录](../validation/2026-10-30-app-basic-repair.md)。

2026-10-30 追加实现提速：阶段报告的精确坐标/共享边索引、比较网格准备中的精确坐标/重复面索引改用哈希表，编号仍按输入首次出现顺序分配，不迭代哈希表生成结果。精确相等（含正负零）、共线/重复清理、组件定义及采样顺序不变。产物回读先逐面精确比较；顺序不一致才使用原有排序比较，不用容差放过改坐标、丢面或改朝向。比较网格准备也由显式重建共用，需覆盖其原生及真实 MeshLib 回归；普通切片/分盘不调用这些验收辅助函数，GUI 重建仅共享同样的等价索引实现，没有新增选项或采用规则。

### 业务分阶段交付报告（CLI 显式开启）

`--model-stage-report` 只适用于 `--check-model`（可组合高级修复/证据）和独立 `--reconstruct-model`。可选 `--model-reference ORIGINAL.stl` 固定所有阶段比较基准，缺省为当前输入。新 `ModelStageReport` 复用有界无修复 STL 解析和现有采样距离，输出目录固定 `model-stage.json`；协议 `orca_model_stage_v1` 包含阶段、输入/基准/产物 SHA256、相对文件路径、回读校验、七类检查、双向采样/包围盒变化、完整连通部件数和重建建议。输入/基准只读，产物必须在输出目录内且不是输入；已有报告不覆盖。

报告只在单次流程正常完成后发布，回读物理三角面须与实际检查网格一致，并再次核对输入/基准/产物哈希。原子无覆盖发布不表示整个进程已经成功：消费者仍须同时要求退出码0、报告协议/身份匹配和实际文件哈希，失败调用不捡目录残留文件。高级阶段可保留部分修复，不套用重建完整通过规则；重建复用已完成的独立检查，不重复全量相交检查。

显式报告模式的 prepared/result 检测和截面证据直接读取实际 STL 原始浮点坐标；不使用 Model 导入居中再平移后可能发生微小舍入的视图。阶段报告专用有界读取仅合并精确重合顶点，不删除、调序或翻转三角面，不合并相邻但不同的浮点坐标；文件哈希仍对应原始字节。这样 STL 每面三个重复角点不会把截面预检的 300 万顶点预算误缩成 100 万面上限，原面数、顶点与截面工作预算不放大。修复算法仍使用原有 Model 路径，严格三角面一致性不放宽；普通未启用报告的检查、独立重建默认读取与 GUI 路径不变。非整数坐标方块/补面回归防止误拒合法导出，真实70de初次失败和修正复测见[本轮验证](../validation/2026-10-17-model-repair-staged-gui.md)。

距离比较允许两侧只读排除退化/重复面，并记录数量；原始包围盒与部件计数仍包含这些面。部件按精确坐标焊接后的共享边连通定义统计，点接触不合并；不等于设计零件或部件对应。采样不是最大误差证明。Orca 不做业务阈值选用，也不编排下一阶段；PDS 采用唯一修复流程、固定实际参数并持久兜底，不按业务版本分流，见[业务接入方案](../../../doc/model-repair-business-integration-design.md)。

显式阶段报告增加 `change.hole_fill`：仅 advanced 且最终网格完整通过时核验局部补洞。原面按物理坐标逐一精确保留；新增面须为连接原始开放边界的独立圆盘，且各自不越过该边界包围盒。原面变化、额外封闭壳、跨孔连接、异常外伸均不能获得证明；无法证明就保留原偏差采用规则，不修改修复算法或补造成功。三角面重排/翻面不影响几何保留判定，方向正确性仍由完整网格检查负责。

阶段比较发现原件含精确零面积面时，复用现有 CGAL `collinear` 清理后的比较网格，增加 `degenerate_cleanup_preserves_surface`：排序面索引核对所有非退化物理三角面精确一致，候选本身不得含退化/重复面。不采用面积容差，不把近共线面或有厚度薄实体当废面。仅完整复检通过的 check/advanced 可据此豁免退化尾巴引起的原始包围盒/连通数差异，双向距离仍受原阈值约束。MeshLib 重建和非零面积孤立面删除不适用；普通模型不新增该排序，普通无报告路径不调用。辅助索引总计每对面8字节，复用已有几何/空间索引，不另复制网格或保存区域。

2026-10-28 真实样本修正：仅完整通过的 check/advanced 且原始连通数变化时，按每个坐标四舍五入至 1e-6 mm 后逐三角面一一匹配，输出 `numerical_cleanup_preserves_surface`。允许导入焊接浮点裂缝导致的计数变化；面数、面重数和位置仍须一致，排序忽略角点顺序，方向正确性由完整检查负责。原始连通数照实报告，PDS 只豁免此计数差异，不豁免距离/包围盒、不适用于 MeshLib。增加两侧面索引共约8字节/对面，普通无报告路径不调用。

阶段报告的有界 STL 读取允许二进制颜色头/属性字节，只读取几何，与普通 STL 检查入口一致；原文件及 SHA256 不改写，不承诺修复导出保留颜色。独立 `--reconstruct-model` 仍使用原严格读取并拒绝直接彩色输入。报告新增实际候选的 `geometry.max_extent_mm`，PDS 在一次 MeshLib 调用前选择 `max(配置体素, min(偏差预算, 最长边/1024))`；默认小模型仍为0.0803mm，不提高原0.25mm验收阈值。1024仅是服务的分辨率启发式，既非内存上界也非误差保证；引擎仍按显式参数执行、保留资源限制和最终检查，不重试调参。15份真实原件结果及限制见上述进行中记录。


阶段只读几何读取也允许 ASCII 文件标准 NaN/Inf 法向字面量，因为法向不参与三角面几何，行为与二进制 STL 忽略存储法向一致。顶点坐标仍必须有限，语法/token/文件/面数上限不变；原文件字节和 SHA256 保留。独立重建的严格读取与 GUI/普通切片导入未变。真实大文件验证说明入口兼容不等于修复成功：81363可以继续检查，但重建仍超资源预算；73342检查通过，详见进行中记录。

重建采用补充证据 `change.material_union` 仅在显式 reconstruction 报告、候选七项完整通过且原始部件数减少时计算。原件有效面≤5万、壳数2–16，逐壳要求闭合、流形、朝外正体积且自身无交叉，复用 CGAL 点内外判断；只将互有内部样本的原始壳归为可合并组。原三角面7点（3顶点、3边中点、重心）逐个比较，位于另一相交原始实体内部的样本不计外表面损失。反向平整接缝允许1e-5mm数值误差，邻域全部面必须共面且方向相反；孔边/折角、独立或仅接触构件不豁免。并非以“位于候选内部”判定有效。内腔朝内壳、开放/自身相交源、超预算或无法证明时沿用原规则。

报告保留原始双向距离/bbox/计数，另给外表面采样距离、内外样本量和预期合并组数。PDS只在摘要有效、容差不大于本任务阈值且实际计数吻合时，用外表面采样距离替代forward验收；reverse、bbox、文件身份和完整检查继续保留。没有修改触发、修复算法或0.25mm默认预算。额外空间树/采样记录仅报告过程存在，最多35万采样记录约8.4MB，另有源壳/候选树开销；不能声称总开销只有索引或零性能成本。普通切片/分盘、未请求报告的重建及GUI不调用。它仍是采样验证，不是连续最大偏差或打印质量证明。真实底板误拒修正、反例及限制见[进行中记录](../validation/2026-10-28-local-repair-adoption.md)。

源面只存排序索引/位集；补面边与局部拓扑信息有10万新增面预算，在进程内释放，仅输出状态、方法和面/区域/边数量。不是服务端区域坐标或数据库新表。PDS 对有证明且完整通过的高级补洞只豁免 candidate→source 的阈值；原表面距离、包围盒、部件数量及身份约束继续生效。MeshLib 重建与普通切片/分盘不使用此豁免，不扩大自动重建条件。实际兔子缺口、误改反例、费用与剩余异常薄片见[局部修复采用记录](../validation/2026-10-28-local-repair-adoption.md)。

默认不传报告参数时不加载额外基准、不比较、不输出 sidecar；v4 六字段及普通修复路由不变。独立重建现统一为 MeshLib，普通切片不自动重建。原生 GUI 无业务阶段报告开关。契约回归为 `scripts/test_cli_model_stage_report.py`，当前结果见[升级记录](../validation/2026-10-31-cgal-621-upgrade.md)。

`test_model_reconstruction.cpp` 的 `[ModelStageReport]` 覆盖二进制/ASCII 的文件哈希、每面坐标/角点顺序、相邻浮点数、重复/反向/退化面的保留；其中 `[slow]` 百万面夹具仅验证有界读取至单层截面预算链，对照旧未共享表示的 `input_limit`，不代表百万面完整高级修复或重建通过。新增测试当前运行状态由本轮统一构建/验证记录给出。

### MeshLib 重建后端（GUI/CLI）

独立重建保留 `--reconstruct-model`，GUI/CLI 唯一引擎为 MeshLib 3.1.3.429。CLI 显式给出 `--reconstruction-voxel-mm`，兼容服务端的 `--reconstruction-engine meshlib`；GUI 显示可编辑的 0.1 mm 初始值。体素须为有限正数且能表示为正 float；不自动粗化或回退，旧 Alpha 引擎和参数明确拒绝。SDK-OFF 构建提示不可用；普通检测/高级修复/切片不自动调用 SDK。

Orca CLI → 当前进程后台线程 → 内部 C++20 静态适配库的单次 SDK marching-cubes提取/预留容量串行拓扑与四区域及全网格交界受约束简化 → CGAL 复检/比较/回变换/凸包 → 独立目录的 STL 与报告。适配接口只传普通数组/标量/报告字符串，SDK类型不泄漏到Orca。SDK输入由 `MeshBuilder::addTriangles` 串行建立：每面三个独立顶点，坐标/绕序/面数保持，不经内存STL编码解码和再次焊接。Thingi10K 100727及6面抽象顶点扇揭示旧SDK装载可能跳面；独立三角面仅改变私有SDK表示，不改变源模型拓扑/属性。仍记录实际面数、跳面数并拒绝漏面，`input_mode=independent_triangles`，旧复制顶点计数为0。没有中间文件、IPC或装载telemetry；内存可能随独立顶点增加，原准入和整个进程协作预算继续适用。MR网格/临时数组先离开作用域，再进行独立复检；库内部缓存可能驻留。最终STL回读逐三角形精确比较，不能以SDK成功替代网格验收。

重建使用去除摆放平移的旋转/缩放毫米坐标，避免 float 输入随打印床位置丢失细边；原体积/实例变换保持，输出局部网格及撤销/恢复旋转缩放后的毫米网格均须完整复检，往返误差不得超过1e-4mm。摆放平移仍保存在原double变换中，不额外烘焙到float校验副本，以免有效细边仅因床面位置量化而被误拒；`coordinate_validation.includes_placement_translation=false`明确此检查范围。这不是已验证任意摆放下的切片或导出，另行导出的实际float产物仍按对应出口检查。`reconstruction_coordinates` 记录未叠加的平移向量，比较指标使用这一共同毫米坐标系；placement 最小 Z/抬升提示换回打印床坐标。简化保留四个顶点坐标互异的最小四面体闭壳；若顶点坐标精确重合、壳体已塌陷，则允许已有 SDK 简化清理，不引入按体积/尺寸删除小件。折叠前检查新面之间及新面与固定邻面之间的共面覆盖和非共面相交；另对5顶点完整闭壳缩成四面体保持有向体积符号/非零，避免小内腔翻转。只阻止不安全折叠，不按模型ID、大小删壳或事后反向；不是全局防相交算法，完整CGAL结果检查保持。完整模型检查默认组件预算统一为256（原128），直接检测、重建验收与导出后复检共用；超过仍明确未完成并拒绝交付，不能跳过包含关系或方向判断来批准候选。

复用重建独占槽、私有输入及选项快照。`InProcessReconstructionControl` 由调用线程每20ms检查截止时间与取消，不采样运行内存；SDK回调只读原子停止状态，不调用GUI/外部回调。先做有溢出/体素网格范围检查的启发式准入估算：包括输入/候选/表面工作量、SDK逐层保留的全网格invalid/sign位集，以及至少两层XY距离块和共享层；避免大包围盒/较细体素仅按表面积估算而漏掉体积相关开销。位集按两份预留，部分空层可能实际更小；这是预留估算，不是测量值或峰值上界。SDK 启动前只读取一次本进程内存，未知时准入拒绝；通过后不再因实际内存增长中断，也不采样运行峰值。失败请求不自动粗化重试。SDK取消、CGAL/凸包阶段检查共享预算，不重置时钟；不可中断阶段可能延迟取消。任何回调异常先取消并join，不detach、不在主进程使用WorkerGuard/RLIMIT/kill。同进程无法隔离SDK崩溃。旧 Alpha Wrap 及其进程监督已删除，不再使用嵌套 sidecar 累计 RSS 选项。

macOS 使用 `TASK_VM_INFO.phys_footprint` 计量 dirty/compressed 等实际负担，不把可回收 clean 页计入，也不因页面压缩而低估；Windows/Linux 保持原有 working set/RSS。共享准入公式不变，不清空分配器、不重试。Mac GUI 在 RAM≥8 GiB时将自动整应用预算下限设为2 GiB，为编辑器和图形内存留出空间，仍不超过RAM四分之一；CLI、低内存Mac及Win/Linux默认预算不变。同一有效预算下仍共用相同拒绝规则。报告 `budget_mode=preflight_memory_cooperative_timeout`，`memory_at_admission_bytes` 是启动前一次测量，`memory_metric` 明示 `physical_footprint/working_set/resident_set`。不再输出 `observed_peak_memory_bytes`，不把初始占用当峰值。GUI/CLI 共用启动前估算和计时/取消控制，普通切片不调用这些重建控制。重复调用诊断与 GUI 验证进度见[升级记录](../validation/2026-10-31-cgal-621-upgrade.md)。

默认时钟回调直接使用 `std::chrono::steady_clock::now()`，避免 MSVC 14.44 在构造函数默认参数的 lambda 中无法解析类内 `Clock` 别名；时钟类型、注入接口及超时规则不变。该头文件在关闭 MeshLib 时仍参与主程序构建，验证范围见 [Windows 编译修复记录](../validation/2026-10-24-msvc-reconstruction-clock.md)。

MeshLib报告保留 `model_reconstruction_v1`，增加 backend/sdk_version、输入/候选SHA256、`engine.sdk`原报告、输入缺陷、独立输出复检和分阶段耗时；`execution`记录同进程PID、非硬超时/无崩溃隔离，`admission`及`resource_limits`记录估算、预算模式、内存计量口径和观测峰值。SDK身份哈希不是原生代码沙箱。双向距离复用共享的有界采样函数，只作偏差告警，不是最大误差证明。候选通过仍需确认间隙、薄壁和独立部件，`shape_confirmation=not_confirmed`、`print_ready=false`、`applied=false`。不按“只留最大部件”或样本专用阈值删除碎片，不硬编码7部件；Q对照79,400面/7部件包含额外删壳，不是无删除后端必达值。无效/取消/超时结果不导出成功STL，原件保留。

同一个Orca构建管理适配层，不单独发布它。源码不含 SDK；macOS 构建脚本为用户已配置的 SDK 制作本地 arm64 / 14.0+ 包，副本重定位和签名后才编译其身份哈希，运行期校验不弱化。外部商业发布与公证不在本轮范围。默认OFF不依赖SDK；ON配置覆盖macOS14+/arm64、Windows MSVC x64及Linux x64/arm64，后两者仍为待原生验证的实验适配，须满足静态宿主依赖及对应ABI限制。实际MRMesh/MRVoxels内容哈希校验允许路径迁移，Windows用宽字符模块定位并输出UTF-8路径；缺库仍可在系统加载阶段阻止程序启动，不保证JSON。不把配置级测试当跨平台运行通过。构建方式见[内部适配层说明](../../../src/meshlib/README.md)和[构建模块](build.md)；实际结果见[执行记录](../validation/2026-10-04-smart-print-engine.md)。

2026-10-19 Linux ON 补齐静态依赖链路参数传播、静态ZLIB选择和包内依赖加载，业务边界不变。完整包进一步审计发现TBB头定义抢占，已补仅Linux ON的局部符号隐藏；修正版重链后，隐藏SDK、原字节解包并搬迁的真实程序通过42项MeshLib／34项阶段报告／10项切片分析及AppRun重建，实际绑定不再由SDK使用主程序TBB定义，普通切片G-code与修前一致。固定Ubuntu24 x64 SDK与MR原字节身份用于测试包，必要的第三方副本可重定位。本机amd64仿真无法直接启动原AppImage外壳，原生Linux入口、目标服务器及GUI手测仍待验；不能把包内程序通过写成全平台或GUI通过。当时 GUI 没有 MeshLib 入口（本轮已统一接入），同一 ON 应用启动会加载这些动态库，边界及证据见[Linux验证与交接](../validation/2026-10-19-linux-github-packaging-review.md)。

### 既有检测与修复路径

GUI 修复入口经 FixModelByCgal 调用模型修复核心。repair_model 创建隔离的 staging 模型，选择 MODEL_PART 体积；修复前检查、网格修复、属性校验成功后才提交。repair_staged_model 供已隔离的调用者使用，失败结果不可直接写回原模型。

### 检测／修复结果的只读证据

`ModelRepairEvidence` 不构建自动流水线。默认 `--check-model` v4 原六字段与退出码不变，仅显式 `--repair-evidence` 时附加 `boundary`（当前 `schema_version=2`），按 `inspection`、`repair`、`proper_crossings`、`sections`、`reconstruction` 表达观察与能力边界。GUI 没有新菜单或自动判断，普通导入、原高级修复、手动重建及模型特征检测不因此增加预检；后续是否调用其他修复由后端或用户决定。

`ModelCheckWorkflow` 仅对显式“检测＋高级修复＋证据”验收整个流程是否完成：正常高级无进展保留unresolved，完成最终产物检测/有效预检后正常返回，不再仅因无修改而抛旧异常。显式转换不能被提前返回跳过；预检对最终保留网格只运行一次。最终健康可免预检，残缺结果须严格通过boundary的完整性/准入判断；partial或unresolved遇预检异常、超限或缺证据都保留产物并报执行未完成。旧调用无进展仍抛原异常、无新增扫描。该规则不要求几何阻断的check_complete强制为true，不清零缺陷、不修改算法、不调度重建。

`inspection` 区分未执行、通过、已知缺陷和不完整，保留已观测缺陷、计数是否完整、未完成检查与结构检查阻碍。检测截断但已有阳性证据时不丢掉已知问题，也不将未知部分当作零；完整七项与部件/壳体结构分析不能混为一项。`repair` 记录原修复报告的实际执行、变更、未解决和失败状态；引擎自身验收不冒充修复后完整检测。

检测面数/顶点预算通过 `ModelInspectionLimitError` 标识，组合工作流记录 `resource_limit`；该类型保留旧 `runtime_error` 继承与消息，不改变门槛或退出码。其他异常按明确执行阶段分类，不解析英文报错猜原因。旧高级核心已吞并为失败报告的异常仍是 `repair_failed`，不能把它进一步伪称为确定的内存不足或几何无进展。

证据未完成保留 `repair_evidence_incomplete` 包装及既有数值码；投影追加 `failure_stage/failure_cause`，从失败子阶段保留截面超限/取消/输入原因、已确认检测预算和局部分类预算，`failure_category` 不再将这些资源保护一律归为 execution。只认明确结构化原因；未知/不适用项仍按 execution，已完成观察的历史 reason 或后续摘要不覆盖早期IO等失败。截面、检测、分类不完整仍 blocked，不据资源失败推动重建。

只有显式“检测＋高级修复＋repair-evidence”且修复正常结束、当前保留网格仍有完整缺陷证据并通过既有重建准入、尚无直接几何依据，才执行 `inspect_model_section_evidence`。未改变的网格复用已有检测；有改变时检查实际导出回读网格并将该副本复用于预检。默认参考 Z 中间平面间距不超过0.2mm、最多2000面，保留30秒协作预算、300万输入面/顶点与1000万潜在三角面-层位相交保护。超限不降采样冒充完整；单次旧调用不保证硬中断。普通旧调用不做额外扫描，健康/失败/未知分支也不跑预检。

直接几何依据复用既有 CGAL 相交对，不新增全对搜索：组合流程开启 `ModelInspectionOptions::classify_proper_crossings`，以 EPECK 的非零交段及下述严格跨面/单侧共面邻接证明确认表面穿透。首个阳性可以结束存在性分类；阴性须完成声明范围内的分类，不能只看 detail_limit 的前200个。原搜索截断或摘要不一致均不能推荐；原七项计数、原 face ID 和副本身份保持。`elapsed_ms` 仅分类开销，不含原搜索。正常旧入口默认不开启，原生 GUI 高级修复和手动重建不因此加扫描。

`ModelRepairEvidencePolicy::allow_boundary_closure` 默认false；CLI只能在上述完整组合显式加 `--repair-evidence-close-boundaries 1`，表示后台确认输入应为闭合实体且允许封口，不表示当前操作会封口。维护台证据模式提供默认关闭的对应验证复选框；开放薄片不能借此自动加厚，格式/面数/对象数不能代替设计约定。历史 schema1 只读兼容，不为旧报告补造穿透分类或封口授权。

同一轮 Z 切层同时取得原始闭圈/开放链和经普通 `slice_mesh_ex` 同规则整理的 ExPolygons；不重复切层、不增加全量二维自交检查、不生成墙/填充/支撑/G-code。有效区域统计、全空区域、非退化闭圈被抵消及最多16个位置样本补充旧开链/补缝数据；绝对闭圈面积和包含洞及重叠，不能当预期实体面积或丢失比例。CLI 无工艺上下文，明确 reference_z_midplanes/printer_layer_plan=false；共享接口可接受调用方完整层位及有效参数，坐标按变换后的毫米解释，身份/完整计划由调用方负责。异常/取消/超限不改变旧返回或产物；内部 elapsed_ms 与包含网格准备的 workflow_elapsed_ms 分别记录。规模保护不是硬 RSS 限制；区域在全 Z 生成后汇总释放，不能宣称恒定内存或30秒硬截止。

`evidence_present` 统一要求高级正常结束、完整已知缺陷和重建准入 eligible，依次接受 `proper_crossing_after_repair`、明确封口策略下的 `open_boundaries_under_closed_solid_policy`、原 `no_effective_regions`。前两者命中时截面状态为正常 `not_run/reconstruction_evidence_already_present`，不重复预检；第三者仍要求完整 Z 计划全无有效区域且存在非退化闭圈、没有能主动删区的参数干扰。开链、自交总数、单个空层、非流形数量或面积跳变不独立触发。其余 undetermined，失败/取消/未知 blocked；applicability 独立准入，necessity=not_established、automatic_adoption=false，不能把质量策略建议说成原模型必定切片失败或候选必定保真。not_needed 仅表示当前完整网格检查通过。

穿透分类仅在显式证据组合启用，默认 `classify_proper_crossings=false` 不新增工作。原双三角片严格跨面快速路径优先；未命中时允许单侧共面双邻面补证：另一侧原片必须严格跨面，精确非零交段整体落在支持边，支持边全网格恰两非退化邻面，邻面共面且第三点异侧。只复用已发现的交对，不新增全对搜索；最多4096个候选、300万面的一次局部邻接收集，每边最多保存3个face ID即可拒绝多面共边。健康无交对或快速路径命中不扫描邻接；预算不足明确 incomplete。曲面/不共面邻面、双侧补证、共享多面边不证明穿透，避免将两实体边接触重组为交叉曲面。

`proper_crossings` 自身schema2保留原pairs计数，增加范围/分类完成/预算摘要和原pair的2面或3面支持见证；消费者检查kind/source、支持面互异与锚点、邻接实际扫描完成。原无版本strict摘要兼容，但不能把新版patch元数据删一部分伪装legacy。负结果仅表示声明范围未证明穿透，不是全几何或实体重叠保证；原完整搜索要求不放宽，四面双patch即使ID合法也不能形成建议。

普通高级修复和独立重建 CLI 也仅在 --repair-evidence 时投影已有结果，不增加检测/预检。重建投影保留 shape_structure_guaranteed=false、printability=not_assessed；共享候选核心/GUI 不无条件改变报告，不改变原偏差告警、风险确认、人工采用和撤销语义。

2.5核心日志记录焊接顶点、删面、补洞、翻转/删除壳体和检查的相交面对数；相交计数不是成功消除数量。不再输出旧候选检查点/距离门槛日志。阶段报告及独立检测继续以实际保留结果为准。

本次移植固定 `v2.5.0-beta` 的 `345efec64c7b95a05ce5cf96df0dde66a158835c`，本分支升级为 CGAL 6.2.1，适配头/API名称；新文件单独启用CGAL的TBB宏，不改变已有布尔编译宏。上游的局部自交5%面数、0.1%体积变化限制不等于整模保形证明。官方路径中反向重合孔壁可能被清除后封口（frame已实际复现）；本地按下节保留物理孔壁并验证删除界面，仍不能从网格全项通过推导任意孔洞/结构完整。

独立重建由用户明确发起：验证适用性与源身份，复制选中对象，按 `instance × volume` 转到毫米空间，交现有 MeshLib 适配层单次重建。候选及逆变换后的局部/重新变换的物理浮点网格均须通过闭合、流形、方向、体积、自交及共享完整检查。合法把手、分离实体及正确朝向内腔允许存在；这些检查仍不能证明设计结构保留。原件保留，GUI 确认后用既有提交/Undo 机制采用，CLI 只保存新产物。

Alpha Wrap 算法、预封口、自动粗化、专用子进程和通信协议已删除。只被预封口使用的 `close_mesh_holes` 包装已移除；高级修复内部的 `fill_holes` 和环形补洞实现保留。



候选凸包、坐标验收和缓存准备在同进程后台任务内完成，主线程只安装候选并清除旧体积投影/实例轮廓缓存。调用方轮询取消并等待任务结束；不 detach，不强制结束主进程。

协作预算从准入前开始，覆盖输入检测、SDK、候选/坐标验收和凸包；初始 STL 读取/私有副本准备及最终 CLI 导出/长度及面数校验/哈希不在此预算内。不支持取消的 SDK/CGAL 阶段可能延迟返回，不声称整个操作具有硬截止时间或崩溃隔离。

## 配置与约束

输入分流复用已有检查：边界、非流形边、方向、重复和退化项均完成且为 0 时设置 `close_holes=false`，交 SDK Auto 选择；其他情况显式使用 HoleWindingNumber 封口。GUI/CLI 共用判断。旧版固定绕数和分块计算的历史结果不代表当前原生策略。

是否需要高级修复、是否允许部分结果、是否允许清除绘制与能否保色是独立政策。GUI／CLI 的默认策略必须分别查看调用处；共享核心不能被理解为允许丢弃材质。外层拆分/小件删除已移除，正常导入仍使用原ADMesh基础修复，不自动升级到CGAL或重建。

高级修复的2.5核心按现有拓扑进行一次处理，修后按请求检测范围验收；没有旧polygon-soup多候选/全局距离门槛。部分结果不能新增精确重复/退化面；严格调用仍要求完整通过。显式阶段报告和重建的距离/外形比较独立保留，不用检测项全零代替实际孔道和结构验证。

重建首版限一个普通 `MODEL_PART` 和一个实例；阻断附加体积／负体积／修改器、面级颜色与支撑／接缝／绒毛绘制、变层高、手工裙边点、SLA 点位／排液孔、切割关联及可编辑文字／浮雕／纹理。只读拒绝，不清除属性后再继续。健康模型允许用户手动尝试；单个网格内的开放边界、非流形边、自交、方向冲突、多壳／嵌套壳和贯通孔允许进入重建，不与多个 ModelVolume 混淆。孤立非退化面可生成有厚度的壳，但不保证厚度可打印；全退化、越界索引、非有限坐标仍拒绝。清理计数写入报告，仅由已保留三角形计算包围盒，不让废弃顶点影响度量。

偏差告警阈值默认 0.25 mm，CLI 旧参数名 `--reconstruction-max-deviation` 保留，含义为告警而非否决。共享输入上限 300 万面、输出 100 万面，独立 STL 最多 256 MiB。体素采用调用方明确输入值，不为通过验收自动减面、粗化或重试。

当前原生重建及按需局部修补见本文开头。旧版 beta=3、关闭预细分、自定义分块采样与四区域简化已删除；SDK 默认预细分/绕数与内建简化恢复，角度优化迭代为 1。失败时保留候选检查原因及原件，不改普通切片。当前 Mac CLI 和 BODY/dragon GUI 验证、已知开放穹顶拒收和独立退出观察见[重建对照记录](../validation/2026-11-05-mac-rebuild-comparison.md)。

`model_reconstruction_limits` 按输入面数选择默认预算：不超过 20 万面为 120 秒/1024 MiB，20 万至 100 万面为 180 秒/2048 MiB，以上为 300 秒/4096 MiB；自动内存取物理 RAM 四分之一上限，至少 128 MiB，未知 RAM 回退 1024 MiB。这些预算沿用现有设置，不代表当前原生 SDK 的性能上界。Mac GUI 在机器内存至少 8 GiB 时将自动预算下限提高到 2048 MiB，CLI 仍按调用参数或共享默认值运行。`ModelReconstructionOptions.limits` 零值表示自动，正值保留调用方选择。启动前一次读取整个 Orca 的进程内存（macOS footprint、Windows working set、Linux RSS）并加到估算，不是 SDK 增量。该内存值只作准入门槛，运行中不监测。GUI 显示生效估算门槛，报告保留实际配置，不自动探测容器额度。

双向距离为采样估计，不能表述为最大误差保证；超过阈值只告警。缺陷优先重建不以输入代数体积／内部见证点证明结构保持，`interior_check_status=not_preserved`、`reference_interior_check_complete=false`；原有孔、空腔和薄壁可能被填充、合并或加厚，GUI 必须提示并确认。独立 `model_reconstruction_v1` 区分 `candidate_ready`、几何检测、人工确认、采用与试切片；首版 `trial_slice=not_run`、`print_ready=false`，GUI 可明确采用为待试切片候选。网格七项通过不意味着无悬空或能生成首层路径；外部诊断试切片结果单独记录，不伪装为自动流程已执行。check-model v4 原字段和退出码保留，仅显式 --repair-evidence 时附加上述 boundary；旧普通 repair JSON 和高级修复策略不变。



CLI可用`--reconstruction-memory-mb`显式传128–4096的整数MiB，复用`options.limits.memory_limit_mb`并保持调用者预算优先，不再次按物理RAM缩小；不传则默认行为不变。此为服务调用配置，不是新修复策略；没有容器cgroup/Job自动探测，应用外多个作业的总资源由调用方管理。GUI无新增资源输入框，两端核心处理同一预算的规则相同。

## 失败与取消

GUI接入新核心各阶段的原子取消信号，返回前join并回滚整个事务；CGAL单次内部调用和完整检测不保证即时可中断。坏面计数比较、表面重排比较和绘色覆盖复用同一只读验证worker，Model/ID修改仍在主线程。单体积执行异常仍可导致整个事务回退。检查函数抛错不能转换成“需要修复”继续更重操作。成功写文件也不证明修复后的网格正确。

高级修复和 MeshLib 重建均采用协作取消，各自保留原件/事务。重建停止后必须等待后台线程返回再退出；不自动重启或重试。不支持中断的 SDK/CGAL 阶段可能延迟取消，同进程原生库崩溃无法由该机制隔离。

2026-10-30 的2.5核心采用规则：闭合候选仍可能有相交等缺陷，full/GUI 必须保留 partially_repaired 状态。partial 候选若新增精确重复面或退化面则拒绝并保留原件；只重排面序不计修复。纯平面无法形成实体时为普通几何拒绝，不再把该情况等同于执行异常；非法数据、worker异常、取消及严格绘色失败仍回滚。旧 split_volumes/created_parts/removed_parts/basic_removed_faces 响应字段为兼容零值。

内部焊接容差仍来自上游算法，但计算前排除精确共线面和未引用点，防止远离实体的无效数据放大阈值；不删极窄有效面。有效空腔、开口管环形封口、小件和薄壁有回归。续接修正已保留frame的反向重复孔壁；clubbot仍与官方安装包的残留不同；bracket补洞后的重复内部封盖已通过精确内部面证明清除，完整网格检查及孔道/绘色回归必须同时通过；详见[2.5移植实测与GUI交接](../validation/2026-10-30-thingi-repair-242-comparison.md)。网格通过不代表保形或打印验证通过。

### 各修复方式的统一策略（2026-10-30续接）

| 入口 | 当前处理 | 采用与边界 |
| --- | --- | --- |
| 普通导入基础修复 | 原ADMesh；与固定2.5.0 Beta算法一致，只多本地统计 | 原默认开关及切片/分盘路径保持 |
| GUI/CLI高级修复、App basic高级 | 一次共享MeshRepair核心 | full/GUI完整检测、basic明确范围；允许部分收益但不误报全修，新增坏面候选保留原件 |
| 严格CGAL兼容/切割修复调用 | 同一核心 | 仍要求完整通过，不采用partial |

| GUI/CLI 显式 MeshLib 重建 | 固定体素的单次 SDK 调用 | 完整独立验收与协作取消，保留源模型；不粗化、回退或自动采用 |

共享输入去重只保留一份物理面，包括反向重复孔壁；原先提前删除双面内部界面的路径也延后到可证明阶段。补洞和原有扁壳清理之后，仅对需要修复的壳复用精确重合面清理，提前提取的健康闭壳不参与合并。候选必须闭合、流形、无交叉；要完整删除的物理面，其开放内部必须位于候选实体内，与候选外表面的精确相交只能落在该面的边上。沿用旧内部隔板证明的2048面/20000接触预算，不能证明则保留未清理候选，外层继续拒绝新增坏面。双面孔壁、孔内薄片及跨孔薄片、健康闭壳、相邻实体、bracket均有反例/正例；不是按重心或三面边数单独判定，也没有重新运行整套修复。

原本已闭合的壳（包括汤转换后不需补洞的壳）只按精确共面排除零厚度面，不按全模型包围盒比例删除真实薄实体；补洞和自交重网格产生的残片仍沿用上游体积/面积阈值。区分两者避免修好一处开口却丢失另一薄件，也保留radio补洞残片的清理能力。

本次 CGAL 6.2.1 升级同时移除了 Alpha Wrap 专有代码和测试。基础/高级修复、孔壁保留、双向采样比较及最终网格检查仍使用各自现有实现，不能把重建替换理解为删除 CGAL。

## 修改与验证

见 [Linux 2.3.2 合入主线验证](../validation/2026-12-28-master-linux232.md)。

[Windows 自交检查和打包验证](../validation/2026-12-11-windows-rebuild-launch.md) 涵盖模型输入、运行环境、自动化结果和 GUI 交接。

本轮 README、服务报告兼容与发布分支集成状态见[发布记录](../validation/2026-11-06-release-integration.md)。内存仅启动前估算，运行中保留协作超时和取消；新导出字段要求服务配套兼容，不将引擎打包等同于服务部署。

2026-11-02：MeshLib 绕数系数统一为 3，并扩充密集/旋转穹盖回归。原系数 4 在新增反例中产生微小内腔；不是通过删除闭壳消除，输入体素、阈值、简化与完整检查保持。精度系数不提供严格误差保证，实验对照、Mac 构建与 GUI 状态见[升级记录](../validation/2026-10-31-cgal-621-upgrade.md)。

纹理“修复后导入”现在也直接复用 `repair_mesh`，颜色映射留在 TextureToColor；默认跳过高级修复，基础三角汤兼容步骤保留。当前盘/全部盘高级修复复用 ModelRepair staging/提交语义；没有新增 MeshLib 参数、自交布尔合并或自动重建。原件/失败保护与孔壁修正继续保留，本轮[验证记录](../validation/2026-10-31-cgal-621-upgrade.md)区分新入口测试与历史回归。

CGAL 6.2.1 适配边界环 API、std::variant 和 AABB 类型，保留高级修复策略。Alpha Wrap 及其 visitor、预封口、worker 和测试已删除；GUI/CLI 共用现有 MeshLib。执行结果、已知拒绝及平台/GUI边界见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)。

`test_model_repair_evidence.cpp` 覆盖检测完整性与缺陷投影、未执行/失败/取消的区别、残留截面证据与无法确定重建必要性、只读原件保留及预算边界。`test_mesh_slice_diagnostics.cpp` 的 `[MeshSliceDiagnostics]` 对照普通切层输出，覆盖开放链、补隙、未焊接重合点、水平缺盖、变换/模式与取消。现有 `scripts/test_cli_model_check.py` 扩展 v4 `boundary` 断言，核对旧字段/退出码、只检测不运行断面和显式组合修复的实际证据。测试范围不等于已运行；没有新增自动编排集成或自动采用测试，实际构建、CLI、GUI、跨平台与实机结果分别记录。

改核心需检验健康模型、开边、退化／重复面、空体积、材质与绘制、失败原模型不变。按验证规范选 `[MeshRepair],[ModelRepair],[MeshBoolean],[SavedPainting],[OBJ],[stl]`，无匹配不能计为通过。

现有测试/工具范围：`tests/libslic3r/test_model_repair.cpp`；`tests/libslic3r/test_meshboolean.cpp`；`tests/libslic3r/test_saved_painting.cpp`。测试范围与实际通过记录分开，执行要求见[验证规范](../validation.md)。

移植回归增加 `[MeshRepair]` 官方15项几何用例和 `[Repair250]` 事务/残留/不拆volume/无进展用例，替换已删除的旧尺寸删除、检查点及准备阶段测试契约。保留绘色、异常/取消、源数据保护、切片和分盘回归。来源、六模型对照、构建身份及GUI交接见[2.5对齐记录](../validation/2026-10-30-thingi-repair-242-comparison.md)。

后续环形孔回归覆盖不同网格密度、倾斜、镜像和部分双面导出；实际修复后G-code验收同时暴露并修正了分色中“自动线宽0被当作零宽度”的既有问题（见多材料模块），不改变修复算法或采用规则。该轮274原生/集成、88修复CLI、64普通切片CLI通过；工艺为隔离合成配置，实际机型与GUI仍需验收。

重建专项为 `[MeshReconstruction],[ModelReconstruction],[InProcessReconstruction]`，显式集成为 `[ReconstructionIntegration],[MeshLibInProcessIntegration]`。覆盖完整网格/坐标验收、源身份/事务、协作停止和已知内腔/薄壁，不保留 Alpha 算法或子进程测试。CLI 使用 MeshLib 和阶段报告脚本，GUI 按当前交接另验。

MeshLib 实际集成测试覆盖带内腔方块和 0.1 mm 薄壁，验证体积/壳数/厚度、原件不变及候选状态；只证明这些固定样例。新入口、SDK-OFF 和普通切片对照见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)。

## 分支现状

本分支新增 ModelInspection/ModelCheckWorkflow：检查入口与导出产物复检共享 256 MiB 输入上限及 300 万面/顶点默认，交叉检测另有资源限制。检测不完整不能计为通过。基础清理限精确零面积/同向重复面并保留属性与事务约束；公开业务检测结果由专用投影给出，不把内部历史结构直接输出。普通 STL/OBJ 导出与此流程不同。

## 关联模块

[模型数据与网格属性](model.md)、[模型／工程格式、颜色与缩略图](formats.md)、[应用入口与 CLI](cli.md)、[后台切片、任务和取消](jobs.md)。
