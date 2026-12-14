# 自由扭曲（0.79.0）

固定基线：Compositor1.4.6，提交fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Copyright (c) 2026 Wonder Assembly LLC。源文件SHA256见distort-source.json。

| 固定源码 | Windows对应 | 本批覆盖 |
| --- | --- | --- |
| Document/Distort.swift / corners,isUsable,isConvex,homography,carried | src/distort_warp.h | TL/TR/BR/BL、有限±1000000、两半面积>0.01、正/反绕序凸四边形、闭式单应及逆映射、放置蒙版和组成员外推 |
| DistortWarp.warp,warpFolded,warpTrimmed,warpMask | 同上 | 原整像素外接框、凸图透视、凹/折叠双三角、透明外界及透明裁边、Gray8蒙版背景和非零绕数、1×1蒙版资产保留 |
| Document/LayerTransform.swift / TransformDrag.corners | src/transform_handles.h、transform_handles_ui.h | 角点单动、边的两个角联动、整个形状位移、按住Shift轴约束、初始角点冻结，不累积采样 |
| Document/Distort.swift / beginDistort,distortTarget,commitDistort,distort | src/transform_handles.h | 持续事务、成员共同透视、冻结可见成员/父子去重、链接/独立蒙版、确认裁边及资产替换 |
| Document/LayerMask.swift / commitMaskTransform | src/distort_warp.h及LayerHandleEdit.raster | 独立蒙版变形、原背景、链接/启用状态及位置保存 |
| Rendering/EditorCanvas.swift、TransformOverlay.swift、UI/TransformInspector.swift | src/transform_handles_ui.h、inspector_ui.h、app.cpp | Ctrl鼠标消息、角/边/体拖动、十字扭曲光标、四边轮廓与边中点、隐藏旋转点、只读仿射字段、Enter/Esc |
| CompositorTests/DistortTests.swift | tests/distort_tests.h | 作者红色梯形的50×20边界、两个内部Alpha255和两个外部Alpha0；另有闭式25点独立矩阵对照与原子历史/文件往返 |

## 数据和事务

普通图层、组/多选可见图像成员，以及普通层未链接蒙版已接入。组本身及隐藏子层不作为图像成员。链接且未独立放置的蒙版和图像取相同四角、相同裁边；链接的已放置蒙版按同一透视外推，非凸外推沿用作者保持位置的分支；未链接蒙版冻结原文档放置。纯色1×1蒙版沿用原资产。保留层ID、名称、父组、显隐、透明度、混合、剪贴引用和效果参数；形状经像素扭曲后转普通像素。

草稿不改现场文档，不产生逐帧历史；确认在安静后台任务中按完整边界重新计算，无处理弹窗，取消/异常保留原文档。组预检按所有候选源像素预算及Windows尺寸限制拒绝整批，避免作者逐个跳过非法成员可能产生的部分提交。无变化Ctrl点角再确认精确保留原资产，属于Windows数据保护。工程格式15、174项动作及原圆角ICO不变；扭曲存确认后的像素，不引入新工程字段。

浮动选区的透视映射及合回尚未接入，本批明确拒绝该手势并保留原草稿；已有浮动选区仿射移动/缩放/旋转不变。没有PSD/RAW/文字或持久化任意矢量扭曲的新增承诺。

## Windows替代与预览

CoreImage不可直接使用。凸图采用原闭式单应变换的逆映射、预乘双线性和有限域半值向上量化；图内边缘取样夹到有效像素，斜外边缘做4×4覆盖，整像素矩形不做额外模糊。折叠沿原0→2对角线分成两半，使用重心仿射和最近邻，公共对角线不重复混合；有重叠的两半按源顺序叠加。Gray8置外背景按作者规则处理，白色背景的折叠蒙版再按非零绕数裁形。这些是Apple栅格API的Windows替代，不是Mac逐像素等价证明。

后台预览冻结不可变源；按住时640长边、松手1536长边，完整确认不设预览上限。普通顶层复用不变背景，按住时在不高于当前视图的二分比例合成，避免将640纹理先放大到完整画布再缩小显示；松手恢复原有清晰合成比例。复杂混合和组保留完整合成回退。描边/投影等先按作者意图缓存含效果的原源，再随形状扭曲，确认保留参数并按新像素重算效果。缓存同时按工程ID、修订、事务token及缩放隔离。

任务只保留最新请求；快帧运行时允许持续发布，精细补算遇新输入取消；结束编辑、换目标和退出会取消旧预览。图像和四角通过同一个完成帧发布。线程任务每行检查取消，全部收尾后释放源。临时文件和QA截图在本项目D盘，交付后清理本轮脚本和测试工程。

核心/原生/文件检查和本机输入至可见延迟见VALIDATION-0.79.0.md及validation-0.79.0.txt；人工重点TESTING DG节。
