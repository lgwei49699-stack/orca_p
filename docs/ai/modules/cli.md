# 应用入口与 CLI

<!-- module-review
{
  "id": "cli",
  "source_fingerprint": "sha256:54984d1bb8236bb96983c27fa9ef453afb352bddf2caea15794cd9bcd0fc2841",
  "reason": "2026-12-31 显式 --raft-merge-nearby 必须配合 --slice，且仅接受 0 或 1。未传时维持原行为，不改其他开关。"
}
-->

## 擦料塔外框右上角

`--wipe-tower-top-right 178,178` 以每盘局部毫米指定塔脚最右、最后的两条边。塔 Brim、加强筋及料线半宽已包含在内。只支持旋转角 0°。该选项优先于工程和 CLI 的塔身 XY，不自动开启塔。`--ignore-wipe-tower` 优先。未传新选项时沿用原定位方式。自动摆盘和独立切片要使用相同的参数和耗材绑定。

仅导出 3MF 时保存估算的塔身左前角，切片后保存实测反推的左前角。未把新参数写入预设或工程。塔脚越界或落入设备禁区报 `-2`，切片后的模型冲突沿用 `-101`。碰撞检查使用 `Slic3r::Polygon`，显式限定命名空间以避开 Windows GDI 的 `Polygon`。见[Windows 构建记录](../validation/2026-12-28-windows-model-inspection.md)。[用法与验证](../validation/2026-12-20-ep7-wipe-tower.md)

## 分盘时预留独立垫层空间

`--arrange-raft-sharing 0` 让 Orca 按每件 Cura V1 垫层独立占位分盘。省略或传 `1` 时，兼容件可以按共享垫层收紧间距。该开关作用于单盘、多盘、按来源组及按颜色的分盘入口。切片仍读取各对象的最终底座工艺。桌面对应「分盘时允许共享垫层」。 [分盘规则](arrangement.md) · [验证记录](../validation/2026-11-13-compact-raft-support.md)

共享时 `--arrange-spacing 0` 使用各件的支撑预留，正值指定模型净距。兼容件之间无需额外筏层间隔。分盘成功后还需检查切片结果中的实际支撑冲突。 [分盘验证](../validation/2026-12-24-raft-arrange-sharing.md)

`--raft-merge-nearby 1` 对应偏好设置中隐藏的「开发者调试 → 筏层主动合并」。仅当前 CLI 调用生效。显式传入开关时必须搭配 `--slice`，接受空格或等号连接的 `0` 或 `1`。裸开关、空值、`true`、`false` 和其他数值均会报错。省略开关或传 `0` 均关闭。工艺 JSON、3MF 和桌面会话不会启用它。关闭时保留自然相交、共边及基底连接处加宽。开启时，正的 `--raft-smoothing` 允许兼容的相邻基底跨间隙连接，在空间足够时向中间层和顶层延伸。此项不改变摆位。

`--raft-segmented 1` 与 GUI 的「筏层分块」共用切片逻辑。相交的兼容组内有一件启用即可分块。开启主动合并且两个独立组均设置 `--raft-segmented 0` 时，仍可用相同的正 `--raft-smoothing` 值（mm）使相邻基底连成整片。平滑为 0 时保留间隙。两个组均开启分块且可以合并时，按原始基底一起平滑，清理薄边并裁剪到可打印区域，再对连通轮廓分块。分块模式不同的独立组不跨隙合并。各层工艺须兼容，合并区域须可打印。中间层与顶层仅在各自轮廓内沿用实际切缝。 [邻近筏层合并验证](../validation/2026-12-25-raft-nearby-merge.md)

## 多文件模型检查与修复

`--check-model` 可以传多个 STL 或 OBJ，按位置参数顺序独立处理，不合并网格。保留普通单文件 v4 返回格式。以下命令用于与 PDS 相同的 basic 检查和按需高级修复。

```sh
orca-slicer --check-model --model-inspection-mode basic --repair-model cgal \
  --outputdir out a.stl b.stl
```

- 不加 `--repair-model cgal` 时仅做检查。独立完整检查可用 `orca-slicer --check-model --outputdir out a.stl b.stl`。
- 单文件与多文件共用 `result.json` 根字段 `return_code`、`error_string` 及 `model_checks`。按文件位置读取第 i 项，重复路径也各占一项。进程退出码 0 表示交付了报告。基础修复结合 `repair_status`、`repair_committed` 与 `output_file` 判断是否采用产物。
- 多文件逐件写入同一个 `result.json.tmp-*`，完成后重命名为 `result.json`。服务端只在进程异常退出后才从本次新建目录的唯一临时文件提取完整条目。遇到不完整项就停止读取。
- 批量模式拒绝切片变换、`--model-stage-report` 和 `--model-reference`。阶段报告仍要求单个输入。

[本次验证](../validation/2026-12-17-multi-model-repair.md)

## 按来源组分盘

