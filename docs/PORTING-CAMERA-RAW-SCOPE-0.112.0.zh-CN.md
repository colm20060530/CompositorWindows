# 0.112.0 Camera Raw 颜色示波器

固定上游 `Compositor/Document/CameraRaw.swift` 的 `CameraRawScope` 与 `Compositor/UI/CameraRawControls.swift`（Wonder Assembly LLC，MIT）：在 Camera Raw 调整面板切换直方图和 64×64 颜色矢量示波器，角度表示色相、离中心距离表示饱和度；透明像素跳过，中性像素不产生色相，半透明像素按 Alpha 加权。Windows 的 BGRA 预乘像素按通道比例处理。画布鼠标悬停显示预览图像直色 RGB，移出或透明时清空。

Windows 的调整面板较紧凑，因此额外提供可关闭、重新打开且能随预览更新的放大示波器窗口；这是 Win32 适配，不声称窗口外观与 macOS 完全一致。统计工作独立于图像预览在后台执行，任务取消旧请求并保留最近已完成的图，最终跟随最新画面；调整值、原图和撤销记录不因查看示波器改变。

直方图和示波器取普通调整后的像素，临时 Alt 剪切、锐化蒙版或点颜色可视化不计入统计；Windows 既有直方图继续按选择区域加权。诊断模式下为获得普通结果可能增加后台计算。关闭预览时统计原图，重新启用后统计调整结果。Camera Raw 的最终确认仍基于完整原图，不能把这里的调整窗口视作 RAW 格式导入窗口。

验证见 `VALIDATION-0.112.0.md`；人工验收见 `TESTING.zh-CN.md` 的 FC 节。尚无 Mac 参考图，不声明跨平台逐像素一致。
