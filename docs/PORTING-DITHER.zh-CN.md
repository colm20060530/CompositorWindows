# 0.45.0 抖色滤镜移植

固定 Compositor 1.4.6 / fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Copyright 2026 Wonder Assembly LLC。

## 来源与覆盖

行为基线 Document/Dither.swift、Document/Filters.swift、UI/FilterSheet.swift 和 CompositorTests/DitherTests.swift。Rendering/DitherPixels.h 原字节复制；DitherPixels.c 的像素公式、扩散顺序、阈值矩阵、图案数据和写回公式移入 vendor/DitherPixels.cpp；仅为MSVC编译将Apple dispatch block改为C++范围lambda、malloc添加显式类型、Kernel复合字面量改为C++聚合初始化、跨线程失败标志改为atomic。独立范围最多8段并行，线程启动失败时该段在当前线程完成；扩散算法仍按原蛇形顺序逐行执行。MSVC 仅抑制原二值覆盖转 float 的 C4244，未改变计算。源码归属保留在文件头及 Compositor-LICENSE.txt。

11种样式全部接入：Atkinson、Floyd–Steinberg、Bayer 2×2/4×4/8×8、半调圆点/线条/菱形、Mac图案、ASCII、CRT扫描线。黑白/双色/原图颜色三个模式，双色可调用现有20色位记忆选色器；相关参数及亮图案/暗底、圆形像素随样式显示。135项可改键动作，新滤镜不强加默认键。

参数默认和范围：像素尺寸2/1～32，色阶数2/2～8，扩散100/0～100，密度与对比度0/−100～100，网格8/4～64，角度45/−90～90，文字14/6～64，扫描线间距4/2～32，辉光35/0～100，圆点0/0～100，摆动0/0～64。尺寸和色阶数仅接受整数。滑条、数字、标题拖动/双击重置与现有参数窗口保持一致。

## Windows 适配边界

- 原 C 使用预乘 RGBA，Windows BGRA 在处理前后交换R/B；不转工作色彩空间、不声称HDR/16bit工作流。原文件中的 dither_quantize16 仅作为来源代码保留，并不代表本版有RAW导入或16位编辑。
- 像素块：原作者依赖 CGContext 高质量插值缩到 ceil(W/block)×ceil(H/block)，再最近邻放大并按原尺寸裁剪。Windows 明确替换为预乘域面积平均，末块按完整 block² 除数保留透明外侧的分数覆盖。圆形像素继续调用原 dither_dots。block=1时逐像素保持Alpha和全透明像素；block>1会像源流程一样重采样Alpha，不能称逐像素Alpha不变。
- ASCII：原CoreText系统粗等宽字体替换为GDI Consolas Bold、灰度抗锯齿、内存DIB栅格化。以M的宽度建立固定格子、逐字符居中，计算覆盖率、去重并按覆盖排序后传入原C选择字符。每次释放DC/字体/位图，后台线程不使用屏幕窗口。去换行、空集回退默认字符；最多64个Unicode码点，保留完整UTF16代理对。Swift以扩展字素簇计数，组合符/emoji序列的计数与字形可能不同；不声称字体逐像素一致。
- CRT辉光：沿用 sigma=间距×3+3、缩小倍数floor(sigma/4)、最终强度glow/100×2.5和原 dither_glow。CoreImage的边缘钳位/缩放/模糊替换为面积缩小、复制边缘补边、现有CPU Gaussian、双线性恢复。重采样/模糊按最多8段并行，原C的独立准备/扫描线/辉光范围也并行，误差扩散保持串行。辉光不增大图层尺寸，不提升Alpha，RGB不超过Alpha。
- 按 Filters.swift 对抖色采用完整分辨率预览，避免网点/文字大小随2048预览限制改变。大图计算成本会相应增大；参数与进度文字合并更新，保留已完成帧，后台仅合并最新等待请求。取消在C调用前后和Windows行循环检查；原C内部执行时需等待该次调用完成，未声称随时中断或恒定60fps。

## 事务、选择与工程

复用普通图层滤镜事务：先在不可变原图后台预览，确定计算完整像素并一次写入历史，取消/Esc不改进入时的结果。选择/羽化在变换后的图层像素映射到文档坐标，最终按覆盖精确混合；未选区域保持原像素。几何、组关系、透明度、混合模式与蒙版保持，蒙版编辑目标/多选/空图像层拒绝入口。

同一会话、同图像资产/放置/选择等条件下重开回忆上次设置并从那次调整前图像重算，相同确认不叠加、不增加历史；Reset恢复作者默认滤镜参数，不代表恢复原图。`.comp`/PNG保存最终像素，参数不跨重启保存；仍未实现非破坏滤镜/调整层。未做Mac参考图逐像素比对。结果与测试证据见VALIDATION-0.45.0.md。
