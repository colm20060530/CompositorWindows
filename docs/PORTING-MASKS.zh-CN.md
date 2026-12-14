# 0.5.0 基础图层蒙版移植记录

基线：Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`。原作者 Copyright (c) 2026 Wonder Assembly LLC，MIT。此轮完成基础模块，不表示完整蒙版系统或 Mac 像素一致性已通过。

## 源码对应

| 原版源码 | 本轮移植 / 平台替代 |
| --- | --- |
| `Document/LayerMask.swift`：LayerMask.solid、addLayerMask、toggleLayerMask、deleteLayerMask、selectLayerTarget | 独立 Gray8 覆盖；添加默认 1×1 白/黑；已有蒙版不重复添加；启停、删除、目标选择和一次撤销。Windows 位于 core.h/core.cpp、app.cpp |
| `LayerMask.swift`：FolderMaskClip | 对每个像素子层叠乘所有祖先蒙版，保持组穿透；使用组自己的 transform 定位和裁剪。不是先压平组再乘蒙版 |
| `Document/EditorSession+Brush.swift`、`ColorPalette.swift` | 只允许在可见且启用的蒙版上用画笔；蒙版使用独立黑白前景色，X 交换，不改图像颜色；图像缩略图与蒙版缩略图选择不同目标 |
| `Document/BrushStroke.swift` | 沿用原版蒙版无 alpha、白显示/黑隐藏、固色蒙版绘画时扩展到源像素网格的规则。CPU 连续线段抗锯齿画笔和脏区更新是 Windows 当前替代实现；未移植原版分块、GPU、贝塞尔平滑、软刷累积及动态扩展范围 |
| `Document/SelectionEdits.swift` | 当前没有选区；蒙版整幅填充、反相修改灰度，复制快照与撤销不改原图像素 |
| `IO/ProjectStore.swift`、`docs/project-format.md` | WIC 写无 alpha 的 Gray8 PNG；`maskFile`、`maskEnabled`，默认 linked；普通蒙版至少版本 4，组蒙版至少版本 6；含组仍写版本 8 |
| `UI/NativeLayerList.swift` / 图层面板交互 | 原生 Win32 双缩略图；点击选择、Shift 点击启停、蓝色目标框、停用交叉线；菜单提供添加/编辑/删除 |
| `CompositorTests/LayerMaskTests.swift` | 对应的白/黑/灰覆盖、透明度相乘、翻转/旋转/缩放、组逐层遮盖、源图保留、往返、缺失素材及版本检查；Windows 另外验证脏区、24 种混合模式和原生窗口操作 |

## 数据与生命周期

Gray8 蒙版通过独立 shared_ptr 参与文档快照；每筆开始按需复制一次，后续移动原地修改当前蒙版。撤销历史和后台渲染保留旧数据，图层源图片不被复制或改写。普通层复制和整组复制初始共享蒙版，第一次绘画时分离。历史预算同时计算源图片与蒙版的独立缓冲区。

渲染先对源像素乘蒙版覆盖，再应用原有不透明度与混合模式。禁用蒙版跳过遮盖。完整合成、画笔局部更新和导出复用相同路径。灰度 PNG 不转成带 alpha 的彩色 PNG；载入时严格检查格式、文件名、版本、路径和总像素预算。缺失/损坏素材会失败，不能静默显示无遮盖原图。

蒙版绘画暂限当前层/组的像素网格，不向画布其余范围扩展。普通图层变换时蒙版随层变换；文件夹整体变换按原版只改变可见有像素后代，组文件夹记录和组蒙版本身范围留在原位。取消编组删除组属性，也会去掉该组蒙版，撤销可恢复。

## 未移植与兼容边界

- `maskPlacement` 非空和 `maskLinked:false` 尚未实现，加载时明确拒绝；`maskLinked:true` 等价默认值，可以读取。
- 蒙版独立查看、复制/拖入其他层、独立移动/缩放/扭曲、取消链接、全画布扩展、选区生成/载入、模糊/羽化及剪贴蒙版不在本版范围。
- 画笔当前提供黑/白；工程已有的中间灰度会保留并正确合成，但还没有灰度画笔强度滑块。
- Apple 的 CoreGraphics 灰度插值、颜色空间、刷头覆盖用 Windows CPU/WIC 替代。未进行 Mac 导出参考图或双向工程验收；不可称为逐像素一致。
- 当前图片加蒙版源像素合计上限 6,400 万，单张上限 3,200 万；复杂多组多蒙版性能尚需专项优化。

结果见 `VALIDATION-0.5.0.md`；操作验收见 `TESTING.zh-CN.md` I1–I8。建议下轮先实现 `maskPlacement` 与链接切换，补齐蒙版独立变换，再推进剪贴蒙版。
