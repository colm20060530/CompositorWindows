# 0.115.0 画布与选区填充

固定来源为 Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，Wonder Assembly LLC，MIT。

- `Document/SelectionEdits.swift` 的 `fillSelection`：有画布选区时限制填充，无选区时覆盖画布；文字无选区改文字颜色并保留可编辑性，有选区时执行像素编辑。
- `Document/BrushStroke.swift` 的 `paintCanvas` 和 `growsMask`：将文档坐标的选择范围映射到原图或蒙版网格，覆盖画布内的目标范围，并保留原有素材和画布外内容。
- Windows 在 `src/selection_fill_ops.h` 复用渐变的图层网格变换和逐像素选择覆盖，限定分配到原网格与受影响选择区域的并集；`src/pixel_selection_ui.h` 使用状态栏后台任务和 Esc 取消，完成后一次历史提交。`src/type_ui.h` 按有没有画布选区分派可编辑文字改色或像素填充。
- 图像扩展时保留原图关联蒙版的文档位置；独立蒙版、组蒙版保留自身背景与放置；隐藏目标、空选区和完全位于画布外的选区不产生提交。

Windows 使用有限容量的连续 CPU 栅格和既有 4×4 选择覆盖／羽化采样，替代原版按需分块和 CoreGraphics；超出资源预算时拒绝并保留原工程。选区是会话状态，保存只保留填充结果。未作 Mac 实机逐像素对照，不宣称采样细节完全一致。
