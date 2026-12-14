# 导航工具源码移植对应（0.53.0）

依据本地只读Compositor1.4.6，提交fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Wonder Assembly LLC。本轮未更新作者源码版本。

| 原作者文件与行为 | Windows对应 |
| --- | --- |
| Document/EditorSession.swift：hand/zoom工具、H/Z标签，zoom(to:anchor:)与zoomKeyboard | commands/shortcuts增加H/Z，可自定义，旧配置占用默认键时保留旧绑定；命令面板增加实际可用工具 |
| Rendering/CanvasViewport.swift：0.001–32倍率，setZoom固定锚点，17个keyboardZoomLevels及浮点容差，96点fit留白 | navigation_ops.h / app.cpp；物理屏幕像素为画布坐标，逻辑拖动距离和fit留白乘DPI；缩放不触发CPU文档重合成 |
| Rendering/EditorCanvas.swift：spaceHeld/hand开手与握手、drag translate、Zoom按下记录初值，水平3点门槛与pow(2,dx/100)，无拖动松手2或0.5倍 | navigation_ui.h保留初始倍率和落点；Win32鼠标捕获/松手/取消/失焦状态机，Space平移保持所选工具；双击第二次按下也走同一Zoom路径 |
| UI/NavigationToolHeader.swift：Pan/Zoom标题、0.1–3200%输入、Return/Escape释放焦点、失焦提交、Up/Down一或Shift十个百分点、%单位拖动，编辑中不覆盖输入 | 原生深色Edit/Static，严格校验与原值恢复、IME Enter保护、记录已显示文本避免仅聚焦就修改fit或把精确分数倍率取整；百分号横向拖动实时更新 |
| ContentView.swift顶栏100%、放大/缩小 | 顶栏补减号；Ctrl+1保留中心图像点，Ctrl+/−固定档位。键盘档位最高16倍；Z连续/输入上限32倍，按源码保持区别 |

平移和缩放始终属于视口，不改工程像素、图层位置、蒙版、选区、revision或历史记录。渲染复用现有Direct2D位图，仅重画视图及叠加层；没有“正在处理图像”任务弹窗。保留既有中键平移和滚轮缩放。色阶/曲线/色相等调整窗口的画布消息与键盘循环接入临时Space导航，Space优先于吸管取样；颜色范围面板也可Space平移而不取样。

平台替代：AppKit点换成Windows逻辑DPI单位；NSCursor替换为按DPI创建的开手/握手/加减放大镜单色光标，图标轮廓不声称和macOS系统光标逐像素相同。Mac触控板捏合、惯性/动量和手势旋转未实现；没有新增文档格式字段。原有选区/渐变/形状/变换的正在编辑手势优先，不能用Space在一笔绘画中途切换成平移。F纯画布复用同一编辑器状态。

测试步骤见TESTING.zh-CN.md BZ节。自动检查和实际版本证据见VALIDATION-0.53.0.md；没有Mac实机对照，不宣称全平台完全一致。
