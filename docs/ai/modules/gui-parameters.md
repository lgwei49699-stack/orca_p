# 参数面板与对象覆盖

<!-- module-review
{
  "id": "gui-parameters",
  "source_fingerprint": "sha256:38b6aa448377a7cc1e1ea0f4c163725c20215f8ef6c71ceaffb7ea4cac3c71fb",
  "reason": "2026-12-30 平滑仅依赖有效的 Cura 筏层，关闭分块仍可调整。更新中英文提示，GUI 待复核。"
}
-->

## 职责与边界

本模块负责参数面板与对象覆盖。归属以[模块清单](../modules.json)的 `gui-parameters` 为准。

## 入口与调用

- [Tab.cpp](../../../src/slic3r/GUI/Tab.cpp)：`Tab` 及机器／耗材／工艺子类构建参数页，管理预设切换、脏状态及修改回调。
- [ParamsPanel.cpp](../../../src/slic3r/GUI/ParamsPanel.cpp)：`ParamsPanel` 组织全局／对象参数面板与布局、搜索高亮和选择状态。
- [GUI_ObjectSettings.cpp](../../../src/slic3r/GUI/GUI_ObjectSettings.cpp)：`ObjectSettings::update_settings_list` 从当前选择刷新对象覆盖项；先核对对象／体积索引。
- [ConfigManipulation.cpp](../../../src/slic3r/GUI/ConfigManipulation.cpp)：`ConfigManipulation::apply` 应用参数联动，温度等专用检查和 toggle 接口控制有效字段。

## 核心流程

Tab 构造参数页及预设编辑状态，OptionsGroup／Field 处理值和显示单位；ParamsPanel 在全局与对象范围切换，GUI_ObjectSettings／ObjectTable 把覆盖写回模型。ConfigManipulation 根据组合规则调整可见／可用状态并提示不合法组合。

## 配置与约束

在工艺高级模式的“筏层 → 筏层形状”增加“筏层轮廓类型”。Cura 风格 v1 显示，存在有效筏层时启用，独立于分块开关。传统模式隐藏。轮廓和三项外扩提示说明计算起点为模型首层和支撑落脚区。三个阶段均可填写相同外扩量。

显示默认值、父预设继承值和对象显式覆盖必须区分；0 只有在具体选项定义允许时才有继承含义。内部单位及序列化键由 PrintConfig 决定，不能用控件文案推测。修改一项后需同步脏标记及后台失效；同时检查 CLI 反序列化后的相同有效值与处理规则，不能只让 GUI 控件正确。

主界面耗材下拉框 `PlaterPresetComboBox::get_preset_name` 默认可显示 alias；EP7、EPONE 系列及 Advancer3 保留完整预设名，使 `@机型`／喷嘴标识可见。耗材编辑窗口本身已使用完整名；向导与耗材管理网页的显示逻辑另见[向导模块](guide.md)。此规则只改变 GUI 标签，不改预设身份、兼容性或 CLI 参数。

## 失败与取消

Tab 的脏状态页签刷新通过自身 `CallAfter` 排队，销毁 Tab 时一并清理未执行事件；执行前检查正在销毁状态及页签控件。不可改回携带裸 this 的应用全局队列，parent 非空不是对象仍存活的证明。此为 GUI 生命周期逻辑，CLI 无页签回调；动态参数有限切换回归及原偶发现场限制见[验证记录](../validation/2026-10-09-adv3-custom-feasibility.md)。

选中对象被删除或参数页重建时，事件可能晚到；先验证对象和页状态。批量更新有防递归处理，不应在 change 回调里反复重新选择预设。

在 FFF 逐层模式的自动摆放选项中，开启「分盘时允许共享垫层」后，兼容模型使用自动支撑预留或手动输入的净距。切片时，高级工艺「筏层 → 筏层形状 → 筏层分块」与 CLI `--raft-segmented` 共用同一逻辑。相交的兼容组内任一成员勾选即可启用分块。两个独立组均关闭分块时，「筏层轮廓平滑」仍可编辑。平滑和平台裁剪后相连的兼容基底可连成整片，不生成切缝。两组均开启分块时，连通基底一起分块。仅一组开启时不跨间隙合并。「筏层轮廓平滑」设为 0 时保留基底间的正间隙。模型位置保持不变，中间层和顶层在各自轮廓内沿用首层切缝。 [邻近筏层合并验证](../validation/2026-12-25-raft-nearby-merge.md)

## 修改与验证

见[筏层轮廓、支撑起始高度与逐层验证](../validation/2026-12-24-raft-footprint.md)。

高级工艺的「筏层 → 筏层通用设置 → 筏上模型首层墙优化」默认勾选。传统筏层层数大于零或 Cura V1 有有效筏层时显示。关闭后按原墙设置生成，切换时不回写精准外墙、单层墙和墙层数控件。 见[筏上首层墙验证](../validation/2026-12-24-raft-object-walls.md)。

改控件或文案需中英文、恢复默认、对象覆盖、保存／重开验证。墙长“倍”是相对于路径宽度的系数，GUI 文案修正不等于 CLI 参数数值迁移；分支差异见墙模块。具体参数入口、设置值与保存重开步骤按[GUI 交接规范](../gui-validation.md) 写到本轮验证 MD。

现有测试/工具范围：`tests/libslic3r/test_config.cpp`。测试范围与实际通过记录分开，执行要求见[验证规范](../validation.md)。

云端标准档导入优先匹配带 `[standard]` 的名称，再兼容旧无后缀名称；快速／精细独立匹配各自档位。兼容命中的旧标准工艺只有成功从云端导入／替换后才在列表显示 `[standard]`，内部名称、文件及云来源键保持原样，已有后缀不重复添加。仅上传形成关联不增加显示标记；准备页与参数页按条目索引映射真实预设名，更新修改标记也使用真实名称，避免显示重名时选错工艺。标签不会自动更改层高、速度等参数，实际配置来自所选档的3MF或其内嵌参数。导入后沿用原业务恢复先前的工艺选择；用户手动切到实际导入工艺并修改时，脏状态按其云来源匹配。机器／耗材替换及另存确认仍走既有流程，详见[云模块](cloud.md)。

## 关联模块

[配置定义、预设继承与资源更新](presets.md)、[配置向导与预设创建](guide.md)、[FFF 切片步骤与层状态](slicing.md)、[周长墙与 Arachne 可变线宽](walls.md)。
