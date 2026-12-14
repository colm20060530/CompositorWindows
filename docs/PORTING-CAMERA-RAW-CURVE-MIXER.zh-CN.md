# Camera Raw 曲线与颜色混合器（0.75.0）

固定来源：Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT / Wonder Assembly LLC。

| 原作者源码 | Windows 对应 | 本轮覆盖 |
| --- | --- | --- |
| Document/CameraRawColor.swift / CameraRawCurveSettings | src/camera_raw_curve_mixer_ops.h | 四个参数区、25/50/75默认分区、两段1.66指数弯曲及33锚点平滑、四通道点曲线、256项浮点表、细化饱和度 |
| UI/CameraRawColorControls.swift / CameraRawCurveControls | src/camera_raw_curve_mixer_ui.h | 拖图改变锁定的色调区、拖下方三条分区线、最多16控制点、点的邻接约束、双击按x距离删除内部点、线性/中等/强对比度预设、RGB专用细化饱和度 |
| Document/CameraRawColor.swift / CameraRawMixerSettings、CameraRawPointColor | src/camera_raw_curve_mixer_ops.h | 红橙黄绿青蓝紫洋红八族H/S/L；40度相邻族权重；最多8个独立取样及三种偏移、三种范围 |
| UI/CameraRawColorControls.swift / CameraRawMixerControls | src/camera_raw_curve_mixer_ui.h | HSL总览、单族颜色视图、点颜色取样/重采样、选样、范围可视化、组旁路 |
| Document/CameraRaw.swift / beginCameraRawDrag、dragCameraRaw、sampleCameraRawPointColor、cameraRawSample | 同上 | 原图取样，Rec.709色调、作者的HSV饱和度及HSL明亮度取样，按向上拖动距离×0.35调整；参数区、点曲线最近锚点、混色器加权联动；重采样保留三种偏移并恢复默认范围 |
| Rendering/AdjustPixels.c / adjust_camera_raw_curve_color | vendor/CameraRawColorPixels.c、src/tonal_ops.h | 使用上一版已经逐函数提取的原C内核；曲线→混色器→点颜色→颜色分级在同一次调用中完成，不拆成多个8位往返 |

## Windows 界面适配

- 现有“分组”菜单新增“曲线 · 参数”“曲线 · 点”“颜色混合器 · HSL / 颜色 / 点颜色”五页。用原生下拉菜单表达原版页签、通道和圆形色族/取样按钮的选择状态，保持紧凑窗口及深色风格。
- HSL总览八个数字框及彩色滑条，单族页共享相同参数；没有重复应用两次。点颜色显示样本H/S/L、六个精确参数及范围预览开关。
- 点曲线的图只显示当前通道点曲线；参数图只显示参数弯曲。两者仍同时参与最终计算。关闭曲线组后图仍保留已编辑的曲线。
- 补充原生键盘操作：选中控制点后方向键移动，Shift十倍，Delete/Backspace删除内部点。字段上下键、滑条双击重置和标签拖动继续可用。点的输入/输出按0–255显示。
- 显式“添加取样颜色”选择空槽并进入画布取样，已有槽的“取样 / 重新取样”只替换当前样本；新增删除按钮使八个槽位可以重复使用。选满时禁用添加，避免隐式覆盖。
- 按住左键向上/下拖是定向调整。混色器使用HSL页最后选中的分量；建议先在HSL页选色相/饱和度/明亮度，再使用定向工具。滚轮缩放和中键平移保留。离开分组清除取样/定向状态及临时范围显示。

## 数据及预览边界

- 范围可视化只传给预览任务，未存入ToneSettings、召回缓存或确认计算；即使亮着“显示范围”直接确定，也不会把暗化提示烘焙进图像。
- 曲线、混合器、分级、校准、光色和效果独立旁路；组关闭不删除数值。非法输入禁止切页或确认。取消不修改原图、历史或工程；确认从原始源分辨率计算，羽化选区只在最后混合一次。
- 复用384快速预览、100ms安静期后1024清晰预览及过期清晰任务取消；曲线图或画布定向捕获期间保持快速路径，不等待松手才更新。复杂混合/组或遮挡继续用完整合成回退。
- 本轮仍是图像像素Camera Raw滤镜，工程保存确认后像素；同会话召回原始源和参数，重启工程不会恢复Camera Raw参数。没有增加RAW文件解码或永久参数滤镜。
- 细节、光学、几何及相机RAW解码仍待接入。没有Mac运行参考，不能宣称跨平台逐像素或性能一致；本轮验证范围是原C内核、Swift逻辑翻译及Windows适配。

人工步骤见 TESTING.zh-CN.md DC 节，自动证据见 VALIDATION-0.75.0.md。