原始 OBJ 已拆出的 STL／OBJ 组件按位置参数顺序传入。每个文件配一个同名的 `--model` 块，并用 `--model-source-group N` 标明来源。组号为正整数，最多 10 个不同来源；首次出现的顺序决定试摆优先级。此编号只参与本次排盘，耗材仍按现有选项和 OBJ／MTL 绑定。

下例沿用服务分盘时忽略擦料塔的设置。将文件名替换为已解析的机型、工艺、耗材和组件路径，在仓库根目录执行。

```sh
mkdir -p out
./build/arm64/src/Release/OrcaSlicer.app/Contents/MacOS/OrcaSlicer \
  --load-settings 'machine.json;process.json' --load-filaments filament.json \
  --arrange 1 --auto-plate 1 --arrange-by-source-group 1 --ignore-wipe-tower \
  --model body.obj --model-source-group 1 \
  --model eyes.obj --model-source-group 1 \
  --model base.stl --model-source-group 2 \
  --export-model-transforms --export-3mf layout.3mf --outputdir out \
  body.obj eyes.obj base.stl
```

`out/result.json` 中的 `model_transforms` 和 `out/layout.3mf` 使用现有输出格式。需要实际切片时在同一条命令加 `--slice 0`。省略 `--ignore-wipe-tower` 时按实际机料和工艺决定每盘的塔占位。

按来源组试摆要求全局多盘自动排布。两个全局开关 `--arrange-by-source-group` 与 `--arrange-by-color` 互斥；前者按空间合组，后者可配合每件的来源号按颜色合组。来源组模式与手动排布组、按颜色拆分、显式单盘、合并为单一对象及整盘重复互斥。 [算法和边界](arrangement.md)

### 按组件的颜色集合分盘

在上述命令中把 `--arrange-by-source-group 1` 换成 `--arrange-by-color 1`，每个 `--model` 块保留来源号。颜色来自实际使用的 OBJ 面材质或显式耗材绑定，STL 也可在自身的块中使用 `--model-color '#FF0000'` 指定排盘色。来源号或颜色集合都不需要写入响应。省略所有来源号时，`--arrange-by-color` 沿用既有主色分盘。 [输入与验证](../validation/2026-11-11-cli-color-source-arrangement.md)


显式重建导出后验证二进制 STL 面数、长度和哈希；重建阶段报告标记 binary_stl_count_and_size，其他阶段维持完整回读。 [本轮验证](../validation/2026-10-31-cgal-621-upgrade.md)

显式重建在读入 STL 后、生成候选前向 stderr 提示超过一亿格的请求。进入资源预估的报告用 `admission.large_grid_warning` 记录该判断。提示允许继续处理，候选与退出码仍由重建结果决定。 [Mac 实测](../validation/2026-10-31-cgal-621-upgrade.md)

2026-11-06：仅显式 `--check-model --repair-model cgal --repair-evidence` 增加 `boundary.reconstruction.admission`，在实际修后产物上判断默认 0.30 mm、2 亿名义格、2048 MiB 的资源准入，并返回 60 秒运行预算；四项均可配置。资源拒绝保留高级结果、既有 assessment 与正常退出语义，不启动重建；其他命令带准入参数拒绝，独立重建原解析不变。阶段报告同步相同对象。GUI 无自动流程，普通切片/分盘不调用。实现、验证及后端交接见[准入交付](../validation/2026-11-06-reconstruction-admission-handoff.md)。

2026-11-06 用户确认简化：`--reconstruction-memory-mb` 保留名称和数值，仅为启动前估算门槛。显式重建运行中不采样/中断内存，仍有超时和取消；报告删除运行峰值，改为启动前占用，完整说明见[交付文档](../validation/2026-11-06-reconstruction-admission-handoff.md)。

## 职责与边界

结果一致性：如果资源准入后阶段报告发布失败，业务投影把 `admission.accepted` 改为 false、reason 改为当前失败原因，保留已经计算的格数和内存估算。不能同时返回流程失败和允许重建；原退出码不变。

本模块负责应用入口与 CLI。归属以[模块清单](../modules.json)的 `cli` 为准。

## 入口与调用

后端实施优先阅读[完整调用交接](../validation/2026-11-06-backend-model-repair-handoff.md)：首检 basic，允许重建的高级阶段 full + evidence，只有显式准入允许才启动独立重建。独立重建不接受 inspection-mode/max-grid-cells；full 阶段报告省略 scope，不能要求其字面值为 full。文档同时区分现有引擎与后端待接入项。

- [OrcaSlicer.cpp](../../../src/OrcaSlicer.cpp)：main → CLI::run；动作、模型加载与导出路由。
- [OrcaSlicer.hpp](../../../src/OrcaSlicer.hpp)：CLI 动作与配置成员的接口边界。

## 核心流程

