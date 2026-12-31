# Brim、Skirt 与平台附着

<!-- module-review
{
  "id": "adhesion",
  "source_fingerprint": "sha256:5c4f4420370333090915a3c964bdd1ea7563e027e63349da85f65261ce996444",
  "reason": "2026-12-31 两种模式都先裁剪平台和禁区，再生成裙边和 Brim，模式切换使旧附着路径失效。"
}
-->

## 固定塔脚与附着路径

CLI 指定外框角时，塔的外沿已包含整圈 Brim 和料线半宽。模型和支撑生成的 Brim 在世界坐标中与塔脚矩形单独比较。现有模型间 Brim 规则保持不变。

## 职责与边界

本模块负责Brim、Skirt 与平台附着。归属以[模块清单](../modules.json)的 `adhesion` 为准。

## 入口与调用

- [Brim.cpp](../../../src/libslic3r/Brim.cpp)：`make_brim` 汇集首层模型／支撑区域并生成 Brim 挤出路径；边界处理按本分支实现核对。
- [Brim.hpp](../../../src/libslic3r/Brim.hpp)：声明 `make_brim` 的取消回调、对象路径与包围盒输出契约。
- [GLGizmoBrimEars.cpp](../../../src/slic3r/GUI/Gizmos/GLGizmoBrimEars.cpp)：`GLGizmoBrimEars` 在模型表面拾取并维护手绘耳朵位置，供切片读取。

## 核心流程

Brim 从模型或支撑首层外轮廓构造外侧／内侧附着路径，Skirt 在 Print/GCode 的相关阶段生成；绘制耳朵由 gizmo 保存专用点信息。附着料线与模型本体是不同角色，也会影响分盘占地。

## 配置与约束

固定 brim_width、自动 Brim、模型间隙及实际线宽不同；自动宽度为 0 的配置不一定等于禁用自动 Brim。平台边界需计入半线宽，而不是只判路径中心线。

当前分支可检索的配置键：`brim_type`、`brim_width`、`brim_object_gap`、`skirt_loops`、`skirt_distance`。定义与默认值集中于 PrintConfig；实际生效仍要读取对象覆盖后的值。

## 失败与取消

裁剪和简化可丢失闭合外圈，边界容差不能只凭预览调整。取消须由调用者传入长循环。贴床补放、普通生成和最终边界审计是三处不同合同。

## 修改与验证

默认只对自然相交或共边的兼容基底统一规划，打开主动合并后兼容基底可跨隙连接，按开关生成整片或分块筏层，再生成裙边和 Brim。两种模式均在切缝前按原有连通区域分别加宽连接处，平滑后重新裁剪到平台并扣除禁区，不扩大邻近合并的搜索范围。禁区阻断连接处时不跨越补线。只有机型已配置的缺口才能参与裁剪。验证时同时检查筏层、裙边和 Brim 的实际挤出范围，尤其是靠近禁区和贴床件的区域。 [邻近筏层合并验证](../validation/2026-12-25-raft-nearby-merge.md)

改 Brim 需测试内/外侧、自动、禁放区、旋转、偏移盘及半线宽包络；与 arrangement 的预留范围同时审阅。

现有测试/工具范围：`tests/fff_print/test_skirt_brim.cpp`；`tests/fff_print/test_support_material.cpp`。测试范围与实际通过记录分开，执行要求见[验证规范](../validation.md)。

## 分支现状

本分支 Brim 生成按 Print 配置的平台/禁放区进行半线宽安全裁剪，最终连接后再检查；与分盘的自动 Brim 补放配套。原首层外圈缺失的历史失败与修复记录在筏层专题，不能当当前未测版本已通过。

## 关联模块

[自动分盘与打印板](arrangement.md)、[筏层计划、合并与分块](raft.md)、[G-code 生成与后处理](gcode-export.md)、[FFF 切片步骤与层状态](slicing.md)。
