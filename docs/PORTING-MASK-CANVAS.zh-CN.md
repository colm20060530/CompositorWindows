# 蒙版跨边界绘画和组蒙版渐变（0.57.0）

固定基线：Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3。Wonder Assembly LLC，MIT。upstream、vendor和用户ICO未修改。

| 作者源码 | Windows 对应 |
| --- | --- |
| Document/BrushStroke.swift init(growsMask:) | mask_canvas_ops.h复用渐变准备的原网格/逆映射画布范围并集；独立蒙版用自己的像素网格，纯色小蒙版按原规则展开；旋转/翻转保持 |
| Document/LayerMask.swift background(of:) | 原边缘大多数白/黑决定新区域背景；复制原有覆盖，保留图像与蒙版的文档位置、采样及链接标志 |
| BrushStroke.committedBounds、transform(for:) / EditorSession+Brush.commitPaintSnapshot | 笔画范围与原内容范围并集，松手裁掉多余网格、同步设置maskPlacement；一次历史，取消恢复原资产；Windows按实际笔触范围裁切，作者分配256像素瓦片，两者保存边界可能不同 |
| EditorSession+Brush.makeRasterEdit / beginBrush | 仅B蒙版绘画启用画布范围增长，复用软刷、整笔不透明度和羽化选区；蒙版笔触明确限制实际文档矩形，包括旋转后网格中的画布外角落 |
| LayerMask / Gradient / Project层记录 | 允许组maskPlacement合法数据、加载和保存；扩展后的组蒙版画笔/渐变作用于各可见子图，仍通过祖先蒙版相乘进行穿透合成，不改子图像素 |

Windows使用现有CPU Gray8连续缓冲和Win32捕获/Direct2D局部更新。准备时需容纳原网格与逆映射画布的并集，尚未移植作者稀疏RasterSnapshot/Metal瓦片分配：极小尺寸但高像素密度的蒙版可比作者更早触及单面32百万、单边16384、文档64百万像素预算。失败不替换原文档；没有新增处理弹窗。此项不代表GPU优化或Mac逐像素一致性。

组蒙版的渲染位置存在明确适配：固定源码EditorCanvas的部分FolderMaskClip/GPU路径读取folder.transform，而BrushStroke提交又可能写mask.placement。Windows统一由既有MaskSampler读取maskPlacement，避免扩展后按旧组范围拉伸或错位；这是根据作者数据模型补全的Windows一致性处理，不声称直接复制这些Mac渲染路径的结果。原网格无需重采样时按行复制，提交裁切失败则恢复笔画前文档并释放捕获。

不新增快捷键或改动原150项自定义动作。蒙版橡皮擦行为保持原范围；用黑色B隐藏，白色B恢复。白色覆盖白色等无像素变化的蒙版笔触不提交空历史。

核对并修正历史清单：固定源码EditorSession.canTransform/beginTransform在组/多选时先走transformsAsGroup，变换可见子图，不能宣称作者有组蒙版独立手柄。LayerMask结构没有全局羽化或密度属性，这些也不应按Photoshop功能印象列为作者待移植项。独立普通蒙版扭曲仍待实现；选区羽化已有，不等同新增蒙版属性。

验证重点：蒙版旧边界以外落笔；黑/白背景；旋转翻转/软刷/羽化；单笔透明度；空笔画与Esc；松手裁切/撤销重做；组穿透合成；扩展后渐变；Gray8与maskPlacement工程往返；既有采样与最大化自动适应回归。测试步骤见TESTING.zh-CN.md的CE节。
