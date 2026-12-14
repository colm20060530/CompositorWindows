# 裁剪工具移植记录（0.20.0）

基线 Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`。作者版权 Wonder Assembly LLC，MIT；上游检出只作参考。

| 原版来源 | Windows 对应 | 行为 |
| --- | --- | --- |
| `Document/Crop.swift` CropGeometry / CropDrag / CropSnap | `src/crop_ops.h` | 反向拖动标准化、像素取整、创建/移动/八手柄、Alt 中心对称、按最近边缘吸附，锁比例的创建/缩放不吸附 |
| `Document/LayerTransform.swift` upright resize branch | `src/crop_ops.h` | 保留抓取偏移，八个手柄围绕对侧锚点或中心缩放，越过对边仍得到正尺寸；锁比例沿原对角投影 |
| `Document/Crop.swift` commitCrop / changeCropRatio | `src/crop_ui.h`、既有 `canvas_ops.h` | 七种比例，修改比例保留宽度与垂直中心；提交使用负原点 contentOffset，不重采样 |
| `UI/CropControls.swift` | `src/crop_ui.h`、`editor_ui.h` | 左栏工具、顶部比例/尺寸/取消/确认；草稿无撤销，无有效草稿禁用确认 |
| `Rendering/EditorCanvas.swift` crop drag / key routing | `src/app.cpp`、`crop_ui.h` | C 切换，Enter 确认，Esc 取消；Alt 对称、Ctrl 临时禁用吸附、切工具取消草稿、失去捕获结束拖动 |
| `Rendering/TransformOverlay.swift` drawCrop | `src/crop_ui.h` | 外部半透明遮盖、三分线、八手柄；复用已上传 bitmap，不触发 CPU 重新合成 |
| `CompositorTests/CropTests.swift` | `tests/crop_ops_tests.h`、`src/crop_ui_tests.h` | 原版几何、吸附、原资产保留、偏移/扩展、取消与一步撤销案例，并增加独立蒙版和工程往返检查 |

确认后平移所有图层、隐藏层和显式独立蒙版，层级、剪贴链接、源图片、Gray8 蒙版、分辨率保持。裁掉的内容仍在画布外，可扩大画布恢复；保存工程保留这些数据，导出的 PNG 仅包含当前画布，不包含裁剪覆盖线。

Windows 用 Direct2D 重画现有 bitmap 和覆盖线；未独立建立 AppKit 的 overlay layer，不能宣称只有 overlay 图层发生重绘，但拖动不提交合成任务、不重建 bitmap。常规显示范围仍是当前画布：向外扩展的待确认区域显示工作区背景，确认后显示扩展区域的透明格与保留图片。原版可预览画布外资产的 viewport union 尚未接入。

吸附当前支持画布边和可见图片层旋转后包围盒边，取整到像素；源算法和 8 屏幕逻辑像素吸附距离沿用原作者。参考线、网格及完整 View > Snap To 尚未实现，暂用裁剪栏“边缘吸附”开关。仅 Free/Original 和五种固定比例，没有添加作者本模块不存在的自定义输出像素/分辨率。

Windows 沿用现有单边 16384、画布 3200 万像素和源资产 6400 万像素预算。无 Mac 实机逐像素比对，未承诺跨平台覆盖线和抗锯齿完全一致。
