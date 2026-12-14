# 0.19.0 图像尺寸与修边源码移植

基线：Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`；Copyright 2026 Wonder Assembly LLC，MIT。Windows 继续使用 MSVC/Win32，未引入 Qt。

| 上游来源 | Windows 对应 | 本轮接入 |
| --- | --- | --- |
| `IO/ImageResizer.swift` | `src/image_ops.h` | 整体尺寸、分辨率、逐层像素重采样、图层身份与层级、蒙版处理 |
| `UI/ImageSizeSheet.swift` | `src/image_ops.h`、`src/image_ui.h` | 四种单位、当前比例锁定、分辨率、重采样开关、三种采样方法与输入草稿 |
| `Document/LayerTransform.swift` 的 placing | 复用 `followingTransform` | 独立蒙版的轴向缩放、旋转和翻转；原版无法表达的剪切分量按源码丢弃 |
| `Rendering/LayerRenderer.swift`、`DownsampleCache.swift` | `resizepixels` | 逐层变换光栅化、至多六级 2× 缩小预滤波；Apple 图形 API 替换为 CPU 核 |
| `Document/ImageTrim.swift` | `src/image_ops.h` | 透明非零 alpha 边界、左上/右下像素颜色比较、四边选择、可见合成修边 |
| `UI/TrimSheet.swift` | `src/image_ui.h` | 三种依据、四个边缘开关、全不选时禁止确认 |
| `IO/ProjectController.swift` | `runImageOperation` | 后台处理、不可编辑状态、取消、最后整体提交与适应画布 |
| `CompositorApp.swift` / `KeyboardShortcuts.swift` | `src/shortcuts.h` | Ctrl+Alt+I，新增图像尺寸和修边改键动作，共 83 个 |
| `CompositorTests/ImageSizeTests.swift`、`ImageTrimTests.swift` | `tests/image_ops_tests.h`、`src/image_ui_tests.h` | 按源码测试意图检查像素、隐藏旋转层、分辨率导出、修边、历史与工程往返 |

图像尺寸与画布尺寸的区别：本轮“图像尺寸”改变整体比例并重采样各图层像素；上轮“画布尺寸”只改变画布边界及位置，不重采样。旋转层在非等比缩放时会产生剪切，不能只修改原有宽高和角度。按源码，先把四角映射到新的文档轴，取 floor/ceil 包围盒，再独立光栅化每层；结果旋转/翻转归入像素，新的层变换为轴对齐位置。没有把整幅画面合并成单层。层 ID、名称、父组、显隐、混合模式、不透明度、剪贴来源和活动层保留；隐藏层也重采样。Undo 恢复原始共享资产与变换。

与图层共用变换的非 1×1 蒙版按灰度覆盖分别重采样；1×1 均匀蒙版保留原对象。显式独立蒙版保留原像素，仅把 placement 跟着文档坐标缩放，包含未链接蒙版。非等比缩放旋转的独立蒙版会按照原作者 placing 规则丢弃剪切，并未额外声称保留仿射矩阵。

关闭重采样时，恢复当前工程的原始像素宽高，只开放英寸和厘米，禁用采样选择及比例解锁。改打印尺寸会反推分辨率；改分辨率不变像素。开启重采样且使用物理单位时，分辨率变化保持物理尺寸、相应修改像素数。非法分辨率不会覆盖上次可用换算基准。分辨率可存入 `.comp`，PNG 导出由原有 WIC 写入，并用独立解码器读取验证。

修边先渲染可见合成，透明模式保留 alpha>0 的全部内容；颜色模式比较预乘 RGBA，计算与角落颜色不同的内容范围。四个边缘独立决定是否采用该范围。全透明、全同色、没有需要裁去的边缘均不修改工程。实际修边复用 `resizeCanvas` 的显式整数偏移，所有层和独立蒙版同步平移，裁去的边缘像素仍留在原资产中；隐藏层不影响边界计算但也跟随平移。底层 tolerance 参数按源码保留，窗口沿原 TrimSheet 不提供容差编辑。

后台工作处理不可变文档副本，在 UI 线程一次性提交。窗口仍分发绘制与取消消息；Esc 或取消按钮设置原子取消标志，处理按行检查，完成前不写入文档或历史。失败、容量拒绝与取消恢复编辑器。完成时检查文档 ID/修订号，避免覆盖处理期间变化的工程。

平台替代与边界：最近邻直接取像素，平滑采用双线性，高质量放大采用 Catmull–Rom 双三次；缩小时沿源码的宽度因子和至多六级 2× 链做 CPU Lanczos-3 预滤波，再按源码分支使用双线性进行最后缩小。该 CPU 核替代 CoreGraphics/Accelerate，并不等于直接移植 Apple 系统实现。整数直角四角有 1e-9 稳定取整处理；旋转边缘覆盖使用像素中心判断，尚不含 CoreGraphics 的几何抗锯齿。预乘颜色钳位到 alpha 以内，避免透明边缘发光。不能宣称 Mac 高质量像素或所有旋转边缘完全相同。

本轮采样只用于图像尺寸操作的资产重采样；普通画布渲染仍沿用既有双线性/最近邻路线，`.comp` 中非最近邻的 placement 保存仍记为 Smooth。仍限制单边 16384、单图/画布 3200 万像素、图/蒙版合计 6400 万源像素及 256 层；全部目的资产和显式蒙版 placement 在分配前检查。源与目标、撤销快照在处理时共存，复杂大工程仍需手工压力验收。像素选区、参考线、图层文字/形状/调整字段未实现，继续拒绝无法保真的工程，不在本轮悄悄丢弃数据。裁剪工具仍未实现。
