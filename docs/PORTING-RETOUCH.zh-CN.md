# 修图工具组逐项移植核对（0.49.0）

固定上游Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3；MIT，Copyright 2026 Wonder Assembly LLC。新增vendor/HealPixels.c/.h与upstream对应文件逐字节相同，保留Compositor-LICENSE；MSVC C编译仅定义_USE_MATH_DEFINES提供M_PI。

| 原作者来源及行为 | Windows实现/检查 |
| --- | --- |
| BrushStroke.swift / SpotHealingMode三个类型 | RetouchSettings / HealingMode，UI三选项，顺序内容识别、创建纹理、近似匹配；J和Tab |
| BrushStroke.publish深色wash，不使用前景色 | 原笔刷覆盖累积，31/255灰色、0.45覆盖的临时图像；只在落笔到松手间显示，Esc丢弃；窗口另存wash截图 |
| BrushStroke.heal覆盖边界、(maxSide+32)*3.2搜索区、原像素输入 | RasterRetouch.finish裁剪同一搜索区，独立原图/覆盖输入，RGBA/BGRA显式交换；直接spot_heal，保持种子、opacity、边缘膜融合和三模式公式 |
| heal最后通过selectionClip发布 | 几何覆盖和选区分开，内核仍见完整刷过范围，最终选择/羽化约束修复像素；六组模式/透明度与原C逐字节比对 |
| BlurTool.blurSample，Radius独立于画笔大小，以pixelToDocument行列式换算源图sigma | retouchBlur，0.5–50画布像素、滑块0.5–20；透明补边/蒙版背景色、内存预算下的fit缩样、源网格放置和不可变每笔样本 |
| Core Image applyingGaussianBlur | 使用既有spatialblur::gaussian CPU替代：窄核离散Gaussian/宽核方差匹配盒；没有冒充复用Apple内核。本版在后台准备每笔样本，原版可按tile延迟渲染；巨图首笔延迟与内存行为不同，完成后绘制复用样本 |
| Blur对像素source-over、对mask灰度混合 | RasterRetouch.append按原笔尖覆盖、Strength和选区混入；普通/独立/组蒙版不扩展放置；原图片像素不变 |
| SmudgeLiquify.WarpStroke起点拾色、spacing=diameter*.005、hardness<=.98、strength>=.01 | RetouchWarp，起点只拾色；后续密集落点，携带上一次painted的浮点颜色，避免反复盖起点形成幽灵副本；CPU逐像素译写 |
| MetalWarp.warp_push位移场，spacing=diameter*.025 | RetouchWarp保存稀疏64×64 float2位移瓦片，读取每个dab之前的局部位移，再从不可变原图双线性采样一次。使用该GPU算法的CPU翻译，未采用反复采样像素的Swift CPU旧退路；小图单行/单列边界安全适配 |
| EditorSession.finishWarp直径+4、硬tip/opacity1、replacement copy、按diameter*.05稀疏重放 | RetouchWarp.finish只将经过路径复制回原图自己的网格；透明像素用替换混合，可降低Alpha；保留原网格和画布外原像素，选择/羽化仅限制最终发布 |
| BrushControls三模式、大小/硬度/Opacity或Strength，Blur独有Radius | 原生深色模式选择器、数值框、硬度/强度/Radius滑块；窄窗口自适应压缩，宽窗口增加滑块宽度；滑块无白底闪烁 |
| NumericScrub / arrowSteps / unit help | 大小/硬度/强度/半径标签可拖动；数值上下键调整，Radius步长0.1；保留右键调大小/Shift右键硬度和数字透明度；源帮助文本及双语工具提示 |
| EditorSession.tipFamily，healing与brush家族0，clone家族1，smear家族2 | normalTip/cloneTip/smearTip；R独立40px软刷起点，J共享普通笔尖；修图不启用Smoothing。没有擅自给J发明独立家族 |
| EditorCanvas J/R/Tab，cycleToolMode | J=修复，R=涂抹工具组，Tab循环已实现的模式；画笔/擦除、选框形状、套索、仿制取样层和渐变形状也按源支持。Object未实现，不开放虚假的魔棒对象模式。原版R不等于Photoshop旋转视图键 |
| canPaint / canEditLayers / isMaskSelected限制 | 单一有效可见目标；空选区/隐藏父组/多选拒绝；修复/液化/涂抹不编辑蒙版，Blur可编辑启用蒙版；不提供原作者没有的全层修复取样开关 |
| finishBrush / cancelBrush / commitPaintSnapshot | 每笔背景准备/收尾，不把临时wash/画布working资产保存到历史；确认才一次history，Esc/取消恢复原资产；保存.comp为实际像素，不添加不支持字段 |

范围审计：本批包含所有六个现有模式及其参数、绘制预览、模式循环、取色、选区、蒙版适用范围、取消、历史、工程往返和双语；不是只实现六个入口。Retouch窗口检查另覆盖短/高窗口、侧栏宽度和100/125/150% DPI，测量参数标签是否容纳实际文本。保留原圆角图标。

Windows替代边界：本版为CPU执行，未新增Metal或D3D计算后端；密集栅格/全尺寸画布工作副本受既有像素预算约束，极端缩放图层/巨型刷头可能比原版tile/GPU更慢或更早触发预算。处理取消会丢弃结果，但原C内核内部没有中断回调，需等当前内核返回；没有把取消写成即时终止的承诺。Gaussian/原图栅格化/浮点舍入与Apple实现可能不同，缺少Mac实机逐像素参考。选区/工具参数仍按当前Windows工程格式和会话边界处理，不能据此宣称完整Mac工程互通或项目全部复刻完毕。

验证入口：TESTING BT，tests/retouch_tests.h，src/retouch_ui_tests.h，VALIDATION-0.49.0.md。两张examples PNG是确定性的验收素材。


0.49.1交互修正：Windows准备线程启动前保留画布捕获，消息泵缓存移动/松手并按顺序回放，含各事件当时的Shift状态；准备时Esc、焦点/捕获中断会丢弃本笔。J/R后台任务不再复用通用模态处理窗，慢任务只更新状态栏，不禁用或激活其他窗口。普通画笔专属控件按最终可见状态显示，避免每笔sync瞬时覆盖修图参数；修图布局直接落到对应位置。状态栏前置目标层名，未发生像素变化时显示选择正确图层的提示。完整回归见VALIDATION-0.49.1.md。
