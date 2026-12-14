# HEIC / HEIF 图片入口（0.92.0）

固定对照 Compositor 1.4.6 commit `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，Wonder Assembly LLC，MIT。原版 `IO/ImageImporter.swift` 接受 HEIC 并规范化图片方向及颜色；Windows 使用系统 WIC 图像解码器，沿用已有 EXIF、ICC 和 BGRA8 导入管线。

“打开”与“导入”对话框的默认图片列表增加 `.heic` / `.heif`。打开仍以解码后的图片创建新画布；导入仍按照选定的适应画布或原始尺寸作为图层。系统未能解码时，说明可能是图像损坏或缺少兼容的 HEIF/HEVC 编解码器，导入事务保持原工程及尺寸偏好。大小写不敏感；根据内容而不是后缀选择 WIC 解码器。

本版没有内置 HEIC 解码器，能否打开实际照片取决于用户 Windows 中可用的 WIC 解码组件。沙箱中真实 HEIC 测试样本无法解码，不能宣称实际 HEIC 成功、EXIF方向或颜色与Mac一致。请在已具备兼容系统解码器的桌面用自己的 HEIC 文件验证；文件损坏和缺少解码器可能产生相同提示。测试详情见 `VALIDATION-0.92.0.md`。
