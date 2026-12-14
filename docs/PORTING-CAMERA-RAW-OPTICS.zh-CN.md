# Camera Raw 光学组（0.77.0）

固定来源：Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT / Wonder Assembly LLC。

| 原作者源码 | Windows对应 | 覆盖 |
| --- | --- | --- |
| Document/CameraRawDetailOptics.swift / CameraRawOpticsSettings | camera_raw_ops.h | 11个数值、两开关、有效性、色相对排序、共享旁路、通用配置与手动畸变相加 |
| UI/CameraRawDetailOpticsControls.swift / CameraRawOpticsControls | camera_raw_ui.h、camera_raw_curve_mixer_ui.h、tonal_ui.h | 通用配置条件展开、色差、11轴数值/滑条/标签拖动/方向键/双击默认值；Windows拆成镜头、去色边、暗角补偿三页 |
| Rendering/AdjustPixels.c / optics_*、adjust_camera_raw_optics | vendor/CameraRawOpticsPixels.c/.h | 10个函数原样提取作为参考；Windows行范围适配与有限字节数学加速 |
| Rendering/LensPixels.c、Document/Filters.swift / lensStrength | 既有LensPixels/LensRows | 原双线性径向畸变；强度0.35；超出图片区域透明，图层外框尺寸不变 |
| Document/CameraRaw.swift / sampleCameraRawDefringe、hueDegrees | CameraRawOptics::sample、sampleLevelsCanvas | 从原图像素取样，按290°/90°的绝对距离选紫/绿，范围±25°，零数量起为50、非零保持；透明/越界拒绝、持续取样 |
| Document/CameraRaw.swift / apply、applyDetailOptics | tonal_ops.h、camera_raw_effects_ops.h | 校准→基本光色→曲线/混色/分级→效果/颗粒→光学→细节；选区最终只混合一次 |

## 原算法与适配

- 移除色差严格沿用作者的红/蓝水平方向取样位移和径向强度权重，保留当前像素Alpha。不是Windows自行替换的自动镜头识别。
- 普通图层没有相机/镜头元数据。启用配置后只使用通用强度：`k = 手动畸变/100×0.35 + 配置畸变/100×0.35`，暗角补偿增加`配置暗角/100×35`。关闭配置时收起两配置强度及说明，手动项仍可编辑；重开保留数值。绝不将此功能称为真实镜头配置库。
- 紫/绿去色边依原色相区间减弱色度；两个色相区间按Swift规则排序，不将交叉上下限解释为跨0°的环绕范围。数值、滑条与显示同步；吸管不是只允许取两次，而是保持开启直到再次点击或换页。
- 明暗角补偿沿用原径向平滑遮罩。正数提亮、负数压暗，原配置与手动量相加，不擅自限制叠加后的补偿值为100。
- 原C光学函数的scale参数未参与色差位移，Windows保留该行为；预览/完整图的色差像素位移不额外自创缩放修正。
- 保留10个原函数不变，SHA256见camera-raw-optics-functions.json。Windows新增行范围函数从同一函数体提取，畸变/色差各使用独立不可变输入副本，行间并行；每行轮询取消。有限字节的比较/量化避免逐分量CRT开销，不开启fast-math，逐像素对照原函数。

## 预览、历史与文件

- 保留384长边快速、约100ms安静后1024长边精细预览；参数变化合并为最新请求，旧精细任务可取消。增加两档光学阶段缓存，光学改参复用不变光色/效果，细节改参复用不变光学结果；换源、比例、上游参数、配置/色差/组开关和光学数值都会正确失效。
- Alt剪切和临时锐化黑白预览绕过光学，按作者处理顺序执行。光学的“去色边”不会生成图层蒙版缩略图。
- 确认按完整原图计算；取消恢复进入前状态，一次撤销/重做覆盖整批。会话召回保留原始底图和光学值，直接再确定不叠加。工程保存确认后的完整像素，同会话参数召回不等于永久可编辑滤镜元数据。
- 核心对照覆盖不同尺度、正/负畸变、两类去色边、色差/配置开关、透明/窄图、组合顺序、羽化一次混合、缓存、取消和真实保存重开。原生检查包括数值映射、布局、吸管、条件展开、按住连续可见预览、最新精细结果、完整原图确认、历史及文件。
- 几何/Upright、真实相机RAW解码和镜头配置数据库不在本批范围。没有Mac输出参考，不宣称跨平台逐像素一致。最终实际延迟、窗口回归及包校验见VALIDATION-0.77.0.md。

人工检查见TESTING.zh-CN.md DE节。文件保存可靠性由开发者自动回归，人工重点检查图像效果与跟手。
