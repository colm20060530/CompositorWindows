# 快捷键与多选变换移植（0.12.0）

基线 Compositor 1.4.6，`fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT，Copyright 2026 Wonder Assembly LLC。

| 原作者源码 | Windows 实现 |
| --- | --- |
| UI/KeyboardShortcuts.swift：ShortcutDefinition、ShortcutSettings.problem/save、canvasEvent、KeyboardShortcutsSheet、ShortcutRecorder | src/shortcuts.h、shortcut_ui.h、commands.h：稳定命令 ID、默认表、草稿、录入/清除/恢复、重复检查、原按键失效、原生输入边界、便携持久化 |
| Document/EditorSession.swift：transformsAsGroup、groupTransformMembers、groupTransformBox | src/selection_transform.h：所选可见像素层、所选组后代、祖先去重、旋转角点包围盒 |
| Document/LayerTransform.swift：following/placing；Document/LayerFlip.swift | 复用 layer_groups.cpp 中已有 followingTransform、setLayerPlacement；多选缩放/旋转按共同中心，翻转按共同轴 |
| CompositorTests/TransformTests.swift、MaskTransformTests.swift | tests/next_batch_tests.h 与 src/next_batch_ui_tests.h：数值、蒙版链接/独立位置、撤销和工程往返、真实窗口事件 |

## 按键选择

作者大量采用 Photoshop 同名快捷键，但不是所有操作都完全一致。Windows 将 Command/Option 转为 Ctrl/Alt；已实现动作统一从一个表分发，主菜单、右键菜单和工具提示显示当前设置。

- V/B/E 移动/画笔/橡皮，Ctrl+J 复制，Ctrl+G 编组，Ctrl+Shift+G 取消组，Ctrl+Alt+G 剪贴，Ctrl+Z 撤销，Ctrl+Shift+Z 重做。
- Ctrl+[ / Ctrl+] 调整层顺序，[ / ] 调整现有画笔半径，Shift+- / Shift++ 循环混合模式，Ctrl+- / Ctrl++ 缩放，Ctrl+0 适应、Ctrl+1 原尺寸。
- Ctrl+Alt+Shift+K 打开“编辑 → 键盘快捷键”，遵循 Photoshop 设置入口；提供当前已实现的 59 个动作，含未分配默认键的菜单动作。
- Ctrl+T 当前打开数值变换参数；没有自由变换手柄、透视或扭曲，不能视为完整 Photoshop 自由变换。
- Ctrl+Shift+E 导出 PNG、Ctrl+Shift+O 导入图层、Ctrl+Shift+B 新绘画层保留现有 Compositor Windows/作者约定；尤其 Photoshop 的 Ctrl+Shift+E 是合并可见图层，本预览尚未实现该动作，不能称为全部 PS 键位一致。
- 固定的列表导航、Ctrl+A、Ctrl+空格、输入框编辑键、Enter/Esc 与鼠标修饰手势保留原有语义，不能在设置中重分配。方向键及 Shift+方向键在画布中移动图层，在列表中导航/选择。
- 保留 Windows 系统按键，除现有剪贴键外，Ctrl+Alt 字母组合保留给 AltGr；支持带 Shift 的 Ctrl+Alt 组合。Win 键组合不录入。未支持的动作暂不列出。

Adobe 官方依据（2026-10-10 查阅）：[快捷键列表](https://helpx.adobe.com/content/dam/help/en/photoshop/using/default-keyboard-shortcuts/photoshop-keyboard-shortcuts.pdf)、[快捷键设置入口](https://helpx.adobe.com/photoshop/desktop/get-started/settings-and-preferences/view-keyboard-shortcuts.html)、[撤销与重做](https://helpx.adobe.com/photoshop/desktop/get-started/set-up-toolbars-panels/use-undo-redo-commands.html)。

## 交互与保存

设置在点击“保存”后生效，冲突时阻止保存；“取消”丢弃草稿，“恢复默认”仍需保存。设置保存为程序旁的 `CompositorWindows.language.shortcuts.json`，以临时文件加原子替换写入。写入失败保留旧设置，损坏/不支持版本的文件启动时保留原文件并使用默认键，不修改图片和工程。语言与快捷键独立；自检使用 D 盘隔离配置。

多选后 V 可在画布整体拖动，一次松开一次撤销；Esc 取消移动。数值 X/Y/宽/高/角度及翻转/旋转操作作用于共同包围盒。隐藏层、文件夹记录及未选层保持原位，选中组和其子层不会重复变换，组自身蒙版保持既有行为。链接蒙版跟随像素层，非链接蒙版保留独立位置。缩放和旋转不重采样源像素。选择集合保留，撤销/重做沿用原有回到主层单选行为。

原版的搜索列表、全部工具/文字/选区快捷键、自由变换手柄和扭曲、组蒙版独立变换仍未移植。SwiftUI/AppKit/UserDefaults 替换为 Win32/JSON，未声称窗口像素或 Mac 全功能等价；当前算法未建模 shear，延续已有仿射分解边界。没有新的帧率性能承诺。
