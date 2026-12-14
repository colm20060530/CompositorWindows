# 0.33.0 图层移动与手柄吸附

固定基线：Compositor 1.4.6，`fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT，Wonder Assembly LLC。Windows 使用本机 MSVC、Win32、Direct2D/WIC，原图标和已有功能保留。

## 源码对应

- `Document/LayerTransform.swift` 的 `TransformSnap.offset/shift` → `src/transform_snap.h`。用移动目标旋转后的四角计算轴对齐外框，以左/中/右、上/中/下分别寻找最小位移；距离相同时保持先遇到的候选。每个方向最多一条提示线。
- `Document/Guides.swift` 的 `alignmentSnapTargets` → 画布两边及中心、有效可见的其他图像层外框及中心。其他图层目标按作者规则取整，画布中心保留半像素。移动的成员全部排除，隐藏父组内图像不参与；不按透明度、源 alpha 或蒙版可见像素改变矩形。
- `Document/Crop.swift` 的 `snappedMove` → 图层、组、多选和独立蒙版的身体移动；`snappedResizePoint` → 未旋转的缩放手柄。自由比例分别吸附被拖边，等比例只取最近的一轴，另一轴跟随比例。按指针多移动一个像素测量边的变化量，再反算所需指针位移，保留 Alt 中心缩放和跨边翻转。旋转过的图层缩放及旋转操作不吸附。
- `Rendering/EditorCanvas.swift` 的 transform drag → 先计算手柄吸附，再计算并取整变换草稿，移动则在取整后吸附。距离是 10 个界面逻辑像素，Windows 换算为 `10 × dpi / zoom` 个文档像素；DPI/缩放变化不改变屏幕上的吸附范围。原 AppKit Control 临时绕过映射为 Windows Ctrl，已有 Command 选层映射也使用 Ctrl，这是 Windows 合并修饰键的适配。
- `Rendering/TransformOverlay.swift` 的 `drawSnapGuides` → Direct2D 绘制横贯画布的蓝色对齐提示线。位置随合成任务返回，与图像/手柄来自同一完成帧；结束、取消、失去捕获或切换目标时不保留旧线。此线仅为临时反馈，不是工程中的用户参考线。
- `CompositorApp.swift`、`Document/EditorSession.swift`、`UI/KeyboardShortcuts.swift` → 视图中的“吸附”和“吸附到 → 图层 / 画布边界”，首次默认开启。主开关默认 Ctrl+Shift+分号，两个目标动作默认无绑定；均可自定义，总计 112 个动作。
- `CompositorTests/ResizeSnapTests.swift` 的边手柄、等比例角点、旋转层不吸附，以及 `TransformSnap` 最近距离意图 → Windows 核心检查及原生窗口交互检查。

## 事务与 Windows 适配

偏好存入 layout 的第 4–6 字段，接在面板宽度、显示变换控件、自动选层之后。旧配置兼容；吸附偏好不写入 `.comp`，切换开关不产生文档历史。正在拖动时修改目标或按下/释放 Ctrl，会基于原始手势位置重新计算，不需要再移动鼠标。

身体移动沿用已有普通移动/手柄事务；吸附后的 Alt 副本仍与移动一次撤销。Esc/捕获丢失按既有事务取消，不改变图像源。手柄松手不再次取整吸附位置，避免奇数画布的中心半像素对齐出现松手跳动。点击或拖回原位置仍保留精确的无操作，键入的小数变换字段和键盘微移不参与指针吸附。

Ctrl 在手柄按下前仍属于尚未实现的自由扭曲手势，程序明确拒绝；要临时绕过缩放吸附，先按下鼠标开始普通缩放，再按住 Ctrl。开始拖动前 Ctrl 也影响自动选择；这两种作用按上下文区分。Shift 先约束移动方向，再按原版顺序对两个轴执行吸附，可能有微小的另一轴对齐修正。

## 当前边界

本批仅补齐整层/组/多选/独立蒙版的移动和已有手柄缩放吸附。用户参考线、网格、标尺和吸附到这些对象尚未接入；选框绘制、选区像素移动、裁剪仍使用其已有规则，尚未统一到原版全工具主吸附开关。现有裁剪“边缘吸附”开关保留，不能据此宣称全工具吸附已复刻。

自由扭曲、选区像素缩放/旋转及 GPU 预览仍待实现。算法行为来自固定作者源码，缺少 Mac 运行对照，不声明逐像素一致或固定帧率。人工验收见 TESTING 的 AY 节，最终测试记录见 VALIDATION-0.33.0.md。
