# 0.121.0 虚拟图片文件拖放

固定来源：Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，Wonder Assembly LLC，MIT。对照 `IO/ImageFileDrop.swift` 和 `UI/ProjectTabs.swift` 的图片 provider、目标选择与批量导入。

Windows 使用 OLE IDataObject 的 FileGroupDescriptorW / FileGroupDescriptor 和按索引读取的 FileContents（IStream 或 HGLOBAL），参照 [Microsoft Shell Clipboard Formats](https://learn.microsoft.com/en-us/windows/win32/shell/clipboard)。最多 256 项、每批编码数据累计不超过 512 MiB，解码像素累计不超过 6400 万。名称只作为显示用途，进行非法字符替换；目录和无效数据逐项报告，不写磁盘或更改系统剪贴板。

数据在 Drop 内同步复制，确保来源释放后仍可用；慢速来源或大文件可能使松手操作等待。随后后台解码，新建目标逐张创建工程，已有工程有效项一次提交、一步撤销，失效目标不提交。单个普通虚拟文件无法解码但同时提供图片数据时可回退；PSD/PSB、RAW 和 SVG 需先保存为本地文件，避免默默压平图层或绕过现有处理流程。仅提供 URL、HTML 或 IStorage 的来源不保证支持；可用编解码器取决于 Windows 配置。

此实现是 Windows 平台适配，不保证覆盖 Apple provider 全部行为或像素完全一致；跨应用鼠标拖动仍需人工验收。
