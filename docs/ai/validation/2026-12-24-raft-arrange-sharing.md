# 共享垫层的模型间距与分块

## 当前执行状态

在 Orca `master` 的 `8e43ea2443` 和已有筏顶落脚、轮廓改动上完成。arm64 Release 已构建，159 个自动化用例通过，已核对 CLI 实际分盘、切片与路径。未提交。GUI 操作、保存重开、Linux 打包和实机打印未执行。

**实切建议** 原尺寸双船按模型净距 13 mm 可同盘共享、完成分块和切片。2 mm 可同盘摆放，但此方向的两个树状支撑互相穿插，无法导出。不要把分盘成功当作打印放行条件。

## 最终构建与自动化

本机根目录为 `/Users/liwei/Desktop/wiseBeginner/projects/slicer/orca-slicer-soft`。本轮未修改工程输入或预设。GUI 与 CLI 共用 `src/libslic3r/ModelArrange.cpp` 和 `Arrange.cpp` 的对象准备及摆放、`Print::process` 的共享与连接。应用的 Resources 指向本仓库 `resources`。缓存中的版本标记不作为源码身份，以下为实际差异和二进制哈希。

| 项目 | SHA-256 |
| --- | --- |
| `git diff HEAD -- src tests localization` | `0a5f9ddce02a0076db2e7f00adf9081b06e8c239a7ee855a07ae8faa49c4d644` |
| 应用 | `1216b85d5ac5e71b1f81d2005fac2e338b77f54117e9fb1de406a2a24a02e301` |
| libslic3r_tests | `010d933a4c983310b802ec89d6442142a64699f002c4629b9359c87f10205ad7` |
| fff_print_tests | `1fe23a31e825fc37da32ab4d08004cc197d353214abfbb564ed9a24d8605b099` |
| 中文 MO | `12ac3f6bd58f6b1e4d7f9d17938fbe23f4c709633714bffaa235f1904ad7d68c` |

```sh
cmake --build build/arm64 --config Release --target OrcaSlicer libslic3r_tests fff_print_tests --parallel 6
(cd resources && ../build/arm64/tests/libslic3r/Release/libslic3r_tests.app/Contents/MacOS/libslic3r_tests '[Arrange]' --reporter compact)
(cd resources && ../build/arm64/tests/fff_print/Release/fff_print_tests.app/Contents/MacOS/fff_print_tests '[Raft],[SupportMaterial],[TreeSupport]' --reporter compact)
```

最终构建和两组测试均退出 0。分盘 45 例 3477 条断言，筏层与支撑 114 例 166351 条断言。含 100 / 180 mm 床、固定物、禁区、混排、显式和自动支撑间距、关闭共享及开关恢复、临界净距 29.9 / 30 / 30.01 / 30.1 mm、绕障、移动、删除与缓存重算。日志在 `/private/tmp/orca-raft-gap.XDeH12` 的 `build3.log`、`arrange3.log` 和 `raft3.log`。

## CLI 实测

示例均在 `/private/tmp/orca-raft-gap.XDeH12/final`，文件为本机临时测试副本，不进入源码仓库。以 EPONE Plus、120 × 100 mm 平台、0.4 mm 喷嘴、EPONE-PLA Overhang、逐层打印、树状自动仅构建板支撑进行测试。Cura v1、Orca 风格、基底 / 中间 / 顶面为 1 / 2 / 2 层，外扩 6 / 2.5 / 2 mm，平滑 6 mm，缝宽 0.8 mm。原尺寸双船用 40 mm 分块，半尺寸用 20 mm 显示切缝。间距是模型外沿间距，补线则另按首层垫层外沿之间的间隙判定。

```sh
APP=/Users/liwei/Desktop/wiseBeginner/projects/slicer/orca-slicer-soft/build/arm64/src/Release/OrcaSlicer.app/Contents/MacOS/OrcaSlicer
DIR=/private/tmp/orca-raft-gap.XDeH12/final
OUT=$(mktemp -d)
cd "$OUT"
"$APP" --debug 4 --outputdir "$OUT" --arrange 1 --auto-plate 1 --orient 0 --allow-multicolor-oneplate --ignore-wipe-tower --arrange-raft-sharing 1 --arrange-spacing 13 --slice 0 "$DIR/boats.3mf"
```

只导出变换时把 `--slice 0` 换成 `--export-model-transforms`。比较原位置时用 `--arrange 0 --auto-plate 0` 和下表样件。各次使用独立输出目录。脚本与日志见 `cases.py`、`actual.py`、`extra.py`、`extra2.py`、`verify.py`、`auto3.log`、`verify.log` 及各输出目录的 `run.log`。

| 样件与 SHA-256 前 16 位 | 本轮结果 |
| --- | --- |
| `boats.3mf` 0bf53007b7b8901e | 两个原尺寸 60 × 31 × 48 mm 独立对象。默认估算为每侧 12 mm，自动分为两盘。2 mm 共享得到一盘，Y 为 66.502 / 33.498 mm，与关闭垫层及关闭分块的两组坐标一致。仅关闭共享则两盘。2 mm 自动实切仍有真实支撑冲突，退出 155，JSON 为 -101，未输出 G-code。11、12、13 mm 均同盘完成切片，合并为一组五层。 |
| `cubes.3mf` 20b3aba10c05e77e | 两个 20 × 20 × 4 mm 方块手动净距 2 mm 排布后中心相距 22 mm，同盘实切合并一组五层。 |
| `pair-26.3mf` 552798a884ff7718 | 两个缩放 50% 且绕 Z 转 90° 的独立船，中心距 26 mm。基底相交，按一组处理并分块。 |
| `pair-44.3mf` 7b4775f44e7ed3d8 | 同样两船中心距 44 mm。基底间隙约 9.38 mm，首层一条 1 mm 宽斜线，第二到第五层不跨空隙。关闭分块后无连接。 |
| `pair-76.3mf` 316c716dd5dcd7c7 | 中心距 76 mm，基底间隙约 41.06 mm，各自分块。五层均无跨空隙挤出。 |
| `copies.3mf` 89a86334e18b3ae3 | 一个对象的两个副本，中心距 44 mm，实际 G-code 只增加一条首层线。仍共用对象路径，不按独立对象合并重叠面。 |

