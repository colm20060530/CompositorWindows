# 精细变换与图层不透明度（0.55.0）

固定基线 Compositor 1.4.6，提交 fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Wonder Assembly LLC。upstream 仅作参照，未修改。

| 原作者源码 | Windows 对应 |
| --- | --- |
| UI/TransformInspector.swift 的 change、finish、TransformValueField | inspector_ui.h：有焦点的有效字段输入建立 fromFields 草稿，后台预览；离开字段或 Enter 提交一步历史，Esc 取消。显式 Ctrl+T 的字段修改保留在持续事务中，等待 Apply/Enter |
| TransformValueField；UI/NumericScrub.swift；ContentView.swift 的 arrowSteps | 上下键增减 1，Shift 增减 10；X/Y/W/H/角度/缩放标签横向拖动，每次相对按下时数值计算。Win32 子类、鼠标捕获与横向光标替代 SwiftUI 输入 |
| TransformInspector.resize / locksTransformRatio | 宽高输入按当前比例联动，左上角不变；关闭比例后单独调整。手柄原有 Shift 临时反转规则保留 |
| LayerTransform.scalePercent、scaled(toPercent:pixelSize:)；EditorSession.transformPixelSize | 单层以源图像像素尺寸为 100%，宽高一起缩放并保持中心/旋转/翻转；组/多选使用事务开始时共享框，独立蒙版回退到所属图层尺寸，连续输入不复利累计 |
| UI/LayerAppearanceControls.swift / Document/LayerAppearance.swift | 不透明度数字框、上下键与标签拖动，范围 0–100%；连续焦点会话一次撤销，组只改组自身，数字、滑块与合成预览同步。原多选数字快捷键继续保留，单层字段在多选时禁用 |

标签拖动遵循作者控件范围：X/Y ±30000，宽高 1–30000，角度 ±360，缩放 0.1–30000%；几何字段拖动结果取整，不透明度拖动保留分数。手动输入与方向键不使用较窄的标签范围，按图层几何校验：坐标绝对值不超过1000000，宽高1–300000；角度按360取余。百分比结果也须满足这些几何限制，不会为输入极值分配新源图像。输入未完成或非法时保留最后有效草稿，离开字段规范化显示；不逐字符创建撤销。百分比允许 `%` 后缀。

Windows 不透明度保留已有工程支持的分数值，界面显示两位小数，而作者面板通常显示整数。本轮让数字输入也与Windows已有滑块一样实时预览；作者该数字框在离开焦点时应用，标签和滑块则本来实时预览。此项为Windows交互扩展，提交仍合并为一次历史。

普通层、组/多选和独立蒙版复用既有 LayerHandleEdit 与 renderer 请求合并。取完成的渲染帧再更新外框；不会弹出“正在处理图像”。源像素不因几何字段修改而重采样；形状提交时继续按原形状元数据重新生成。保存现有 placement 和 opacity 字段，无新增工程版本或配置格式。输入法候选 Enter、文本原生复制/粘贴/撤销保持优先。

仍未移植：TransformInspector 的三档插值选择及完整高质量缩小、自由扭曲、选区像素缩放/旋转、组蒙版独立手柄。原 Windows Apply 与图层名称入口保留；本轮不宣称整个变换模块或 Mac 像素对照完成。手工验收见 TESTING.zh-CN.md CB 节。

后续0.56.0已接入单图层/独立蒙版三档采样、降采样及保存往返，见PORTING-SAMPLING.zh-CN.md。上文未接入说明为0.55.0发布时的边界。
