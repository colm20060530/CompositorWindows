# 图层三档采样与逐级缩小（0.56.0）

固定基线：Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3。Wonder Assembly LLC，MIT。未修改 upstream 或 vendor。

| 作者源码 | Windows 对应 |
| --- | --- |
| Document/LayerTransform.swift / LayerSampling | 三态枚举 Nearest / Smooth / High quality，新图层默认 High；保留旧工程显式 Smooth、Nearest，缺省值按作者为 High；图层和 maskPlacement 保存原有三档名称，不再将 High 降成 Smooth |
| UI/TransformInspector.swift | 右侧图层属性“采样”列表。普通层和其独立蒙版可选；列表打开时预览，确认一次撤销、取消恢复；Ctrl+T 内与几何修改合并为一笔历史，取消列表仅回退采样，不丢几何草稿 |
| Rendering/DownsampleCache.swift | 宽度输出/源像素小于0.5时，floor(log2(1/factor))，最多六次严格2倍缩小；每级奇数尺寸向上取整。RGBA透明补边、Gray8重复边缘；逐级副本按源身份/文档修订/像素内容版本复用，最近未使用的副本按预算淘汰 |
| Rendering/LayerRenderer.swift / reduced / interpolation / coverage | Nearest 不降采样；Smooth、High 大幅缩小时先降采样，末级缩小用双线性；放大时 Smooth 双线性、High 双三次。坐标按原始源像素/2^level计算，奇数补边不挤压原内容。原尺寸整数位置保留直接复制路径 |
| Rendering/LiveMaskRenderer.swift / FolderMaskClip | 普通层、剪贴层、图层蒙版与祖先组蒙版都使用相同准备流程，画布合成与PNG/JPEG导出共用；普通层原像素复制和Ctrl+J选区复制共用该栅格化路径，仍不混入图层透明度/混合/蒙版 |

Windows 替代边界：作者用 Accelerate/vImage 的 Lanczos，Core Graphics 的 low/high 插值；此处复用 Windows 图像尺寸模块的 CPU Lanczos-3，并使用双线性/双三次末级插值。预计算半采样滤波权重；高质量透明边缘超出不透明alpha时同比规范化颜色，避免出现色边。未取得 Mac 实机参考图，不声称逐像素相同。

缓存每线程RGBA与Gray8各保留最多400万降采样像素，合计约20MB数据，不保留源图像强引用；实际画帧和临时滤波缓冲不包含在此预算内。比作者约400MB上限更保守；预算不含整个程序内存。连续绘画更新内容版本；局部更新范围包含降采样和末级插值的完整滤波支持，防止旧缓存及重绘残影。此轮不是GPU/分块改造。

三档选择作用于**单个图像层**，或其**解除链接的独立蒙版**；链接蒙版使用图层设置，已有独立设置保持。组/多选属性明确禁用，仍保留每个成员原采样值，不伪装已经支持批量采样。空层及组独立蒙版变换原有限制保持。

本轮处理图层自身缩放，仍由既有文档分辨率CPU合成后交给Direct2D显示；整幅画布进一步缩小时的设备像素级逐层渲染、画布外预览及分块/GPU流水线仍待实现。仅调视图倍率不能替代修改图层宽高来验收本轮。

源码：core.h / core.cpp、downsample.h、image_ops.h、clipping_render.h、inspector_ui.h、transform_handles.h、io.cpp、clipboard_ops.h、selection_copy_ops.h。测试：tests/sampling_tests.h、src/sampling_ui_tests.h，以及原有完整回归。150个可自定义快捷动作保持；未给采样添加冲突快捷键。图标文件原样保留。
