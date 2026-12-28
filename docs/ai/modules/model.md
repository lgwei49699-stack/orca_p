# 模型数据与网格属性

<!-- module-review
{
  "id": "model",
  "source_fingerprint": "sha256:864fa12c7784ce92999fa925a54a0b354bf4aa6f03e521d5174cd0b9e4dd6a2d",
  "reason": "涂色用料缓存时间戳初始为零，避免新建或复制体积时漏算用料。"
}
-->

## 体积用料缓存

`ModelVolume::mmuseg_ts` 初始为 0。新建和复制体积的涂色用料缓存尚未计算，首次按标注时间戳取用，供多盘试摆判断是否需要擦料塔。

## 职责与边界

本模块负责模型数据与网格属性。归属以[模块清单](../modules.json)的 `model` 为准。

## 入口与调用

`Model::read_from_file` 的可选输出 `obj_arrange_palette` 由 CLI 在联合分盘时传入，复用本次 OBJ 导入的面材质。GUI 调用沿用默认导入和交互式颜色映射。 [格式规则](formats.md)

- [Model.hpp](../../../src/libslic3r/Model.hpp)：定义 Model→ModelObject→ModelVolume／ModelInstance 的所有权、ID 和配置接口。
- [Model.cpp](../../../src/libslic3r/Model.cpp)：`Model::read_from_file`／`read_from_archive` 分发导入；复制与链接更新保留对象结构。
- [TriangleMesh.cpp](../../../src/libslic3r/TriangleMesh.cpp)：网格读写、几何变换及基础属性；`ReadSTLFile`／`from_stl` 接受是否基础修复的选择。
- [TriangleSelector.cpp](../../../src/libslic3r/TriangleSelector.cpp)：三角面选择、细分和面状态存储；涂色／支撑绘制依赖这些状态。

## 核心流程

Model 包含对象、体积、实例和材质，TriangleMesh 保存三角网格，TriangleSelector 保存绘制选择；导入器建立这些结构，编辑器修改后 Print::apply 以 ID／变换／配置差异重建打印对象。共享网格与实例副本不能混为一谈。

`ModelVolume::set_convex_hull` 只安装由调用方保证已验证且匹配当前网格的凸包，不计算几何，并清除全部二维投影缓存。独立重建在受限 worker 内计算和验证模型局部凸包，父进程仅检查受限协议与校验值后安装；替换候选还使实例轮廓及对象包围盒失效，不能沿用 staging 副本复制的旧轮廓。

## 配置与约束

体积类型、材质编号、挤出机编号、变换及 supported/seam/MMU/fuzzy 绘制都附着在不同对象层。几何修复若改变面索引，必须由修复事务判断是否保留或重新映射属性。

## 失败与取消

网格为空、索引越界、非有限坐标与非流形是不同问题；不要只凭有体积或 signed volume 判定可打印。导入的基础整理也不能替代完整几何检测。

## 修改与验证

修改 mesh、复制和变换优先测试导入往返、实例与体积归属、包围盒失效、绘制保存恢复；关联修复测试需确认所用二进制身份。

现有测试/工具范围：`tests/fff_print/test_model.cpp`；`tests/fff_print/test_trianglemesh.cpp`；`tests/libslic3r/test_saved_painting.cpp`。测试范围与实际通过记录分开，执行要求见[验证规范](../validation.md)。

## 关联模块

[模型／工程格式、颜色与缩略图](formats.md)、[二维／三维几何与空间算法](geometry.md)、[模型检测、修复与保色](model-repair.md)、[场景、对象与交互编辑](scene-editing.md)。
