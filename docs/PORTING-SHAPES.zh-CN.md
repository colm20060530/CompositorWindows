# 形状工具源码移植记录（0.50.0）

基准：Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3（MIT / Wonder Assembly LLC）。未修改upstream参考代码。Windows继续使用MSVC2019、Win32、Direct2D/WIC，不引入Qt。

| 原作者模块 | Windows对应实现 |
| --- | --- |
| Document/ShapeTool.swift：ShapeKind、ShapeDraft、beginShape/dragShape/finishShape | shape_ops.h、shape_ui.h：矩形、椭圆、圆头直线，整数锚点与DragBox取整；矩形圆角快照，直线端点以包围盒单位坐标保存 |
| Document/Selection.swift：DragBox.rect | Shift正方形/圆形与Alt中心盒；直线Shift按原长度吸附到45°方向，Alt不改直线端点（沿用源代码） |
| Rendering/EditorCanvas.swift：snappedCorner与drawShapeDraft | 使用已有选择端点吸附器，参考线/画布/图层/网格目标与Ctrl临时绕过；后台在当前层上方、较高层下方插入临时栅格层以正确遮挡 |
| UI/ShapeControls.swift | U、Shift+U/Tab三模式；半径0～5000、线宽1～5000，日常滑块分别0～200、1～100；数值上下箭头、标签拖动、前景填色；不同模式只显示适用参数 |
| Document/SelectionClipboard.swift：addPixelLayer | 按作者规则在活动层上方/活动组内部插入、独立命名选中新层、保留选区但不使用选区裁掉形状，一次历史；取消和工具切换丢弃草稿 |
| LayerShape/liveShape | core.h中的ShapeStyle/LayerShape与原图像指针身份绑定。像素画笔/滤镜替换图像后不再是liveShape；提交时清理失效元数据，不用原形状覆盖像素编辑 |
| ShapeTool.redrawShape / shapeTransformPreview | 确认变换后重新绘制，保持文档像素圆角和线宽；保留原图Undo和蒙版世界放置；圆角矩形拖动预览在渲染线程按最多2048边长重绘 |
| IO/ProjectStore.swift、EditorSession+Projects.swift | shape可选字段与kind/red/green/blue/cornerRadius/lineWidth/start/end保存；归一化端点采用CGPoint Codable的二元素数组。载入保留已保存PNG，不因载入重绘；非法、未知样式字段拒绝，不静默扁平化 |
| CompositorTests/ShapeToolTests.swift | 直接按作者矩形像素范围、圆/中心约束、取消、圆角/胶囊断言移植；另测直线、栅格身份、重绘、蒙版、工程往返和恶意样式字段 |

Windows栅格化替代：Core Graphics路径填充/描边由C++距离判断与边界8×8采样替代；直边/内部区域直接写入，避免整张图重复边界计算。未声称与Mac的抗锯齿逐像素相同。草稿按屏幕需要的尺寸绘制，最长边不超过2048；最终像素按完整尺寸生成，预算仍为16,384单边、32MP单面、64MP源资产，不能据此宣称原版GPU/分块容量或速度。

作者当前finishShape代码中的零长度Line会生成圆头小点；Rectangle/Ellipse点击无拖动不生成图层。代码注释泛称“点击不新增”与Line分支实际行为不同，本版跟随实际Line实现，并在验收步骤中注明。形状参数用于下一形状，源ShapeControls没有加入“选中旧形状再改样式”的编辑模式，本版也不伪装提供该能力。文字、任意贝塞尔路径、形状描边、矢量SVG导入不属于这批。

保存仍是已有Windows光栅工程子集加shape字段；没有Mac实机工程交叉打开证据。0.49.1及更早Windows版会明确拒绝含shape的新工程，不能把它当作无损向后兼容。像素编辑后的原形状按作者保存为普通PNG层；旧版可以读取无shape的既有光栅子集。

验证入口：tests/shape_tests.h、src/shape_ui_tests.h、TESTING.zh-CN.md的BV节，最终数量与证据见VALIDATION-0.50.0.md。原圆角图标和21个vendor文件均保持。