`--optimize-model-detail-paths`是独立、默认false的CLI运行时开关，显式无值或`1`开启、`0`关闭。开启时才使用薄墙总退化恢复及可变线宽分组/体积修正；未传时保持修正前切片路径。需要一个`--slice`动作，开启时拒绝`--load-slicedata`/`--export-slicedata`，避免缓存缺乏算法模式身份；不修改普通缓存调用。每盘设置Print运行时状态并在开启时记录日志，不保存到参数/预设/工程。GUI按用户要求不接入，仍为默认关闭；分析报告开/关与该选择完全独立。平台要使用候选修正必须显式透传此CLI参数，不能仅部署二进制就宣称启用。

`--slice-analysis-report` 是默认关闭的只读导出选项，仅配合一个 `--slice` 动作及明确 `--outputdir` 使用。完成 G-code 后按盘输出 `plate_N.analysis.json`，不新增 `result.json` 字段、不改变打印参数/客户端通知。现有开关同时传到导出器和GCodeProcessor：未启用时不收集新增运动/流量/层用料统计，也不进行报告几何遍历或JSON导出；原预览、耗材和预计时间解析保留。预检拒绝已有同名报告；报告先写临时文件再无覆盖发布，报告失败返回 `CLI_RESULT_WRITE_ERROR`，保留已生成的 G-code。只有本次进程成功且对应盘报告存在才表示所请求报告完成，不能复用旧报告。输出目录应每任务独立；GUI 没有新控件，不调用报告核心。指标语义、限制和验收见[实施记录](../validation/2026-10-18-slice-analysis.md)。

报告沿用 schema 1，保留逐层计划足迹、底面占用、成本及材料流量/冷却观察，不新增动作或自动选参。本轮新增只读 `gcode.quality_paths`，复用既有moves遍历汇总质量相关角色的正挤出路径、指令速度/风扇和名义宽高；不是恢复已删除的角色运动估计器、加速度或名义流量统计。材料峰值及超配置cap距离使用同一已定型运动块，保留未知和不适用，并对合法float端点舍入仅归一化报告副本。这些不是实机测量，计划足迹也不等于最终打印覆盖；参数不合法或证据缺失不输出质量通过。`test_cli_slice_features.py` 验证同几何两种墙生成器以及稀疏内部/顶面的正常反例；启用/关闭报告仍核对最终指令与有效配置一致，普通调用不生成报告。

报告现在只保留能支持调参的二维覆盖/孔缝/窄宽、床面面积与成本/流量/冷却及质量角色执行证据；停止三维名义连通、源面/体积采样、连续深度、跨层投影及区域/接缝坐标明细，不保留旧模式或新版本开关。最终 JSON 保持紧凑序列化，字段数值不因缩进变化而改变。消费者与范围详见[G-code 报告模块](gcode-preview.md)。本轮未修改CLI动作源码；不改切片、分盘、修复命令或输出失败语义。

现有报告另含每组单个峰值层的 `solid_fill_peak` 来源摘要，区别非桥接顶底、内部实体、桥接和跨类重叠；仅解释已有总未覆盖最大值，不重复计算所有层分类。验证器兼容无摘要旧报告；有摘要时核对真实最大值、层/Z、互斥类别之和和完整性。无新CLI开关或原生GUI入口，默认不生成报告时不调用该分类。

残余质量观察另含无路径岛峰值与最终分区轮廓的交/差、孔交叠峰值的互斥路径来源，以及G-code同段线宽/层高观察。验证器兼容旧报告缺项；新摘要核对真实峰值/分类和，同段宽高核对范围/比例/数量与长度，桥接不套用普通挤出判断。只读报告不自行修改参数或重新切片，普通动作、输出保护和退出语义不变。






业务阶段交付仅显式 `--model-stage-report` 生效，允许在check-model及独立重建入口输出固定 `model-stage.json`；`--model-reference` 指定统一原始STL基准，不能单独使用。其他动作/无动作GUI拒绝这两个显式选项，不默默改变普通切片。旧result.json与reconstruction.json语义不变，默认不增加比较成本；新报告必须与exit0、实际产物hash共同验收。后端选择与失败兜底不放进Orca路由，见[修复模块](model-repair.md)。

阶段报告的原始STL基准／导出回读精确共享重合顶点，避免把每个三角面的三个角点重复计入截面顶点预算；不移动坐标、不删面、不改文件哈希，不改变现有参数、资源上限或退出语义。该共享选项只由阶段读取开启，普通独立重建、GUI与切片导入保持原路径。当前整合已包含 master 的固定位置修复；合并后的阶段、报告开关及固定位置组合回归结果见[实施记录](../validation/2026-10-18-slice-analysis.md)，不以此前单项通过替代整合验收。

2026-10-28 阶段读取允许彩色二进制STL的几何及ASCII非有限法向字面量，仍要求顶点有限，文件身份保持原始字节；直接重建仍使用严格输入限制，未新增CLI参数。阶段报告新增数值裂缝清理的逐面保留证明和候选最长边，业务选择仍由PDS处理。声明注释同步为geometry-only；普通切片、分盘和GUI入口未改。当前44阶段CLI、普通入口冒烟及10-29当前程序报告开关耗时对照见[当前修复记录](../validation/2026-10-28-local-repair-adoption.md)。

