# Camera Raw 几何组（0.78.0）

固定来源：Compositor1.4.6，MIT / Wonder Assembly LLC，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`。

| 原源码 | Windows实现 | 覆盖 |
| --- | --- | --- |
| Document/CameraRawGeometryCalibration.swift / CameraRawGeometrySettings | camera_raw_geometry_model.h | 7轴默认值/范围、双投影、组旁路、有效线过滤、前两线启发式、有效校正与角点顺序 |
| 同文件 apply / CIPerspectiveTransform | camera_raw_geometry_render.h | Apple滤镜替换为有取消检查的逆单应矩阵采样；固定原尺寸、透明外界、退化保护、预乘像素 |
| 同文件 Constrain Crop + Document/BrushStroke.swift / BrushRaster.draw | 同上及原vendor/BrushPixels.c | 原alpha外接框、等比例居中适配回原尺寸；BrushRaster的.none取样用最近邻对应 |
| UI/CameraRawGeometryCalibrationControls.swift | camera_raw_geometry_ui.h、camera_raw_ui.h、camera_raw_curve_mixer_ui.h | Windows紧凑布局拆引导/透视/构图三页；所有字段、滑条、名称拖动、方向键、双击归零、条件画线/清除 |
| Document/CameraRaw.swift / begin/continue/commitCameraRawGeometryGuide | camera_raw_geometry_ui.h | 原图左下归一化坐标、图内起止点、持续工具、松手提交、取消草稿、页切换退出 |
| Document/CameraRaw.swift / apply | tonal_ops.h、camera_raw_effects_ops.h | 几何先于校准/基本光色/曲线混色分级/效果颗粒/光学/细节；选区最终相对未变换原图只混合一次 |

## 严格保留的原源码行为

- 垂直/水平透视±100、旋转±45°，宽高比/缩放/两偏移±100。角点按TL/TR/BR/BL、CoreImage向上Y轴计算，再换到Windows向下坐标。透视系数0.18，直线投影强度0.55；先旋转，再宽高比（横乘纵除），再缩放。垂直偏移对顶/底反向作用，中心也随移，保留作者实际公式而不自创普通平移。
- 空Guided、单独投影或约束裁剪不使中性图像进入变换。长于归一化0.01的线有效；第一有效线决定旋转，第二线按角度方向加±25的水平或垂直校正，仅前两线影响结果。保留反向画线时单次±90归一化的源行为；不宣传为多线优化或自动建筑识别。新增线段草稿和端点用于Windows可见反馈。
- 原图坐标采样不读已变形预览；离开图像时保留最后有效端点，失焦/取消捕获丢草稿，已提交线不删除。绘线与普通标尺参考线独立。
- 约束裁剪使用原brush_alpha_bounds非透明外接矩形、最小比例居中适配。输出始终原尺寸，可能仍有透明角或留白；不替换为最大不透明矩形算法。

## Apple替代和边界

Apple CoreImage不可直接移植。Windows解8参数逆单应变换，在像素中心做预乘双线性采样，外部透明；并行行处理，每行取消。零面积或矩阵奇异安全输出透明原尺寸。裁剪后的适配按BrushRaster.none最近邻取样。角点/启发式来自原Swift，采样为Windows替代；没有Mac输出证据，不宣称逐像素一致。

为几何调参重算全部下游增加camera_raw_rows.h线程复用；每次等待全部行任务结束后才传播错误，测试异常恢复和并发调用隔离。camera_raw_fast_pixels.h从保留原C派生有限域适配：有限fmin/fmax用条件比较、已限定预乘分量用相同半值向上规则量化，C的malloc增加C++类型转换，其余处理顺序和公式保持。不启用fast-math，不用近似颜色LUT；67项新检查直接对照保留原函数，覆盖基本光色/剪切、六种校准、曲线混色分级/点颜色、所有辉光暗角样式/比例/Alpha和取消。

384快速/1024精细预览保持，安静约100ms细化，后台只追最新参数。几何缓存按不可变源指针、几何状态及分辨率/比例隔离，其他组变化可复用既有变换图；几何变化使下游阶段正确失效。剪切、锐化蒙版和点颜色范围临时显示按原源码跳过几何。确认仍完整原图重算，取消不改文档，一次撤销/重做和同会话召回。工程格式15保存确认后的像素，不是永久可编辑Raw参数；174项动作与原ICO保持。

验证见VALIDATION-0.78.0.md。人工重点TESTING DF节；保存、备份、重开、故障保护由自动回归负责。
