# 0.116.0 小图层的画布范围画笔

固定来源：Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，Wonder Assembly LLC，MIT。

- `Document/BrushStroke.swift` 的初始网格、画布裁切、`committedBounds` 与 `transform(for:)`：将画布覆盖范围映射回原始像素网格；保留源图和画布外内容；落笔后限制提交范围。
- `Document/EditorSession+Brush.swift` 的画笔事务：按住期间更新画布，松手作为一步历史，取消恢复原始素材。Windows 使用 `src/brush_canvas_ops.h` 和 `src/app.cpp` 的现有画笔曲线、软刷覆盖和增量重绘；蒙版画笔沿用已有单独路径，仿制图章沿用既有准备逻辑。
- 小图层扩展时保留源图像素网格、旋转／翻转和原蒙版的文档放置；松手按原范围与实际笔迹范围裁掉未使用的扩展，避免把蒙版拉伸到新的图层边界。橡皮仍作用于已有像素，也可擦除已扩展的笔迹。

Windows 目前先建立连续 CPU 缓冲，再在松手时裁切；原版采用按需分配的 256 像素瓦片。极大的画布或小尺寸高像素密度图层可能更早触及单面 3200 万、文档 6400 万像素预算，拒绝时保留原文档。画笔边缘和重采样由现有 Windows 实现承担，不宣称 CoreGraphics／Metal 逐像素一致。
