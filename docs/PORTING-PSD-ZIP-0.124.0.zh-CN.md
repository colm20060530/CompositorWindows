# 0.124.0 Windows PSD/PSB ZIP 压缩支持

在已有 PSDReader / PSDChannelCoder / PSDDocumentBuilder 的 Windows 移植上，依据 [Adobe Photoshop 格式说明](https://www.adobe.com/devnet-apps/photoshop/fileformatashtml/)增加压缩代码 2（ZIP）和 3（ZIP 预测）。固定的原作者 1.4.6 源码只实现原始和 PackBits；本项是 Windows 文件兼容扩展。

使用 zlib 1.3.2，官网发布压缩包 SHA-256 为 `e8bf55f3017aa181690990cb58a994e77885da140609fc8f94abe9b65d2cae28`；只编译解码所需文件，随包提供 ZLIB-LICENSE.txt。每行处理并检查取消、校验流尾及数据完整性，8 位预测按每行恢复差值；支持现有 PSD/PSB 图层、透明度、像素蒙版及无图层时的合成背景。裁切时逐行验证原数据并仅保存画布交集，现有转换报告和用户确认仍生效。

单个压缩流解码上限 2.56 亿通道样本；文档像素、图层及压缩输入仍受现有上限约束。此项不新增 16 位、CMYK、未知图层效果或专色编辑能力。自动测试使用独立 zlib 数据及自行构造的完整文件；尚无真实 Photoshop ZIP 样本，需按测试清单人工验收。
