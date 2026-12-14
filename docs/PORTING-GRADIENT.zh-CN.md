# 渐变工具源码移植记录（0.47.0）

固定基线：Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Wonder Assembly LLC。

| 原作者源码 | Windows实现与验证 |
| --- | --- |
| Document/Gradient.swift | gradient_ops.h / gradient_ui.h：默认线性/前景到透明/全不透明，线长至少0.5，重新绘制替换草稿，端点编辑、确认/取消、不可变原图 |
| Document/BrushStroke.swift，fillGradient / paintCanvas / 初始化网格 | inverse canvas bounds、网格扩展、放置保持、已有原图/蒙版采样、源上方合成、画布与羽化选区限制、确认裁剪透明补边 |
| UI/GradientControls.swift | 顶部线性/径向、两种样式、反向、不透明度、前景背景色；使用既有双色调色板表示端点颜色 |
| Rendering/EditorCanvas.swift，beginGradientDrag / snapped | 10点端点命中、按住Shift吸附45°、Alt暂时取色、待确认线可在缩放平移后继续编辑 |
| CompositorTests/GradientTests.swift | gradient_tests.h：翻译线性端点/中点、径向等半径、反向透明、原图上叠加、重拖替换、蒙版揭示和一步撤销等；额外验证并行、旋转/翻转/选区、取消、存取、预算和预览维度 |
| UI/KeyboardShortcuts.swift | G渐变；JPEG的Cmd+Option+Shift+S映射Ctrl+Alt+Shift+S。保留既有快捷键覆盖，新增G动作可编辑 |

Windows没有Core Graphics画笔上下文，以CPU解析渐变参数、预乘BGRA源上合成、Direct2D叠加端点、后台CPU图层合成替代。渐变按编码RGB插值，8位量化；颜色管理、系统渐变边缘/采样和Core Graphics未进行Mac逐像素对比，不能声称二进制或像素一致。

拖动时使用最长边1024像素的副本，最多8个扫描线分段，主线程只更新控制线和发布完成帧。正在算时只保留最新待计算设置，不排队每个鼠标位置；完成帧可先显示，最后一次设置必须收敛。确认根据原始分辨率和最终端点重新生成，只有最后确认结果进入历史。重复拖线期间不修改原始资产。Esc/意外失去捕获取消活动手势；松手只结束拖动，保留草稿。

普通图层可以创建首个图像资产；已有图像会扩展到逆变换后的画布网格并保留旧像素。无显式放置的蒙版在图像扩展时锁定原世界放置。实色放置蒙版按世界尺寸扩展成可编辑网格；蒙版背景采用旧边缘多数值。确认后像素、蒙版和放置通过既有.comp字段保存，没有添加不被支持的工程字段。文字、矢量形状、持久化渐变图层不在本批。

当前工程模型禁止组蒙版独立放置；需要扩展其原放置范围的渐变明确拒绝，防止静默改变子层或蒙版位置。覆盖画布的组蒙版仍可用。此差异记录为部分支持，不标为完整组蒙版对齐。渐变设置为会话工具状态，不跨重启保存；确认后的像素结果保存于工程，端点不持久化。拖出标尺参考线前会先确认渐变，避免另一次工程修改使草稿失效。
