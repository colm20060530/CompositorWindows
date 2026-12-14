# 选区像素移动接续记录（历史计划）

当前实现与交付记录见 PORTING-PIXEL-MOVE.zh-CN.md、VALIDATION-0.28.0.md；下面保留实现前的源码核对与计划。

2026-10-13。用户已验收 0.27.0，要求继续下一批；按此前“复杂模块先提醒”的约定，已选择先切到 Astra + High。本轮仅核对源码和记录范围，没有修改程序功能或发布版本。

## 已核对的入口

- 固定上游基线 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`。
- `upstream/Compositor/Document/SelectionEdits.swift`：PixelMove、beginPixelMove、movePixels、finishPixelMove、cancelPixelMove、nudgePixels。
- `upstream/Compositor/Document/BrushStroke.swift`：liftSelection（约 769 行）、liftedTarget、moveLifted（约 806 行）。继续读完整实现及栅格编辑准备，不用现有剪贴板的“文档坐标复制成新层”冒充同层像素搬移。
- `upstream/Compositor/Document/EditorSession+Brush.swift`：makeRasterEdit（约 35 行）、commitRasterEdit（约 186 行）。需要核对 work raster、pixelToDocument、源位置/分辨率与提交后的图层变换。
- `upstream/Compositor/Rendering/EditorCanvas.swift`：选区内 Cmd 拖动（约 2364 行），Cmd+Option 拖动复制；拖动时 Shift 约束主轴（约 1873 行）；松手提交（约 2072 行）；Cmd 方向键（约 2186 行），Esc 取消（约 2269 行）。Windows 默认映射为 Ctrl、Alt。
- 测试依据 `upstream/CompositorTests/SelectionEditTests.swift` 的 cmdDragMovesSelectedPixelsAndOutlineAsOneUndo、duplicatePixelDragPreservesSourceAndUndoesTogether、cmdArrowNudgesPixelsAndMasksRefuse；GPUCanvasTests 另有可参考的预览/变换案例，不直接移植 Metal。

## 建议本批范围

1. 选框/套索/魔棒工具中，按住 Ctrl 在现有选区内拖动，移动该图层的选中像素和轮廓；普通拖动保持现有“只移动轮廓”。以源码为准，不直接让 V 移动整个图层的旧逻辑改变语义。
2. Ctrl+Alt 拖动复制所选像素到同层，保留原位置；Shift 约束水平/垂直。
3. Ctrl+方向键移动像素 1 文档像素，Ctrl+Shift+方向键 10 像素；普通方向键保留现有轮廓移动/原生文本、列表导航。当前快捷键保留 Ctrl 方向键为列表导航，接入时必须按焦点和选区上下文处理，避免全局抢键。
4. 拖动基于固定原图/固定提取结果重建，不能反复剪切/模糊上一帧；偏移按整文档像素取整，图层旋转/缩放/翻转下换算到工作栅格坐标，非整数目标按原作者插值规则处理。
5. 松手一次撤销同时提交图像和移动后的轮廓；零偏移不提交；Esc/失败/取消不改变原图，鼠标捕获丢失明确处理。保留羽化参数，拖动预览不能每帧重算整个高斯遮罩。
6. 原作者拒绝蒙版目标、不可绘画/多选/不可见等情况；普通带蒙版图层搬移的是图像像素，蒙版自身和图层位置要按源码保持。检查画布外及源栅格边界处理。

## Windows 当前接入点

- `src/pixel_selection_ui.h` 目前 beginMarquee 在选区内拖动只移动轮廓；drawPixelSelection 只读取 marquee.drag 或 doc.pixelSelection。不要破坏既有 Ctrl 缩略图载入、Alt 减去和 Shift 添加。
- `src/app.cpp` CanvasProc 的选区工具鼠标分派在约 541 行，按键和 Esc 分派在 key()，Undo/Redo、finishDrag、requestRender/displayDocument 需要与预览状态统一。
- 可复用 `pixel_selection.h` 的不可变选区、movedPixelSelection 预览/最终覆盖重建、selection_edits.h 的软覆盖；`clipboard_ops.h` 提供像素采样参考，但它的文档坐标输出不等价于上游工作栅格。
- 当前版本 0.27.0：1105 项核心检查，中英文各 1032 项窗口检查，便携包实际解压自检通过。最新产物在 dist/0.27.0 和 releases，不能覆盖用户正在运行的旧 EXE。
- 开发仍使用本机 MSVC 2019、Win32/Direct2D/WIC。遵守 AGENTS.md，所有临时脚本/产物放 D 盘项目目录并清理；不能声称已做 Mac 像素对照。

## 验证要求

先翻译原作者的两色图、移动取整、复制保留原图、1/10 像素微移、蒙版目标拒绝和一次撤销用例，再增加软边、重叠、非整数工作栅格位移、旋转/缩放/翻转、带蒙版/组父层、画布边缘、空/不可见、多选、零偏移、Esc、失败保留原图和保存重开。实时预览与提交结果应一致，不累积采样误差；测试拖动手感和大图更新成本。

在用户切换后继续实际实现，无需重新询问功能范围或开发授权。完整选区缩放/旋转变换可作为随后一批，当前先把同层平移/复制行为做完整。
