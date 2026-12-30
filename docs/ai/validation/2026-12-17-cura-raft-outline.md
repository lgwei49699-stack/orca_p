# Cura 筏层轮廓类型验证

## 2026-12-30 Orca 风格圆角外扩

本轮实现、自动化与 CLI 验证已完成，GUI 与实印待验。基准为 `master` 的 `1f5fd8cf53`，开始时工作区干净。仅对 Cura V1 的 `model` 在分块前按各阶段外扩量修圆外角。保留其他轮廓、分块规则、落脚区来源和预设。GUI 工艺或对象覆盖与 CLI 解析的有效配置均由普通或树状支撑传入 `make_cura_raft_outlines`。历史 `model` 工程重新切片时也会使用圆角。

本机 arm64 Release 构建树已核对。旧版 9 组 CLI 方形件切片已成功，原始数据在 `before`。已修改共享外扩并增加分阶段外角回归用例。第一轮成功运行 `cmake --build build/arm64 --config Release --target OrcaSlicer fff_print_tests libslic3r_tests --parallel 3`（build.log），随后核对 `[Raft]`（raft.log）与 CLI 走线。诊断目录为 `planning/raft/round-20261230`，GUI 和实印未执行。

首轮轮廓 5 例和 libslic3r 筏层 33 例通过。完整 FFF 筏层有两例失败，删除邻居恢复的独立路径和分块导出的缓存均遗漏了路径简化。仅补简化备份会使二次合并读到不同的挤出范围，第二轮未通过（`raft2.log`），已撤销该做法。第三轮在首次合并前对 Orca 风格独立路径完成一次简化，保留平台保护。沿用上述构建命令，两套测试日志为 `raft3.log` 与 `arrange3.log`。

### 构建和验证结果

本机仓库 `/Users/liwei/Desktop/wiseBeginner/projects/slicer/orca-slicer-soft`。下列路径相对仓库根目录。未提交，构建目录 `build/arm64`，Release 应用为 `build/arm64/src/Release/OrcaSlicer.app`，资源指向本仓库。最终构建退出 0。诊断目录下 `current3.sha256` 记录应用、测试和输入摘要。应用主程序 SHA-256 为 `5fd9f506bcc87cb1613fb63cfd5c23d9be227cb8635da833391dc402d8ec737a`。

- `fff_print_tests '[Raft]' -r compact` 通过 115 例、167352 条断言。新增用例在开启和关闭分块时，检查三个阶段的直边距离与 45° 方向的内外采样点。保留原有邻居删除、缓存、普通及树状支撑、禁区和分块断言。
- `libslic3r_tests '[Raft]' -r compact` 通过 33 例、2306 条断言。另跑 `fff_print_tests '[SupportMaterial]~[Raft]' -r compact`，通过 7 例、157 条断言（`support-other.log`）。
- 诊断目录内 `slice.py` 使用 `dist/wise-presets-20261214/cli` 的 EP3Plus 三份配置副本。以单个 80 × 35 × 1.2 mm 方形件隔离底面形状，关闭支撑，PLA、0.4 mm、Cura V1、1／2／2 层，分块参考尺寸 40 mm、缝宽 0.8 mm、平滑 0。每组完整命令见 `before` 和 `run3` 对应子目录的 `command.txt`。机型禁区只有占位点 `0x0`，前后均记录无法生成禁区三角形。各次切片返回 0，结果 JSON 无切片警告，真实禁区由自动化另验。
- `python3 verify.py run3` 逐组比对 9 对 G-code、3MF 内嵌文件与导出配置，结果在 `verified.log`。各组模型正挤出 XY 路径保持，前五层及模型第一层 Z 依次为 0.32、0.62、0.92、1.12、1.32、1.97 mm。Cura 风格与倒角矩形各自开关分块、Orca 零外扩共 5 组 G0 至 G3 运动指令逐行相同。
- 缺省轮廓与显式 `model` 输出一致。基底外扩 3 mm、线宽 1 mm 时，整张和分块的左下外墙中心线均约 R2.50 mm。分块中心半径 3 mm 内的 5 个端点不变。另测 10／7.5／5 mm 外扩、基底线宽 1.6 mm、间距 3 mm、1 圈墙的分块件，自动摆放时模型旋转，未直接与 X-MAKER 的坐标比较。
- `reopen.py` 在 CLI 重开 `run3/model0` 和 `run3/model1` 两份工程并关闭自动摆放及旋转，复切第 1 盘，两组 G0 至 G3 均与首次切片逐行一致（`reopened.log`）。用 `chart.py` 从首层正挤出坐标绘制本机诊断图 `raft-comparison.png`。

