# 多模型检查与修复

## 当前执行状态

已取消按文件大小分组和按进程内存提前退出。批量处理在同一进程中逐件释放模型，进程异常或进程超时时，服务端可根据逐件进度恢复后续输入。

以已推送的 `codeup/master`（`ff64d35048`）创建 `codex/multi-model-repair-20261217`，独立工作区。保留原单文件协议、切片和分盘行为。

已实现并通过本机验证。PDS 同名分支以 `origin/master`（`58f8902`）为基线。两个独立工作区都没有 CodeGraph 数据库，按分支文档与源码核查。服务端的批量文件协议没有 GUI 入口，保留 GUI 既有选中对象事务和修复算法，未作 GUI 手测。下一步为 Linux 镜像与容器并发验收，本轮未发布。

## 实现边界

使用 [CLI 检查入口](../modules/cli.md#多文件模型检查与修复) 直接处理多个位置参数，每次调用共享的 `run_model_check_workflow` 只接收一件输入。再次读入下个文件前销毁模型和详细诊断树，父进程只用紧凑报告判断已完成的前缀。保留旧单件 v4 协议，拒绝将固定文件名的阶段报告用于多个输入。

## 本地验证

macOS arm64 Release 使用独立的 Ninja Multi-Config 构建目录及本机已有依赖，开启 MeshLib。最终程序 SHA-256 为 `8fdd23241ecba990023f2da13bb148e9b2d9f809c39513e60c0aa8eaa0c06098`。

```sh
cmake --build build/arm64 --config Release --target OrcaSlicer --parallel 7
bin="$PWD/build/arm64/src/Release/OrcaSlicer.app/Contents/MacOS/OrcaSlicer"
out="$(mktemp -d)"
python3 -B scripts/test_cli_model_check.py "$bin"
python3 -B scripts/test_cli_model_stage_report.py --binary "$bin" --output-dir "$out/stage" --meshlib enabled
python3 -B scripts/test_cli_fixed_position_slice.py "$bin" --outputdir "$out/slice"
```

- 模型检查和修复通过 130 项。损坏的第三件未阻止第四件导出。重复输入的产物分开保存，与旧单件输出逐字节一致。
- 阶段报告通过 65 项，完整性检查通过。普通固定姿态切片通过 64 项。
- 在仓库的健康立方体和缺顶小模型之间加入 90,441,234 字节的龙模型（1,808,823 个三角面）。使用 `--check-model --model-inspection-mode basic --repair-model cgal --model-batch-report`，一次调用完成 3 个模型，耗时 6.78 秒，峰值 RSS 为 1178.2 MiB。结果依次为无需修复、部分修复、修复成功。Java 联调也验证了同一批 3 个输入只启动一次 Orca。生产 Linux 容器的内存峰值仍需另行测量。
- 数量对照使用同一批 25 个 STL 方块，按 5 × 5 固定位置摆放。普通切片生成一盘 G-code，逐件核对全部 25 个对象的挤出路径和位置。批量修复一次调用返回 25 项，顺序和输入一致。来源组数只在按来源分盘时校验。
- PDS 已移除修复独有的 20 件上限。离线 Maven 回归通过 490 项，其中 12 项为批量用例。真实引擎联调在一批 25 件中修复第 1 和第 25 件，保留其余 23 件的原始地址。未连接业务数据库、对象存储或打印机。
