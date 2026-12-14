# 像素选区移植记录（0.21.0）

基线 Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，Wonder Assembly LLC / MIT。上游只读；Windows 继续使用 C++17、Win32、Direct2D、WIC。

| 原版来源 | Windows 对应 | 本轮范围 |
| --- | --- | --- |
| `Document/Selection.swift`：DragBox、SelectionMode、applySelection、moveSelection、selectAll/deselect/invertSelection | `pixel_selection.h`、`pixel_selection_ui.h` | 整像素矩形/椭圆，新建/添加/减去，移动轮廓，全选/取消/反选，空选区与未选区区分；不可变历史快照 |
| `Rendering/EditorCanvas.swift`：beginMarquee、updateMarquee、marqueeConstrainArmed | `pixel_selection_ui.h`、`app.cpp` | 按下时锁定模式：Shift 添加、Alt 减去且优先；按下后新按 Shift 才锁正方形/圆；选区内拖动只移动轮廓，Esc/捕获取消丢弃草稿 |
| `UI/LassoControls.swift`、`EditorSession.swift` cycleToolMode | 选框工具与动态顶部控件 | 矩形/椭圆、三种合并模式、椭圆消除锯齿、取消选择、空选区提示；M 返回上次形状，Tab 切换形状 |
| `Document/SelectionEdits.swift`、画笔 selection clip | `selection_edits.h`、`appearance_input.h`、`core.cpp` | 前景/背景填充、透明删除、反相和曝光仅处理选中区域；画笔/橡皮/蒙版共用裁切，旋转/翻转/缩放层及独立蒙版映射 |
| `UI/KeyboardShortcuts.swift` | `shortcuts.h`、`shortcut_ui.h` | Ctrl+A、Ctrl+D、Ctrl+Shift+I、Alt+Delete、Ctrl+Delete；六个新增动作可改键，共 90 个；旧自定义键优先于新增默认键 |
| `IO/ImageResizer.swift` fresh CanvasDocument | `canvas_ops.h`、`image_ops.h` | 裁剪、画布/图像尺寸、修边、整幅旋转/翻转提交时清除临时选区；撤销恢复；不变操作保留选区 |

选区属于文档会话和撤销历史，不写入当前 `.comp` 格式；保存重开保留选区内已经修改的像素与蒙版，选择轮廓消失。合成器与 PNG 导出不画轮廓。不要把选区误认为图层蒙版：选区决定接下来在哪些位置编辑；蒙版保存图层的遮盖关系。

没有选区意味着整层可编辑；明确减成空选区则禁止编辑，并显示提示。反选全画布按作者实现返回“没有选区”。在选框工具中，方向键移动轮廓 1 像素、Shift+方向键 10 像素，不移动图片；V 仍移动图层。本轮没有移动选区内像素，Ctrl 拖动移动像素尚待移植。

Delete 在画布焦点下有选区时删除所选图层中选中的像素；编辑蒙版时用背景黑/白填充该区域；右侧图层“删除”按钮和列表焦点下 Delete 仍删除图层。Alt+Delete 填前景，Ctrl+Delete 填背景；没有选区时填满整层。文本框保留原生 Ctrl+A/Delete。

**平台替代边界：** Mac CGPath 布尔运算和 CGContext 遮罩以 Windows 4×4 子像素位集合替代，先求并/差再平均覆盖，避免多次添加带来接缝；64×64 稀疏压缩块和只读共享减少常量选区及历史开销。位块上限 16384，位图偏移上限 100 万文档像素。轮廓按 50% 覆盖阈值提取，Direct2D 黑白虚线动画；轮廓缓存为文档空间路径，移动/缩放复用。拖动草稿不重新合成、不重新上传图像。本轮仍重画已有画布和覆盖线，并非 Mac 独立 overlay layer。

选区覆盖映射到变换后的源像素中心，采用对应文档像素的覆盖率；与 Apple 的变换遮罩采样并不逐像素一致。矩形整数边界及基本变换已用数值参考验证；椭圆采用有限子像素精度，没有 Mac 实机参考图证据。

仍缺自由/多边形套索、魔棒、对象/主体选择、选区像素移动/复制/剪贴板、羽化/扩展/收缩、从图层/蒙版载入选区、选框参考线/网格/边缘吸附以及作者带工具图标和加减符号的光标。本轮只开放已实现的选框工具，没有用不可用菜单冒充完成其余功能。
