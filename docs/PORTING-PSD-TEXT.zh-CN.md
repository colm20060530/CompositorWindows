# PSD/PSB 可编辑文字移植（0.89.0）

固定基线 Compositor 1.4.6，提交 fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Wonder Assembly LLC。

来源为 upstream/Compositor/IO/PSD/PSDText.swift、PSDReader.swift、PSDDocumentBuilder.swift；夹具和预期参考 upstream/CompositorTests/PSDFixture.swift 的 tySh 与 PSDRoundTripTests.swift 的文字用例。

## 已移植

- TySh/tySh 版本1、文字版本50、递归描述符版本16。TEXT、doub、UntF、long、comp、bool、enum、tdta、Objc/GlbO、VlLs、alis、obj 引用及 type/GlbC。描述符未知类型拒绝，不能靠搜索字节猜字段。
- EngineData 的字典、数组、名称、数值、布尔值、null、括号字符串、转义/八进制、十六进制、UTF-16BE、注释。嵌套深度32、节点总数100000，独立描述符字段数/字节和Unicode长度上限，重复键及损坏输入拒绝。
- 点文字基线锚点；段落检测使用原作者 bounds 对 boundingBox 的尺寸规则。段落框含24像素内边距；颜色、字号、字距、固定/自动行距和对齐均进入原生 TextStyle。
- 引擎字号仅乘矩阵缩放，文档DPI不再乘一次。原作者2%容差的均匀变换识别、旋转/纵向翻转和段落框坐标变换。
- 多样式保留首种并报告；文字变形、伪粗/伪斜省略及两端对齐改左对齐均报告。Windows增补不同段落对齐的损失说明。
- 竖排、剪切、不等比、超大段落框不假装变为可编辑文字，有有效缓存时必须确认后转像素。只有txt2而无TySh同样走缓存转换。未知渲染字段仍拒绝。
- 可编辑文字保留图层透明度、混合、组/剪贴及原蒙版文档位置。再次编辑/取消、一次撤销、.comp样式及原尺寸像素保存均沿用原生文字模块；不写回PSD。

## Windows替代与保护

CoreText/AppKit替换为DirectWrite/D2D，RichEdit负责现有文字编辑和中文输入。字体通过显示名称或PostScript名称匹配已安装字体；不存在时报告并明确改用Segoe UI，中文缺字由Windows字体回退。字体度量/字形、换行及抗锯齿没有真实Mac逐像素认证。

与上游宽松解析不同，本版损坏描述符、截断EngineData、重复键、超深嵌套和无效Unicode整份拒绝，不能误当有效缓存转换。首样式本身存在无法表达的水平/垂直字符缩放时也明确转像素；不会悄悄丢掉缩放。转换报告必须明确确认，严格decodePSD/loadPSD拒绝任何有损转换。正常受支持文字无额外模态窗口；后台处理仅状态栏。

读取8位RGB、raw/PackBits范围保持；ZIP、16/32位、矢量和其他未移植PSD语义仍未完成。自建示例/测试并不等于外部Photoshop兼容认证。最终本机验证见VALIDATION-0.89.0.md。