独立重建现统一调用 MeshLib。必填 `--reconstruction-voxel-mm`，兼容服务端显式 `--reconstruction-engine meshlib`；风险确认、新输出目录和报告合同保留。旧 Alpha 参数、其他引擎及 worker 参数明确拒绝。SDK-OFF 返回不可用，不回退；普通检测/高级修复/切片不自动重建。

`main()` 进入 `CLI::run()`，解析动作、变换和配置，加载模型后按请求分盘、切片或导出；需要交互界面时转入 GUI 启动。模型导出走 `CLI::export_models()`，工程导出走 `export_project()`，不是同一种输出。无 GUI 的业务依然复用 Model、Print 和文件格式层。

独立 `--reconstruct-model` 在普通参数解析、预设及 GUI 启动前分流到 ModelReconstruction。要求一个无色 STL、新输出目录、体素尺寸和显式风险确认；GUI/CLI 共用候选核心。已删除内部 `--reconstruction-worker` 路由。

`--repair-evidence` 是非动作选项（默认关闭，显式 `0` 关闭），不新增修复命令、菜单或编排。默认 `--check-model` v4 仍为六字段；显式开启才附加自身 `schema_version=2` 的 `boundary`，包含 `proper_crossings` 摘要与 `reconstruction.policy`。普通 `--repair-model cgal` 和独立 `--reconstruct-model` 也只在此选项下投影已有报告，保持各自原有投影，不升级为模型检测证据协议；开启选项却不包含上述检测／修复入口时受控拒绝，不能借此启动 GUI 或改变普通导出。原检测七项计数、修复参数和旧入口退出码不变；后端自行调度，程序不因证据字段执行重建。

仅组合 `--check-model --repair-model cgal --repair-evidence` 采用流程完成语义：正常无进展且最终证据完整有效返回0、空error_string，保留unresolved/needs_repair及缺陷。共享工作流仍执行显式格式转换和最终复检。最终健康可跳过预检；残留缺陷须通过完整性及eligible准入检查，已确认真实穿透或允许封口策略下的残留开放边界可直接形成建议并跳过预检，否则最多执行一次完整有界预检。无确定异常的完整观察可以完成，但任意undetermined/缺证据不能直接算完成。预检异常、超限、未知或未完成仍非零（沿用既有码），部分成果照样保留；不把所有-25改0。原生GUI不走该CLI工作流，行为不变；本地维护台按真实命令及返回值显示“已完成，模型未解决”，不改旧231历史。

只有该显式组合复用当前保留网格的同一轮自交搜索，以精确几何判定区分已证明的表面穿透与共面重叠、点/边接触；不重新进行全量搜索。`evidence_present / proper_crossing_after_repair` 需要完整检查及非零长度交线上的跨面证明：保留原双三角片严格跨面，新增有界单侧共面双邻面补证；禁止两侧都重组邻面、共享多面边直接升级。具体证明与4096候选/300万面预算见共享模块；摘要自身schema2记录支持面和分类完整性，超限不能当阴性或建议。允许封口策略下的残留开边对应 `open_boundaries_under_closed_solid_policy`。这两类明确依据使 `sections.status=not_run`、`reason=reconstruction_evidence_already_present`，不是漏执行。只有未取得明确依据的残留缺陷才追加一次 Z 观察，复用普通区域构造得到有效 `ExPolygons`，不生成墙、填充、支撑或 G-code。健康网格直接复用无交对摘要并跳过截面；只检测和默认旧调用不启用该分类或截面，未知／失败结果不继续升级。

证据流程未完成的既有退出码与 `failure_kind=repair_evidence_incomplete` 不变；`boundary.reconstruction` 新增已知子阶段的 `failure_stage/failure_cause` 并正确派生 `failure_category`。如 `sections/plane_limit` 为 resource，取消为 canceled，未知为 execution；不从英文报错推断，不用后续证据覆盖旧IO失败，不放宽blocked或流程完成语义。无新CLI开关或GUI入口。

原有 `evidence_present / no_effective_regions` 保留为另一条充分依据：完整参考 Z 计划全部无有效区域、存在非退化闭圈、无主动删区参数干扰且准入为eligible；不再把它当作所有模型都必须满足的前置条件。开链、单空层、面积变化、自交数量或非流形数量不能单独触发。CLI 未加载工艺，参考层位不等于实际打印层；建议重建不证明原模型一定切片失败，也不证明重建候选可打印。GUI 仍走既有手动修复与候选确认，未新增此评估的展示或自动执行入口。详见[协议](../../../doc/model-check-workflow.md)与[共享模型修复](model-repair.md)。

