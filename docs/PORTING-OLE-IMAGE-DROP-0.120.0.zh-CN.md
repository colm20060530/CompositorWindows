# 0.120.0 应用间图片拖放

固定来源：Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，Wonder Assembly LLC，MIT。对照 `IO/ImageFileDrop.swift` 和 `UI/ProjectTabs.swift` 的图片 provider、目标选择与新建/已有项目交互。

Windows 实现使用已注册的 OLE `IDropTarget`：优先文件列表，否则读取 PNG、DIBV5、DIB 或 CF_BITMAP；PNG/DIBV5 透明度按既有 Windows 剪贴板解码规则处理，CF_BITMAP 按不透明处理。数据从源对象复制后在主线程结束拖放，再在后台解码；不覆盖用户剪贴板，也不在磁盘创建临时图片。多个提供格式的累计数据受 512 MiB 上限约束，排队期间拒绝新拖放；仅接受复制操作。

目标在解码前按会话 ID、导入尺寸和画布坐标固定；目标关闭或进入不允许操作的状态时不提交。已有工程添加一步历史，逃逸取消解码或数据损坏不会提交；新建、普通画布、已有／溢出标签和原有文件处理路径保持。

这是 Windows 数据格式适配，不是 Apple provider 的逐项移植。仅提供链接、HTML、虚拟文件（FileGroupDescriptor/FileContents）的来源不保证可用，应用间真实鼠标手势需人工测试；未进行 Mac 像素对照。
