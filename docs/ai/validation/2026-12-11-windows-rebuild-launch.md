# Windows Release 重建与启动

## Windows x64 验证 · 2026-12-26

本次基于 `master` 的 `abde4e794` 和随本文提交的模型自交检测、CGAL 及 OpenSSL 构建修改。Windows 使用 Visual Studio 2022、Release x64、CGAL 6.2.1、OpenSSL 3 和 Python 3.12。CodeGraph MCP 未暴露，本机未找到 CLI 和索引，按模块文档、源码和调用处复核。下方 12 月 11 日的构建和运行结果仅适用于当时版本。

### 提交前检查

- MSBuild 增量构建 `libslic3r_cgal` 和 `libslic3r` 成功。两个工程的 CGAL 6.2.1 路径均在旧依赖目录之前。确认 Windows 安装清单包含 libcrypto 和 libssl，两个 x64 DLL 与依赖目录逐字节一致。运行 msgfmt 检查简中格式并生成 MO，已查译“筏上模型首层墙优化”和“分盘时允许共享垫层”。
- 首次构建 `libslic3r_tests` 时，既有 `test_model_reconstruction.cpp` 第 328 行的变量名与 Windows 宏 `far` 冲突。仅在本地 MSBuild 对该文件强制预包含原头文件列表，随后 `#undef far`，未改仓库测试源码。关闭构建后自动发现，直接运行 `build/tests/libslic3r/Release/libslic3r_tests.exe "[Inspection],[ModelInspection],[Preparation]" --reporter compact`，38 个用例、1076 个断言通过。程序 SHA-256 前缀为 `6ca189a6ea3b`。测试链接仍有 LNK4098 警告。
- 工作区全量模块检查发现 11497 个未登记的未跟踪文件，其中 11478 个位于历史打包目录。按本次文件范围导出独立副本，35 个模块全量检查通过。保留原目录，未改排除规则。
- 当前运行的旧客户端不作为验证依据。打包使用独立输出，保留已有的安装包和用户数据。构建日志及后续解包、切片和安装包核对结果保存在本机 `build/diagnostics/push-1226`。包内程序和 GUI 验证状态应以对应成品记录为准。

### 安装包复核及 GUI 交接

1. Windows x64 安装包目标为 `build/pkg1226/OrcaSlicer_Windows_Installer_V2.3.2.3-Release.exe`。使用 CPack NSIS，在安装暂存目录校验独立输出的启动器、应用 DLL 和简中 MO 的 SHA-256。解包后核对安装清单、PE 依赖和中文资源，使用解包后的 `orca-slicer.exe` 运行 CLI。完整检查示例为 `orca-slicer.exe --check-model tests/data/model_repair_acceptance/08-intersecting-shells.obj --model-inspection-mode full --outputdir <独立目录>`。
2. GUI 待手测。在干净的 Windows x64 环境安装并启动，检查“关于”中的版本和构建号。选择 EPONE Plus 0.4 mm、标准工艺及默认耗材，启用简中和高级模式。新建单盘，导入 `tests/data/model_repair_acceptance/00-healthy-cube.obj`，保留原尺寸和方向，预期可正常切片。切换到 Cura 风格 v1，确认筏层通用设置显示“筏上模型首层墙优化”。
3. 清空测试盘，再单独导入同目录的 `08-intersecting-shells.obj`，保留原尺寸、不添加对象覆盖，检查缺陷提示及修复操作。取消修复应保留原对象。GUI 基础检查与 CLI 完整检查的统计范围不同，无需逐项比对计数。若出现异常，保留机型、窗口提示、操作时间及对应日志。安装、卸载与界面交互均不可由解包或自动化结果替代。

## 2026-12-11 原执行状态

- 目标：基于当前 `master` 源码重建并启动 Windows Release 应用；不打包、不提交或推送。
- 基准：`ff64d3504`；工作区已有 `CMakeLists.txt`、`ModelInspection.cpp`、`MainFrame.cpp`、`Plater.cpp` 修改及多项未跟踪文件，均保留。
- 构建目录：`build/`，VS 2022 x64 Release，`SLIC3R_MSVC_COMPILE_PARALLEL=OFF`。旧程序时间为 2026-10-15，不能作为当前结果。
- 当前状态：Release GUI 与 `COPY_DLLS` 构建退出 0；新程序已启动，PID 47920，窗口响应正常。
- 程序身份：`build/src/Release/orca-slicer.exe` SHA256 `61a208f024b38566da8d1f404c6c57d0cd98b39627849067acc51131cc8ac5aa`；同目录 `OrcaSlicer.dll` SHA256 `c0c372fd8175258593e9b9a42bced61b53d631e59780efc7d9954474f955d83d`。
- 未验证：云端导入后的 EPONE/EPONE Plus 机型切换、切片与实机打印。CLI 功能测试未运行；仅 GUI 启动与窗口响应已确认。
- 下一步：用户按下方清单验证云端参数切换，必要时回传对应时间段日志和截图；无需重建已验二进制。

## 依赖判断

