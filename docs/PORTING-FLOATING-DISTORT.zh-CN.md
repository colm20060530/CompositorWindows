# 浮动选区透视扭曲（0.80.0）

固定基线Compositor1.4.6 / fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Copyright (c) 2026 Wonder Assembly LLC。7个固定文件SHA256见floating-distort-source.json。

| 原源码 | Windows实现 | 覆盖 |
| --- | --- | --- |
| FloatingSelection.swift / beginSelectionTransform | floating_transform.h、transform_handles_ui.h | 保留原始文档、不可变提取像素/切孔层、临时行和一次事务；沿用已移植仿射流程 |
| mergeFloatingTransform / edit.corners | floating_distort.h、transform_handles.h | 先warpTrimmed，再按原图层像素网格合回；禁止把上次预览当下一次来源 |
| FloatingMerge.merge | floating_transform.h | 文档外包框→原图网格外包框→整像素union；原始孔与扭曲块预乘叠加，保持原图旋转/翻转/比例；扩展隐式蒙版时新区域白色，已放置蒙版保持文档位置 |
| DistortWarp.mapPath | floating_distort.h、pixel_selection_ui.h | 凸形正逆单应；按原提取放置和draft翻转映射轮廓；凹形/交叉返回空选区；保持羽化半径并从基础覆盖重建，不对已羽化像素重复羽化 |
| beginDistort / TransformDrag.corners / TransformOverlay | transform_handles_ui.h | Ctrl角点入口、角/边/体移动、Shift轴约束、箭头微移、持续事务和同帧蓝框；扭曲没有旋转柄，普通仿射旋转保留弧形光标 |
| cancelFloatingTransform / commitTransform | transform_handles_ui.h | Esc恢复原文档与活动行/蒙版视图，Enter或切工具确认、一次撤销；后台处理前先同步临时行删除后的列表，避免旧行访问 |

## Windows API替代与明确边界

复用0.79.0逆单应透视、4×4边缘覆盖、预乘双线性及折叠双三角；CoreGraphics合成替换为有界原图网格CPU采样，CGPath替换为稀疏选择位块和轮廓缓存。轮廓来自Windows已支持的栅格选区边界，并非原生CGPath曲线控制点；无整幅Mac输出参考，不宣称逐像素一致。

原作者合回构造ImageLayer未携带既有效果字段。Windows按项目数据保护要求保留已支持的可编辑效果及原图层名称/ID/组/混合/透明度/蒙版，而非静默丢弃。浮动像素本身不携带目的图层的蒙版与效果，合回后仍由目的图层统一应用。预览代理缩小时，效果宽度/距离/模糊按代理比例换算，正式参数与完整确认分辨率不变。

Windows额外保护：无变动角点点击精确保留原资产与历史；合回和选择预算超限或透视地平线穿过选区时，在分配前拒绝，恢复原文档。凹/交叉图像照原两三角方式显示，选择映射返回空。选区是当前格式的会话状态，不随工程文件保存；已确认像素/蒙版/效果按格式15保存。没有新增快捷键动作，174项及原ICO保持。

## 首轮交互路径

后台只保留最新草稿；输入打断过期清晰补算。按住时扭曲长边640、源网格代理上限640，松手1536细化；原图孔和蒙版代理按稳定整数格缓存，只有移动块重采样。原图背景按视图比例缓存，轮廓/角点仅使用同一完成结果；不会让最新鼠标位置先于像素移动。普通顶层复用交互合成，复杂混合仍回退完整合成；大图/复杂组的同等性能没有保证。

Enter在quiet状态栏任务中执行原始分辨率warpTrimmed和合回，取消不发布旧结果。未新增处理中弹窗。测试与实际耗时见VALIDATION-0.80.0.md，人工入口见TESTING DH节。
