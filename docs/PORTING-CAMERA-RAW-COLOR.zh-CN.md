# Camera Raw 颜色分级与校准（0.74.0）

固定来源：Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT / Wonder Assembly LLC。

## 源码对应

| 来源 | Windows 实现 | 覆盖 |
| --- | --- | --- |
| Document/CameraRawColor.swift，CameraRawGradingSettings / CameraRawGradeWheel | src/camera_raw_ops.h | 四个 H/S/L 色轮、混合默认50、平衡默认0、范围、有效性和旁路 |
| UI/CameraRawColorControls.swift，CameraRawGradingControls / GradeWheel | src/camera_raw_grading_ui.h、camera_raw_ui.h | 三向/阴影/中间调/高光/全局，右侧红色起点、逆时针色相、半径饱和度、独立明亮度横条、双击分别重置 |
| Document/CameraRawGeometryCalibration.swift，CameraRawCalibrationSettings / ProcessVersion | src/camera_raw_ops.h、camera_raw_ui.h | 阴影色调、红绿蓝原色各自色相/饱和度、版本1至6，默认6，组旁路 |
| Rendering/AdjustPixels.c，adjust_camera_raw_calibration / adjust_camera_raw_curve_color 及辅助函数 | vendor/CameraRawColorPixels.c | 逐函数原样提取；调用后者时曲线为原始线性表、混色器与点颜色为空、visualize=-1，仅启用已实现的分级 |
| Document/CameraRaw.swift，apply | src/tonal_ops.h、camera_raw_effects_ops.h | 校准 → 光线/颜色 → 分级 → 效果 → 颗粒；原图与最终结果之间只混合一次选区 |

六种处理版本对校准轴的强度为0.55、0.65、0.75、0.85、0.92、1.0，与作者一致。版本自身不改变图像；至少一个校准轴非零时才产生区别。这些版本处理已渲染图像，并不提供相机 RAW 解码。

## Windows 适配与边界

- 在原生分组菜单中加入颜色分级和两页校准，保持现有窗口大小。三向显示三个色轮，各自下方横条调整明亮度；单独查看包含全局色轮。混合/平衡可拖动也可输入数字。
- 每个色轮缓存固定渐变 DIB，拖动只重画自己的窗口，控件双缓冲。保留原作者的色相、半径、明亮度和双击含义；增加原生键盘支持：左右调色相，上下调饱和度，Ctrl+上下调明亮度，Shift十倍步进，Home重置色相/饱和度。
- 数值非法时禁止切换分组、分级视图和版本，禁止确认。关闭分组不会删除参数。
- 复用384快速预览、停止100毫秒后1024清晰预览及过期任务取消；色轮按住时也保持快速预览。所有组同时开启的输入至画布显示延迟纳入首次验收；松手后结果必须匹配最新完整参数。
- 透明像素和预乘 Alpha 保持不变。Alt黑白剪切预览按作者绕过校准、分级、效果和颗粒。取消不修改工程，确认按完整原图计算，一次撤销；同会话重开召回原始像素和参数，避免叠加。
- Camera Raw 仍是对图像像素执行滤镜。工程保存的是确认后的完整像素；参数召回属于当前会话，不把它称为永久可编辑滤镜或相机 RAW 工作流。
- 曲线、颜色混合器/点颜色、细节、光学和几何组仍未接入。没有 Mac 输出样本，不宣称跨平台逐像素一致；本轮证据覆盖原 C 内核、Windows适配及原生窗口结果。

验证记录见 `VALIDATION-0.74.0.md`；人工只需执行 TESTING.zh-CN.md 的 DB 节，文件可靠性由开发者回归。
