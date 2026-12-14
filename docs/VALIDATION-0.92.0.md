# 0.92.0 验证记录

MSVC C++17 /MT 构建并链接成功。本轮针对图片解码和导入执行检查：

- 图片解码专项 86 项通过，覆盖 PNG、JPEG、TIFF、EXIF、ICC、颜色及安全失败；新增 `.heic` / `.HEIF` 后缀的 WIC 内容路由与损坏图片提示测试。后缀测试使用 PNG 内容，只能证明入口路由，不能证明 HEIC 解码。
- 中英文原生导入窗口回归各 416 项通过，包含损坏 HEIC 导入时给出原因、保留原工程及导入尺寸偏好，以及既有 PNG、PSD、SVG、项目保存重开。
- 使用 libheif 项目 `examples/example.heic` 真实样本进行 WIC 试读，当前受限环境未能解码，返回本版新增提示；没有成功解码证据，原因不能区分为缺少组件或环境访问受限。样本仅作临时 QA 文件，不随发布包分发。
- 本轮没有重跑完整核心和完整窗口回归。真实 HEIC 成功打开、EXIF方向、颜色及导入尺寸必须在具备兼容 WIC 解码组件的真实 Windows 环境继续验证；Windows 系统组件和 Mac 的 ImageIO/Core Image 实现不同。

机器可读记录：`validation-0.92.0-image.txt`、`validation-0.92.0-import-zh-CN.txt`、`validation-0.92.0-import-en.txt`。
