# 0.122.0 虚拟 PSD、PSB 和 SVG 拖入

上游参考：Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，Wonder Assembly LLC，MIT；对照 `IO/ImageFileDrop.swift`、`IO/ImageImporter.swift` 与 `UI/ProjectTabs.swift` 的文件 provider 和多工程导入。

Windows OLE 接收虚拟文件后直接在内存中处理，不经过剪贴板或临时图片。PSD/PSB 使用现有分层解析与转换报告：需要转换时必须确认；损坏、取消或不支持的内容不静默压平。SVG 复用现有的 XML 安全检查、16 MiB 限制和 Direct2D 栅格化，单独打开按固有尺寸，已有画布按照原始/适应画布设置处理。文件名仅用于显示，不作为磁盘路径。混合文件的已有工程成功项一次提交、一步撤销。

单批编码数据上限 512 MiB，解码图像和蒙版合计受现有 6400 万像素预算约束。慢速提供者在松手时同步传输数据，可能导致等待。虚拟 RAW 需先保存本地文件，再使用已有 RAW 显影入口；仅 URL/HTML 或 IStorage 来源不保证支持。PSD 格式范围、SVG 支持范围与现有本地导入一致，真实跨应用鼠标拖动和 Mac 像素一致性仍需验证。
