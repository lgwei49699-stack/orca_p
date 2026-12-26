# Cura 筏层接触不一致调查

## 2026-12-16 至 17 日调查记录

2026-12-17 另核对了用户提供的 XMaker 参考方案。EPONE 和 EPONE Plus 可用现有 Cura V1 工艺试验四层筏，0.4 mm 喷嘴排除 0.5 mm 底层。对比筏结构时保持气隙和重叠量不变，重叠量单独验证。本次仅回答可行性，未写入用户预设。

2026-12-17 在同一基准完成厂商筏层算法与工艺继承链对照。下一步仍是单独验证最上层线距。若要研究筏上模型底面速度，应另开一组对照，保持筏顶及气隙不变。未修改代码或预设。

目标／边界：解释相同气隙下绿色模型整个底面与筏层粘紧、白色大平底中心起鼓的算法差异，提出路径级改进；用户确认问题打印没有分块，并通过实印排除设备 Z offset／网格补偿。本轮不改现有工艺参数或生产代码。

分支与基准：`master`，HEAD `ff64d350486d961ae9566dc404d4f6de7cf88d4e`。仓库已有用户未提交的构建、GUI、模型检查改动和未跟踪产物，均未触碰。本轮仅新增此记录及模块入口。

已完成：静态核对 Cura 模式 Z 计划、模型首层面分类、筏顶线距、顶层路径和模型首层按挤出角色区分的速度；对比用户提供的两张实物照片；按用户提供的对话线索核对 EPONE 上位机／Marlin 下位机的 Z offset 与网格淡出。用户随后实印排除设备补偿，并明确绿色件是整个底面粘紧，否定之前的局部接触解释。尚无两组 3MF／G-code 或实物间隙测量，因此具体切片路径原因仍待定位。

验证状态：本轮没有修改生产代码，AI 未构建或实印；用户另报告了排除设备补偿的实印对照。`git diff --check -- docs/ai/modules/raft.md` 通过；`python scripts/check_ai_module_docs.py --all` 退出 1，输出大量既有未跟踪构建／安装包产物及已有源码变动需复核，不能视为本轮文档检查通过。

用户新增实印对照为关节蛇好拆。本机已找到同名、当天生成的 G-code 并核对路径，尚未确认与实际下发文件完全相同。绿色件、白色大平底的原打印文件仍缺失。下一步优先在难拆件上对比仅改变最后一层筏顶线距的效果，并用大平底和关节蛇检查附着与底面质量。当前只评估可行性，未修改算法或默认值。

## 2026-12-17 用户提供的 XMaker 四层筏方案

按用户给出的数值核对本项目可行性，未取得 XMaker 原始配置或 G-code。底层间距 3.0 mm 按中心距解释，下压 0.15 mm 暂按 Cura 的 `layer_0_z_overlap` 解释。若对方使用其他算法，这两个值需要重新换算。

- 本项目 `raft_mode = cura_v1` 可设置 1 层底、1 层中、2 层顶。参考底层厚 0.40 mm、宽 1.60 mm、中心距 3.00 mm，中层厚 0.30 mm，顶层各厚 0.22 mm，顶面累计 Z 为 1.14 mm。未给出顶层线宽或中心距，不能据此计算 XMaker 的接触密度。GUI 与 CLI 均经 Slicing.cpp 解析，Print.cpp 的筏层检查要求厚度不超过喷嘴直径、线宽大于厚度且不超过喷嘴直径的 5 倍。0.40 mm 喷嘴排除底层厚 0.50 mm。几何检查不代表 1.60 mm 宽、0.40 mm 厚的实际挤出稳定。
- 脚本读取本仓库及本机系统预设的继承链。EPONE 和 EPONE Plus 0.4 mm 喷嘴的最小层高均为 0.08 mm，标准和草稿工艺模型首层均为 0.24 mm。按固定层高、气隙 0.27 mm 计算，模型首层 Z 均为 1.65 mm。PrintObjectSlice.cpp 保持首层不动，从第二层起统一下移一次。设定重叠量 0.15 mm 时，0.20 mm 工艺实际下移 0.12 mm，第二层 Z 为 1.73 mm。0.24 mm 工艺实际下移 0.15 mm，第二层 Z 为 1.74 mm。可变层高按实际第二层厚度重新限制。
- 本轮仅做静态源码、预设和算术核对，未构建，未运行 CLI、GUI 或实印。四层筏结构没有单独改变最上层线距，不能从层数与厚度直接推断是否更好拆。

