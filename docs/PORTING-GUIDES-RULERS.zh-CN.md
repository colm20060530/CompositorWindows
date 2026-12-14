# 0.34.0 标尺与用户参考线

固定基线：Compositor 1.4.6，`fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT，Wonder Assembly LLC。本机 MSVC、Win32、Direct2D/WIC，标尺文字使用 Windows 自带 DirectWrite，不引入外部 UI 框架；保留原图标。

## 源码对应

- `Document/Guides.swift` 的 `CanvasGuide`、`GuideDrag`、创建/移动/删除/取消/清除与 `hitGuide` → `src/core.h`、`guide_ops.h`、`guide_ui.h`。UUID、方向及文档像素位置保存于文档；拖动仅修改草稿，松手提交。拖回任一标尺：新线取消，旧线删除。点击不拖动不修改位置或增加历史；Esc/捕获丢失/失焦取消草稿。
- `UI/CanvasRulers.swift` 的 thickness、majorStep、像素标签与鼠标拖出 → 18 个逻辑像素的深色标尺带、同样的 nice steps 和每 10 小格一个编号。默认关闭，Ctrl+R 开关；顶部标尺生成水平线，左侧标尺生成垂直线。Windows 在画布控件内保留顶部/左侧区域，Direct2D/DirectWrite 替代 AppKit 的独立 NSView；DPI 变化重建文字格式，缩放/平移/适应后重算刻度与零点。
- `Rendering/TransformOverlay.swift` 的 `drawGuides` → 青色线横贯编辑区域及画布外周围区域，不绘入合成图像或 PNG。变换手柄优先命中，普通 Move 身体操作之前命中参考线；画笔等工具不会因经过参考线而改为移动参考线，标尺拖出在可编辑时可用。
- `Document/Guides.swift` 的 `snappedGuidePosition/alignmentSnapTargets` → 参考线可对齐其他同方向参考线、画布边/中心及可见图像层边/中心；移动线排除自身。已有图层/组/多选/独立蒙版身体移动及未旋转手柄吸附扩展为参考线目标。隐藏参考线不吸附，锁定但显示的参考线仍吸附。主吸附和“吸附到参考线”偏好分别控制。
- `IO/ProjectStore.swift` 的 `guides` 字段与验证 → `.comp` JSON 保存 id/axis/position；非空参考线最低格式版本 8。保持 Windows 既有最小版本策略，不将旧无参考线文件全部提升为原作者最新的 11。最多 1000 条，位置有限且绝对值不超过 1,000,000，方向合法，UUID 唯一（Windows 大小写归一）；未知非空字段仍拒绝，覆盖前先验证已有工程，避免静默丢数据。
- `IO/CanvasResizer.swift`、`ImageResizer.swift`、`Document/CanvasRotation.swift`、`Guides.CanvasGuide.mirrored` → 修改画布按内容偏移平移线，图像尺寸按轴缩放，四分之一旋转交换方向并按需镜像，整幅翻转只镜像垂直于翻转方向的线。裁剪/修边复用画布偏移，所以一并同步；分辨率变化不改像素位置。原图像、层级和独立蒙版流程保持。
- `CompositorTests/GuideTests.swift` 的 newGuidesUndoAndClear、lockPreventsCreatingAndMoving、projectRoundTripAndLegacyRejection、canvasAndImageSizeMoveGuides、flipCanvasMirrorsGuides 及 snapTargetsFollowViewMenu 意图 → 核心及原生窗口检查。

## 偏好与交互

五项新增动作：显示标尺 Ctrl+R、显示参考线 Ctrl+分号、锁定参考线 Ctrl+Alt+分号、清除参考线（未绑定）、吸附到参考线（未绑定），共 117 项可改键动作。Mac Command 映射 Ctrl、Option 映射 Alt。参考线默认显示、未锁定、参与吸附；标尺默认关闭。layout 在原六字段之后追加标尺显示、参考线显示、锁定、参考线吸附四字段，旧配置兼容，偏好不新增文档历史。

锁定阻止创建/拖动，显式清除仍可用，与作者测试一致。开始拖出会显示参考线；没有图像层的空画布也可布线。原生窗口测试配置与用户配置隔离，重启检查刻意保存非默认值以验证恢复。

Windows 为避免互相干扰，正在 Ctrl+T 持续变换、绘画、选区/裁剪/颜色范围或其他编辑手势中不开始参考线拖拽；先确认/取消编辑。参考线拖动期间禁止滚轮缩放及中键平移，Esc 优先取消。沿用源像素、层级与既有撤销结构，不把参考线烧入图片。

## 边界

本批不包含网格/网格外观、参考线布局生成、标尺单位选择或原点拖动。选区与裁剪尚未统一到全工具吸附主开关；已有裁剪开关保留。Ctrl 拖动变换手柄的自由扭曲、选区像素缩放/旋转及 GPU 预览仍未实现。没有 Mac 实机或逐像素互操作验证。

最终检查见 `VALIDATION-0.34.0.md`，人工验收见 TESTING 的 AZ 节。