分离截面间距继续作为同一报告逐层字段输出，无新 CLI 参数。它是保留参考截面不同岛的最近边界距离，包括孔内岛；不足两岛为不适用，失败未知，零不代表粘连。象脚层的参考截面不等于补偿后的实际路径，不把它写成参数效果判断。原 34 场景配置保留，另加已知 1 mm 间距的孔内岛双墙夹具；实际通过/失败和程序身份见实施记录。

旧 MTL 自动颜色现在来自共享加载器的明确 Kd，缺 Kd 才回退 Ka。黑色恢复可能使原来被合并的颜色增加一个真实材质槽及相应冲刷矩阵；不改显式材质绑定。原 EP7 黑色32面恢复、显式路径指令不变，详见同一验证记录。

## 配置与约束

筏层轮廓可由 `--load-settings` 加载工艺 JSON 中的 `raft_mode` 和 `raft_outline_type`，也可直接传入 `--raft-mode cura_v1 --raft-outline-type rectangle`。同一全局参数的优先级为命令行、工艺 JSON、3MF 工程。轮廓可选 `model`（默认 Orca 风格）、`cura`（Cura 风格）、`rectangle`（倒角矩形）。传统筏层不使用该设置。Cura V1 下三个阶段都从模型首层和支撑落脚区外扩，可使用 `--raft-base-margin 3 --raft-interface-margin 3 --raft-surface-margin 3` 验证等外扩。分块独立控制，例如 `--raft-segmented 1 --raft-chunk-size 40 --raft-chunk-gap 0.8`。见[验证记录](../validation/2026-12-17-cura-raft-outline.md)。

App 专用 `--model-inspection-mode basic|full` 仅随 `--check-model` 使用，可组合 `--repair-model cgal`；默认full不变。basic先统计开放边、非流形边、重复面、严格退化面、局部方向冲突，任意阳性允许一次高级；取消仅非流形边直接跳过。五项全阴性再做顶点/自交存在性查询，首次阳性用 `count=1/count_is_lower_bound=true/complete=false` 表示至少一处，不枚举完整数量；未执行项仍为null，不误报0。全部必要项阴性才通过。App高级与GUI/full共用既有单次整volume核心，内部准入与修后状态也共用上述basic规则；成功volume保留，失败volume原样保留，不另加外层分组/拆ModelVolume或CGAL中间候选。闭合但仍有缺陷明确标partial，不自动布尔合并或Mesh重建。

basic通过已有 `inspection.next_action=none/advanced_repair` 供服务端分流，不在Slicer重写白名单。App最小结果不请求阶段报告或repair-evidence，检查不导出原件，高级仅committed导出一次；显式阶段报告仍保留对应回读/身份要求，`change={status:not_requested,reason:app_basic}` 沿用。显式basic+repair-evidence不把存在性下界算完整证据，完整性不足仍拒绝；full/重建原验收不变。没有新增CLI参数/App字段；这批Slicer仅补测试，业务已支持这些结果。115检查CLI、64阶段CLI、64普通切片/分盘及真实服务模拟依赖回归见[本轮检查范围记录](../validation/2026-10-31-app-six-checks-review.md)，GUI/Linux/App手测仍待执行。 组合版本验收见[合并记录](../validation/2026-10-31-cgal-621-upgrade.md)。

`--model-layer-height-plan <JSON>`仅为显式单STL固定姿态切片提供局部Z范围透传，须跟随`--model`。计划版本`regional-slope-v1`绑定输入SHA256、统一缩放、XYZ旋转、贴床后高度、基础/首层/上下界及最多128个区间；文件最多64 KiB。1.25倍细化预算仅由PAM选参，不在CLI重复判断；CLI仍检查实际机型允许范围。加载前仅核对一次源文件SHA，变换后核对实际实例；基础层边界和整分层数必须恢复范围外层位。仅沿原`--model-position/scale/rotate`路径设置原生`layer_config_ranges`，不更换为assemble或修改生成算法。

服务常用的`--pipe`进度回传和`--min-save`精简3MF保存可与局部计划组合。前者仅通知任务进度，后者只在导出时省略模型网格；均沿用原处理，不改变切片计划。真实FIFO及服务参数组合回归见工作进展。

此入口要求`--slice`、`--ensure-on-bed`、固定摆位（arrange/auto-plate=0）、关闭再次导入修复；拒绝全局变换、其他层高模式、缓存和不支持的输入。Print::apply后检查有效机型/工艺、无筏/花瓶/精确Z重分配、100%收缩；生成后、导出G-code前按请求计划线性核对每层高度/底顶/采样Z。失败非零，不回退为固定层、不生成成功G-code，不执行第二次切片。参数省略时不加载/哈希/遍历计划。此为CLI任务契约，无GUI开关；GUI普通切片保持原行为，若打开含标准分层范围的导出3MF，则按其原有分层功能读取。回归与服务接入边界见[工作进展](../validation/2026-10-23-feature-strategy-progress.md)。