## 2026-12-17 厂商筏层算法对照

本次按普通单喷嘴、同材质、多层筏、支撑顶部 Z 距离非零、独立支撑层高开启、关闭支撑熨烫的条件核对。静态比较官方版本源码和预设，未运行厂商切片器或实印，无法从中推断故障件的实际粘合面积或剥离力。

- [Bambu Studio 2.9.2.65](https://github.com/bambulab/BambuStudio/blob/v02.09.02.65/src/libslic3r/Slicing.cpp#L155-L180)、[Orca-Flashforge 1.7.15](https://github.com/FlashForge/Orca-Flashforge/blob/1.7.15/src/libslic3r/Slicing.cpp#L152-L203)、[1.7.25-Beta](https://github.com/FlashForge/Orca-Flashforge/blob/1.7.25-Beta/src/libslic3r/Slicing.cpp#L117-L139) 和 [OrcaSlicer 2.5.4](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.4/src/libslic3r/Slicing.cpp#L163-L213) 均由筏总层数计算底层和界面层。5 层拆为 2 层底和 3 层界面，最上面的接触层计入后 3 层。模型首层按常规层高，独立支撑层高关闭时气隙按层高取整。顶面方向由支撑角、层数和界面层序号决定。拓竹另有[多喷嘴直径下的材料和层高分支](https://github.com/bambulab/BambuStudio/blob/v02.09.02.65/src/libslic3r/Slicing.cpp#L182-L209)。
- [拓竹](https://github.com/bambulab/BambuStudio/blob/v02.09.02.65/src/libslic3r/Support/SupportParameters.hpp#L180-L185)、[闪铸](https://github.com/FlashForge/Orca-Flashforge/blob/1.7.25-Beta/src/libslic3r/Support/SupportParameters.hpp#L91-L98) 和 [Orca](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.4/src/libslic3r/Support/SupportParameters.hpp#L121-L132) 将 `support_interface_spacing` 加到挤出流基准间距上，得到筏界面目标中心距。已核对最终接触路径确实使用该密度，见[拓竹](https://github.com/bambulab/BambuStudio/blob/v02.09.02.65/src/libslic3r/Support/SupportCommon.cpp#L2535-L2600)、[闪铸](https://github.com/FlashForge/Orca-Flashforge/blob/1.7.25-Beta/src/libslic3r/Support/SupportCommon.cpp#L1729-L1764) 和 [Orca](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.4/src/libslic3r/Support/SupportCommon.cpp#L1882-L1913)。未见这条常规路径根据模型底面积或关节数量自动改变气隙、接触密度。
- 脚本逐级合并 [X1C](https://github.com/bambulab/BambuStudio/blob/v02.09.02.65/resources/profiles/BBL/process/fdm_process_common.json#L167-L194) 和 [AD5M](https://github.com/FlashForge/Orca-Flashforge/blob/1.7.25-Beta/resources/profiles/Flashforge/process/fdm_process_flashforge_common.json#L48-L55) 的 0.20 mm Standard 四级继承链，闪铸两个版本均已核对。两机预设默认关闭筏层。手动开启多层筏后，按普通单喷嘴路径初始化的 0.42 mm 支撑线宽、0.20 mm 常规层高和 0.50 mm 附加间距，[流基准间距](https://github.com/bambulab/BambuStudio/blob/v02.09.02.65/src/libslic3r/Flow.cpp#L214-L222) 为 0.42 − 0.20 × (1 − π/4) ≈ 0.377 mm。目标中心距约 0.877 mm，[填充器](https://github.com/bambulab/BambuStudio/blob/v02.09.02.65/src/libslic3r/Fill/FillRectilinear.cpp#L3182-L3196) 密度系数约 0.43。这个系数不能直接当作实物接触面积比例。上面 0.20 mm 用于初始化挤出流，实际筏接触层厚度另算。
- 正气隙下，拓竹把模型首层的普通底面填充按[桥接速度](https://github.com/bambulab/BambuStudio/blob/v02.09.02.65/src/libslic3r/GCode.cpp#L7659-L7687)调度，底面路径仍为 `erBottomSurface`。[X1C 预设](https://github.com/bambulab/BambuStudio/blob/v02.09.02.65/resources/profiles/BBL/process/0.20mm%20Standard%20@BBL%20X1C.json#L9-L12)工艺桥接速度为 50 mm/s，材料可覆盖。[闪铸](https://github.com/FlashForge/Orca-Flashforge/blob/1.7.25-Beta/src/libslic3r/GCode.cpp#L5312-L5334)和 [Orca](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.4/src/libslic3r/GCode.cpp#L9595-L9597) 对普通底面采用首层填充速度，[AD5M 工艺](https://github.com/FlashForge/Orca-Flashforge/blob/1.7.25-Beta/resources/profiles/Flashforge/process/fdm_process_flashforge_0.20.json#L7) 为 80 mm/s。这些均为工艺目标，不能代表所有路径或实机速度。闪铸另一个软件 [FlashPrint 的手册第 40–42 页](https://en.fss.flashforge.com/10000/software/4607010505587d660f6330721ae9d7a7.pdf#page=40) 列出筏上模型首层限速、挤出倍率和筏顶与模型夹角，手册不足以确认内部算法。
- [Cura 5.14.1 通用定义](https://github.com/Ultimaker/Cura/blob/5.14.1/resources/definitions/fdmprinter.def.json#L7312-L7339) 为气隙 0.30 mm，重叠量按气隙的一半求值。通用筏为 1 底、1 中、2 顶。顶部中心距跟随顶层线宽，[CuraEngine](https://github.com/Ultimaker/CuraEngine/blob/5.14.1/src/FffGcodeWriter.cpp#L954-L1038) 的顶层折线按 45° 和 135° 交替，最后取 135°，可独立启用最终顶层单调排序。[第二层及以上的下移](https://github.com/Ultimaker/CuraEngine/blob/5.14.1/src/FffPolygonGenerator.cpp#L330-L342) 不改变模型首层气隙。机器、材料和质量预设可覆盖通用值。
- 本项目 Cura V1 默认 1 底、2 中、2 顶，使用首层打印高度作为模型首层厚度，精确气隙 0.27 mm，第二层起默认下移 0.10 mm 并限制最小步长。可确定模型底面方向时，筏顶相对该方向旋转 90°，否则回退到 135°。两层顶面共用中心距。此处的 `raft_surface_line_spacing` 与前述支撑附加间距含义不同。若实现最后一层独立线距，仍按下面关节蛇对照试验，避免一次同时改变气隙、中心距和底面速度。

## 2026-12-16 厂商筏层间隙对照

核对官方发布版源码及 0.20 mm Standard 工艺继承链。拓竹 X1C、P1P、A1 与闪铸 AD5M、AD5M Pro 的这些预设默认筏层数为 0，手动开启后，普通单材料、独立支撑层高开启、支撑顶部 Z 距离非零时，筏面到模型的名义间隙均为 0.10 mm。两家均使用 `raft_contact_distance`。若独立支撑层高关闭，0.10 mm 在 0.20 mm 层高下按源码取整至 0.20 mm。

- 拓竹 Bambu Studio 2.9.2.65 的[参数定义](https://github.com/bambulab/BambuStudio/blob/v02.09.02.65/src/libslic3r/PrintConfig.cpp#L5710-L5717)、[间隙计算](https://github.com/bambulab/BambuStudio/blob/v02.09.02.65/src/libslic3r/Slicing.cpp#L155-L166)及[公共工艺](https://github.com/bambulab/BambuStudio/blob/v02.09.02.65/resources/profiles/BBL/process/fdm_process_common.json)。
- 闪铸 Orca-Flashforge 1.7.15 的[参数定义](https://github.com/FlashForge/Orca-Flashforge/blob/1.7.15/src/libslic3r/PrintConfig.cpp#L5274-L5283)、[间隙计算](https://github.com/FlashForge/Orca-Flashforge/blob/1.7.15/src/libslic3r/Slicing.cpp#L152-L161)及[公共工艺](https://github.com/FlashForge/Orca-Flashforge/blob/1.7.15/resources/profiles/Flashforge/process/fdm_process_common.json)。FlashPrint 属于另一套软件，未确认跨机型统一值。

上述为官方源码与预设的计算结果，未运行厂商软件或实印。关节蛇缓存中本项目 Cura V1 为 0.27 mm，模型首层厚 0.24 mm，首层与筏顶喷嘴 Z 差 0.51 mm。对标时应分别比较气隙、首层厚度和接触路径，不能依据厂商默认值直接缩小气隙。

## 2026-12-16 关节蛇对照与最上层线距

本机 OrcaSlicer 缓存的 `.32584.1.gcode` 标有 `关节蛇.stl`、2.3.2.2-Release、2026-12-16 11:26:56，SHA-256 为 `0CEDC4EAC0F71B94CC145819759D28E62F0FC15FD8CF7335F0349EC8755D61F2`。另找到的 11 月关节龙文件为 Legacy 且筏层数为 0，无法对应绿色件。旧缓存不代表当前源码构建结果。

- 关节蛇为 EPONE Plus、Cura V1、未分块。两层筏顶位于 Z 1.10 和 1.30 mm，线宽 0.42 mm。按长度大于 3 mm 的斜向直线投影到法线，筛选 0.30 至 0.55 mm 的相邻间隔后，两层中位数均约 0.419 mm。模型首层 Z 1.81 mm，标注厚度 0.24 mm，名义气隙为 0.27 mm。
- 按 M83 模式下正挤出且有 XY 位移的路径长度统计，模型首层内外墙共约 2713 mm，占 62%，大部分指令速度为 15 mm/s。底面填充约 1514 mm，指令速度 40 mm/s。该对照削弱了仅凭慢速墙线多解释整件粘紧的假设。
- `raft_surface_line_spacing`（筏层顶层线间距）作用于所有 Top 层。独立试验仅增加最上层的中心距，倒数第二层仍密铺。以 0.42 mm 线宽和原线距为例，先试 0.46 mm，单位宽度直线条数约减少 8.7%，名义线边间隙为 0.04 mm。实际接触面积和剥离力不能按此比例推算。其他预设须按原有效间距评估，避免将更大间距反而设小。
- 在相同材料、温度、方向和冷却条件下对照原版。若绿色件更易剥离且关节蛇无松脱、白色平底中央鼓包与底纹均未加重，再考虑推广。若首层陷入线槽或起鼓加重，停止继续放宽。实现时要覆盖 `SupportCommon.cpp` 的最终接触层和 `RaftMerge.cpp` 重生成的共享筏层。

## 2026-12-16 实物照片对比

- 白色大平底照片：右侧八边形底面外圈线条连续，中央出现多处凸起、拉扯和局部堆料；左侧分离的薄片表面有连续斜向线纹，右侧底面近横向线纹，两者大致交叉，照片中未见薄片大面积缺线。薄片是否就是该件的筏顶，需从 3MF／G-code 或原打印者确认。已能确认缺陷集中在内部，不能把整件等同于统一 Z 间隙过大。
- 绿色环形复杂模型照片：可见窄环和许多分散的小接触几何。用户明确指出整个底面都与筏层粘紧，不能把问题解释为几个局部粘点；照片仍不能测得实际气隙。
- 两图相比，最明确的差别是连续大平面与多处窄小接触。白色薄片的线纹完整使“筏顶大面积没有路径”不宜作为首要假设。两件首层挤出角色与速度是否不同需从 G-code 证实。

## 已确认的软件行为

- `Slicing.cpp` 将 `raft_airgap` 直接作为 `gap_raft_object`；`PrintObjectSlice.cpp` 把首个模型层放在 `raft_contact_top_z + gap_raft_object + first_object_layer_height`。同有效配置时，计划 Z 差恒定；后续层另受 `raft_layer_0_z_overlap` 影响。
- `PrintObject.cpp::detect_surfaces_type` 把没有模型下层的首层标为普通 `stBottom`。`Fill/Fill.cpp` 只对 `surface.is_bridge()` 使用桥接流量／路径；筏层下方的正气隙不会自动使整个模型首层成为桥接面。
- 筏顶默认中心线距等于解析后的顶层线宽，但 `Flow::spacing()` 为 `width - height × (1 - π/4)`，小于线宽。`SupportParameters.hpp` 用这两个数解析密度，`SupportCommon.cpp` 按 ZigZag 路径生成。因此默认“密实顶面”仍存在路径间的几何波谷，不等于连续平面。
- `RaftAngleResolver.cpp` 尽量让筏顶与模型底面方向垂直；无法确定唯一方向时回退固定角。现有 G-code Z 检查只验证有顶层路径和首层计划高度，不核对首层每条料线下方的实际承托。分块逻辑对此次问题不适用。
- `PrintObjectSlice.cpp::new_layers` 保留模型首层计划 Z，却将第二层及以上统一降低 `raft_layer_0_z_overlap`，而每层 `Layer::height` 仍是原切片厚度 `hi-lo`。因此若第二层名义高度 0.20 mm、有效重叠 0.10 mm，第一到第二层的喷嘴 Z 步进只有 0.10 mm；`Fill/Fill.cpp` 的非桥接填充依旧按 `layer.height` 求流量。代码证实几何／出料不一致，是否压到筏顶需实物或 G-code 证据。
- `GCode.cpp` 对模型首层墙线使用 `initial_layer_speed`，底面填充 `erBottomSurface` 使用 `initial_layer_infill_speed`。仓库资源中的 `0.20mm Standard @EPONE` 分别是 15 与 40 mm/s，首层线宽 0.50 mm，墙圈数 2；这只证明资源预设的差异，用户云端工艺有效值需从 3MF／G-code 读取。形状狭窄的模型可能墙线占比高，平底模型则有大量底面填充，固定气隙下实际铺设／冷却行为不同。

## 待验证的解释与方案

### 设备 Z offset 与网格补偿核对

用户实机反馈：2026-12-16 刚打印验证“确实没关系”，即 Z offset／网格补偿不能解释本轮对照中的粘连差异。该反馈作为此批打印的实机排除项；未收到测试步骤、设备回报与 G-code，不扩展为所有机型／固件的普遍结论。

核对固件时，上位机 `explorer1Pro-host` 在 `feature/pausing_test` / `cb90b7e6`，下位机 `explorer-one-slave` 在同名分支 / `870bbd78`；这些是当前源码身份，不证明问题打印所用的已烧录版本。

- 上位机 `main/ui/epone_ui_command_logic.c` 的屏幕 Z offset 经 `M851` 设置探针偏移，并在保存时下发包含 `M500` 的提交命令。`main/printer/uart_stream_worker.c` 在普通文件打印前发送 `M420 S1` 复用保存网格，未指定本次的淡出高度。
- 下位机 `Marlin/Configuration.h` 启用 `AUTO_BED_LEVELING_BILINEAR`、`ENABLE_LEVELING_AFTER_G28`、`ENABLE_LEVELING_FADE_HEIGHT`，默认淡出高度为 10 mm。`Marlin/src/module/planner.cpp::apply_leveling` 以高度相关的因子乘上网格 Z 修正；`Marlin/src/module/planner.h::fade_scaling_factor_for_z` 在 0 至淡出高度间线性从 1 降至 0。实际高度可能从 EEPROM 或 `M420 Z` 改写，需查询当前 `M420` 回报。
- 下位机还启用 `ZXB_EPONE_ABL_OFFSET`，`Marlin/src/feature/bedlevel/abl/bbl.cpp` 将 `z_values` 与额外的 `z_values2` 相加后用于补偿；因此只看屏幕上的单张网格图不一定覆盖全部修正值。
- 同一 XY 且相同网格修正时，恒定 M851／全局 Z 偏移对筏顶与模型首层都作近似相同平移，不会直接把切片 `raft_airgap` 改成零。开启 10 mm 线性淡出时，若两层计划 Z 差约 0.47 mm、该 XY 的合计网格修正为 0.20 mm，差分补偿约 0.0094 mm；这是量级示例，不是实机测值。过低的喷嘴会挤压前几层并改变真实筏顶几何，可能间接影响粘连；网格错误、额外 `z_values2` 或异常淡出高度也需实测排除。

同一计划气隙下，筏顶线峰／谷、模型首层线与顶层线的交叉方式、边缘处的缺少承托、以及实物冷却翘曲，都可能改变实际接触。静态代码只能证实路径规则，不能确认某件实物的主因。

绿色件整个底面都粘紧。关节蛇对照表明仅凭慢速墙线占比不足以判断难拆。第二层 Z 重叠可能影响整体压实，尚无证据证明它导致整片粘连。这里“太近”指实物接触强，实际气隙仍需测量。

先按路径角色统计两件模型首层的墙线／底面填充长度、速度和出料，再计算它们相对最终筏顶料线的接触方式。若差异由首层路径类型主导，应在共享切片／G-code 核心中针对筏上模型首层统一成形规则，再用大平底与窄接触件实印对照；若路径相近则继续检查材料、温度、实际筏顶厚度及冷却。不能只按模型底面积统一改变气隙，也不能在缺少路径证据时宣称已经定位根因。

验证要求：同一有效配置的 GUI／CLI G-code 路径一致；优先覆盖未分块的大平底、小脚、带孔底面及混合对象，检查原有间隙、平台边界和可拆性；最终需两类实印对照。分块属于后续独立回归范围。
