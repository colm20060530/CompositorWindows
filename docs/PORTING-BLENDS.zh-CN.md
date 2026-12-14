# 混合模式模块：来源、移植范围与差异

版本 0.3.0，2026-10-09。基线固定为 Compositor 提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`。原作者 Copyright (c) 2026 Wonder Assembly LLC，MIT，许可证随程序分发。

## 逐文件对应

| 原作者源码 / 测试 | Windows 对应 | 本轮处理 |
| --- | --- | --- |
| `Compositor/Document/LayerAppearance.swift` | `src/core.h`、`src/core.cpp`、`src/io.cpp` | 翻译 24 个模式的枚举、名称、顺序；工程继续保存英文名称，旧九种模式的标识不变 |
| `Compositor/UI/BlendModePicker.swift` | `src/app.cpp` 的 beginBlend / previewBlend / chooseBlend / cancelBlend | 翻译按图层 ID 绑定预览、取消不修改模型、确认才入历史；AppKit 控件改为 Win32 owner-drawn ComboBox |
| `BlendModePicker.swift` 的分组 | `blendGroupStart`、WM_DRAWITEM | 保留原版 1/4/4/7/4/4 分组；组间横线是视觉分隔，不占可选模式索引 |
| `Compositor/Rendering/SeparableBlend.swift` | `src/core.cpp`、`src/blend_math.h` | 原版调用 Core Image / Core Graphics，没有可直接复制的像素内核；Windows 为明确标注的系统组件替代实现 |
| `CompositorTests/LayerAppearanceTests.swift` | `tests/tests.cpp`、`src/app.cpp::smokeChecks` | 翻译九组已知像素、全模式临时预览不影响工程/保存/历史、确认一次撤销的测试意图 |
| `CompositorTests/BlendShortcutTests.swift` | `src/app.cpp::key / cycleBlend / smokeChecks` | Shift＋/－按原版顺序循环，首尾回绕；文本输入时不拦截；画布快捷键及文本焦点分支有测试 |

源码可在 [固定提交](https://github.com/robbietilton/Compositor/tree/fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3) 按表中路径查阅。没有将上述 Swift 文件直接编译进 Windows，也没有将系统滤镜包装器称为“原作者混合算法”。原测试中依赖图层组、画布缩放等未完成模块的部分没有冒称已经移植。

## 计算约定与待对照项

- 使用 8 位预乘 BGRA；混合先转为非预乘的编码 sRGB 分量，再按 source-over alpha 组合。正常模式保留原 Windows 版本的整数快速路径。
- 通用分离模式、柔光及 Hue / Saturation / Color / Luminosity 依据 [W3C Compositing Level 1](https://www.w3.org/TR/compositing-1/#blending)；非分离模式使用 0.30 / 0.59 / 0.11 亮度权重及越界颜色裁切。柔光暗部使用 W3C 三次多项式分支。
- 额外的线性模式、亮光、点光、减去及划分参考 [Microsoft Direct2D Blend 文档](https://learn.microsoft.com/en-us/windows/win32/direct2d/blend)。本实现没有调用 Direct2D Blend effect，也未以 Direct2D 逐像素差分测试作为验收结论。
- 实色混合定义为 `backdrop + source >= 1` 输出 1，否则 0。Microsoft 文档在和接近 1 时另有容差/平局规则，本实现不采用该规则；Apple 原版该边界尚待实机比对。
- 减去定义为 `max(backdrop - source, 0)`，划分定义为 backdrop/source，零除边界为 0/0→0、非零/0→1。Apple 归档滤镜说明对减去输入方向的文字表述存在歧义；不能仅据模式名称断言与原版所有像素一致。
- 原作者指出 Core Graphics 和 Core Image 的柔光存在差异。Windows 目前通过公式、手算彩色样例和上游九组灰度样例验证，**尚未取得 Mac 原程序导出参考图，因此不能宣称 24 种模式与原版逐像素一致**。

## 状态与文件安全

预览模式仅存于 UI 的 `blendPreview` 和 `blendLayer`，渲染时覆写文档浅拷贝中的对应模式。源图像保持共享只读；工程、保存状态、撤销历史均不变。选定后只提交一次；同模式不产生空撤销；图层切换后旧预览不能误写到新图层。取消提交新的渲染序号，过期帧不会覆盖最终结果。

工程按英文名称读写，不按枚举整数存储，因此本轮枚举重排不改变旧工程名称含义。全部 24 模式都有保存/重开像素一致测试；非法模式仍拒绝，组、蒙版等未知字段仍拒绝。该往返测试是在 Windows 内部完成，不等于 Mac 双向兼容验收。

## 本机证据

见 `VALIDATION-0.3.0.md` 和 `validation-0.3.0.txt`。下一模块建议先移植图层组及其合成/历史/工程结构，再接蒙版；两者依赖不能仅靠增加按钮完成。