显式 `--variable-layer-height-min/max` 提供普通自适应层高上下界（mm），两者默认0，均省略/均0保持旧行为。非零必须成对满足 `0 < min <= max`，仅与 adaptive 模式及一个 `--slice` 共用；拒绝缓存导入/导出。新入口交给有界生成器与机器范围求交，保留固定首层；冲突分层覆盖明确失败。生成实际模型层后、导出G-code前再次校验普通层边界，防止末端精确Z对齐等步骤使计划失效。报告独立、普通切片无此校验循环；GUI未接入这两个CLI临时选项，不修改预设。质量策略与验证边界见[本轮记录](../validation/2026-10-22-bounded-quality-policy.md)。

2026-10-23该显式有界路径在共享生成器内尝试末端顶高对齐：原末5普通层窗口内分配、必要时最多补1层，不能突破策略/机器交集或移动之前的层位；无可行解保留原计划。没有新增CLI参数、开启普通precise_z_height或修改旧adaptive入口；已透传min/max的服务无需增加新字段，但须使用本次Orca构建才有该行为。具体不适用条件见[切片模块](slicing.md)。

平行边宽度及材料峰值/超cap距离/冷却仍在同一显式报告；最终G-code空移长度、接缝计数、角色名义流量统计已停止。无新动作、参数、客户端通知或自动选参。40场景真实切片及报告开关保护检查见实施记录；普通GUI/CLI没有报告几何计算。处理器取消非挤出段额外G1距离计算，不改生成指令、估时或GUI挤出距离。




普通 STL/OBJ 等没有盘元数据的输入在加载阶段逐实例加入初始盘，使用 `add_instance(..., false)`，
不移动模型；后续主动摆盘仍可重建归属。`--arrange 0 --auto-plate 0` 因而在空盘过滤前具有正确成员，
固定位置模型正常切片，越界输入仍进入切片校验。已有 3MF 的盘结构继续由导入数据建立。
在所有变换／贴床完成后，原始网格、合并模型或存在切片动作时无移动地刷新盘成员，不重排对象或物理盘；无摆盘的原始输入仍登记到初始盘，
仅导出合并工程也须刷新，避免旧对象下标写出不存在的3MF对象引用；非合并、非切片的已有工程保留原盘元数据。保证无效输入不会被当成空盘。全部盘切片对无盘元数据的 STL/OBJ 批量输入逐实例检查，启用模型全部越界或摆放溢出时，
在生成任何 G-code 前失败，不能仅切成功的子集。保存的工程保留 GUI 语义：未归属任何盘的备用模型不属于盘切片目标；
显式盘号只检查目标盘。JSON 中的虚拟盘号不参与此选择。最终盘号按摆盘后的真实盘数重验，无效盘号返回 -2。
CLI 预检查与 Print::apply 一致，关闭打印的对象／实例不参与越界拒绝、可打印实例统计和三角面数限额；
显式选择全部禁用盘仍返回 -50，明确 skip-objects 后无对象沿用 -60。界面端的实例级越界汇总也过滤打印开关，
保留禁用体积的可视状态；实际操作尚待手测，见下方记录。
每个 FFF 导出必须得到非空普通 G-code 文件；一次 `--slice` 没有任何成功导出时返回
`CLI_NO_SUITABLE_OBJECTS`（JSON -50），不再报告 All done, Success。仅导出未切片工程不受影响。
本改动补 CLI 生命周期及界面禁用实例的检查入口，未修改共享排布／切层算法；回归及部署交接见
[固定位置切片修复记录](../validation/2026-10-19-cli-fixed-position-slicing.md)。

`--export-model-transforms` 仅在已解析的多盘模式（auto_plate_value != 0，含历史省略默认）中重映射越界/无归属实例：先核对 `contain_instance` 归属，再用只读 `check_outside` 及共享 `calc_print_volume_state(BuildVolume)` 复核当前几何与真实床面轮廓，避免异形床只按外接矩形误判，区分真正盘内与仅有编辑归属；不依赖可能在 `--ensure-on-bed` 后过期的盘外状态缓存，每个越界实例单独占一个展示盘。分盘服务仅请求变换 JSON 时，原始组件按排布前输入顺序为超大件插入盘号，正常组件复用所属盘的展示盘号。附带切片或工程导出的命令将超大件编号接在实际盘之后。XY 为有效 `printable_area` 包围盒中心（盘内坐标），Z固定为0，表示独立返回盘上以底面贴床呈现。若本次执行排布，其旋转／缩放从排布前的实例快照组合导出，保留合法输入变换和已完成的自动定向，不带入失败搜索附带的旋转；复制新实例补记快照，重试不覆盖原记录。不排布时仍使用实际姿态。普通盘内实例保持实际姿态与坐标规则，包括原有正/负底面Z；字段结构不变，不增加 `outside`/`position_space`。多盘不重排导出也沿用位置投影规则，正常原始模型先登记归属而不误当盘外。显式 `--auto-plate 0` 不创建虚拟返回盘、不居中、不归零：保留实际姿态和归属，未登记实例沿历史回退到盘0，XYZ为实际包围盒底面中心；重开多盘工程但不重排时也保留实际归属和世界坐标。只读投影不修改模型或盘列表，不受真实36盘容量限制，也不改变实际排布、切片退出码、GUI或3MF。返回虚拟盘号不能当作真实切片盘号；位置规则见[原验证记录](../validation/2026-10-17-cli-oversized-arrangement.md)，姿态对照见[盘外姿态记录](../validation/2026-10-20-cli-overflow-pose.md)。

