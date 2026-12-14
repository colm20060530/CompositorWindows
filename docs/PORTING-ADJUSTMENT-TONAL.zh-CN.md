# 五种非破坏调色调整层（0.60.0）

固定来源：Compositor 1.4.6，MIT，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`。本批增加曝光、反相、黑白、色彩平衡、渐变映射；连同0.59.0的色阶、曲线、色相/饱和度，支持12种中的8种。颗粒、添加杂色、高斯模糊、动感模糊的**调整层**仍未接入，普通图层的像素滤镜已有，不等同非破坏版本。

| 作者源码 | 本次移植与平台适配 |
| --- | --- |
| Document/LayerAdjustment.swift | adjustment_ops.h扩展五种类型、默认值、identity与可编辑判定；参数保持不可变共享元数据，不创建栅格资源。调整层仍在当前层之上/当前组内插入。 |
| Document/AdjustmentEditing.swift | levels_ui.h / tonal_ui.h复用四个既有深色面板，转为编辑图层参数。预览仅覆盖渲染快照，确认一次历史；关闭、取消、Esc恢复旧值；不借用普通像素调色回忆。预览关闭比较的是打开前参数，不是删除整个调整层。 |
| Document/ImageAdjustments.swift、PixelInvert.swift | 曝光沿用线性光曝光/偏移/Gamma查表，继续原LevelsPixels.c；黑白、色彩平衡、渐变映射直接调用已有原TonalPixels.c，处理BGRA/RGBA适配，准备一次权重/渐变表。反相按源码对预乘通道计算alpha减颜色，保留alpha，没有参数面板。 |
| Document/LayerAdjustment.swift的GradientMapSettings默认构造 | 新建时复制当前前景/背景RGB，后续主界面换色不改变已建层。端点选色确认、取消和反转沿用既有拾色界面。 |
| UI/NativeLayerList.swift | 参数层缩略图双击打开编辑器；名称双击重命名。反相缩略图也回退重命名；编辑菜单禁用。调整层蒙版不提供链接按钮；禁用菜单和直接命令，避免隐藏状态被修改。Windows GDI绘制五种不同调整标识，替代macOS符号。 |
| Rendering/LiveMaskRenderer.swift | 复用0.59.0调整合成、混合、alpha恢复及连续剪贴栈；不改变原图。遮罩覆盖为0时跳过颜色计算，覆盖为1直接采用结果，部分覆盖保持原一次插值。大区域继续按行带并行。 |
| 工程adjustment记录 | io.cpp / adjustment_io.h新增Windows格式13。保存曝光3值、黑白6权重/着色/色相/饱和度、色彩平衡9轴/保持明度/当前范围、渐变两端RGB/反转；反相只有类型。仅旧3种时仍写12，无调整层沿用旧格式。读取1–13的已支持子集，未知类型/字段、错维度/类型/范围明确拒绝。 |
| 原AdjustmentLayerTests及相关调色测试 | adjustment_tonal_tests.h、adjustment_tonal_ui_tests.h：独立整图原C对照、半透明/软蒙版/剪贴、叠加顺序、源不变、持久化拒绝、实际四面板及原生创建反相/渐变、选择器确认取消、重编辑/重置/撤销/导出共用合成。 |

新建五个动作进入160项自定义快捷键；没有擅自给它们使用普通像素调色的PS快捷键。创建入口在“图层”菜单，右键和“编辑调整”重开；Windows暂未提供原作者LayersPanel底部半圆调整菜单，功能可从菜单访问，这属于尚未对齐的UI细节。

没有新增库、Qt或Electron，MSVC2019 x64和系统Win32/GDI/Direct2D/WIC继续使用，全部vendor文件及用户圆角ICO保持。没有添加“正在处理图像”短暂窗口。面板准备下方完整合成和退出等待仍可能耗时，复杂多层不保证60fps。

CPU直接调用原C替代Apple渲染器的设备表面/颜色立方，不代表已验证Mac GPU逐像素一致或双向工程互通。仍是8位预乘BGRA与现有sRGB数值路径；未增加ICC完整管理、HDR或16位。项目像素预算和256层限制保持。六种图层效果、文字、PSD/RAW等仍未实现。
