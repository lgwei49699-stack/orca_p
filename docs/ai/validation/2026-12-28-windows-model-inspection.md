# Windows 编译与完整自交检测回归

基准为 master `db8a5b5222`。本次从 `1b2f8e075b` 中仅撤回完整检测的算法变化。仅在 Windows 给 `libslic3r` 额外链接 CGAL 并优先包含选定版本的头文件，保留按需复制 OpenSSL 3 DLL 的处理。独立验证工作树未建 CodeGraph 索引，按当前源码和模块文档核对。

## 收窄 Windows 依赖范围

将 `1b2f8e075b` 给 `libslic3r` 加入的 CGAL 直接链接及头文件优先级限定为 Windows。保留所有平台原有的 `libslic3r_cgal` 配置，完整自交检测仍与 `dde2535d7c` 一致。Windows 重新配置后，`libslic3r.vcxproj` 与 `libslic3r_cgal.vcxproj` 的 SHA-256 均与限定前相同，增量构建后的启动器、应用 DLL 和测试程序哈希也保持一致。macOS 重新编译了主库并重跑下列测试。Linux 仅核对配置，未构建。

## 结果

已核对 [Windows 旧记录](2026-12-11-windows-rebuild-launch.md)。Windows x64 和 macOS arm64 的 Release 应用、测试构建与模型专项回归通过。Windows CLI 须在本次已验证的登录用户会话运行。虚拟机的 SYSTEM 会话异常见下文。未改服务端、打包分支和线上镜像。

## 构建复现

Windows 在仓库根目录执行以下命令，前缀复用本机已构建的依赖。此虚拟机使用 ARM64 宿主编译器，输出为 x64。

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:/WindowsCode/orca-slicer/deps/build/OrcaSlicer_dep/usr/local -DSLIC3R_STATIC=ON -DBUILD_TESTS=ON -DSLIC3R_GUI=ON -DCMAKE_BUILD_TYPE=Release -DSLIC3R_MSVC_COMPILE_PARALLEL=ON -DSLIC3R_MSVC_PDB=OFF
cmake --build build --config Release --target libslic3r_tests OrcaSlicer_app_gui COPY_DLLS --parallel 2 -- /p:PreferredToolArchitecture=arm64
```

## 修改与初次配置

- 完整检查恢复为 `dde2535d7c` 的 `ModelInspection.cpp`，文件 Git 对象为 `3df639330af56a960bc77e04cf6c86d9b06e0667`。非流形边曾导致全件转入手工枚举，反向重复面在两条路径的计数也不一致。新增测试覆盖两种拓扑与独立真交叉。Windows 宏冲突用局部变量 `first_vertex` 解决，未使用强制包含或取消系统宏。
- 在 Windows 11 ARM64 虚拟机的独立目录 `C:\WindowsCode\inspect1228` 使用 VS 2022，MSVC 19.44.35228，目标 x64，CMake 3.28.6，CGAL 6.2.1，MeshLib OFF。保留既有工程，使用其依赖前缀。初次配置找到项目自带的静态 OpenSSL 1.1.1w，随后在 `find_file` 强制要求 `libcrypto-3-x64.dll` 时失败。调整为动态 OpenSSL 3 才复制并登记这两个文件，保留缺文件报错。第二次配置成功，未切换 OpenSSL 版本。源码与测试文件均以 SHA-256 对照。
- macOS arm64 Release 使用同一源码、CGAL 6.2.1 和 MeshLib ON。在工作树 `.worktrees/OrcaSlicer-master-merge232-hdOBnFUj` 的 `build/diagnostics/windows-inspection-1228` 保存初次验证日志，`windows-only` 子目录保存限定后的复验日志，均不入库。
- 对照两端源码、测试、依赖脚本和资源共 14,891 个文件，SHA-256 全部相同。Windows 实际编译使用静态 1.1.1w。另用独立 CMake 工程提取本次运行库复制函数，在 Windows 通过五项配置测试。静态 1.1.1w、声明静态目标的 3 和显式静态选项的 3 均不复制，动态 3 复制并安装两份测试文件，动态 3 缺库时正确拒绝配置。该测试只校验复制和清单，未使用动态 3 编译应用。

## Windows 链接

首次链接 `libslic3r_tests` 时，静态 `libcrypto.lib(e_capi.obj)` 缺少 `CertOpenStore` 等七个证书接口。原先仅 libcurl 传递 `crypt32`，测试程序不经该依赖。将 `crypt32` 加入 Windows 的 `libslic3r` 私有链接列表，重新配置并编译。macOS 重新生成后，应用及测试程序的 SHA-256 均保持不变。

Windows 测试程序首次链接成功后，检测及阶段报告 49 例通过。扩展回归中 `Reconstruction eligibility never clears unsupported data` 的五个分支全部预期 `unsupported`，与关闭 MeshLib 的构建不符。既有 `validate_reconstruction_options` 先判断 SDK 可用性，随后才判断对象资格。仅调整旧测试，SDK ON 要求 `unsupported` 且原因与资格判定一致，SDK OFF 要求 `failed` 且明确报告缺少后端。两者都检查无候选、原件不变及未达到可打印状态。重建流程和返回状态没有改动。

首次构建桌面应用时，MSVC 在 `src/OrcaSlicer.cpp` 的 `cli_tower_conflicts` 报 C2872。全局函数参数的 `Polygon` 同时匹配 Windows SDK 头文件 `wingdi.h` 与 `Slic3r::Polygon`。仅明确类型命名空间，塔脚坐标、碰撞逻辑与返回码保持不变。macOS 应用重新链接后哈希相同，使用 EP7 配置运行 `scripts/test_cli_source_group_arrange.py`，擦料塔坐标、禁区、模型冲突及盘数限制等 33 项均通过。

## Windows 实测与跨平台对照

编译与链接均成功。未使用强制包含、`#undef far` 或外部补丁。以下程序均来自 `C:\WindowsCode\inspect1228\build`，SHA-256 列出前 12 位。

