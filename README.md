# Compositor Windows

面向 Windows x64 的图像合成与分层编辑器，非官方移植自 [Compositor](https://github.com/robbietilton/Compositor)。采用 C++、Win32 和 Direct2D，支持中文与英文界面。

**[直接下载 EXE](https://github.com/colm20060530/CompositorWindows/releases/download/v1.0.0/CompositorWindows.exe)** · **[下载完整便携包](https://github.com/colm20060530/CompositorWindows/releases/download/v1.0.0/CompositorWindows-1.0.0-win64.zip)** · [版本说明](https://github.com/colm20060530/CompositorWindows/releases/tag/v1.0.0) · [中文手册](README.zh-CN.md) · [测试清单](TESTING.zh-CN.md)

## 开始使用

独立 EXE 放在可写文件夹中，双击即可使用。设置和组件目录会按需生成，程序未做数字签名。需要示例及自检工具时，请完整解压便携包，再运行 `CompositorWindows.exe`。首次启动直接进入编辑器。可从 examples 文件夹打开示例。建议把编辑结果另存为 .comp 工程并保留原文件。

- 使用图层、蒙版、选区、画笔、仿制图章、修复、文字、形状和色彩调整工具。
- 支持 RAW 显影和部分 PSD／PSB 图层导入。16 位和灰度素材经确认后转换为 8 位 RGB，CMYK、32 位浮点和部分复杂对象暂不支持。
- 普通画布单边上限 30000 像素，单面最多 2 亿像素。实际容量取决于内存和图层数量。
- 符合条件的普通多图层预览自动使用 Direct3D 11。复杂效果及导出使用 CPU。

详细范围见 [功能对照](docs/PARITY.zh-CN.md) 和 [Windows 验证记录](docs/VALIDATION-1.0.0.md)。

## 从源码构建

需要 PowerShell 7、Python 3、Visual Studio 的 MSVC x64 工具链与 Windows SDK。请递归克隆仓库以获取固定版本的 LibRaw。GitHub 自动生成的源码压缩包不含子模块内容。

```powershell
git clone --recurse-submodules https://github.com/colm20060530/CompositorWindows.git
Set-Location CompositorWindows
pwsh -NoProfile -File .\build.ps1 -Test
pwsh -NoProfile -File .\dist\verify.ps1
```

构建完成后可运行 **python package-standalone.py**，将许可说明嵌入 releases/CompositorWindows.exe。请在签名前完成此步骤。窗口自检需要交互式桌面，测试期间请勿切换窗口或操作鼠标键盘。

## 许可与致谢

Windows 项目采用 [MIT 许可](LICENSE)。保留[原项目许可](vendor/Compositor-LICENSE.txt)。第三方组件和模型遵循各自的许可，详见 [vendor](vendor)、[RAW 组件说明](docs/RAW-LICENSES.md) 和 [RTMDet 声明](vendor/object/NOTICE.md)。
用户提供的[应用图标](src/assets/README.md)不随项目源码授予 MIT 许可。

