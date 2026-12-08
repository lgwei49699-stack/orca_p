# Orca 云方案上传、导入与切片参数核对

2026-11-27 已完成本地复算。Orca `master/bd2096893a`，业务主服务 Print3DService `origin/master/e1b3517f7`，切片服务 Print3DSliceService `origin/master/f94f8ef`。两个后端均按当日获取的远端 master 核对。复算覆盖原始 3MF、工艺提取及默认配置合并。线上部署版本、Nacos 实际值、生产库记录和最终 G-code 尚未核验。

## 云方案从上传到切片

![上传、导回与服务端解析的两条路径](2026-11-27-cloud-scheme-flow.png)

| 环节 | 当前实现 |
| --- | --- |
| 导出 | `project_settings.config` 保存当前工程的有效参数。嵌入预设各自编号。工程预设有可解析父项时只写相对父项的差值，再追加当前预设完整副本。类型和名称相同则保留先收集的条目。 |
| 上传 | 新建从标准档开始。Orca 上传 3MF 到 OBS，调用主服务 `add/edit`。更新前读方案详情，替换目标档后发送档位列表，顶层文件对应标准档。标准档请求也携带工程参数文本。 |
| 保存 | 主服务转发到切片服务。后者对提交的各档重新下载 3MF，分别取机器、耗材、工艺最大编号，以机型公共模板为底合并，保存三份默认 JSON、档位和版本。传入的工程文本不会直接成为 Orca 工艺的最终入库值。 |
| 保存回读 | Orca 核对期望档位及各自的文件 URL，并核对本次修改的名称、备注。当前回读可以确认文件关联，无法发现服务端读错包内预设。 |
| 导回 | 有文件 URL 时下载对应档位原文件。工艺按字段优先用工程快照，缺项才用嵌入工艺。机器和耗材仍优先取嵌入预设。保存新工艺后，界面恢复导入前的选择。 |

### 切片任务在哪里覆盖参数

```mermaid
flowchart TB
    config["按方案和档位读取默认配置"] --> base["机器、工艺、耗材三份基础配置"]
    snap["请求显式提供 configSnapshot"] --> base
    base --> override["应用本次任务覆盖"]
    rule["层高、填充率、附着策略等"] --> override
    override --> cli["写出 JSON，交给 Orca CLI"]
    direct["显式 configFiles 专用入口"] --> filecli["按指定配置文件调用 CLI"]
```

普通方案按 ID 和档位读取。业务场景配置及系统默认方案另有选择分支；指定 `configSnapshot` 的路径直接用请求快照。全局附着关闭等策略还能覆盖已选配置。因此，同一上传包、同一已存方案、同一实际任务是三个不同的核对点。

## 四份原始 3MF 的复算

用 JDK 17 编译两版真实提取器，逐包运行，再用主线 `JsonUtils.mergeJson` 和仓库 `conf/prod/biz.yml` 的对应机型模板合并工艺。按 Orca 当前的 344 个工艺业务键逐项与工程 JSON 比较，包含缺键和序列化值差异，排除预设名称等身份字段。

| 样本及 SHA-256 前缀 | 活动工艺编号／嵌入键数 | master 取号 | master 差异 | 修复分支差异 |
| --- | --- | --- | ---: | ---: |
| EPONE 常规 15%，`69aaea52e05f` | 1／36 | 2（基础-无支撑无垫层） | 89（含 27 个缺键） | 0 |
| Pro 仅构建板 15%，`4a6a3a7eaf4d` | 1／350 | 1 | 0 | 0 |
| Plus 常规 15%，`d6f591920013` | 1／350 | 1 | 0 | 0 |
| Pro 另一份常规 15%，`256cfc239bcf` | 6／36 | 7（5% 填充） | 80（含 25 个缺键） | 0 |

EPONE 工程快照有 581 个键，涉及多个类别，不能把整份 JSON 当工艺覆盖。其 1 号工艺是差量，2 号工艺也缺少支撑类型。按上述模板合并后仍是树状自动、缺省线宽 0.42 mm，但首层高度从工程的 0.24 变为 0.20 mm，支撑线宽从 0.40 变为 0.42 mm。旧客户端的「七项线宽为 0、普通支撑」和主线服务端的「选错编号」有各自的证据与结果。