当前源码 `deps/CGAL/CGAL.cmake` 固定 CGAL 6.2.1；现有 `build/CMakeCache.txt` 指向旧的 5.6.3 提取目录。因此必须先更新构建依赖，不直接使用旧程序。已有 5.6.3 release ZIP 在此 Windows 工程无法作为完整源码走 ExternalProject 配置；本次按仓库锁定的 URL/SHA 下载 6.2.1 到 `build/diagnostics/windows-rebuild-20261211/`，校验后直接指向 release 包的 CMake 配置。

## 执行日志

- 依赖准备：官方 CGAL 6.2.1 release ZIP 已下载至 `build/diagnostics/windows-rebuild-20261211/`，SHA256 与 `deps/CGAL/CGAL.cmake` 固定值 `eebd737d9b7f0199647ba5c1f9f6c7a3d0651aacef9c2fd4dedc52da6c25edbe` 一致；包内版本头为 6.2.1，CMake 配置存在。
- 配置：`cmake -S . -B build -A x64 -DCGAL_DIR:PATH=<上述 6.2.1 配置目录> -DSLIC3R_MSVC_COMPILE_PARALLEL=OFF`，退出 0；日志 `build/diagnostics/windows-rebuild-20261211/configure.log`。已有依赖前缀保留，VS 2022 x64，GUI 开启。
- 首次构建：`cmake --build build --config Release --target OrcaSlicer_app_gui COPY_DLLS --parallel 2`，退出 1；日志 `build/diagnostics/windows-rebuild-20261211/build.log`。`ModelInspection.cpp:248,250` 的新增 `boost::get` 无法读取 CGAL 6 返回的 `std::variant`，连带造成 249、251 行实参错误。该文件其余交点读取已经使用 `std::get_if`，因此按同一类型语义修改两处；其余未提交内容保留。
- 修正：只把上述两处 `boost::get` 改为 `std::get_if`，不改变交点分类条件。重试命令同上，日志 `build/diagnostics/windows-rebuild-20261211/build-retry.log`；该文件通过编译，构建继续至下一处问题。
- 第二次构建退出 1：`TextureToColor/ColorUtils.cpp:15` 找不到 `CGAL/AABB_traits_3.h`。已校验文件存在于 6.2.1 包，但生成的 `libslic3r.vcxproj` 只有旧 `deps/.../include`，没有 6.2.1 include；`libslic3r_cgal.vcxproj` 则已有新路径。`ColorUtils.cpp` 属于 `libslic3r`，该目标应直接链接同一 CGAL 目标，以取得新包含路径和一致的编译配置。计划仅改 `src/libslic3r/CMakeLists.txt` 的目标依赖，并检查生成的包含顺序。
- CMake 修正：`libslic3r` 私有链接同一 CGAL 目标，并将该目标的接口包含路径显式置于旧依赖前缀之前，避免混用 CGAL 5.4 头。重新配置退出 0；生成的 `libslic3r.vcxproj` 顺序已核对。
- 最终构建：同一命令退出 0；`build/diagnostics/windows-rebuild-20261211/build-final.log` 记录 `libslic3r.lib`、`libslic3r_gui.lib`、`OrcaSlicer.dll` 和 `orca-slicer.exe` 生成。`COPY_DLLS` 执行，同目录有 33 个 DLL 和 `resources` 目录。存在既有 C4996/C5051 与 LNK4098 警告，未见 error。
- 启动：2026-12-11 13:51 启动 `build/src/Release/orca-slicer.exe`，PID 47920；十余秒后窗口标题“未命名 - OrcaSlicer”，`Responding=True`，进程路径与构建目录一致。原安装版 PID 39232 保持运行。启动日志 `%APPDATA%/OrcaSlicer/log/debug_Fri_Dec_11_13_51_40_47920.log.0`；其中最近文件缺失和排除三角形计算错误记录未导致窗口退出，尚未进行具体 GUI 操作。
- 检查：`git diff --check -- src/libslic3r/CMakeLists.txt src/libslic3r/ModelInspection.cpp docs/ai/modules/build.md` 退出 0。`python scripts/check_ai_module_docs.py --all` 退出 1，原因包括工作区原有多项未登记的未跟踪截图/安装包/脚本及已有未提交源码对应的模块指纹待复核；详见 `build/diagnostics/windows-rebuild-20261211/docs-check.log`。未因此改动无关文件或暂存提交。

## GUI 验证交接

| 场景 | 操作 | 预期与状态 |
| --- | --- | --- |
| 启动 | 查看当前“未命名 - OrcaSlicer”窗口及任务管理器 PID 47920 | 窗口已出现且响应；构建程序路径见上，已验证 |
| 云端参数切换 | 在当前新程序里先选择 EPONE，查看刚导入的工艺参数；再切到 EPONE Plus，查看对应参数；切回 EPONE | 各机型参数应在其对应机型下可见、切回后仍在；待用户操作，不能以启动成功代替验证 |

若复现参数丢失，请记录切换时间、两次下拉列表截图与选中机型名称；日志取上方 PID 47920 对应文件。GUI 切换场景无同名 CLI 管理入口，本次未进行 CLI 切片对照。
