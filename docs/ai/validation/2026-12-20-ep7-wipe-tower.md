# EP7 擦料塔外框定位验证

## 当前执行状态

在 `codex/ep7-wipe-tower-237` 从 12c53766dd 快进至同树的 38 发布提交 e2745c4d3d。仅回移 [OrcaSlicer #12267](https://github.com/OrcaSlicer/OrcaSlicer/pull/12267) 中适用于本分支的擦料塔重复 XY 修复。GUI 和 CLI 经同一 G-code 导出函数处理，保留现有塔位、禁区、换料和耗材参数。原始异常可在 `build/diagnostics/ep7-space-TJ5sQ4` 的 5 份 G-code 复现。

本次改动在写入移动指令前先移除局部 XY，只把改变的平台坐标写回。编译通过，288 组参数、分盘及旧版调用已通过。待以验证的修复提交打包 Linux AppImage。未做 GUI 或实机测试。

### 重复坐标回归

本次构建命令与下方初版一致，使用 `--parallel 6`。新 CLI SHA-256 为 `d8b33d25ebc7e6cadd0fa82eac4f88d9470a40ce443fab32f711faf65d7b7eba`，下方初版命令列出的两个目标均重建成功。日志在 `build/diagnostics/ep7-xy-fix/build.log`。新增 `tower-rib-repeated-xy`，使用下方分盘脚本做旧、新端对照。该分支没有上游在换料后重设 `tool_change_start_pos` 的分支，故只移植输出 XY 的修改。原 `--wipe-tower-top-right` 调用方式保持不变，普通塔位也走这段代码。

| 检查 | 本地结果 | 证据 |
| --- | --- | --- |
| 三色圆角 Rib，0.12 mm 普通层、0.2 mm 首层，宽 35 mm、清理量 30 mm³、塔 Brim 2 mm、筋宽 6 mm | 原程序复现 X = −0.922 mm，修复后塔 Brim 轨迹最小 X 为 51.110 mm，含半线宽的右上角仍为 (92,92) | group-old.log、group.log，缩小的 100 mm 测试盘 |
| 原异常场景 | 5 份共 584 条局部 XY 消失，E、F 保留。除生成时间、进度和估时外，其他指令一致 | `build/diagnostics/ep7-xy-check-Hfu8Tt/check.json` |
| 288 份 3MF 和 9 组临界排布 | 297 次切片全部成功，共 300 个 G-code。另 295 份仅生成时间变化，分盘和耗材用量未变 | 同目录 id.json、check-stats.json |
| 塔区路径 | 排除机型冲刷宏，检查 2,752,395 条带坐标移动，包含 3,628 条 E0。无异常。297 个塔脚都在禁区内并对齐 (178,178)，其余 3 盘为单色无塔 | 同目录 NOTES.md、verify.py |
| 自动化与兼容 | Catch2 59 例 4825 断言、分盘脚本 54 次调用、固定位置 64 例通过。4 组旧服务调用与 37 的非注释指令一致 | unit.log、group.log、fixed.log、legacy.log |

### GUI 对照清单

本次 macOS arm64 的可执行文件为工作树内 `build/arm64/src/Release/OrcaSlicer`，与 CLI 共用资源和 `WipeTowerIntegration::post_process_wipe_tower_moves`。手测时使用本次构建，勿用安装目录中的旧版本。

1. 打开下方按来源分盘脚本输出目录的 `tower-rib-repeated-xy/layout.3mf`，保留工程参数。此例有三件 16 × 16 × 2 mm 方块、三种颜色和一个圆角塔。不要自动排列或重新套用预设。
2. 在准备页核对 0.4 mm 喷嘴、层高及上表的塔参数，重新切片，不直接复用工程预览。查看首层塔边，打开空驶显示，确认圆角无跨盘跳线。
3. 导出 G-code，核对 `WIPE_TOWER_BRIM_START` 到 `WIPE_TOWER_BRIM_END` 的所有 XY，包括 E0。塔体原点约为 (53.930,72.789)，不得出现 X = −0.922。另存、重开并再次切片，检查同一区域。记录版本、配置和导出文件。GUI 手测与实机打印尚未执行。

以下保留初版定位时的参数及结果，供复查历史版本。

## 初版外框定位的改动与身份

以切片服务 856a740 发布记录指定的 v2.0.37 引擎 `manual-build-linux-20261219-01`（cb0d8b6c34）为基准，在独立工作树 `build/ep7-237` 的 `codex/ep7-wipe-tower-237` 上开发。合入目标为 `linux/release2_3_2`。该分支原先的 3c84107dc9 与线上版本均包含 97bc72b058 的垫层共享逻辑，但批量检查协议不同。合入保留 37 的逐件处理和 `model_checks` 输出，不引回旧的 `--model-batch-report`。未合并 master。新工作树无 CodeGraph 索引，按本分支文档和源码核对。

macOS arm64，Ninja Multi-Config Release，`build/arm64/src/Release/OrcaSlicer`，资源指向本工作树的 resources。测试时 CLI SHA-256 为 `2a5cdff9a8b69e50f666bde28cf06f7af2cc3c34a2db4189e964fa80b8561579`。以下诊断目录均相对该工作树，本地产物不入库。

## 两端接入

仅命令行按请求指定每盘局部右上角。分盘和切片都要传相同的坐标、耗材映射及工艺。以下是本次 EP7 用到的选项，数值由调用方传入。

```sh
--wipe-tower-top-right 178,178 --enable-prime-tower 1 \
--wipe-tower-wall-type rib --prime-tower-width 35 --prime-volume 45 \
--prime-tower-brim-width 3 --wipe-tower-rotation-angle 0 \
--purge-in-prime-tower 0 --enable-filament-ramming 0
```

- 右上角已包含加强筋、塔 Brim 和料线半宽。指定时优先于工程和 CLI 的塔身 XY。未指定时沿用原有定位。`--ignore-wipe-tower` 仍优先。是否出塔仍由有效用料和打印配置决定。
- 试摆按每盘用料、喷嘴、清理量、流量和间距，取首层与普通层较小值计算整行深度，留出加强筋及整圈 Brim。仅导出工程时写入预估塔身 XY。
- 共用的 Print 在换料路径生成后，用目标角减去局部挤出外框最大值，得到塔身 XY。无需二次切片。正式切片后写回当前盘的实际 XY。越界或落入禁区返回 `-2`，模型或 Brim 与塔冲突返回 `-101`。
- GUI 通过标准 3MF 坐标读取塔身位置。CLI 的固定角不持久化，GUI 不新增开关。GUI 重新自动排列或改变耗材后仍使用原有规则。耗材绑定发生变化，需重新确认分盘。单色 STL 在分盘时无法预测之后追加的颜色。

## 输入与准备

在独立输出目录用 EP7 180 × 180 mm、0.4 mm 喷嘴、Rib 宽 8 mm、额外加强筋长度 0 mm、圆角开启、冲刷间距及额外流量 100% 运行。每个 STL 分别绑定耗材，保留旧塔身 (138,128) 验证优先级。无旋转，不启用塔内冲刷和耗材尖端成型。用 2、3、4 个不同颜色的方块，覆盖固定模型位置、单盘自动排、多盘自动排。每次从原始输入重新生成，保留 3MF 和 G-code。

取各层 Prime tower 正挤出线段两端及半线宽的外包矩形。下表为实际 G-code，单位 mm。24 组的最大 X、Y 均在目标的 0.005 mm 内。平台右、后各留 2 mm。

| 用料数 | 普通层高 | 首层层高 | 最小 X | 最小 Y | 最大 X | 最大 Y |
| --- | --- | --- | --- | --- | --- | --- |
| 2 | 0.20 | 0.20 | 135.552 | 161.918 | 178 | 178 |
| 3 | 0.20 | 0.20 | 134.032 | 152.472 | 178 | 178 |
| 4 | 0.20 | 0.20 | 132.830 | 144.724 | 178 | 178 |
| 4 | 0.12 | 0.12 | 132.744 | 133.208 | 178 | 178 |
| 4 | 0.10 | 0.10 | 132.378 | 127.856 | 178 | 178 |
| 4 | 0.08 | 0.08 | 131.772 | 119.126 | 178 | 178 |
| 4 | 0.08 | 0.20 | 131.166 | 118.522 | 178 | 178 |
| 4 | 0.20 | 0.08 | 132.326 | 127.804 | 178 | 178 |

预留量与外框定位精度是两个指标。四色 0.08/0.20 时分盘预留 50 × 85.5 mm，实际 46.834 × 59.478 mm。分盘预留偏大可能减少可排空间。塔内冲刷、尖端成型、特殊换料顺序和其他机型的预留充分性未验证。切片复核使用塔外框和模型凸包，凹形模型可能被保守拒绝。

## 自动化与 CLI 结果

下列命令在独立工作树内运行，先设定 EP7 三份测试 JSON 所在目录，使用对应的 machine_ep7.json、process_ep7.json 和 filament_ep7_red.json。

```sh
cmake --build build/arm64 --config Release --target OrcaSlicer libslic3r_tests --parallel 12
build/arm64/tests/libslic3r/Release/libslic3r_tests "[Arrange],[SavedPainting]"
cli="$PWD/build/arm64/src/Release/OrcaSlicer"
base=../../planning/multicolor/multObj
python3 -B scripts/test_cli_source_group_arrange.py "$cli" --machine "$base/machine_ep7.json" --process "$base/process_ep7.json" --filament "$base/filament_ep7_red.json"
python3 -B scripts/test_cli_oversized_arrange.py "$cli" --machine "$base/machine_ep7.json" --process "$base/process_ep7.json" --filament "$base/filament_ep7_red.json" --outputdir "$(mktemp -d)"
python3 -B scripts/test_cli_model_check.py "$cli"
```

构建与各测试套件退出码均为 0。初测发现仅导出 3MF 需要检查预留边界、G-code 同名坐标重复写入。修复后重新构建，并补测只与模型 Brim 相交的情况。日志在 `build/diagnostics/`。

| 检查 | 结果 | 证据 |
| --- | --- | --- |
| Release 与 Catch2 | 59 例，4825 断言通过 | engine3.log、unit3.log |
| CLI 分盘与塔 | 53 次调用，含按色多盘、单色、旧 XY、忽略、非零角、边界、禁区、冲突和仅导出工程 | group4.log 及各用例 result.json |
| EP7 实切 | 24 组，读取全层挤出线段，均通过 | ep7-3.log、各目录 check.json |
| 重新导入工程 | 7 组，含仅切第二盘、重排、覆盖坐标和不传参数回读 | reopen3.log |
| 超大件分盘 | 184 次调用通过 | oversize3.log |
| 37 批量模型检查及修复 | 130 例通过 | model3.log |

## GUI 操作清单

| 场景 | 具体操作顺序 | 预期结果 | 对应 CLI 证据 | GUI 实际结果／状态 |
| --- | --- | --- | --- | --- |
| 四色回读 | 从 ep7-3.log 对应目录打开 multi-4-0.08-0.2-138-128-0/layout.3mf，保留工程配置，查看首层预览 | 塔脚在右后角，含 Brim，与两边各相距约 2 mm | ep7-3.log | 待验证 |
| 保存重开 | 使用同一工程，保持耗材和层高，不自动排列，另存后重开并重新切片 | 塔身坐标约为 (137.083,123.761)，预览无重叠 | reopen3.log | 待验证 |
| 两盘 | 打开 group4.log 对应目录的 tower-color-plates/layout.3mf，逐盘切换预览 | 两盘用料和塔深不同，100 mm 测试盘的塔脚均止于 (92,92) | group4.log | 待验证 |

## 用户回传与复核

尚无 GUI 操作日志或实机数据。复核时记录所用构建、工程、操作顺序及输出 G-code。

## 初版定位时的结论

macOS arm64 自动化和 CLI 通过。Linux 构建、GUI 手测、实机打印、服务接入和发布未执行。此变更未调整机器预设、服务模板、分盘接口或前端。
