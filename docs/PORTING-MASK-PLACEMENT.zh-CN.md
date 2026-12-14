# 0.6.0 蒙版链接与独立变换移植

固定基线：Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，Copyright (c) 2026 Wonder Assembly LLC，MIT。继续使用 MSVC / Win32 / Direct2D / WIC，不引入 Qt。

## 源码与行为

| 原版 | Windows 移植 |
| --- | --- |
| `Document/LayerMask.swift`：placement(movingLayer:to:) | 链接且无独立位置时跟随源图网格；已偏移的链接蒙版通过 following 变换随层运动；未链接时固定在旧画布位置；1×1 固色蒙版在源图变换时去掉无意义位置 |
| `LayerMask.swift`：toggleMaskLink、commitMaskTransform、maskTransform | 切换只改链接标记，不抹掉偏移；独立变换只改位置，返回与图层相同位置时归一化为空；图像与蒙版像素共享缓冲不被变换改写 |
| `Document/LayerTransform.swift`：samePlacement / following / placing | 同位置比较忽略采样设置；复用 0.4.0 已移植的三点仿射基变换，非等比缩放舍弃剪切的边界仍保留 |
| `Document/EditorSession.swift`：beginTransform / groupTransformMembers | 普通层未链接且选中蒙版时，数值栏、包围框、拖动和方向键作用于蒙版；组仍变换可见有像素后代，按每个后代的链接状态处理蒙版 |
| `Document/LayerFlip.swift` | 菜单翻转作用于图层，不把未链接蒙版一起翻转；链接且有位置的蒙版通过 following 跟随。翻转旋转层时同时反转旋转角，保留原版语义 |
| `Document/BrushStroke.swift` | 已放置蒙版在自己的位置、像素网格上绘画；小型固色已放置蒙版扩展为每文档像素一像素；撤销仍每笔一次，源图不变 |
| `IO/ProjectStore.swift`、project-format | 读写 `maskPlacement` 完整 transform 与 `maskLinked`；缺省 linked=true；普通蒙版版本仍为 4，含组仍为 8；非法/缺失素材与未知属性不静默降级 |
| `CompositorTests/MaskTransformTests.swift` | 移植原版 linked、unlinked layer、unlinked mask + relink、hide-all outside、placement persistence / painting 五类测试意图，另补旋转/缩放、组、脏区、文件拒绝和窗口回归 |

## Windows 替代实现

原版 `clipImage` 用 CoreGraphics 将已放置蒙版重采样到图层网格并缓存；本版 CPU 合成直接从画布坐标采样蒙版，避免生成整层中间灰度图。它们遵循同一几何和外部覆盖规则，但插值路径不同，不能据此宣称像素一致。

蒙版外部背景读最多 96 像素缩略图的边缘，平均值达到半灰就显示，否则隐藏。原版高质量缩略采样由双线性替代。背景值每次合成每层计算一次；当绘画改变边缘多数而改变外部背景时，整画布刷新，避免脏区以外残留旧画面。首次绘画重建非固色蒙版网格时也更新整幅预览。

独立位置、链接属性与覆盖像素共同参与文档快照。拖动从固定初始快照计算每次预览，结束时记一条历史，避免累计变换误差。

## 明确边界

- 独立操作目前针对普通图层蒙版。原版 `transformsAsGroup` 对组始终走后代变换；组蒙版本身沿用 0.5.0 范围，界面不提供组链接切换，非空组 `maskPlacement` 仍明确拒绝。
- 菜单翻转保持原版图层翻转语义。数值位置、宽高、角度支持蒙版独立变换，但没有独立蒙版翻转按钮、拖动手柄或扭曲。
- 未实现蒙版单独查看、复制/拖入、动态扩展到全画布、羽化/模糊、选区生成与剪贴蒙版。
- Mac 原程序双向工程打开及逐像素参考比较未进行。Windows 的持久化、渲染和撤销一致性以本版测试记录为准。

新增核心测试位于 `tests/mask_placement_tests.h`，人工操作见 `TESTING.zh-CN.md` J1–J8。建议下一步按原版 `maskSourceID` 与对应测试实现剪贴蒙版。
