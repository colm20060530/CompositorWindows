# 浮动拾色器工作流移植对应（0.54.0）

固定基线Compositor1.4.6：fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Wonder Assembly LLC。upstream仅参照，未修改。

| 作者源码及测试 | Windows对应 |
| --- | --- |
| Document/ColorPalette.swift：openColorPicker、ColorPickerState、sampleIntoColorPicker、closeColorPicker | color_picker_ui.h与color_workflow_ui.h：前/背景单一浮动状态，原色与工作色分离，采样只更新工作色，确定更新目标调色板；取消不修改调色板。共享HSB与Hex算法保持灰/黑的既有Hue语义 |
| UI/ColorPickerSheet.swift的FloatingPanel宿主与channelRow | Win32 owned WS_EX_TOOLWINDOW及主消息循环；RGB原生Edit方向键/Shift微调，R/G/B标签捕获拖动。复用已验证SV/Hue缓冲绘制与用户20个常用色位 |
| UI/FloatingPanel.swift.positions及ColorPickerTests.pickerReopensWhereItWasLastLeft | 进程内共享上次窗口左上角，首次按画布居中、开着切目标保持位置；工作区限制应对移除显示器。作者明确为app session，本轮没有引入跨重启位置保存 |
| Rendering/EditorCanvas.swift的picking、samplingOriginal及refocus | 普通画布点击/拖动优先采样，Space/中键保留导航，滚轮/视图操作可用；松手回拾色器，一次取样Esc恢复按下前工作色；透明处/画布外不改变有效颜色 |
| ColorPaletteControls.onChange(isMaskSelected) | sync选中蒙版时取消RGB拾色器，保留蒙版黑白颜色入口 |
| CompositorTests/ColorPickerTests.swift | 原HSB/Hex测试保留；新增真实浮动窗口采样、前后景只在OK提交、取消、会话位置、窗口目标切换、输入法、键盘/标签拖动、导航互操作及过期关闭消息检查 |

Win32替代使用共享生命周期和带代号的延后关闭消息，确保颜色控件回调结束后再销毁窗口，旧消息不会关闭新状态。父窗口保持启用；取色不落笔、不变换图层、不改选区或撤销。开启文件/调整等新的模态场景时取消未确认的浮动颜色草稿，防止窗口与对话框生命周期交叉。

平台与范围：保留Windows已有754×510逻辑客户区和用户要求的48基础色/20常用色，不照搬Mac更小的面板尺寸。只对前/背景及形状前景入口使用持久浮动宿主；扩展色、网格色、JPEG背景、滤镜颜色等嵌套对话框继续使用其原模态宿主并共享RGB交互。未实现的文字、图层效果等颜色目标没有伪造入口。Windows原有严格数值校验与确定失败时保留窗口的规则保持，没有承诺Mac系统颜色管理或像素完全一致。

手工步骤见TESTING.zh-CN.md CA节；核心、原生窗口与交付校验见VALIDATION-0.54.0.md。
