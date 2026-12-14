# 0.28.0 选区像素移动移植说明

固定基线：Compositor 1.4.6，`fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT；保留 vendor 中上游许可证。

## 源码与对应实现

- `Document/SelectionEdits.swift` 的 PixelMove、beginPixelMove、movePixels、finishPixelMove、cancelPixelMove、nudgePixels → `src/pixel_move.h` 的不可变原文档快照、提取/挖空、整文档像素位移、一次性提交与 `pixel_move_ui.h` 的操作事务。
- `Document/BrushStroke.swift` 的初始化工作范围、liftSelection、liftedTarget、moveLifted、transform(for:)、BrushCommit.render / expandMask → 保持源图片自己的像素网格；工作范围为源图范围与逆变换后的画布范围的并集。提取当前选择覆盖区域，固定保留原图与挖空图；每帧从固定快照组合，不迭代剪切上一帧。目的位置按逆旋转/缩放/翻转换算，移动可超出原图栅格但不超出工作范围。非零 alpha 紧边裁剪后重新计算栅格放置；有独立放置的蒙版保持原资产和放置，随图层网格的蒙版扩展/裁切以保留其文档位置。
- `Document/EditorSession+Brush.swift` 的 canPaint / makeRasterEdit / commitRasterEdit → 拒绝无图、组图层、隐藏/隐藏父层、多层、蒙版编辑目标、空选区；像素与选区一起提交，一次撤销；提交前检查原文档标识和修订，取消/错误不写现场。
- `Rendering/EditorCanvas.swift` 的 lassoMouseDown、pixelDragStart、mouseDragged、mouseUp、keyDown → 选区工具内 Ctrl 拖动，Ctrl+Alt 复制，Shift 约束；Ctrl 方向键 1、Ctrl+Shift 方向键 10。Mac Command/Option 映射 Ctrl/Alt。普通拖动仍移动轮廓；Move 工具仍整体移动图层。文字和列表导航优先，未闭合套索不启动像素移动。
- `CompositorTests/SelectionEditTests.swift` 的两色图移动/复制/微移/蒙版拒绝用例 → `tests/pixel_move_tests.h`；真实窗口消息与渲染链检查在 `src/pixel_move_ui_tests.h`。

## Windows 平台替代和边界

CoreGraphics/Metal 不可在 Windows 直接使用。这里使用 BGRA8 预乘色 CPU 合成和 Direct2D 呈现；源网格整数位移逐像素拷贝，非整数源位移使用透明外延的双三次插值替代 CoreGraphics 的 high。选区覆盖沿用现有稀疏几何/16 位羽化遮罩；没有进行 Mac 逐像素、ICC 或不同系统插值核对照，不能宣称采样结果完全一致。

后台只保留一个待处理的最新预览请求，鼠标事件不等待整幅重建。原始图片、挖空图与提取图只生成一次，任务间以共享不可变快照传递。羽化轮廓在拖动时共用遮罩，最终提交才重建移动后的羽化。0.28.1 增加 Windows CPU 区域预览：固定底图四条边仍有非零 alpha，且目的区域不扩展原栅格时，证明紧边和蒙版网格保持原样；后台缓存可变工作图，仅恢复旧目的区域、重新合成新目的区域，并按 canvasRegion 的插值边距重绘对应画布区域的全部图层。输出给 UI 的帧始终是独立不可变副本。无法满足条件或回到原点时重走原完整路径，后续重新进入条件范围则重建缓存；提交算法未改变。显示位图局部上传要求前驱帧序号一致，否则上传完整帧；虚线使用同一已显示图像的位移。优化为 Windows 平台实现，没有移植原版分块 GPU 路径；超大图/复杂层栈刷新率仍取决于硬件。

准备和最终提交在后台执行，超过 180 ms 才显示可取消进度。预览失败取消当前手势；Esc、捕获丢失、失焦取消，不让旧后台结果覆盖恢复的画面。容量校验在大目的栅格分配前执行。零位移保持原资产/选择，不生成撤销记录；单次方向键微移作为一次历史步骤。

107 个现有可改键动作保持。Ctrl/Alt 鼠标组合和 Ctrl 方向键属于上下文操作，本批未加入独立改键项。选区缩放/旋转、自由扭曲、对象选择、跨工程图层复制及 Mac 外观精确对照继续保留在差距表。选区不写工程，实际图像/蒙版编辑可以保存重开。
