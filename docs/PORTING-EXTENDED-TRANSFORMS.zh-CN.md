# 0.30.0 图层组、多选与独立蒙版变换手柄

固定基线：Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT。使用本机 MSVC、Win32、Direct2D/WIC，原图标不变。

## 源码对应

- `Compositor/Document/EditorSession.swift` 的 `transformsAsGroup`、`groupTransformMembers`、`groupTransformBox`、`beginTransform`、`commitTransform` → `src/transform_handles.h` 的目标分类和 `LayerHandleEdit`。多个所选根节点或一个组共享初始外框；成员限于有效可见的普通图像层。嵌套组递归收集，父组和子层同时选中时成员仅出现一次；隐藏父组下的子层不参与。组记录、组自身蒙版和隐藏成员不变。
- `Compositor/Document/LayerTransform.swift` 的 `following(from:to:)` → 现有 `src/layer_groups.cpp` 的 `followingTransform`。每一帧从冻结的初始成员位置和初始外框计算，避免反复预览导致位置漂移。沿用 0.29.0 的八手柄、旋转、Shift 比例/15°、Alt 中心、跨边翻转和整像素鼠标预览；输入参数保留小数。
- `Compositor/Document/LayerMask.swift` 的 `placement(movingLayer:to:)`、`commitMaskTransform` → `setLayerPlacement` / `setMaskPlacement`。普通层蒙版未链接且作为编辑目标时，手柄仅改变独立蒙版位置；链接时编辑图层和蒙版一起变换。独立放置过的蒙版重新链接后也随图层移动。图片和 Gray8 蒙版源资产不重采样。
- `CompositorTests/MaskTransformTests.swift` → `tests/extended_transform_tests.h`。白色背景中的黑块移动后，蒙版外继续显示；黑色背景中的白块移动后，蒙版外继续隐藏。保存/重开保留独立位置和链接状态。
- `src/extended_transform_ui_tests.h` 验证实际窗口中的组、多选和蒙版抓取、后台预览、确认、取消、捕获丢失、一步撤销以及黑白单独查看。`tests/extended_transform_tests.h` 另外用独立的仿射公式验证等比例缩放加旋转后的每个成员四角，而非仅调用实现自身进行比较。

## Windows 事务与边界

V 自动显示当前目标的手柄，Ctrl+T 进入持续变换，Enter/应用统一提交，Esc/取消恢复。直接拖动手柄松手提交。多选提交保留所选根节点；撤销恢复图像和蒙版位置，现有撤销机制会重新按活动层恢复列表选择，不承诺恢复多个高亮。

所有预览在临时文档中计算和校验。如果共享外框有效而某个成员变换后超过 Windows 的位置/尺寸容量，整批候选会被拒绝，现场文档与当前草稿均保留。与作者跳过无效单个成员的提交路径相比，这是防止部分更新的 Windows 保护。预览和手柄显示使用同一完成帧；没有固定刷新率或 Mac 像素一致性承诺。

非等比例拉伸旋转成员沿用作者的 `following` 位置/宽高/角度近似，不表示保留任意仿射剪切。组自身蒙版尚无独立手柄；选择组时仍按作者组分支变换可见图像成员。选区像素缩放/旋转、自由扭曲、自动吸附、Alt 画布拖拽复制以及 GPU 变换预览仍未接入。Ctrl+T 遇到像素选区和 Ctrl 拖动扭曲手柄仍明确提示未实现。快捷键仍为 108 项，没有重置已有配置。