11 月 20 日另一次 Plus 截图还有选择状态因素。当天新导入的 Plus 无支撑工艺与下载样本一致，截图选中的是名称近似的旧本地工艺。见[当日文件、日志与界面选择记录](2026-10-24-epone-cloud-preset-roundtrip.md)。

## 耗材页的双向同步

![按耗材 SN 和机型同步参数](2026-11-27-cloud-filament-flow.png)

上行以读到的远端字段为底，叠加解析继承后的本地已知字段；下行跳过受保护、未知或无法解析的字段。主服务写入机型对应的 `orcaSliceParam` 和温度，再把该 SN 的各机型记录全量同步给切片服务。切片服务在适用的多色任务按机型和耗材 SN 叠加耗材设置。更新耗材不会重新解析云方案的工艺或改变其填充率。

## 优化顺序

| 优先 | 改哪里 | 具体改法与验收 |
| --- | --- | --- |
| 1 | 切片服务解析及历史方案 | 复用已有 `feature/f_3MF参数解析修复_20261024` 的 `add2c3e`。按 `print_settings_id` 匹配工艺、按工艺键合并工程快照，显式 0 和百分比保留；匹配有歧义时返回错误。该提交的键集合与当前 Orca 的 344 键相同，四样本工艺差异均为 0。机器和耗材另按 `printer_settings_id` 和逐槽 `filament_settings_id` 解析，补多耗材用例。EPONE 的机器、耗材均为活动 1、现取 2，旧分支也保留这个行为。 |
| 1 | 已存档与实际任务 | 先离线重算并列出差异，再按方案、版本、档位回填，保留旧版本并标记相关旧产物待重切。验收用同一文件核对工程值、库中三份配置、无额外覆盖任务的 CLI 输入；再用显式改填充率的任务验证覆盖生效。 |
| 2 | Orca 保存云方案 | 沿用切片服务已有的单档更新和可选 `versionNo` 校验，打通详情版本回传。当前 Orca 发送全档列表且遗漏版本；两个窗口同时编辑不同档时，旧列表可能覆盖另一人的修改。按档回报服务端实际解析的配置摘要，可检出“URL 相同、字段不同”。 |
| 2 | 耗材同步 | 主服务写库后再跨服务全量同步；远端失败或旧请求晚到可能造成两边暂时不一致。复用已有全量补同步，增加按 SN 可重试记录和版本，切片服务忽略过期版本。 |
| 3 | Orca 导入反馈 | 成功后列出“已保存工艺”和“当前工艺”，提供“切换到刚导入的工艺”。机器和耗材也应按类别及槽位补齐快照中的继承字段。 |
| 3 | 参数包体积 | 当前上传采用完整工程导出。EPONE 附件实际有 156 个模型三角面和 5 张 PNG。如果方案仅用于同步参数，可增加只含有效设置、活动预设及槽位映射的导出方式，保留旧 3MF 读取兼容。 |

### 源码入口

| 仓库 | 入口 |
| --- | --- |
| Orca | [导出与上传、导回与选择](../../../src/slic3r/GUI/Plater.cpp)，[工艺字段合并](../../../src/slic3r/Utils/GFDCloudPreset.hpp)，[保存载荷与回读](../../../src/slic3r/Utils/GFDCloudConfig.hpp)，[耗材页双向同步](../../../src/slic3r/GUI/Tab.cpp) |
| Print3DService `e1b3517f7` | `ManageSliceParamConfigController.add/edit`、`ManageSliceParamConfigServiceImpl.update`、`FilamentTemperatureServiceImpl.updateSliceParam/syncFilamentSliceParam` |
| Print3DSliceService `f94f8ef` | `ThreeMFConfigExtractor.doExtractConfig`、`SliceParamConfigServiceImpl.buildOrcaSliceConfig/update/resolveForJob`、`OrcaSliceServiceImpl.getProcessSetting`、`FilamentSliceParamServiceImpl.sync` |

本次在临时目录编译提取与合并代码，未修改业务源码或生产配置。工艺字段一致性验证止于默认配置；样本差异数无法直接换算成打印质量差异。
