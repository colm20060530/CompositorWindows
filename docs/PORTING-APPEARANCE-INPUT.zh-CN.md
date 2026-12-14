# 0.13.0 数字透明度、画笔笔划透明度与拖眼睛显隐

对照固定 Compositor 1.4.6 / fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，原项目 MIT，Copyright 2026 Wonder Assembly LLC。

## 来源与移植规则

- `Compositor/Document/EditorSession+Brush.swift` 的 `typeOpacityDigit`：单键 1–9 对应 10–90%，0 对应 100%；0.6 秒以内连续两位设精确百分比，00 沿源码夹到 1%。一对数字处理后清除待配对数字。移动工具设置选中图层，画笔及橡皮设置工具透明度；绘画过程中不接受透明度切换。未实现的渐变、修复等工具没有接入。
- `Document/LayerAppearance.swift` 的 `setSelectedLayersOpacity`：全部选中 ID 单独赋值，包含隐藏层、组和同时选中的组内子层；不扩展未选中的后代，不对祖先去重。组本身与子层自己的透明度会在合成时共同起作用。有限值夹到 0–1；没有变化不增加撤销记录；像素、蒙版和层级不改动。
- 原版 `canEditOpacity`、`canEditAppearance` 限单选。本版保留该限制，多选透明度用数字键；没有新增原作者没有的多选混合模式编辑。
- `Document/BrushStroke.swift` 的分块 coverage、hardness >= 1 的 lighten 覆盖和原始底图加整笔划 opacity：Windows 在已触及的 256×256 Gray8 瓦片记录最大覆盖，每次根据绘画开始前的像素或扩展后的蒙版底图合成。因此同一笔重叠不突破设定透明度，新的笔划再叠加。原 CoreGraphics/Metal 圆头绘制改用现有 C++ 胶囊线段栅格化，尚未实现软笔头和笔划平滑；不声称 Mac 边缘逐像素一致。保留局部合成和整笔划稳定的目标缓冲区。
- `Document/EditorSession.swift` 的 `beginVisibilitySwipe` / `setVisibilityInSwipe` / `endVisibilitySwipe`、`UI/NativeLayerList.swift` 的 `EyeSwipeButton`：按下眼睛决定显示/隐藏状态，拖过其他行赋予相同状态，松开后整次一步撤销；不改变当前主图层、多选或蒙版编辑目标。原版 AppKit 事件跟踪和 autoscroll 用 Win32 鼠标捕获与定时滚动替代。Windows 补充跨过中间行、失去捕获时结束，以及 Esc 取消。
- `UI/KeyboardShortcuts.swift` 原有十个 opacity digit 动作：加入 Windows 的稳定 ID 快捷键表，共 69 个动作，支持改键、清除与恢复默认。主键盘和数字键盘数字均可用；改键后原键失效；文本输入不执行快捷动作。若旧配置已把某数字分配给其他动作，只清除该新数字动作的默认绑定，保留用户旧绑定，其他非法或冲突配置继续拒绝。

对照测试：`CompositorTests/LayerAppearanceTests.swift` 的多选数字透明度、文件夹赋值和撤销；`CompositorTests/BrushTests.swift` 的数字输入、整笔划重叠封顶和蒙版透明度。对应 Windows 验证见 `tests/appearance_input_tests.h` 和 `src/appearance_ui_tests.h`。

## 当前范围

画笔上方增加不透明度百分比输入框，范围 1–100。Enter 或离开输入框后生效，也可直接使用数字快捷键。它与右侧图层不透明度分开，当前属于会话工具设置，没有新增工程字段或启动记忆。

显隐拖动修改行本身的 visible；关闭组仍让子层保留自己的显隐值。撤销恢复原混合状态，工程保存保留结果。没有 Alt 单独显示图层功能，固定基线 EyeSwipeButton 也未实现该手势。

尚缺硬度/软头、刷头光标、平滑/直线约束、选区限制、蒙版全画布扩展等。验证结果与平台边界见 `VALIDATION-0.13.0.md`。
