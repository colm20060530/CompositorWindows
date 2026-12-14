# 0.114.0 图层面板画布缩略图

固定来源为 Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，Wonder Assembly LLC，MIT。

- `upstream/Compositor/UI/CanvasThumbnail.swift`：按画布比例显示透明棋盘、将素材放在画布坐标内，蒙版画面外延为边缘背景。Windows 在 `src/canvas_thumbnail.h` 中实现旋转、翻转和画布裁切，以固定小图采样替代 CoreGraphics；不宣称逐像素一致。
- `upstream/Compositor/UI/NativeLayerList.swift`：素材、位置和画布比例变化后更新图层与蒙版图；行信息显示图层实际大小、宽度缩放百分比、剪贴底层名称及可编辑类型。Windows 保留其图层列表和双语翻译，在 `src/editor_ui.h` 实现；同时保留不透明度和混合模式的行信息，空间不足时省略。
- `src/mask_drag_ui.h` 的蒙版复制拖动小图采用同一画布比例，沿用已有目标高亮、捕获、取消和一次撤销规则。
- 缓存使用弱引用、像素内容版本、素材/蒙版几何与画布尺寸；不保留素材导致额外写时复制。图片或蒙版被删除、原位编辑、移动及画布改变时重新计算。

缩略图仅供识别，采用有限采样，细线和小细节可能不完整；画布和输出像素不使用缩略图。已有文字、调整层图标和图层组入口保持。蒙版背景使用当前 Windows 合成器的边缘背景规则。项目格式不变，不等同于所有 Mac 界面细节或像素完全一致。
