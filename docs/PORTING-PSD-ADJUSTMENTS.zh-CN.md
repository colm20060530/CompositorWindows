# PSD/PSB 可编辑调整层导入（0.87.0）

0.88.0补充了需要明确确认的智能对象缓存、效果及混合/组模式转换，见[PSD转换说明](PORTING-PSD-CONVERSIONS.zh-CN.md)。下文仍记录本章对应版本的严格支持范围，不表示已具备复杂PSD原生编辑。

依据固定Compositor 1.4.6（fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT）：IO/PSD/PSDReader.swift的PSDAdjustments，PSDDocumentBuilder.swift的调整层分支，CompositorTests/PSDAdjustmentTests.swift。转换后复用现有LayerAdjustment、Levels/Curves/HueSettings及作者C查表内核；不增加一套不同的图像算法，不把调整结果变成像素层。

补充核对：[Adobe Photoshop File Formats Specification 2019](https://www.adobe.com/devnet-apps/photoshop/fileformatashtml/) 的Curves、Hue/Saturation和Levels设置格式。固定基线把曲线version 1的第二字段当count，本版按官方定义读取通道位图，避免只修改蓝通道时误读成主控；version 4仍按曲线数量。支持PSD前导点曲线标志及裸点曲线参数，Crv索引扩展保留明确的RGB通道。该项是有来源的格式纠正，不宣称与原Mac错误读取行为一致。

## 支持范围

- `levl` version 2：完整29条结构中的主控/R/G/B、输入黑白点、输出黑白点、以百分之一保存的Gamma；其余通道仅接受无变化或空记录。Lvls version 3的总数29扩展可读，额外alpha/专色记录目前拒绝。
- `curv` version 1/4：RGB主控与单通道，每曲线2–19点，输出/输入坐标转换；按作者排序并补齐两端的平坦延伸。支持稀疏位图及Crv显式通道索引，拒绝重复横坐标、超范围点、未知版本、RGB之外的通道与查表曲线格式。
- `hue2`及携带相同version 2结构的`hue `：主控和六色范围HSL、环形四端点、着色开关和独立着色值。负着色色相规范到等价的0–360度，匹配Windows现有设置模型。旧version 1格式不支持；只保留当前使用的着色/非着色参数分支，沿用作者模型，不保存备用参数银行。
- 调整层始终覆盖画布，不以PSD未定义的图像缓存通道生成源像素，也不计作额外源图像；像素蒙版按画布网格和默认值放置并计容量。组、可见性、透明度/填充、混合及以普通图像为基底的剪贴关系继续保留；调整层不能成为普通剪贴基底。
- 导入后是独立可编辑图层。实际图层缩略图双击进入既有参数面板；预览/确认/取消、一笔历史、.comp保存重开使用同一流程。导入提示放在状态栏，说明与Photoshop外观可能存在差异，不创建处理中弹窗。

## 保护与限制

完整有界读取，三个参数块均检查版本、长度、RGB通道与有效范围。坏参数、同层多个调整类型、附带未支持效果或其他未知渲染元数据仍拒绝整份导入；当前工程保留。源PSD只读，保存目标仍为.comp。本批不提供PSD导出，不把尚未支持的PSD曝光/反相/黑白等类型，因Windows已有相同功能就算作已移植其PSD格式。

仍沿用PSD首批的8位RGB、原始/PackBits像素与蒙版通道、256层及像素预算；文字、矢量、智能对象、图层效果等后续移植。Windows与Photoshop曲线插值/色相处理可能不同；没有真实Mac或Photoshop逐像素对照证据，不能宣称跨软件完全一致。

## 验证

tests/psd_adjustment_tests.h用独立二进制夹具验证PSD/PSB、三类参数、Gamma百分之一、着色/环形色带、稀疏曲线、索引扩展、实际组合像素、蒙版坐标、嵌套剪贴、预算、每个截断前缀、错误不替换及参数/像素保存覆盖重开。src/psd_adjustment_ui_tests.h验证实际打开/文件选择、三类面板初始化、组合图像连续预览、真实缩略图双击入口、一次历史/取消/重开和错误保护。

提供examples/psd-adjustments-demo.psd和psb-adjustments-demo.psb。具体次数、预览耗时和未重跑项目见VALIDATION-0.87.0.md，不将测试夹具通过当作所有外部PSD兼容认证。
