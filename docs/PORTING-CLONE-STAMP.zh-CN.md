# 仿制图章移植记录（0.48.0 / 0.48.1）

固定基线Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Wonder Assembly LLC。

| 原源码 | Windows对应 |
| --- | --- |
| Document/CloneStamp.swift | clone_ops.h：CloneSettings、set来源/清偏移、整数偏移、对齐/非对齐、空闲/绘画来源位置、当前层/可见合成取样 |
| Document/EditorSession+Brush.swift | clone_ui.h及app.cpp：先设置来源才开始，不允许蒙版；每笔开始固定来源；普通图层网格扩展、独立历史、Esc/撤销/重做 |
| Document/BrushStroke.swift 的clone/sample发布 | StrokeCoverage.sample及core.cpp：固定来源通过软刷覆盖绘入，样本透明时不清除目标，来源在笔划中不可变，选择/羽化覆盖与整笔透明度封顶 |
| Rendering/EditorCanvas.swift | Alt点击设来源；Shift连线从上一笔终点计算来源偏移；Direct2D来源十字和既有刷圈；切换工具结束当前笔划 |
| UI/BrushControls.swift及EditorSession的笔刷默认/缓存 | 对齐、当前/所有图层、大小/硬度/透明度；图章独立默认40像素/硬度0并记住同会话更改，离开时恢复原画笔/橡皮参数 |
| CompositorTests/CloneStampTests.swift | 复制绿方块、后续对齐复制红色、非对齐重新复制绿块；独立软刷起点/还原等翻译为核心/窗口测试，并补齐多层、透明、旋转、选区、历史和工程往返 |

CGImage/CGContext/Metal接口没有直接复用。Windows使用现有CPU软刷积分、8位预乘BGRA源上合成与双线性取样；取样变换的逆矩阵预先保存，避免每个像素重复计算三角函数。所有图层模式在笔划开始调用生产composite生成固定画布快照；当前层模式引用原始像素及世界放置，忽略其透明度、混合模式和蒙版（与原cloneSample意图一致）。取样透明或越界不擦除目标。

目标层按原有源像素网格与逆变换后的画布并集扩展；蒙版若原先隐式依附目标层，会固定其原世界放置。每笔绘入自己的可写副本，源快照保持只读；笔划结束裁掉透明补边，不重采样原像素。取消或完全无像素改变不保留新资产。相同笔划重复覆盖从笔开始前图像计算，防止不透明度叠加；下一笔重新获取来源快照。

仿制来源按文档ID隔离，源点、偏移及工具设置不写入.comp；工程保存已经写入的像素及放置。新S默认与Photoshop/作者一致，用户旧S自定义绑定优先，不因新增动作使旧配置失效。原圆角ICO保留。

0.48.1翻译EditorCanvas.clonePreview及BrushCursorOverlay的悬停源图、单次笔尖覆盖、落笔隐藏、旧新十字区域分别失效的行为；Direct2D替代CGImage/NSView。来源使用已有CloneSample逆变换和双线性采样；单点软刷复用生产SoftBrushTip及8位覆盖量化，额外按Windows选区约束预览。当前层直接复用不可变源资产，所有层复用已完成的全尺寸后台合成，未完成时隐藏旧图；Windows为控制悬停延迟将原作者1024上限适配为256、先裁剪可见画布，不重新合成整图。CPU缓冲、软刷查表和Direct2D位图复用；缓存键包含源图/放置/偏移/选区/可见范围/笔刷，目标设备更换时重新建位图。Alt取样期间隐藏笔圈和旧标记，松手恢复。屏幕预览对变换后的目标像素网格、图层混合/蒙版的叠加并非最终像素模拟；不把此项标为完整Mac像素一致。Windows双线性边缘、软笔栅格/8位Alpha量化及颜色管理与Core Graphics/Metal可能不同，没有Mac参考图逐像素一致证据。多层大图快照和网格准备在后台任务中进行，180ms以内不打开进度窗口，慢任务可取消；并非承诺所有半径/图片大小60fps。
