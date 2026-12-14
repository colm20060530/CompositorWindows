# 0.81.0 导入尺寸验证

2026-10-23，MSVC2019 x64，最终构建无编译警告。核心4250项通过，较0.80.1新增78项；中文完整窗口4521项、英文4521项通过。每种语言还启动另一进程再跑完整窗口检查，并验证配置恢复；最终脚本输出AUTOMATED CHECKS PASSED。最终双语导入专项各125项通过（含启动前缀，不能与完整数量相加）。测试后未重编最终二进制。开发过程中第一次完整回归曾停在旧画笔实际鼠标位置检查（system capture cancellation never warps the native pointer），该现象在同一候选程序重跑时未再出现，原因未确认；第二次发现旧窗口测试仍断言0.80.1版本标题。修正版本断言及中文标题/关于翻译后，第三次运行在旧面板菜单退出，原生DEBUG_EVENT记录抓到first-chance 0xC00000FD栈溢出，随后为second-chance 0xC000041D。PE展开数据表测得大型smokeChecks函数在该候选版占582520字节（0.80.1为573832字节），既有模态菜单/command/编辑器调用叠加而触及默认栈边界。将Camera Raw与导入专项拆成独立noinline函数，避免扩大旧大函数栈帧；修复后最大帧为437848字节，比触发异常候选版减少约25%；没有提高线程栈上限、删断言或改图像算法。以下最终结果来自此修复后的重编和完整回归。三个中断记录及原生异常记录保留为docs/validation-0.81.0-attempt*.txt和validation-0.81.0-stack-exception.txt。StackWalk64未解析出可靠函数栈，其输出未作为函数定位依据。

## 行为与像素

- 缺省Fit：只等比缩小过大的图像；横图、竖图、仅一边超出、等大、小图、极窄图及非整数放置尺寸均检查。Original：保留原宽高和画布外原图像素。
- 两种模式均固定画布、居中；不重采样解码原图，只修改Placement。完整源指针/像素和原图边缘、组内插入、一次撤销/重做、保存/覆盖/重开身份及放置尺寸均验证，重开合成逐像素一致。
- 原生IFileOpenDialog真实打开、禁用父窗口、显示双语模式组合框；测试对实际ComboBox发送选择与确认通知，并按真实导入/取消按钮。验证Unicode路径、成功后记忆、取消不记忆、解码失败不改状态、偏好不可写仍成功导入且只在状态栏提示。
- WM_DROPFILES真实消息验证Fit与Original均遵循记忆。“打开图片”在Fit模式下仍建立原图同尺寸新文档。独立进程恢复导入模式，连同原来的语言、颜色、快捷键、面板、网格、标尺等一起验证。
- 文件与原图保存是开发者检查范围；人工验收主要看TESTING DJ节。没有新增处理中弹窗。

## 原有功能回归与边界

对0.80.1完整中文窗口记录逐标签计数核对，原有每个PASS断言及其执行次数均未减少，记录见validation-0.81.0-coverage.txt。

绘画/修图、形状、选区/浮动变换/透视、完整清晰拖动、蒙版/组、调整/效果/Camera Raw、真实鼠标与快捷键、工程保存/备份/失败保护/外部冲突/多工程继续全量回归。174项动作和格式15不变。原ICO及308个vendor/upstream源文件字节保持。

本项是用户确认的Windows增强；作者固定普通位图导入默认为原尺寸。“适应画布”不会消除长宽比不同产生的透明留白，也不会放大小图。未实现PSD/RAW/文字等剩余模块，不宣称Mac全功能或逐像素一致。源对应和平台差异见PORTING-IMPORT-SIZE.zh-CN.md。

最终EXE SHA256：fa5cbf3782f7101c6acb43a60b6979b5e146fc1ecadbf8f995d86b753c1707c0

## 既有清晰拖动测量

以下为本次完整回归实际记录。测试1280×800画布、960×600源，包含普通移动/缩放/旋转、浮动选区、蒙版、组与旧选区移动入口；维持原采样和完整源分辨率，停止/松手像素一致。数值为本机测量，不保证所有图片和设备的帧率。

```text
BENCHMARK Clear drag kind=0 median=6.0622 p95=11.9407 ms held650ms frames=38 inputs=39
BENCHMARK Clear drag kind=1 median=14.6216 p95=15.6416 ms held650ms frames=33 inputs=43
BENCHMARK Clear drag kind=2 median=6.7495 p95=12.1953 ms held650ms frames=32 inputs=38
BENCHMARK Clear drag kind=3 median=6.1603 p95=11.7254 ms held650ms frames=41 inputs=42
BENCHMARK Clear drag kind=4 median=8.7115 p95=12.2551 ms held650ms frames=40 inputs=41
BENCHMARK Clear drag kind=5 median=9.4039 p95=11.6918 ms held650ms frames=33 inputs=38
BENCHMARK Clear drag kind=6 median=5.9531 p95=11.8971 ms held650ms frames=42 inputs=43
BENCHMARK Clear drag kind=7 median=6.0435 p95=9.3591 ms held650ms frames=39 inputs=41
BENCHMARK Clear legacy route=0 median=12.0452 p95=12.3672 ms held650ms frames=39 inputs=40
BENCHMARK Clear legacy route=1 median=11.962 p95=21.5157 ms held650ms frames=42 inputs=43
BENCHMARK Clear legacy route=2 median=12.1223 p95=14.3225 ms held650ms frames=41 inputs=42
BENCHMARK Clear drag kind=0 median=6.0851 p95=11.3432 ms held650ms frames=42 inputs=43
BENCHMARK Clear drag kind=1 median=15.0767 p95=23.1234 ms held650ms frames=31 inputs=38
BENCHMARK Clear drag kind=2 median=6.9421 p95=11.2342 ms held650ms frames=34 inputs=40
BENCHMARK Clear drag kind=3 median=6.0012 p95=11.7884 ms held650ms frames=39 inputs=40
BENCHMARK Clear drag kind=4 median=9.6027 p95=11.35 ms held650ms frames=39 inputs=40
BENCHMARK Clear drag kind=5 median=8.7308 p95=11.6771 ms held650ms frames=37 inputs=42
BENCHMARK Clear drag kind=6 median=6.0461 p95=12.1379 ms held650ms frames=41 inputs=42
BENCHMARK Clear drag kind=7 median=6.0441 p95=10.0793 ms held650ms frames=40 inputs=41
BENCHMARK Clear legacy route=0 median=12.0472 p95=22.9191 ms held650ms frames=39 inputs=40
BENCHMARK Clear legacy route=1 median=12.035 p95=12.5295 ms held650ms frames=43 inputs=44
BENCHMARK Clear legacy route=2 median=12.1992 p95=16.1984 ms held650ms frames=42 inputs=43
```
