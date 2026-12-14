# 0.35.0 辅助网格

固定基线 Compositor 1.4.6，提交 fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT。继续使用本机 MSVC、Win32、Direct2D，保留原图标。

## 源码对应

- `Document/Guides.swift` 的 LayoutGrid → `src/grid_ops.h`：默认间距 64、细分 8；构造值约束 2–4096 / 1–64，细分不超过间距。坐标从原点乘步长后分别四舍五入，100/3 不逐步累积误差。画布尾部不足一格不强加边界。
- 同文件 GridAppearance → 十种颜色预设、三种线型、默认 45% 不透明度；细线透明度为主线的 28/45。保留上游预设浮点 RGB；自定义使用 Windows COLORREF 通道存储。恢复默认保留自定义颜色。
- `Rendering/TransformOverlay.swift` 的 drawLayoutGrid → `src/grid_ui.h`：Direct2D 替代 CoreGraphics，网格仅裁切到文档矩形，位于参考线/手柄下方，线宽一个物理像素；虚线 4/3、点线 1/2 按逻辑屏幕距离处理，不随文档缩放改变长度。细分间距低于 4 个逻辑屏幕像素时不绘细线；主线仍绘制。无 Mac 渲染逐像素验证。
- `UI/GridSettingsSheet.swift`、`IO/ProjectController.swift` 的 gridSettings → 原生深色模态设置窗口，字段/颜色/线型/不透明度实时预览。打开时暂时显示网格；确定和取消均恢复打开前的显隐状态。取消、Esc、标题关闭或异常恢复原值；确定保存工作区设置。拾色器支持即时预览、取消回原预设，不修改画笔双色。
- `Document/Guides.swift` alignmentSnapTargets / snappedGuidePosition → 已有图层、组、多选、独立蒙版移动和未旋转手柄缩放追加网格目标；参考线拖动可吸附到网格。主开关、网格目标和显示三者同时开启才生效；Ctrl 拖动期间绕过。坐标包含主线和细分，与显示细线的密度抑制分别处理，与源行为一致。
- `UI/KeyboardShortcuts.swift` 的 ShowGrid Command+' → Windows Ctrl+'，另两动作网格设置/网格吸附默认不绑定，均可自定义，共 120 项。
- `CompositorTests/GuideTests.swift` 的默认/不整除坐标/范围限制/外观/隐藏不吸附意图 → 核心回归；Win32 窗口增加真实控件、消息队列快捷键、取消/确认/异常、嵌套拾色器、吸附及工作区重启检查。

## 存储与边界

网格是工作区辅助显示，不写入文档、不修改图层资产和撤销、不进入 PNG。既有 `.layout` 十字段后追加网格显示、网格吸附及间距/细分/预设/线型/不透明度/自定义色六字段；旧配置沿用默认，非法数值不能替换有效配置。保持 .comp 原版本策略，不因网格提升格式。

保留 0.34.1 的仅键盘过滤和生产消息队列回归。尚未覆盖裁剪/选框统一吸附、像素放大网格、参考线自动布局、标尺单位/原点、旋转后的缩放吸附、选区变换或 GPU 预览。本批不宣称与 Mac 完整功能或像素一致。
