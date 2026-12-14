# 图层拖拽批次移植记录（0.11.0）

本批一并交付：单层/多层排序、拖入/移出图层组、整组移动、Alt 拖动复制，以及落点指示、取消和边缘滚动。

基线：Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT，Copyright 2026 Wonder Assembly LLC。

| 原作者源码 | Windows 对应 |
| --- | --- |
| UI/NativeLayerList.swift：validateDrop、place、draggedLayers | src/layer_drop.h：固定父组/锚点、根去重、面板顺序、组内逆序处理和底部插入 |
| Document/LayerGroups.swift：canPlaceLayer、placeLayer | 既有 placeLayer 增加 atBottom 参数，沿用父组合法性、剪贴维护和层级验证 |
| Document/SelectionClipboard.swift：duplicateLayer | dropLayers 复用已移植的单根子树复制，再放至目标，一次提交 |
| UI/NativeLayerList.swift：mouseDown/native drag tracking | src/layer_drag_ui.h / editor_ui.h：Win32 捕获、拖动阈值、插入线、目标组边框、Alt 状态、Esc/丢失捕获取消和滚动定时器 |
| CompositorTests/LayerTests.swift：moveLayer、duplicatingALayerByDraggingPlacesTheCopyAsOneStep | tests/drop_tests.h 与 layer_drag_tests.h：核心数据、历史、工程及真实原生消息检查 |

AppKit 的拖拽/粘贴板服务由同一 Win32 图层列表中的鼠标捕获替代。暂不做跨窗口/跨工程拖放，也不冒充支持蒙版或图层效果拖拽。

## 规则

- 从名称或图片缩略图拖动。眼睛、组箭头、蒙版缩略图仍是独立控件；Alt 点击底部剪贴条带仍创建/释放剪贴，不开始复制拖动。
- 普通行上半段指向其上方插入线，下半段指向下一可见行上方；组中间一半是拖入组，顶部/底部四分之一是插入边界。列表末尾空白区域落到根层栈底部。
- 多选中按下一行先保留选择集，越过系统拖动阈值后带上全部所选根；未拖动的普通点击在松开时回到该行单选。选择组时携带后代，已经选中的后代不重复移动/复制。
- 按面板顺序处理根；组内放置反向处理，保证落位后相对顺序。父组、锚点 UUID 和底部标志在修改前固定，避免第一层移动后让第二层落点漂移。
- 移动后保留所移动根的多选，最高根为主项。Alt 复制沿用原版逐根 duplicateLayer：多根全部复制，但最后处理的副本成为单选主项；Ctrl+J 仍选中全部副本根。
- 组复制保留子树、内部父组/剪贴 UUID、图片/蒙版资产及折叠状态；拖入折叠组后展开目的组。
- 插入线/目标组边框和复制“+”只更新列表与状态栏，悬停不修改图层、修订或历史；松开后一次提交。Esc、丢失捕获、失焦、面板外松开均取消。边缘滚动每 80 ms 检查一次，不产生历史记录。
- 自己/后代父组等无效落点禁用。Windows 对“多选中的某个根同时是插入锚点”整体拒绝移动，避免逐根部分落位；Alt 复制到原层上方允许。无变化的落位不增加历史。
- 维持原版剪贴连续性规则：拖离来源可能解除剪贴链接，拖入现有剪贴范围可能加入剪贴。父组透明度/蒙版与层序变化可能改变外观，不保证画面在任意排序后不变。

## 边界

所有操作先修改候选文档再验证，层级/来源像素预算失败不替换原文档。复制仍受 Windows 256 层、6400 万来源像素预算限制，超层数目标提前禁用。菜单移入/移出和上移/下移继续可用。

尚无跨工程拖放、蒙版/效果拖拽复制、画布 Alt 拖动复制、多选画布变换、鼠标扭曲手柄。尚未在 Mac 原程序上做运行或像素对照。Windows 系统移动/十字/禁止光标加蓝色落点反馈替代 Mac 专用光标。
