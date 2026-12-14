# 0.119.0 多工程文件拖放

固定来源：Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，Wonder Assembly LLC，MIT。对照 `Document/ProjectWorkspace.swift` 的 `receive` / `receiveProviders`、`UI/ProjectTabs.swift` 的 `NewProjectDropTarget` 和标签目标。

Windows 顶部新建按钮接收系统文件拖放：每张图片按源尺寸打开为独立工程。已有标签上的多个图片按原 Windows 批量导入事务加入目标，默认一次撤销；当文件列表还含工程时，工程单独打开，后续图片仍回到收到拖放的原标签。隐藏标签可从溢出菜单选择或取消。无法读取的文件汇总，其余成功文件不回滚；PSD 转换与 RAW 显影沿用既有确认和取消路径。

实现采用 Win32 `WM_DROPFILES`，未接入原版任意图片 provider、拖动时目标高亮或 Mac 安全范围 URL。自动化测试直接发送系统格式的拖放消息；实际资源管理器跨窗口鼠标拖放仍需人工验收。
