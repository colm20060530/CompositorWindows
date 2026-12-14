# 0.17.0 刷头光标与右键调节源码移植

固定基线：Compositor 1.4.6，`fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`。MIT，Copyright 2026 Wonder Assembly LLC。来源为 `Compositor/Rendering/EditorCanvas.swift` 的 `updateBrushCursor`、`brushTipDrag`、`rightMouseDown/Dragged/Up` 和 `Compositor/Rendering/BrushCursorOverlay.swift` 的圆圈/硬度内圈及旧新区域失效规则。

翻译模型在 `src/brush_controls.h`，Windows 消息与 Direct2D 绘制在 `src/brush_controls_ui.h`，接入 `src/app.cpp`。仅覆盖现有画笔、橡皮、蒙版绘画；源仿制图章的采样十字、图像预览及其他未实现工具不在本轮范围。

- 圆圈：中心位于鼠标屏幕位置，外径为 `max(1, diameter * pointsPerPixel)` 逻辑屏幕像素；Windows 换算为物理像素 `max(dpi, diameter * zoom)`。双描边为白色 2.5 逻辑像素、黑色 1 逻辑像素，保持深浅背景可见。调硬度时内圈直径为外径乘硬度，硬度大于零才画内圈；虚线为 4/3 逻辑像素。最低 1 像素光标仍有可见边界，不改变实际刷头大小。
- 右键拖动尺寸：记录按下时的起点、直径和硬度；水平位移 dx，直径 `round(startDiameter + 2 * dx / pointsPerPixel)`，限制 1–2000，硬度回到按下时的值。垂直位移不影响参数。
- Shift+右键拖动硬度：`clamp(startHardness + dx / 200, 0, 1)`，直径回到按下时的值。模式随 Shift 改变，始终从按下时的基准计算，而不是逐消息累计。圆圈在整个调节中固定于按下位置，松开后随鼠标移动。尺寸随缩放换算；硬度的 200 点范围独立于缩放。Windows 使用 DPI 独立的逻辑屏幕距离。整数物理鼠标坐标可导致高 DPI 下少量亚像素取整，字段显示整数百分比。
- 现有 [ / ]、Shift+[ / Shift+] 和自定义键不变，调完参数后光标同步更新。固定鼠标手势沿用原作者的右键与 Shift+右键，未冒称 Photoshop Windows 的 Alt+右键/垂直硬度手势已经复刻。画笔/橡皮按钮悬停提示包含本轮操作说明。

平台替代：AppKit 的透明图层覆盖与 `NSCursor` 改为 Direct2D 光标几何和 Win32 `SetCursor(nullptr)`；不调用全局 `ShowCursor` 计数，也不为最大尺寸/缩放生成巨幅光标位图。画布使用保留内容的渲染目标，只失效旧/新圆圈边界，按原生脏区域裁剪重绘；相同光标消息不重复失效，鼠标悬停不重新提交 CPU 图层合成。场景缓存、原图和 `.comp` 完全不加入光标。目标丢失后恢复全画布，避免局部恢复留下空白区域。

Windows 补充规则：松开右键应用最终位置，包含没有最后一条移动消息的情况。Esc 恢复这次按下时的参数；失焦/捕获取消保留已应用参数并结束调节，不留鼠标捕获。正在画、擦、取色、平移时不开始右键调节；正在调节时忽略左/中键和普通快捷键，避免误画。参数属于会话设置，不占文档撤销或修订；绘画、橡皮、蒙版共用设置。离开画布、切移动/吸管、Alt 临时取色或中键平移时隐藏圆圈；放开 Alt、结束平移或重新进入后恢复。0.16.1 的连续平滑和收尾沿用原实现。

0.17.1 Windows 手感修正：原作者在 `rightMouseUp` 把 `brushPointer` 直接换成松手点，0.17.0 沿用了这个中心切换，用户观察到松手跳动。现在先应用松手点的最终参数，再用 `SetCursorPos` 将隐藏的实际指针对齐到固定预览中心；正常悬停直接从该点继续，下一笔不会与圆圈错位。Esc 同样对齐并恢复原参数；只有仍持有画布捕获且画布有焦点的主动结束才对齐，失焦、取消捕获、切工具、滚轮结束不移动系统指针。若系统不允许定位则保留原有正常跟随，不仅修改虚假的预览位置。这是用户要求的 Windows 交互调整，原作者尺寸/硬度算法不变。

验证覆盖见 `VALIDATION-0.17.0.md`、`VALIDATION-0.17.1.md`。验证没有 Mac 实机逐像素参考，不宣称跨平台光标或绘画像素完全一致。源样条尾段、右键以外的刷头高级设置及未实现工具继续按 PARITY 记录。
