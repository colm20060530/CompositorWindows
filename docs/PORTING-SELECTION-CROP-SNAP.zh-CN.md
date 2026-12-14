# 0.36.0 裁剪与选区轮廓共享吸附

固定 Compositor 1.4.6，提交 fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT。Win32、MSVC、Direct2D，保留原图标。

## 源码对应

- `Document/Guides.swift` alignmentSnapTargets(includeCenters:)、`Document/Crop.swift` cropSnapTargets → 扩展 src/transform_snap.h 的既有公共目标生成，默认图层变换保留中心及目标顺序；裁剪与选区调用 includeCenters=false，仅使用可见图像层旋转包围框边缘、画布边缘、已显示网格及已显示参考线。图层目标可包含当前图像层，与源规则一致。
- `Crop.swift` snappedPoint → src/selection_snap.h / pixel_selection_ui.h：矩形和椭圆选框按最近目标独立吸附起点和端点；屏幕逻辑距离 10，固定比例仍由既有选框约束处理。稳定距离相同时保留先出现的目标。
- 同文件 snappedSelectionOffset → 选区轮廓以原始几何边界加原有偏移及本次四舍五入偏移，寻找边/中心对最近目标；羽化不扩展原始轮廓吸附范围。只移动选区，图像和蒙版像素不变。Shift 主方向约束先于吸附，锁定轴不提供目标，避免被拉偏。
- `Rendering/EditorCanvas.swift` snappedCorner / dragMarqueeDraft / dragSelection → src/pixel_selection_ui.h 与主 key()：普通 M 创建、M/L/W 从内部移动轮廓，Ctrl 在手势过程中临时绕过；Ctrl/Shift 按下/释放无新鼠标移动也重新计算。生产队列原生检查保留 0.34.1 的非键盘消息分发保护。只在带左键的拖动消息中更新指针，普通悬停不覆盖草稿；首次指针移动之前的点击/修饰键不执行吸附。结束、Esc、捕获丢失清除提示；套索工具 Esc 取消进行中的轮廓移动，保留原选区。
- EditorCanvas beginCropDrag / dragCrop 与 `Crop.swift` CropSnap → src/crop_ui.h 使用同一目标集，逻辑距离 8。复用已移植的自由尺寸、移动保尺寸、比例缩放不吸附、Alt 对称规则。Windows 在目标开关改变时重新计算活跃草稿，便于即时更新；作者捕获目标起点的实现改为重取目标，几何算法相同。
- `EditorSession.swift` snappingEnabled 是 snapEnabled 的别名 → 删除 Windows 裁剪独立布尔开关；保留裁剪顶部按钮与既有可改键动作，改为同一视图主开关，保存同一工作区值。仍有 120 项快捷键动作。
- `Rendering/TransformOverlay.swift` snapGuides → 已有蓝色提示扩展到活跃选框/轮廓草稿，直接使用草稿数据；不触发图像合成，原变换提示仍匹配工作帧。裁剪仍以框本身显示吸附，与上游 CropSnap 不产生独立提示的方式一致。

## 平台适配与边界

Swift 原版轮廓为 CGPath 浮点坐标；Windows 既有选择遮罩及偏移以整像素和子像素位块存储，算法保留分数结果，实际选框/轮廓偏移按既有整像素规则取整。分数参考线或奇数宽度中心的最终轮廓可能有不超过半像素的量化差异，不宣称 Mac 逐像素或浮点路径一致。

Mac Command 对应 Windows Ctrl，用于像素移动；Mac Control 对应既有 Windows Ctrl 吸附绕过。因此本批只接入选框与普通轮廓手势的绕过，按住 Ctrl 开始的像素移动保留原流程，不在此处强加冲突手势。固定键盘微移仍是精确 1/10 像素，不自动磁吸。套索自由/多边形绘制节点、对象/主体选择、选区变换、像素拖动吸附未新增。

核对固定基线未发现按行列/边距自动生成参考线的模块，之前将其列为待复刻项的描述应纠正：不将自行设计的布局工具算成原作者未完成移植。本批选择实际存在的共享吸附函数推进。

核心对应源 CropTests 的目标/比例/对称规则与 GuideTests 的网格显隐意图，新增 point/outline/锁定轴/羽化/旧偏移检查；原生队列覆盖真实手势、取消、撤销、图像保持、开关与 Ctrl 更新。最终结果见 VALIDATION-0.36.0.md，人工步骤见 TESTING 的 BC 节。
