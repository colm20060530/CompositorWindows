# SVG 2 本地引用导入（0.93.0）

固定对照 Compositor 1.4.6、commit `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，Wonder Assembly LLC，MIT。作者 `IO/ImageImporter.swift` 用 AppKit 栅格化 SVG。Windows 使用 Direct2D/WARP，并继续将 SVG 导入为普通像素图层。

Windows 原有 SVG 子集只允许 SVG 1.1 的 `xlink:href`。本版接入 SVG 2 不带命名空间的 `href`：本地 `<use>` 图形复用、线性和径向渐变引用都可使用。直接向系统渲染器传入 SVG 2 引用可能被静默忽略，因此先用 XmlLite 解析、校验引用，再将属性规范化为渲染器可识别的格式。属性值、命名空间和 UTF-8/UTF-16 输入由 XML 解析器处理，不以字符串替换修改源文件。

仍拒绝外部文件或网络引用、缺失 ID、循环引用、重复 ID，以及同一元素同时带 `href` 和 `xlink:href` 的情况。原文件不改动；失败不提交图层。DTD 禁用，继续使用既有尺寸、节点与输入文件预算；规范化输出最多 32 MB。

这只扩展已有 SVG 子集，并不增加任意路径节点编辑、文字、CSS 类、滤镜、外部图片或完整 SVG 支持。SVG 打开/导入仍生成普通像素图层，不能再作为矢量节点编辑。Mac 与 Windows 的边缘抗锯齿未做逐像素对照。