对三个半尺寸样件逐个比较开启与关闭分块的 G-code，核对首层实际挤出及后四层，首个筏上支撑落脚和模型起始路径保持一致。11–13 mm 是本样件对照值，不能视作所有模型的安全距离。

## GUI 复核清单

1. 从 `/Users/liwei/Desktop/wiseBeginner/projects/slicer/orca-slicer-soft/build/arm64/src/Release/OrcaSlicer.app` 打开上述 `boats.3mf` 工程，使用工程工艺和两件独立对象。选择「准备 → 自动摆放选项 → 分盘时允许共享垫层」，输入 13 mm 后自动摆放并切片。核对同盘五层共享垫层、模型位置和支撑落脚。2 mm 仅验证摆放及冲突提示，不打印。
2. 打开 `cubes.3mf`，指定 2 mm 后自动摆放，确认同盘并切片成功。切换共享开关后再次自动摆放，观察独立模式保留完整外扩。恢复原设置。
3. 分别打开三份 `pair-*.3mf` 并保持原位，逐层查看第一层和第二至第五层。切换「工艺 → 高级 → 筏层 → 筏层形状 → 筏层分块」，检查上表三种结果。保存副本后重开，再移动近距船使筏间隙超过 30 mm 并重切，旧线应消失。
4. 如有差异，保留当次工程与导出的 G-code.3mf，记录预览层号和 `~/Library/Application Support/OrcaSlicer/log/` 中对应日志。

## 初始对照

原有轮廓修改、基线程序及测试见[轮廓验证](2026-12-24-raft-footprint.md)。本机 arm64 Release 应用 SHA-256 为 8b4af4184aa0b59b199d5b07cd971802111bd2631a581379eb1dd144e46bfe71。
在 /private/tmp/pack-raft-test.KAWy3G 中，boats.3mf 含两个独立原尺寸 3DBenchy。开启树状支撑时，自动间距有无垫层均为两盘。指定间距 2 mm 后，无垫层为一盘，Cura V1 两盘。test-cura-2 与 test-support-only-2 保存修改前日志与变换。分盘结果仅说明摆放，另需核对支撑冲突和切片。

## 切片与首轮构建

按用户确认，近距离仅在首层补一条连接线，远距离分开。用之前提到的 30 mm 作为外沿净距上限。在 master 现有轮廓代码上复用本地独立工作树中首层连接、分块开关、恢复和按实例出线的相关修改，限制最短间距与避障换点后的跨度。两组间不填整片空白。不开分块不补线。GUI 与 CLI 共用 Print::process。未引入新工艺键。

已运行 cmake --build build/arm64 --config Release --target OrcaSlicer libslic3r_tests fff_print_tests --parallel 6。构建记录 /private/tmp/orca-raft-gap.XDeH12/build1.log。分盘与新增测试在后续构建中完成。

首轮构建退出 0。分盘修改沿用按对象判断的支撑估算，参与共享时排除筏层扩张，手动使用指定间距。独立布局保留原约束。GUI ArrangeJob 和 CLI 单盘、多盘共用准备与候选校验。补充显式 2/5 mm、自动支撑、固定项与共享开关、近远分块、避障和重切测试。基线原尺寸双船中心距 33 mm 切片触发 155 路径冲突，见 old-tight/run.log，不能以分盘成功代替实切。
运行 cmake --build build/arm64 --config Release --target OrcaSlicer libslic3r_tests fff_print_tests --parallel 6，日志 /private/tmp/orca-raft-gap.XDeH12/build2.log，随后从资源目录运行 [Arrange]、[Raft] 和支撑回归，核验 3MF 实切。

第二轮构建退出 0。45 个分盘用例通过。分块连接初测三组差异。30 mm 轮廓边界的两条墙各有 0.002 mm 内缩，已计入间距换算。斜向避障覆盖可走通和实际跨度超限两种情况。缓存重放的两端坐标完全相同，原有基底路径并集面积差小于 0.00006 平方毫米，改为逐实例严格核对线段端点及基底 0.001 mm 轮廓容差。临时探针 11 例 699 断言通过。不同已开启的分块尺寸或缝宽继续独立预留。
运行 cmake --build build/arm64 --config Release --target OrcaSlicer libslic3r_tests fff_print_tests --parallel 6，日志 /private/tmp/orca-raft-gap.XDeH12/build3.log，随后从资源目录运行 [Arrange]、[Raft] 和支撑回归，核验 3MF 实切。

## 文档与资源核对

`git diff --check`、中文 PO 编译检查和新 MO 提示匹配通过。按本轮源码、已有轮廓改动和相关文档建立临时 Git 索引，`python3 scripts/check_ai_module_docs.py --staged` 验证 15 个模块无问题，未修改仓库真实暂存区。工作目录 `--all` 另报 resource-ui 指纹差异。对比 HEAD 确认该模块仅多出工作开始时已有的未跟踪样件 `resources/handy_models/3DBenchy1.3mf` 和 `resources/handy_models/3DBenchy_epone.3mf`，未改动两份样件或该模块记录。
