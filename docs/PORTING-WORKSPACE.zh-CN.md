# 工作区移植记录（0.52.0）

固定基线：Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT，Wonder Assembly LLC。upstream仅作源码参照，未修改。没有Mac实机截图或逐像素/全屏平台行为一致的证据。

| 作者源码 | Windows对应 | 保持的行为与适配 |
| --- | --- | --- |
| UI/CommandPalette.swift及CompositorTests/CommandPaletteTests.swift | src/workspace_ops.h、tests/workspace_tests.h | 字母顺序子序列匹配、单词起始/连续得分、五档相关度、短标题优势、稳定次序、可用优先、Up/Down循环、相同查询保留选择 |
| UI/CommandPalette.swift的菜单/工具收集 | src/palette_ui.h | 读取当前菜单路径（去除Windows助记键标记）、启用和勾选状态、实际自定义快捷键；补充已实现的矩形/椭圆/直线、套索、修图等工具具体模式；关闭面板后再异步执行 |
| UI/CommandPaletteView.swift | src/palette_ui.h | 410×290逻辑尺寸、搜索输入、结果列表、空结果、方向键/Enter/Esc、失焦关闭；Win32原生编辑控件保留IME候选确认，列表缓冲绘制 |
| IO/CompositorApplicationDelegate.swift、ContentView.swift、CompositorApp.swift | src/workspace_ui.h、app.cpp | F切换、忽略重复按键和文字输入；黑背景纯画布、隐藏编辑器控件、退出恢复窗口；Win32无边框覆盖当前显示器替代AppKit frame window及presentation options |
| Rendering/EditorCanvas.swift drawPixelGrid、Document/EditorSession.swift | src/workspace_ops.h及workspace_ui.h | 默认启用、zoom≥8、文档像素边界、1屏幕像素细线、灰0.55/Alpha0.45、可见范围裁切；用Direct2D合并几何避免交点叠加Alpha |

命令面板沿用作者Cmd+F对应Ctrl+F，纯画布沿用F；像素网格没有强加默认按键。三项接入现有自定义键，共148项。旧F/Ctrl+F已被用户分配时，新默认键让位。菜单读取使用保留的HMENU，纯画布移除原生菜单后仍能执行命令及切换语言。

Windows扩展：中文界面允许英文别名检索；菜单保留Windows的File项目，略去Help/About/Exit；底部蒙版按钮的隐式Alt动作在命令面板中转为明确命令；无进行中操作和选区时Esc也可退出纯画布。像素网格设置追加在旧.layout末尾，老文件保持默认启用，纯画布状态不保存。模式切换不触发文档修订或撤销；像素网格只做显示叠加，不改变合成和导出。自动适应随视口变化，手动缩放/平移保持。

边界：没有实现的文字、对象选择、独立Hand/Zoom工具不列入模式清单；不会通过菜单搜索制造并不存在的功能。Unicode分类和大小写使用Windows UTF-16与GetStringType/CharLowerBuff，未声称完整Swift Character字素等价、拼音检索或macOS多显示器Spaces一致。纯画布使用同一原生窗口，非Windows独占全屏。像素网格不同于可配置大辅助网格，本轮不加入其颜色/间距设置。窗口回归及人工操作见VALIDATION-0.52.0.md、TESTING BY节。