| 文件 | SHA-256 前缀 |
| --- | --- |
| `src\Release\orca-slicer.exe` | `1749f127ddb5` |
| `src\Release\OrcaSlicer.dll` | `cd6d0d280934` |
| `tests\libslic3r\Release\libslic3r_tests.exe` | `5358fe4c3dae` |

- 在 resources 目录用与下文 macOS 相同的筛选条件运行测试，207 例、6,816 个断言通过。断言数量因 SDK 可用性分支而异。
- 在 Parallels 的登录用户会话中，用 `orca-slicer.exe --check-model --model-inspection-mode full` 分别检测 `tests/data/model_repair_acceptance` 中的健康方块、相交壳体，再检测三件反向重合面与非流形边组合样本，以及目录内按文件名排序的 25 件 STL / OBJ。另用 `--model-inspection-mode basic --repair-model cgal` 批量修复 12 件 STL。每次指定独立 `--datadir` 和 `--outputdir`。5 次调用退出码均为 0。健康方块自交 0 对，相交壳体 52 对，反向重合两种拓扑均为 1 组重复和 0 对自交。
- 同样输入在 macOS 运行，按位置对比，忽略产物路径中各自的工作目录后，五份业务 JSON 一致。两个实际修复的 STL 分别对照，两端 SHA-256 一致。坏文件保留位置，不将批量命令成功视作每件模型已修复。
- 环境边界。使用默认 `prlctl exec` 的 SYSTEM 会话 0 启动应用，未产生结果。Windows 事件记录显示 `ntdll.dll` 异常 `c0000005`，偏移 `0x1ac4b0`。用相同方块复测 `C:\WindowsCode\raft8253-1224` 已有的 12 月 24 日应用与当前应用，二者均在同处失败。改用 `prlctl exec "Windows 11" --current-user` 登录用户会话 1，两者均退出 0 并生成结果。未定位系统会话崩溃的根因，本次不调整启动器。此结论仅适用于这台虚拟机的两种启动环境。

## Windows 登录用户会话复验

