# 筏层各物理层共用首层切缝

## 当前执行状态

Orca `master` 的 `8e43ea2443` 加已有未提交的轮廓、共享和分盘改动。本次已完成分块修正、两种语言的提示、回归用例及本地验证。未提交、未部署。GUI 手工预览和实机附着仍待验证。

## 行为与范围

- GUI 工艺高级模式「筏层 → 筏层形状 → 筏层分块」和 CLI 加载工艺、对象覆盖后，均在 `Print::process` 中通过 `RaftMerge` 调用 `plan_raft_geometry`。
- 原来每层独立比较尺寸。基底连通而上层内缩或分离时，上层可能小于 40 mm，导致底部切缝被上层填上。现在仅首层按连通区域和长宽比决定分块。以平台内实际挖去的区域为切缝，逐层从各自轮廓中扣除。上层没有材料的地方保持空白。未投影整盘延长线，独立小岛不会被误切。
- 日志中 `cuts` 为共用方案的刀数，未与切缝相交的上层记 0。各层可以有不同数量的岛，是否贯通以走线为准。
- 保留分盘、首层短连接、原有同高度支撑避让、平台限制和分块关闭时的逻辑。未对模型或支撑新增绕缝处理。XMaker 的[支撑跨缝样本](../../../doc/print_settings/support/xmaker_support_scope_review_20260921.md)有 5 条挤出线跨缝。[临界尺寸对照](../../../doc/print_settings/support/xmaker_raft_deep_review_20260921.md)中顶部可以保持连片。本次让 Orca 的筏层共用切缝是针对实际需求的调整。

## 构建与验证身份

本机工作目录为 `/Users/liwei/Desktop/wiseBeginner/projects/slicer/orca-slicer-soft`。临时日志根目录为 `/private/tmp/epone-raft-through.EIgl38`。应用在 `build/arm64/src/Release/OrcaSlicer.app`，使用链接到仓库 resources 的资源目录。以下 SHA-256 对应最终 arm64 Release。

| 项目 | SHA-256 |
| --- | --- |
| 修改前 `git diff HEAD -- src tests localization` | `0a5f9ddce02a0076db2e7f00adf9081b06e8c239a7ee855a07ae8faa49c4d644` |
| 修改后同一命令 | `7996ad72c20b9b003134a4b5ba0ea0bab0b1b2cb5155d24ff16114f16ef3adc0` |
| OrcaSlicer | `97481ffd6c6afdfcd4fa9c85a49524e3ca0701f2401767dfa4ae4d51bf95409d` |
| fff_print_tests | `da135603e5bd9c81f9b70956177657b2f1af628137701e7bc246df0213cd6544` |
| 简中 MO | `44e9065e9595541bc37f2eaf33be9d63989f89d55092b5d91e0ef8a784c1d96f` |

1. 首轮修改几何和测试，构建与 116 项回归通过。复核发现参数提示仍写各阶段独立，更新英中提示并重编。最终 `cmake --build build/arm64 --config Release --target OrcaSlicer fff_print_tests --parallel 6` 退出 0，见 `build-final.log`。原有数值转换警告未动。简中 `msgfmt --check-format` 和从应用资源按英文键查译均通过。
2. 从 `resources` 运行 `../build/arm64/tests/fff_print/Release/fff_print_tests.app/Contents/MacOS/fff_print_tests '[Raft],[SupportMaterial],[TreeSupport]' --reporter compact`，退出 0，116 个用例、166302 次断言通过，见 `final/tests.log`。含边长 40.5 mm 内缩临界、偏心小岛、真实挤出覆盖和关闭恢复。
3. 使用已下载的 11 盘线上 EPONE 系列预分盘输入，在临时目录 `final` 执行 `compare.py`、关闭分块对照 `run(41, 'off')`、`measure.py`、`all_gaps.py` 和 `report.py`。输入来自本机 `/private/tmp/epone-layout.fCtCXK/prod*/on/args.json`，复用同盘 `same_on` 或 `same_off` 的机器参数和旧输出。保留对象位置、缩放、旋转和对象工艺，`--slice 0 --auto-plate 0 --arrange 0 --orient 0`。未接入测试环境或写入线上服务。
4. 11 盘均输出 G-code，8 盘有首层切缝，3 盘未触发。沿用本机 `/private/tmp/epone-seams.BDT2xB` 导出的首层实缝和各层轮廓交集作参考，用新旧 G-code 的线宽和正挤出线段扫掠测量交叠。8 盘的 16 个中间层、16 个顶层切缝内的交叠均为 0 mm²。首层仅有一盘测得 0.00434 mm² 微小交叠，修改前后相同。首层短连接仍共 15 条。详见 `final/all_gaps.log` 与 `final/report.log`。

## 样本复核与限制

- 小鲸鱼样本 41 其中一个基底岛约 48.07 × 64.25 mm，缩到中间层后各岛均小于 40 mm。主组分块日志从 4/0/0/0/0 变成 4/4/4/4/4。另一组保持全 0。第 2 至 5 层切缝内覆盖由 36.706、36.609、75.513、75.557 mm² 降到 0。关闭分块对照的首层及后续挤出指令签名与原版本一致。
- 11 盘中 10 盘首层挤出签名一致。样本 510 未触发切缝，但树状支撑场景首层轮廓在重复切片时变化。关闭分块和平滑再切 5 次仍有波动，见 `final/repeat.log` 与 `final/repeat-off.log`。本次未修改支撑生成。
- 切缝可能经过模型或支撑脚。样本 0 的支撑脚与筏顶挤出带的投影交叠约从 154.31 降到 135.63 mm²。数值描述二维覆盖，实机底面缝痕和细脚附着需试印。没有从参考样本推断所有版本均无保护。

## GUI 验证清单

使用上述新应用，简体中文，EPONE、0.4 mm、PLA、冷板、逐层打印。新建 32 × 32 × 0.8 mm 的方块，置于平台中央，关闭支撑、裙边和 Brim。工艺选 Cura 风格 v1，Orca 轮廓，基底／中间／顶部层数分别为 1／2／2，外扩分别为 6／2／2 mm，参考尺寸 40 mm，缝宽 0.8 mm，平滑为 0。无对象覆盖。

| 操作 | 预期 | 自动化对照 | GUI 状态 |
| --- | --- | --- | --- |
| 关闭分块，切片后在预览逐层只显示第 1 至 5 层 | 五层均无放射切缝 | 五层方块禁用对照 | 待测 |
| 开启分块，悬停检查中英文提示，重新切片，在俯视图逐层查看 | 提示说明首层确定切缝。底层约 44 mm，上层约 36 mm，切缝位置一致，外轮廓仍各自内缩 | 五层方块用例与样本 41 | 待测 |
| 关闭后再切片，重新开启、保存项目并重开切片 | 关闭时切缝消失，重开后恢复，模型位置不动 | 开关、缓存回归与样本 41 关闭对照 | 待测 |

如出现差异，保留项目 3MF、导出的 G-code.3mf、分层俯视截图及当次日志的 `[Raft][Geometry]` 部分，注明显示层号和使用的应用版本。