### GUI 手测清单（待验证）

1. 使用上面的 Release 应用打开诊断目录 `run3/model0/square.3mf`，选择工程内预设，确认单盘、单件、101 × 101 mm 平台，EP3 Plus 0.4 nozzle、通用 PLA、0.20mm 通用。保持原位置与方向，不加对象覆盖。进入高级工艺的“筏层 → 筏层形状”，选择“Orca 风格”，外扩 3／2.5／2 mm，基底线宽 1 mm。
2. 重新切片并单层查看基底。确认四角向外圆滑。仅打开分块，复切并与 `run3/model1` 对照，查看外框圆弧、切缝和中心尖端。将分块关回，确认恢复整张圆角轮廓。
3. 依次切换为 Cura 风格、倒角矩形、Orca 风格并各自重新切片。对照 `run3/cura0`、`run3/rectangle0` 与 `run3/model0`，检查直边包络、45° 倒角和恢复的圆角。将 Orca 风格的三个外扩都改为 0 后复切，核对无额外圆角。恢复外扩，保存重开并重新切片。
4. 如复现差异，保留程序路径、复现时段、参数页、同一物理层截图、项目 3MF 和导出 G-code。实机翘边、拆除和底面质量需分别确认。

## 2026-12-17 三种轮廓的历史记录

## 构建与自动化

- 在 `master` 的 `ff64d3504` 基础上验证本次轮廓改动。构建目录为 `E:\workspaces\Orca\Orca_gfd\orca-slicer\build`，VS 2022 x64 Release。GUI 和 CLI 使用同一份 `src/Release/orca-slicer.exe` 和同目录的 `OrcaSlicer.dll`。本机另有构建、模型检查和界面改动，未纳入本次提交。下文路径从仓库根目录解析，诊断目录 `build/diagnostics/raft-outline-20261217` 中的本地输入、日志和输出不入库。
- 启动器、DLL 和 `build/tests/fff_print/Release/fff_print_tests.exe` 的 SHA256 依次为 `61a208f024b38566da8d1f404c6c57d0cd98b39627849067acc51131cc8ac5aa`、`4fdcd05f8e858f9cdb4d44f64ae8592f1fd96d29b8379c34f5a7ecf64bf2f990`、`2189a8e8e70ad7069bf799a60958c7487ad35518a9432c89e108e30f9a2768c0`。已更新简体中文 MO，`msgfmt --check-format` 和资源读取通过。
- 先构建 `libslic3r`、`OrcaSlicer_app_gui` 和 `COPY_DLLS`。Windows 测试目标首次编译遇到 Boost.Regex 的 Win32 NLS 类型缺失，随后遇到 BCrypt 链接错误。测试进程设 `CL=/MP3 /DBOOST_REGEX_NO_W32=1 /DBOOST_REGEX_USE_CPP_LOCALE=1`、`LINK=/DEFAULTLIB:bcrypt.lib`，以 MSBuild 构建 `build/tests/fff_print/fff_print_tests.vcxproj`，参数为 `/p:Configuration=Release /p:Platform=x64 /p:BuildProjectReferences=false`。
- 初次全筏层测试有 5 例因 Windows 临时文件仍打开而失败，另有 1 例 Klipper 标签失败。测试显式关闭流、指定非 BBL 机型后通过，保留原有断言。最终 `[SupportMaterial][Raft][Outline] --reporter compact` 通过 4 例、511 条断言，提交前 `[Raft] --reporter compact` 通过 94 例、100960 条断言。日志为 `chamfer-name-outline.log`、`prepush-raft.log`。
- 回归覆盖旧配置、三种轮廓、逐层重切和切回、普通／细树／有机支撑、平滑和分块、圆床及禁区。轮廓仅影响 Cura 风格 v1 的 XY 路径，原有气隙和首层下压规则不变。

## CLI 路径核对

诊断目录中的 `L-44x40.stl` 是由 44 × 12 mm 横臂和 14 × 40 mm 竖臂在左下角对齐并合并的 L 形件，厚 1.2 mm。以下命令使用本地工艺和材料。在三个独立输出目录中分别传入 `model`、`cura`、`rectangle`，再与通过工艺 JSON 设置相同轮廓的结果逐行比较。

