# 图片解码、EXIF与ICC的Windows移植（0.82.0）

固定基线Compositor 1.4.6，提交fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，Wonder Assembly LLC / MIT。源为 `IO/ImageImporter.swift` 的decode：读取第一帧、检查尺寸与预算、默认方向1，使用CIImage.oriented(forExifOrientation:)后，以sRGB RGBA8生成图像。ImageImporter actor将解码放在异步导入流程中。

Windows实现 `src/image_decode.h` 为IO私有辅助：WIC读取JPEG的/app1/ifd/274及TIFF的/ifd/274；8种方向以无重采样的整数旋转/镜像完成。5、7两种先90°再单独镜像，避免复合标志操作顺序歧义。非法方向回落1，未标记的源图不转。方向落实到源像素，图层角度保持0，打开画布和导入适配使用归一化后的尺寸。

嵌入ICC优先于EXIF色彩标记，通过IWICColorTransform转换到sRGB；明确sRGB和缺少/未校准信息保持原有默认路径。ICC上下文数最多16，嵌入配置大小最多16MiB。无法读取/转换的显式配置拒绝导入，保留现有文档。索引调色板先展开，其他格式让WIC在色彩转换前处理原分量；转成32bppBGRA后，按既有对称整数规则预乘Alpha。灰度蒙版资产依旧走独立Gray8通道，不进行色彩转换。

`loadImage`与`decodeImageBytes`共享整条解码管线，内存调用覆盖PNG剪贴板和JPEG预览等既有入口。可选取消标记在各阶段及128行读入/预乘之间检查；分带与整幅读取对照逐像素一致。普通图片打开/导入在独立初始化COM的工作线程执行，复用状态栏任务，不创建处理窗口；Esc取消当前图片，不提交不完整图层或尺寸偏好。Windows编解码器的一次内部调用不能硬中断，取消等待安全返回。项目目录载入沿用已有工程路径；不声称本轮把所有工程I/O都移到后台。

规范化后的源像素按现有PNG资产保存，重开不再次套用原始ICC/EXIF。输入文件只读，不修改相机照片及其元数据。工作区仍是sRGB 8位数值，未新增显示器校色、16位/HDR编辑、完整EXIF编辑、多帧选择、RAW开发、PSD或SVG；普通文件使用已安装的Windows编解码器。格式15、174项动作、原ICO保持。没有Mac参考图，不能将WIC转换宣称为Core Image逐像素一致。

验证使用自行构建的ICC矩阵/TRC测试配置，不复制或分发系统ICC文件。线性128经sRGB传递函数约188，彩色三通道与Alpha有独立数值参考；8种方向用ABC/DEF排列的显式预期表验证，包含TIFF/JPEG、Unicode路径、无关扩展名、无效方向、颜色与方向叠加、取消、文件/内存一致和工程重开。实际窗口继续验证画布尺寸、适配比例、导入撤销、失败保护及消息泵。上一轮文件窗口测试的自动化计时器改为持有COM强引用，并在点击导入/取消前停表，防止后台导入的消息泵访问已经销毁的测试选择器；这是测试生命周期修复。

依据：

- [WIC颜色转换接口](https://learn.microsoft.com/en-us/windows/win32/api/wincodec/nf-wincodec-iwiccolortransform-initialize)
- [WIC EXIF颜色空间](https://learn.microsoft.com/en-us/windows/win32/api/wincodec/nf-wincodec-iwiccolorcontext-initializefromexifcolorspace)
- [WIC整数旋转/镜像](https://learn.microsoft.com/en-us/windows/win32/api/wincodec/ne-wincodec-wicbitmaptransformoptions)
- [ICC sRGB规范](https://registry.color.org/rgb-registry/srgb)
- [W3C颜色转换和传递函数](https://www.w3.org/TR/css-color/)