在独立工程中重新编译本次涉及的 4 个 C++ 文件。主程序、测试程序与运行库复制目标均构建成功。复验时启动器、应用 DLL 和测试程序的 SHA-256 前缀依次为 `1749f127ddb5`、`15a7b4fbfeeb` 和 `38a21dcf20e4`。本次使用静态 OpenSSL 1.1.1w，未启用 MeshLib。

- 模型专项测试 207 例、6,816 个断言通过。CLI 检测修复 130 例、阶段报告 59 例、EP7 分盘与擦料塔 33 项全部通过。
- 单件、批量及非流形边等 9 组输入的结果与 macOS 一致，对比时忽略输出目录差异。12 件基础修复中 7 件无需修复、2 件已修复、3 件未解决。两份修复产物的 SHA-256 均与 macOS 对应文件一致。
- 使用独立空数据目录启动桌面应用，登录窗口持续响应。主动关闭登录窗口后返回 -1，与 12 月 24 日的程序一致。Windows 应用程序日志未发现这两次运行的崩溃记录。

## macOS 回归

在验证工作树执行 `cmake --build build/arm64 --config Release --parallel 10 --target libslic3r_tests OrcaSlicer`。应用 `build/arm64/src/Release/OrcaSlicer` 的 SHA-256 为 `9f53fc7a809140c1b18ea984f8fd861dc94f34a53cc5c8553c02e8f1edb7e8c5`，测试程序的 SHA-256 前缀为 `24dd0ebfaef9`。

- 在 resources 目录执行 `libslic3r_tests '[Inspection],[ModelInspection],[Preparation],[ModelRepair],[MeshRepair],[ModelReconstruction],[MeshReconstruction],[ModelStageReport],[MeshSliceDiagnostics]'`，207 例、6,813 个断言通过。新增的组合用例单独运行 10 个断言通过，已包含于上述集合。
- `scripts/test_cli_model_check.py` 的 130 例与 `scripts/test_cli_model_stage_report.py --meshlib enabled` 的 65 例均通过，阶段报告完整性检查通过。
- 同机 Release CLI 对照 `--check-model --model-inspection-mode full`。计时含进程启动、导入、检测和写文件，取三次中位数，改动前 3DBenchy 额外边仅测一次。改动前取同机原 `db8a5b5222` 的历史记录，本轮虚拟机也在构建，耗时只作量级参考。对照输入的业务 JSON 均与 `dde2535d7c` 一致，包括额外检查的反向重复面、basic 检测及 basic 修复样本。

| 输入 | 改动前 | 本次 | 本次自交对数 |
| --- | ---: | ---: | ---: |
| 历史 PDS 样本，59,924 面 | 22.275 秒 | 0.498 秒 | 13,160 |
| 兔子加一条非流形边 | 13.509 秒 | 0.547 秒 | 0 |
| 两个正常兔子，中间一件多一条非流形边 | 14.444 秒 | 1.396 秒 | 0 / 0 / 0 |
| 3DBenchy 加一条非流形边 | 62.139 秒 | 1.332 秒 | 398 |

## GUI 交接

Windows 已验证命令行入口与登录窗口。登录后的操作、安装包、Linux 构建和实机打印均未验证。GUI 普通修复走现有 `MeshBoolean::cgal::requires_repair`，不直接显示 CLI 的完整统计。

1. 使用 Windows 登录用户启动 `C:\WindowsCode\inspect1228\build\src\Release\orca-slicer.exe`，确认能打开准备页。选择 EPONE Plus 0.4 mm、默认 PLA 和标准工艺，单盘，无对象覆盖。
2. 从 `C:\WindowsCode\inspect1228\tests\data\model_repair_acceptance` 导入 `00-healthy-cube.obj`，保持大小和朝向，确认可正常切片。
3. 清空后导入 `08-intersecting-shells.obj`，执行模型修复，取消时确认原对象仍保留。异常时记录步骤、时间和日志。该 Windows 构建未启用 MeshLib，独立重建不在本次 Windows GUI 验收范围内。