命令行加载的机器／耗材／工艺配置与输入工程的配置合成为有效配置，再应用动作及对象覆盖。输入顺序、单位变换、多盘及颜色分组都会影响输出，不能只比较命令末尾几个参数。日志、进程退出码与结果 JSON 分别核对。

`--repair-evidence-close-boundaries 0|1` 默认false，仅允许与 `--check-model --repair-model cgal --repair-evidence` 同时启用。值1是调用方明确承诺“输入应为闭合实体、允许填补剩余开口”，仅影响重建建议，不执行封口、重建或采用；不从STL格式、面数或组件数猜测设计意图。`boundary.reconstruction.policy` 记录版本1及实际 `allow_boundary_closure`。显式传0也必须在该组合使用；普通修复/导出和独立重建早分流均拒绝这个策略参数，独立 MeshLib 重建仍使用自己的风险确认及体素参数。该选项不是对旧 `--auto-repair-model 0|1` 的替代。

`--slice 0` 全部切片跳过空盘及全部实例明确关闭打印的盘，不因这些盘在 apply 后没有打印对象而中断任务。显式指定该盘仍执行原有校验；启用但越界的模型不因此跳过。`--min-save --export-3mf` 使用共享导出快照，只写选定的可打印盘的 G-code/切片信息，未选中盘仅留编号空槽兼容既有读取器；参与打印但未切片、缺失 G-code 或没有目标盘仍失败。普通带模型工程允许包含未切片盘，不套用切片包限制。

重建只生成候选，拒绝额外输入及普通切片配置/变换，STL 按毫米解释。参数包括体素尺寸、偏差告警阈值、时间及内存预算；不自动重试。`max-deviation` 是告警阈值，报告 `deviation_policy=warning_only`。GUI/CLI 使用同一 MeshLib、完整网格和坐标验收，不从候选成功推导可打印。

## 失败与取消

重建输入最多 300 万面、256 MiB，输出最多 100 万面；默认按面数选择 120/180/300 秒及 1024/2048/4096 MiB，内存另受物理 RAM 约束。CLI 可用 1–300 秒和 128–4096 MiB 覆盖，GUI 不手填资源预算。统计整个 Orca 的进程内存（macOS footprint、Windows working set、Linux RSS），时间/内存是协作预算，不是硬隔离；报告保留生效值和停止原因。

输入解析、参数组合、IO 和切片校验失败有不同出口；分盘未排入与进程成功不能画等号。应同时核对盘归属、警告和实际产物。用户没有要求时不要启动真实设备任务，也不要把运行生成的 result.json 入库。

重建不覆盖源 STL/已有目录，新目录保存 `candidate.stl` 和 `reconstruction.json`。失败不提供可用候选；退出 0 仅表示候选生成和验收成功，`trial_slice=not_run`、`print_ready=false` 和待人工确认保持，不自动打印。

Alpha Wrap、预封口/粗化及专用 worker 已删除，基础/高级修复使用的 CGAL 保留。GUI/CLI 均接同一核心；新体素输入及 GUI 手测见[当前交接](../validation/2026-10-31-cgal-621-upgrade.md)。


保存工程与本次新增 STL/OBJ 混合时，盘外备用对象豁免按导入实例身份判断，合并模型时传递身份；新增输入不会因批次含3MF而漏检。显式选择盘也不能略过本次新增但完全无归属的启用网格，避免只切成功子集。

全局 `--rotate/--rotate-x/--rotate-y/--scale` 原来作用于 volume；变换 JSON 需将实际 volume 的前后差值与实例及自动定向变换合成，不能只读取实例字段。按对象保存差值，拆色和repetitions复制时传递变换记录；不修改原有几何操作。仅在请求JSON且存在全局变换时计算volume差值。JSON导出对全局变换、左手镜像实例或有自动定向记录的对象使用实际矩阵分解，将反射方向保存在有符号scale中，正确组合实例镜像与orient；即使没有全局选项，镜像3MF也不能只输出旋转和正缩放。负号可等价归到X轴并配合旋转，不要求保持源文件的镜像轴标记；应以还原几何比较。非等比实例缩放与orient不一定可交换，必须按实际顺序组合后分解，不能直接将原缩放附在组合旋转之后；可表示的变换正确导出，产生剪切时沿用下述明确拒绝语义。普通无镜像、无定向、无全局操作的入口保持原行为。若多部件各自变换不等同于一个整体仿射变换，或分解的合成矩阵有剪切、奇异或非有限值，现有 rotation/scale 字段无法忠实表达，返回 -2 并说明原因；关闭JSON的3MF导出仍沿用原行为。单独per-model参数行为保持。该协议仅CLI提供，GUI不输出此JSON；共享工程导出保护见[格式模块](formats.md)。

