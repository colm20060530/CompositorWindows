# 0.31.0 Alt 画布拖动复制

固定基线：Compositor 1.4.6，`fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT，Wonder Assembly LLC。使用本机 MSVC、Win32、Direct2D/WIC，保留原图标与 0.30.2 滑块修复。

## 源码对应

- `Document/EditorSession.swift` 的 `beginDuplicateTransform`、`transformDuplicate`、`commitTransform`、`cancelTransform` → `src/transform_handles.h` 的 `duplicateHandleEdit` 和 `src/transform_handles_ui.h` 的延迟复制事务。多个所选根节点按原版去除祖先已选中的子节点；复制后选中副本，移动副本而保留原层。复制与移动统一撤销，Esc 删除整个临时副本树并恢复源选择。
- `Document/SelectionClipboard.swift` 的 `duplicateLayers`、`insertCopy` → 复用既有 `duplicateSelectedLayers`。复制完整子树（包括隐藏子层），重建子树内父节点与剪贴引用 ID；多个根节点按作者层栈规则排列在最高原节点附近。资产使用共享不可变源，后续既有绘画流程按其原有保护进行编辑。组和多选的移动继续用冻结原始外框/成员的 `followingTransform`，只移动有效可见的图像成员。
- `Rendering/EditorCanvas.swift` 的 `duplicatesTransformOnDrag`、`beginTransformDrag` 和鼠标拖动分支 → Alt 按下只准备，实际首个非零指针移动才复制。Alt 点击不复制；已经创建后拖回起点仍保留重叠副本，按 Esc 才取消。Alt 拖动缩放手柄保留中心缩放，旋转手柄保留旋转，不触发复制。Shift 约束移动方向；Option 映射为 Windows Alt。
- `CompositorTests/TransformTests.swift` 的 `duplicateTransformPreservesOriginalAndSupportsUndoAndCancel` → 核心及窗口中的副本位置、源不变、一次撤销与取消检查。
- `CompositorTests/TransformPressTests.swift` 的 `optionDraggingOutsideTheLayerDuplicatesIt`、`CursorTests.swift` 的 `duplicateAndDistortCursors` → 在空白画布按 Alt 也拖动复制当前目标，以及复制悬停/捕获/松键光标检查。Windows 使用现有的十字系统光标区分复制拖动，不宣称与 AppKit 的箭头加号外观相同。

## 事务与平台边界

首个真实移动时，在临时文档中完成所有复制与校验，成功才显示临时副本。现场文档在拖动期间包含这些副本，但历史保持不变，原图像与原层位置不变；预览的位置从固定初始快照计算。松手以复制前的完整文档作为唯一撤销快照。取消、捕获丢失或失焦恢复文档、源选择、蒙版编辑目标、黑白查看和折叠组状态。256 层容量等校验不通过则拒绝副本，避免部分复制。

如果已有 Ctrl+T 草稿，Alt 移动首先确认该草稿，再进行新的复制拖动，分别对应两次编辑。组和多选的副本保留隐藏成员，但这些成员不随外框移动；纯色 1×1 蒙版保留其已有优化，不赋予有空间意义的独立位置。

Alt 从蒙版编辑目标开始时复制整层及其蒙版，并切回图像合成；取消恢复之前的蒙版查看状态。这不是独立复制/替换蒙版的工具，Alt 拖动蒙版缩略图的原版流程仍未实现。Ctrl+Alt 在选区工具内的同层像素复制保持原行为；V 的 Alt 复制整层，不消耗像素选区。快捷键配置保持 108 项，鼠标修饰组合为作者固定手势。

自动选择鼠标下方图层、选区像素缩放/旋转、自由扭曲、吸附和 GPU 变换预览仍未接入。当前拖动复制当前选择，预览沿用 CPU 合成，没有固定刷新率或 Mac 逐像素一致性承诺。
