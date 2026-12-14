# 0.16.0 刷头硬度、软刷覆盖及尺寸规则移植

基线：Compositor 1.4.6，`fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT，Copyright 2026 Wonder Assembly LLC。

来源：`Document/BrushStroke.swift` 的 `BrushRaster.falloff`、`spacingFraction`，`Rendering/MetalBrushCoverage.swift` 的 `brushCoverage`、`tipDensity`、`segmentDensity` 和软/硬覆盖分支；`Document/EditorSession+Brush.swift` 的 `changeBrushSize` / `changeBrushHardness`；`UI/BrushControls.swift` 和 `UI/KeyboardShortcuts.swift`。对应 `CompositorTests/BrushTests.swift` 的软线比单点积累更多覆盖、整笔透明度封顶、旋转/翻转/非均匀层上的圆形刷头等测试意图。

硬度 100% 保留既有硬圆胶囊与像素边缘抗锯齿；0–99% 在硬度半径以内为实心，外圈使用归一化高斯 `(exp(-2.5*u*u)-exp(-2.5))/(1-exp(-2.5))`，刷头边缘降到零。单点在像素中心采样，零硬度的最中央像素可能因点击落在亚像素位置而略低于 255，这是该公式的结果。

软线把覆盖换算为光学密度 `-log(max(1-coverage,.001))`，在每条移动线段的刷头支持范围内作原版八点 Gauss-Legendre 积分，再除以 `max(.25,diameter*.025)` 的沉积间距。 touched 256×256 float 密度块累积到 20，像素覆盖为 `round(255*(1-exp(-density)))`。最后仅一次乘笔画透明度，与本笔原始像素合成；自交可累积软覆盖但不能超过工具透明度，新笔画可以继续叠色。原图、擦除的预乘颜色/alpha 和 Gray8 蒙版都走同一覆盖。相同指针位置重复消息不增加软覆盖。

Windows 的替代：将 Metal 积分翻译为 CPU，保留现有按线段更新的画笔路径，不引入 Qt 或第三方图形运行时。每笔创建 16385 项密度表以减少内循环 exp/log，硬度 ≥95% 的极薄软边用精确公式；密度表只存在于笔画期间。已对 0/25/50/75/90/99% 硬度和每个 20001 个距离点验证单点 alpha 误差小于一个 8 位档位；这是表插值验证，不是完整 Mac 像素对照。

尺寸栏从半径改为**直径**，1–2000 像素，默认 40，栅格内部继续用直径/2。已有工程的像素与变换不变，刷头参数不属于工程字段；旧测试的半径数值翻倍，以保持原来物理刷头尺寸回归。`[` / `]` 以约五分之一变化且至少 1 像素；`Shift+[` / `Shift+]` 到下一个 25% 边界，例如 80% 向下到 75%、向上到 100%。笔画期间忽略尺寸/硬度快捷键，参数在开始时固定。Enter 应用输入并回到画布。76 个动作支持改键；旧配置占用 Shift 括号时保留旧分配，新增冲突默认留空。

边界：刷头硬度/直径为会话状态，不增加工程或设置格式。沿用 Windows 原有图层栅格边界与线段路径，本轮未移植原版可替换的样条尾段、笔画沿画布扩张、圆形刷头光标、右键尺寸/硬度拖动、选区裁切、压感和其余修图工具。0.15.1 的工具激活终点重置保留。没有 Mac 运行参照，不宣称完整刷头或像素一致性。性能和实际验收记录见 VALIDATION-0.16.0.md，人工检查见 TESTING.zh-CN.md 的 X 节。
