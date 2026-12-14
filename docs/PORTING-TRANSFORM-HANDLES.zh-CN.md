# 0.29.0 普通图层拖拽变换

固定基线：Compositor 1.4.6，`fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT。Windows 使用本机 MSVC、Win32、Direct2D/WIC；原图标保留。

## 源码对应

- `Document/LayerTransform.swift` 的 `handles`、`point`、`TransformDrag.updated` → `src/transform_handles.h`。八个角/边手柄，旋转后用局部坐标计算大小；反向手柄固定为锚点；Option 对应 Alt，锚点改为中心；默认比例锁定，Shift 对比例锁定取反；旋转中心不变，Shift 按 15° 取整；跨过锚点产生正宽高和轴翻转，保留源像素。比例缩放沿原对角线投影。交互宽高遵循上游 1–300000 像素范围，同时保留当前 Windows 位置/角度容量校验。
- `Rendering/TransformOverlay.swift` 的八点几何、旋转点、`hit`、`resizeCursor` → `TransformGeometry` 及 `transform_handles_ui.h`。旋转手柄与上边中点保持 28 个逻辑屏幕单位，命中半径 10 个逻辑单位；DPI 转换后用 Win32 四种标准缩放光标替代 AppKit 光标，旋转使用十字光标。整条边可命中，几何不受源像素翻转改变。
- `Document/EditorSession.swift` 的 `beginTransform`、`previewTransform`、`commitTransform`、`cancelTransform` → `LayerHandleEdit` 原文档快照与 UI 事务。预览不修改现场文档、修订号或历史；Ctrl+T 为 persistent，连续手势后 Enter/应用统一提交；直接 V 手柄拖动为 transient，松手提交。取消保留原文档；无变化不产生历史。切换工具、图层或执行其他文档命令先确认已完成手势的草稿。Ctrl+T 与现有自定义快捷键的 `transform` 稳定标识保持；显示控件新增可改键项。
- `Rendering/EditorCanvas.swift` 的变换拖动分支 → 按住 Shift/Alt 的实时重算，鼠标预览按整像素/整角度取整，键入字段保留小数。取手柄时用初始手柄加指针位移避免跳动；Windows 增加精确零位移保留，避免三角函数误差把一次单击记入历史。捕获丢失/拖动失焦取消整个当前事务；先清理事务/拖动状态再释放捕获，兼容渲染器销毁。
- `CompositorTests/TransformTests.swift` 的 rotatedResizeKeepsOppositeAnchorAtEveryHandle、moveRotateAndShiftConstraints、hoverRegionsMatchRotatedEdgesCornersAndRotationHandle、documentMappingAndRotatedHitTesting、previewCommitCancelAndUndoPreserveSources 等 → `tests/transform_handles_tests.h`；新增 `src/transform_handles_ui_tests.h` 验证实际 Win32 消息、后台合成、手柄与图像同帧、取消和持久化设置。

## 本批交付边界

普通单个可见图像图层的拖拽缩放、旋转与 persistent 变换已接入。图层带蒙版时，图像变换仍调用已有 `setLayerPlacement`：链接蒙版跟随，未链接蒙版保持原文档位置，资产不重采样。蒙版编辑目标、组和多选的手柄不开放；原有数值变换继续保留。空白无源图、隐藏/隐藏父组拒绝手柄编辑。

Ctrl+T 遇到像素选区明确提示先取消选区；不把整层变换冒充选区缩放/旋转。Ctrl 拖动手柄的自由扭曲明确提示尚未实现。自动吸附、组/多选/独立蒙版手柄和浮动选区变换仍待后续批次。原版按系统坐标提供的 Control 自由拖动/Command 扭曲不能直接无区别映射到 Windows Ctrl，当前没有开放扭曲分支。

V 的普通手柄默认显示，可以从“视图 → 显示变换控件”关闭；Ctrl+T 显式编辑时仍显示。显示控件偏好与现有 `.layout` 文件一同保存，旧文件仅有面板宽度时按默认开启载入；比例锁定为会话内参数。后台复用现有 CPU 合成，尚未引入原版 GPU/低分辨率变换预览。图像与手柄采用同一完成帧，不承诺复杂层栈固定刷新率。没有 Mac 逐像素、色彩管理或真实多屏 DPI 对照结果。

0.29.1 修正 Win32 光标事件顺序：通用工具的 WM_MOUSEMOVE 刷新优先调用变换手柄判断，避免覆盖 WM_SETCURSOR 已选的缩放光标；捕获时每次移动显式维持当前操作光标，并在松手/预览完成后按最新位置刷新。八方向悬停、旋转/身体、旋转图层的方向映射和捕获拖动已增加实际 GetCursor 窗口断言，见 VALIDATION-0.29.1.md。