## 修改与验证

[Linux 2.3.2 合并与回归记录](../validation/2026-12-25-linux232-master.md)

见[筏层轮廓、支撑起始高度与逐层验证](../validation/2026-12-24-raft-footprint.md)。

普通纯 OBJ 多文件批次在未使用 `--model-filaments`、未进入 CGAL 修复，且普通耗材列表非空、各项均为同一非空配置路径时，才累积统一自动颜色槽，保留默认槽 1，并同步重映射后续对象/体积挤出机与涂色面。沿用首文件的既有导入配色；该默认耗材兼容分支不再由后文件覆盖全局表。不同耗材路径、空列表或空槽保留旧编号及其配色流程，不能因 MTL 颜色不同改用另一份耗材；`--load-defaultfila` 也不授权重排。路径不同但文件内容相同仍保守不合并。包含默认槽最多 16 槽，超过时受控拒绝。单文件、显式材质绑定、混合格式与修复策略保持原流程；GUI 导入已有材质映射交互，不解析普通 CLI 耗材列表，也不进入该批处理分支。两端共用擦料塔矩阵校验，验证及 GUI 待验见[EP7 多 OBJ 修复记录](../validation/2026-11-02-ep7-multi-obj-wipe-tower-crash.md)。

该兼容入口还排除 `--load-filament-ids` 和克隆对象，避免重排用户指定的绑定。普通自动 OBJ（含单文件）若颜色槽超过所传耗材配置数，只在所有配置路径相同、或用户已启用 `use_first_fila_as_default` 时追加默认配置；原条目及顺序不改，不按色值合并真实耗材。若不同配置缺项且无明确默认，不猜测材料，沿用配置错误出口。正常显式绑定、已有足量配置及其颜色优先级不变；专项核对实际 G-code 工具、同色不同耗材参数和修前修后指令。

纹理导出可显式加 `--texture-repair`，在共享纹理转换内调用高级修复；默认关闭，只允许配合 `--export-texture-obj`，不能与另一 `--repair-model cgal` 入口混用。失败不导出 OBJ/MTL，输入保留。与 GUI“修复后导入”使用同一算法及最近原面颜色映射；回归脚本为 `scripts/test_cli_texture_repair.py`，记录见[当前交接](../validation/2026-10-31-cgal-621-upgrade.md)。

修改动作路由优先检查 run/export_models 和结果序列化；验证无参数启动、模型导出、分盘→切片和不合法参数。先查看本分支可用的 CLI 脚本，测试写入隔离输出目录。共享功能同时核对 GUI 的调用及生效配置，验证实际产物与错误语义一致；对应 GUI 步骤按[交接规范](../gui-validation.md) 提供，不能只凭 CLI 退出 0 结束验收。

现有测试/工具范围：`tests/fff_print/test_gcode.cpp`。测试范围与实际通过记录分开，执行要求见[验证规范](../validation.md)。

独立重建用 `scripts/test_cli_meshlib_reconstruction.py --binary <当前应用> --output-dir <新证据目录>` 验证，SDK-OFF 加 `--expect-unavailable`；阶段报告用 `scripts/test_cli_model_stage_report.py`。公共夹具/断言位于 `scripts/reconstruction_test_helpers.py`，已删除 Alpha CLI 脚本。结果见[当前记录](../validation/2026-10-31-cgal-621-upgrade.md)。

现有三个修复CLI脚本覆盖默认旧协议、显式on/off证据、非法组合、输入/早期参数失败，以及相同模型修复/候选身份和原件不变；不另设自动修复协议脚本。`test_cli_model_check.py` 新增schema2、真实穿透见证、封口策略开/关/默认、无开边不误触发，以及新参数在普通入口/独立重建及显式0时拒绝的契约检查；用高级修复实际保留网格验证建议，不能以修复已通过的缺顶方块冒充残留开边触发。只检测不运行分类或截面观察。脚本覆盖不等于已运行，统计与平台/GUI状态见主记录，不能据证据字段宣称已经可打印。

## 分支现状

本分支支持独立 `--check-model` 工作流、受约束的高级修复与对象分盘。可检测一个或多个未变换 STL/OBJ，禁止混入切片变换。

## 关联模块

[模型／工程格式、颜色与缩略图](formats.md)、[配置定义、预设继承与资源更新](presets.md)、[自动分盘与打印板](arrangement.md)、[FFF 切片步骤与层状态](slicing.md)、[模型检测、修复与保色](model-repair.md)。

本次 Linux 分支合入盘外 JSON 姿态修复的冲突处理与验证见[合并记录](../validation/2026-10-20-linux-overflow-merge.md)。
