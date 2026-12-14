# 0.41.0 四个普通层色调调整模块

固定 Compositor 1.4.6、fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Wonder Assembly LLC；MSVC 2019、Win32/Direct2D/WIC，原圆角 ICO 不改，没有新运行库。

## 算法与来源

Document/ImageAdjustments.swift 的 ExposureSettings / GradientMapSettings / BlackWhiteSettings / ColorBalanceSettings → src/tonal_ops.h 的分种类模型、合法范围、默认值及表构建。Windows 参数打包为按源顺序的数组，各模块分别保存，不跨用其他模型。Exposure −20～20、offset −0.5～0.5、gamma 0.01～9.99；sRGB 解码为线性光，乘 2^exposure 加 offset，取 1/gamma 幂后重新编码 sRGB，构造 256×3 float 查表，直接用原 LevelsPixels.c levels_apply。默认曝光/平衡精确恒等直接用原资产；这是 Windows 避免无意义复制与撤销的适配。

Gradient Map 默认端点黑/白，首次菜单进入按 Filters.swift beginFilter 使用前景/背景。反向只换表应用端点，不改变存的颜色。RGB 逐通道线性插值、四舍五入 0～255，256×3 RGB byte 查表；原 adjust_gradient_map 在反预乘后的 RGB 用 2126/7152/722 整数 Rec.709 权重取亮度、用原整数复预乘保留 Alpha。

BlackWhite 六权重默认红40/黄60/绿40/青60/蓝20/洋红80，范围 −200～300；着色默认关闭，色相40°、饱和度20%，范围 0～360/0～100。原 adjust_black_white 把颜色分为中性最小值、相邻次色 mid−min、最大主色 max−mid，按六权重混合成灰；着色将灰作为 HSL lightness，不是单纯去饱和。ColorBalance 九轴按阴影/中间调/高光三组每组 RGB 对立色 −100～100，保留 luminosity 默认开启；原 tonal_weights 使用 a=.25/b=.333/scale=.7 的重叠曲线，按每通道原值权重偏移，保明度按原 .299/.587/.114 亮度比恢复并裁边。

Rendering/AdjustPixels.c 中 adjust_gradient_map 与完整 BlackWhite/tonal_weights/ColorBalance 块逐字提取到 vendor/TonalPixels.c，没有改它们的算式、循环和字节舍入，附原版权和 MIT 文件。未引入同文件未用的 Camera Raw/Lens 依赖，不将后续内核也算作已移植。Windows 每个处理行先在新副本交换 R/B 得到 RGBA，调用原 C 后换回 BGRA；原资产只读。曝光的三通道同一查表无须交换。大图沿用 Hue 的最多8扫描线并行，future 全部完成后才返回/传播取消。选择覆盖在源→文档映射后混合原图，保留羽化/Alpha。

## 窗口与事务

UI/FilterSheet.swift 的四种控制组和 CameraRawSliderTrack 参考 → src/tonal_ui.h：精确字段、缓存彩色渐变条、Gamma 对数位置、单值双击、文字水平微调、重置、预览/Alt+P、取消/确认。色彩平衡原作者同时显示九轴；Windows 用阴影/中间调/高光下拉分组显示三轴，九个值独立保留，属于紧凑控件适配。黑白两个着色字段关闭时禁用而非隐藏，保持稳定布局。三个较小面板按内容收紧高度；黑白使用8条完整参数。

渐变两端用现有直接选色/20常用色槽的 Windows 拾色器，颜色窗口确认后更新面板预览、取消保留旧端点；父窗口锁住，其余编辑仍受共享保护。原作者渐变是非模态选色且可在选色过程中预览；Windows 本批使用嵌套模态拾色，确认颜色才更新外层预览，不宣称非模态逐像素取样已移植。前景/背景不因选端点改变，普通选色不必存色槽。渐变/黑白默认本身有效果，打开即预览默认转换；重置也恢复默认转换而非彩色原图。

与色阶/曲线/Hue 共用 src/levels_ui.h 的锁定、准备、后台最新请求、普通消息完成通知、及时显示完成帧、取消/全尺寸确认和生产渲染。通用 FilterEdit.previewLimit 为2048，本四项遵循2048，Hue/Levels维持8000。Windows 双线性预览缩小替代 Apple medium 绘制，全尺寸确认仍原资产。四个 ToneRecall 分别保留最近事务的原图、已应用弱引用、设置及资产/变换/画布/选择条件，重复确认不叠加，取消不改缓存；曝光/平衡恒等重置可恢复原图。工程只存像素，不存参数或调整层。只替换 image，其余图层身份、父组、蒙版及独立 placement、混合、透明度、选择保持。改变条件/重启/打开工程后不能回忆旧事务。旧曝光 ±0.25 入口仍为先前算法，本批完整曝光遵循 ImageAdjustments.swift 线性公式，不混称两者相同。

Ctrl+B 色彩平衡、Ctrl+Alt+Shift+B 黑白按 Windows Photoshop 习惯配置；作者这四个菜单未指定默认键，属于明确的 Windows 适配。曝光/渐变映射不强加默认键。四项均可自定义，稳定 ID exposure-adjust / gradient-map / black-white / color-balance，总127项。快捷键对照参考 [Adobe 托管的 Windows Photoshop 快捷键教学资料](https://cdn.edex.adobe.com/v3/uploads/resourceFile/2023/c0c1aaee-43e8-4c03-9b2c-aaec2c3d9285/08d7c4a0-c2ba-4d6a-8fa2-396d2d99c346.pdf)，该文件为教学资料而非 Adobe 官方帮助正文。

## 验证边界

对应 CompositorTests/ImageAdjustmentTests.swift 的线性曝光176/181/89、梯度端点/反向/128中间值、Control.resetting 单项恢复，以及源函数的六权重/对立色和透明规则。tests/tonal_tests.h 验证串并行、所有Alpha、羽化、取消、源不可变、保留元数据、工程往返和同内容确认；src/tonal_ui_tests.h 覆盖四个真实面板、数值通知、非法值、对数/默认、独立九轴、嵌套选色取消/确定、锁定、生产渲染帧、预览、回忆、确认/撤销/重做/选择和取消。最终数量/日志见 VALIDATION-0.41.0.md。

非破坏调整层、工程参数持久化、多文档事务、无限多停止点的渐变映射、Camera Raw、Mac 实际图像像素对照尚未完成。双色端点是基线作者的实际 GradientMapSettings，不是暂时漏掉已存在的中间停止点。多DPI/多屏/大图复杂层栈持续性能未作完整保证。