```powershell
$d = (Resolve-Path 'build/diagnostics/raft-outline-20261217').Path
foreach ($type in 'model', 'cura', 'rectangle') {
    $out = Join-Path $d "check-L-$type"
    New-Item -ItemType Directory -Force -Path $out | Out-Null
    & 'build/src/Release/orca-slicer.exe' --datadir "$d/userdata" --load-settings "$d/machine.json;$d/model.json" --load-filaments "$d/filament.json" --arrange 1 --orient 0 --ensure-on-bed --raft-mode cura_v1 --raft-outline-type $type --raft-segmented 0 --slice 0 --outputdir $out --export-3mf "L-$type.3mf" "$d/L-44x40.stl"
}
```

- 三组 G0 至 G3 指令各为 3565、3435、3503 条，逐组与工艺 JSON 切片一致。最终名称为 Orca 风格、Cura 风格、倒角矩形。旧预设缺键时与 `model` 一致。传统筏层切换该参数后挤出路径不变。
- 对 EPONE Plus 两盘 3MF 的第 1 盘，用原工程和显式参数 `--raft-mode cura_v1 --raft-outline-type rectangle --raft-segmented 1 --raft-chunk-size 40 --raft-chunk-gap 0.8 --raft-smoothing 0 --slice 1` 分别切片，120874 条运动指令完全一致。改成 `--raft-outline-type cura --raft-segmented 0` 后导出配置相应改变，运动指令为 119387 条。见诊断目录下 `cli-usage` 中各组的命令与输出。
- 斜切版此前还完成 12 组切片，均返回 0，3MF 内嵌 G-code 与对应的 `plate_1.gcode` 一致。EPONE 禁区字段为单点 `0x0`，日志另有无法生成禁区三角形的提示。L 形件和圆脚件在三种轮廓下的筏层 Z 均为 0.30、0.60、0.80、1.00 mm，模型首层 Z 为 1.51 mm，各自的模型挤出段 XY 和 E 一致。
- 圆脚件 `ThreePads.stl` 尺寸为 62 × 49.5 × 1.2 mm，外扩 5／4／3 mm，底层线宽 1.6 mm、间距 3 mm、墙数 1。倒角矩形四角各一条斜边，沿 X、Y 均退让约 3.53 mm，差值不超过 0.001 mm。重新导入 `final-pads-cura/pads-cura.3mf` 与 `final-pads-rectangle/pads-rectangle.3mf` 后关闭重新摆放、切片，配置及 G0 至 G3 指令保持一致。

## GUI 已核对及待验证项

已在简体中文客户端打开上述 EPONE Plus 工程，确认“筏层 → 筏层形状”显示“倒角矩形”，气隙 0.22 mm。未确认该工程预览完成。下列交互、英文界面和实机效果待验证。

1. 使用本目录构建的 `build/src/Release/orca-slicer.exe`，以简体中文打开新工程，选择 EPONE 0.4 nozzle、EPONE-PLA Overhang @EPONE、0.20mm Standard @EPONE。导入上述诊断目录的 `L-44x40.stl` 一件，尺寸 44 × 40 × 1.2 mm，底面朝下，保持方向，置于 120 × 100 mm 盘中心。不要对单个对象覆盖工艺。
2. 进入工艺高级模式，选择“筏层 → 筏层模式 → Cura 风格 v1（新增）”，在“筏层形状”中确认“筏层轮廓类型”默认为“Orca 风格”。基底／中间／顶部层数为 1／1／2，外扩 3／2／1 mm，普通支撑关闭，裙边圈数为 0，无 Brim，不分块，平滑 0。传统模式应隐藏该行。
3. 每次只切换轮廓并重新切片。依次选择 Orca 风格、Cura 风格、倒角矩形、Orca 风格，逐层预览前四层及模型首层。L 形缺口应依次保留、以直线跨过、填成倒角矩形、恢复原样。模型第一层 Z 不变。改为倒角矩形后保存 3MF，关闭再打开，确认选项与路径保留。另可直接打开上述圆脚件的旧版长方形 3MF，复查四个 45° 斜边。切换英文应显示 Raft Geometry → Raft outline type，选项为 Orca-style、Cura-style、Chamfered Rectangle。
4. 靠近平台边缘重新切片，检查没有越界挤出。若有异常，记录使用的程序路径、操作时间、参数页及首层截图、项目 3MF、导出 G-code 和对应时间段的日志。实机附着与拆除效果需分别验证。
