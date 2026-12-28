# Linux 2.3.2 有机树底部净空

## 基线与迁移范围

2026-12-21，独立分支 `codex/organic-gap-232` 从 GitHub Linux 打包标签 `manual-build-linux-20261221-01`（`f75fc46b7a`）创建。标签的父提交为当时 `origin/linux/release2_3_2` 的 `e2745c4d3d`，保留标签上的擦料塔跨盘空驶修复。[既有打包记录](https://github.com/lgwei49699-stack/orca_p/actions/runs/50779139343) 对应移入本修复前的版本。

只移入 `TreeModelVolumes.cpp`、`TreeModelVolumes.hpp` 的有机树碰撞与落脚计算和 `test_support_material.cpp` 的新增用例。未合并开发分支。迁移前后的三文件 `git patch-id --stable` 均为 `4a3a0cb8acf8007be29f6bf9b9e3b27ac81c379e`。模块复核记录按本工作树重新生成。基线和工作树均未引入其他筏层轮廓选项或云预设保存逻辑。

## 验证

本地验证环境为 macOS arm64，Ninja，Release，CGAL 6.2.1、zstd 1.5.7，`BUILD_TESTS=ON`。测试目标和临时回归使用本工作树的切片核心。

```sh
CPATH="$PWD/build/organic/CGAL-6.2.1/include" cmake --build build/organic --parallel 6 --target fff_print_tests
test_bin="build/organic/tests/fff_print/fff_print_tests.app/Contents/MacOS/fff_print_tests"
"$test_bin" '[OrganicGap]'
"$test_bin" '[Raft],[TreeSupport]'
```

底部距离校验使用有机树实际支撑底面与模型顶面。仅当 Cura V1 起始层重叠生效、独立支撑层高、等层高且允许树根落在模型表面时考虑提前一层。首层、重叠不足、显式支撑阻挡体和避墙碰撞下限各自保留原有约束。首两处台阶同时可达时，两者的外露区域都应可落脚。顶部 Z 距离、支撑排层和流量不变。

### 本地结果

- `[OrganicGap]` 的 9 组、135 个断言通过。`[Raft],[TreeSupport]` 的 94 个用例、50453 个断言全部通过。日志为 `build/organic/target.log` 和 `build/organic/suite.log`。
- 用临时测试程序连接本工作树的切片库，通过 `Print::process`、`Print::export_gcode` 比较修改前后。对照组用标签版的碰撞计算实现。输入为单个 48 × 32 × 18.04 mm 台阶，台阶顶高 6.04 mm，原姿态居中。按原 G-code 的配置块重新切片，导出前后 581 个配置项与输入逐项相同。测试工具首次直接向默认配置反序列化时枚举映射丢失，改为单独读入并逐项克隆、断言映射有效后两组均完成。此处理只在临时测试程序中使用。
- 机型 MyMarlin 0.4 nozzle / EPONE Plus，PLA 1104 柠檬黄，首层 0.24 mm，常规 0.20 mm，Cura V1 气隙 0.22 mm、起始层重叠 0.10 mm。树状自动、默认样式，开启独立支撑层高，允许在模型上落脚，底部距离 0.30 mm。
- 计算台阶内部 X 43–67、Y 36–64 的首条支撑挤出，并核对线段中点和下方模型表皮重合。模型顶面 Z 7.48 mm，支撑厚度 0.20 mm。原版首条走线 Z 8.18 mm，净空 0.50 mm。修改后首条走线 Z 7.98 mm，净空 0.30 mm。见 `build/organic/probe/check.log` 及其同级的 `before/step.gcode` 第 22752 行和 `updated/step.gcode` 第 19439 行。该对照使用本地测试入口，未执行 GUI 手测。

### GUI 复核

本地验证工程为 `EPONE-232-Step.3mf`，未随源码提交。使用包含本分支改动的应用打开工程并保留其参数，选第 1 盘重新切片。在走线预览中查看台阶内部，Z 7.78 mm 应无树根，Z 7.98 mm 应开始出线。将重叠改为 0 并重切，台阶顶面和树根打印高度应为 7.58 和 8.18 mm。恢复 0.10 后复核初始结果。如有偏差，保留工程、导出文件和对应层截图。上述结果来自台阶测试件。原模型未重切，未做实机打印。
