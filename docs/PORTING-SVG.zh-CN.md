# SVG 图片打开与导入（0.85.0）

## 0.130.0 补充：内嵌 PNG／JPEG

继续对应固定基线 `IO/ImageImporter.swift` 的 `decodeSVG`：图片绘制一次作为普通图层，保留原尺寸／适应尺寸、透明背景和现有事务。Windows 用 WIC 与 Direct2D 实现，不新增可编辑 SVG 或图片链接对象，不要求 Mac 工程验收。

允许 `image` 元素的 `href`／`xlink:href`，数据必须为标准填充 Base64 的 `data:image/png;base64,...` 或 `data:image/jpeg;base64,...`；接受 MIME 大小写和编码部分的 ASCII 空白，不支持其他参数、MIME、相对／绝对路径、网络地址或内嵌 SVG。先校验编码与图片签名，再用普通图片的 WIC 解码路径统一 EXIF 八方向、ICC 到 sRGB 和预乘透明度；重新编码为不带原方向／色彩元数据的 PNG，只在内存中交给 Direct2D，避免系统静默忽略坏图或重复变换。

支持明确的 x／y／width／height、绝对和百分比单位、preserveAspectRatio 的 none／九种对齐及 meet／slice，沿用组变换、clipPath、透明度、CSS、局部 use 和绘制顺序。嵌入资源的能力依据 [Microsoft Direct2D SVG 支持说明](https://learn.microsoft.com/en-us/windows/win32/direct2d/svg-support)；EXIF／ICC 规范化与明确拒绝是 Windows 的一致性处理，不宣称与 AppKit 逐像素一致。

输入 SVG 仍最多 16 MiB。最多 256 个内嵌 image 元素，累计解码 3200 万像素、规范 PNG 数据 128 MiB、展开后的内部 XML 192 MiB；即使图片位于 defs 或不可见，也必须通过资源校验。重复的 use 不重复计为 image 元素。资源预算独立于最终普通图像层的工程容量计费：完成后只保留最终栅格，不将临时解码像素长期计入图层。最终画布／图片仍受 16384 单边与 3200 万像素限制，适应画布不能绕过嵌入资源上限。

内存 PNG 编码改为 64 行工作缓冲，按块检查取消，沿用原有预乘到直通道换算；不再为规范化额外复制整张像素数组。读取、Base64、解码、PNG 编码和绘制阶段前后均检查取消；单次系统绘制／编码调用不能保证立即终止，取消或失败不提交部分图层。

包内正例 `examples/svg-embedded-images-demo.svg` 展示透明 PNG、JPEG 比例适应和半透明圆形裁切；反例 `examples/svg-embedded-image-invalid.svg` 用于验证坏图不会被静默忽略。清单接续 GE 节，实际窗口、像素与容量证据见 VALIDATION-0.130.0.md。下方章节为历史能力记录。

## 0.129.0 补充：兄弟、属性与结构样式

继续对应固定基线 `IO/ImageImporter.swift` 的 `decodeSVG` 和 `Document/EditorSession.swift` 的 SVG 分支：原版委托 AppKit 解码，本批扩展 Windows 有界替代，不依赖 Mac 工程验收，不新增可编辑矢量层。

支持相邻兄弟 `+`、后续兄弟 `~`，以及 `[属性~=词项]`、`|=`、`^=`、`$=`、`*=`；空字符串的词项和子串匹配不会误匹配全部元素。支持 `:root`、`:empty`、`:first-child`、`:last-child`、`:only-child`、`:first-of-type`、`:last-of-type`、`:only-of-type`、四种 `:nth-*()` 及 `:not()`，共 13 类。序号支持有界整数、odd/even 和正负 `an+b`，系数／常数绝对值最多 1000000；`:not()` 限 CSS3 的一个简单条件，不含条件列表、复合条件或嵌套否定。

规则依据 [W3C Selectors Level 3](https://www.w3.org/TR/selectors-3/)。兄弟关系只计元素；结构序号包括原 XML 中稍后被移除的 style 等元素，同类型序号按命名空间和标签计数。`:empty` 忽略注释，但把字符、空白、CDATA 和元素子节点视为内容。`:not()` 使用参数的优先级；普通内联样式仍高于普通样式表，important 规则保持原优先关系。

在写出归一化 SVG 前建立原始树索引，保留原属性、父级、前一兄弟、同级／同类型序号和总数，避免流式读取时不知道后续兄弟而误判最后一个元素。回溯匹配仍受 200 万工作量预算限制，长属性子串搜索也计费；保留文件／节点／深度／规则／选择器长度限制和取消检查。

继续拒绝动态伪类、伪元素、CSS 转义、命名空间选择器、属性大小写修饰符、外部样式和媒体规则，保留渐变与不透明度组合、文字、滤镜及外部资源的既有限制。包内 `examples/svg-structure-demo.svg` 展示三排十二块颜色，人工清单接续 GD 节，Windows 验证见 VALIDATION-0.129.0.md。下方章节保留各历史版本当时的边界。

## 0.127.0 补充：层级、属性和重要样式

继续扩展固定基线 `IO/ImageImporter.swift` 的 `decodeSVG` 图片入口。原版用 AppKit 解码，Windows 的替代实现仍先检查受支持内容，再经 Direct2D 栅格化为普通图像层；没有新增可编辑 SVG 路径或文字模型，也不要求 Mac 工程验收。

本批支持空格后代选择器与 `>` 直接子级选择器，允许和既有元素、类、ID、逗号分组组合；支持 `[属性]` 和 `[属性=值]` 精确匹配，带引号的属性值可包含空格或逗号。选择器按原始 XML 属性匹配，`data-*` 作为非绘制元数据参与匹配后移除。祖先匹配允许回溯，避免最近同名祖先不满足条件时漏掉更远的合法匹配。

支持样式表及内联声明的 `!important`。先比较重要性，再比较 ID／类和属性／元素的优先级，最后比较出现顺序；内联声明在相同重要性下优先。普通 XML 绘制属性仍是未被样式覆盖时的默认值，组属性继续由 SVG 渲染器继承。规则依据 [W3C Selectors 3](https://www.w3.org/TR/selectors-3/) 与 [CSS 2.2 层叠规则](https://www.w3.org/TR/CSS22/cascade.html#important-rules)，并以实际输出像素验证。

这是有界子集：不支持兄弟选择器、伪类／伪元素、命名空间选择器、其他属性运算符或大小写修饰符、CSS 转义、外部样式及媒体规则。选择器最长 4096 字符、最多 32 个组成部分，全文件最多 4096 条规则及 200 万次节点匹配；超限或无法准确处理的语法在提交图层前拒绝。渐变与不透明度的保守拒绝、文字、滤镜及外部资源限制继续生效。示例 `examples/svg-selector-demo.svg` 和 TESTING 的 FZ 节覆盖四种新能力，Windows 验证记录见 VALIDATION-0.127.0.md。

## 0.125.0 补充：内嵌 CSS 样式表

支持 `style` 中的元素、类、ID 和单元素组合选择器，以及逗号分组、多个类、注释、同优先级的后出现规则与内联样式优先级。实现先由 XmlLite 解析与转写，再交原有检查与 Direct2D 栅格化，支持本地渐变等既有属性。只允许原有受支持的绘制属性；外部样式、后代或伪类选择器、`!important`、文字、滤镜与外部资源仍明确拒绝。

经本机验证，Direct2D SVG 可能忽略渐变叠加的不透明度。因此含样式表的 SVG 若同时含渐变和非 100% 不透明度，当前保守拒绝；该判断可能连不同元素上的渐变与透明度也一起拒绝。旧的不含样式表路径仍可能受系统渲染器的同类限制，不能保证该组合显示正确。手工清单见 TESTING 的 FS 节。

固定基线Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3。来源：IO/ImageImporter.swift的decodeSVG；Document/EditorSession.swift约825行的SVG分支。作者使用NSImage/AppKit绘制一次，生成普通图像图层；本批同样不将SVG冒充可编辑路径或文字图层。

Windows使用系统Direct2D SVG和D3D11 WARP软件设备栅格化，不引入Qt、浏览器或新的模型依赖。打开按声明尺寸创建新文档；导入可按原尺寸，或直接在适应后的尺寸绘制矢量内容。现有Windows“适应只缩小、不放大小图”的用户偏好继续生效，作者fitting分支会放大小SVG，此处是已确定的Windows行为差异。SVG栅格化后不会保留一份可再次无损放大的矢量源。

## 支持范围与明确拒绝

支持基本图形（矩形/圆角、圆/椭圆、线、折线、多边形）、路径和描边、组变换、线性/径向渐变、透明度、clipPath、defs和xlink:href局部use/渐变引用、内联style中的受支持绘制属性；viewBox、纵横比及px/pt/pc/in/cm/mm声明尺寸。无明确尺寸时使用viewBox，完全未声明时使用300×150默认视口。输出保持透明及预乘BGRA。

Direct2D只支持SVG子集，不能直接宣称完整SVG兼容。代码先用XmlLite检查，再绘制；文字/text、滤镜、mask、pattern、外部image（0.130.0起支持上述内嵌PNG/JPEG）、脚本/动画、foreignObject、相对em/ex单位及其他未支持的元素/属性均明确拒绝。0.125.0 起支持上述内嵌 CSS 子集，0.127.0 扩展部分选择器与重要声明。0.93.0 起支持部分 SVG 2 无命名空间 href，范围与限制见 PORTING-SVG2-HREF.zh-CN.md。未知可视内容不能悄悄丢失后显示“导入成功”。编辑器私有元数据可忽略，私有绘制属性拒绝。

XML禁用DTD和实体；文件最多16MB，节点最多100000、深度128，重复/丢失/循环引用拒绝。最终受现有16384边长、3200万图片像素和工程来源像素预算约束。大尺寸SVG可在分配前适应画布；原尺寸打开超限会拒绝。单次Direct2D绘制不能中途分段取消，但前后和读取/扫描行检查取消，取消不提交结果。工作在线程中，沿用状态栏提示与Esc，没有处理弹窗。

需要Windows 10 Creators Update及更新的Direct2D SVG接口；绝对单位由系统Fall Creators Update之后的实现支持。Windows与Mac的抗锯齿、单位解释或边界像素未作逐像素比较。

微软支持清单：https://learn.microsoft.com/en-us/windows/win32/direct2d/svg-support

## 验收范围

覆盖真实像素、尺寸/单位/viewBox、透明与渐变/裁切/引用、拒绝与容量、原生文件窗口/拖入、撤销重做、取消、工程保存重开以及双语错误提示。实际日志和最终数量见VALIDATION-0.85.0.md。示例在examples/svg-demo.svg及必须拒绝的svg-unsupported-text.svg。
