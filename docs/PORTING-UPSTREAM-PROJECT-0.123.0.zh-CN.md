# 0.123.0 原版工程调整与效果读取

来源：固定的 Compositor 1.4.6、fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，Wonder Assembly LLC，MIT；对照 `IO/ProjectStore.swift`、`Document/LayerAdjustment.swift`、`Levels.swift`、`Curves.swift`、`HueSaturation.swift` 与 `LayerEffects.swift`。

原版工程 7–11 的调整图层按 Swift Codable 字段读取，空间/噪声类需版本 9 起；效果遵循原版可选字段。支持 12 类调整，颜色、枚举通道、曲线点、色相字典和旧版色相标量转为 Windows 编辑模型。与已存在的新色相数据同时存在非默认旧参数、或包含不属于当前调整的非空设置时，拒绝打开而非丢弃；未知字段、损坏参数和现有预算限制仍会拒绝。

Windows 仍写自身的工程格式 12–15，不宣称能由 Mac 原版直接读取。为保护源文件，对已包含原版调整或效果且版本不高于 11 的目标工程禁止原位覆盖，必须另存到新路径。尚未对不含这些字段的旧格式工程建立来源识别；旧工程升级保存可能不再兼容原版，建议用户保留独立备份。真实 Mac 工程、字体渲染、系统效果及跨平台像素仍需实机验收。
