# 0.82.0 图片方向、ICC和后台解码验证

2026-10-23，MSVC2019 x64，最终构建无编译警告。核心4333项通过（比0.81.0新增83项），中英文完整窗口各4535项通过（各新增14项）。两种语言各在另一进程重跑完整窗口检查并验证偏好恢复；脚本最终输出AUTOMATED CHECKS PASSED。双语导入/解码专项各139项通过，含启动前缀，不与完整数量相加。测试结束后未重编最终二进制。

## 数据与像素

- JPEG、TIFF各8种EXIF方向，对照ABC/DEF显式预期排列，文件和内存入口逐像素一致；90/270度与转置/反转置交换宽高。无关扩展名、Unicode路径、缺省与非法方向均验证。
- 自建线性RGB ICC配置，RGB矩阵/TRC测试不依赖系统ICC文件。中灰128应转为约188，64/128/192三个通道对照独立sRGB传递函数，允许最多2级WIC色彩/矩阵量化误差；测试部分透明和全透明预乘，PNG/TIFF、整体/128行分带输出逐像素一致。
- 真正破坏已编码TIFF中的嵌入ICC字节，再验证解码拒绝；不是只测试fixture写入失败。规范化后PNG/工程重开无重复方向或色彩应用。
- 原生窗口Open创建摆正尺寸画布，Import按摆正比例适配并保留源分辨率；Undo/Redo、ICC/Alpha、保存/重开、实际Esc取消、真实坏ICC导入失败、导入偏好和历史保护均通过。源相机文件逐字节不变。
- COM后台工作线程复用状态栏消息泵，实际ICC+EXIF解码中验证窗口保持启用、busy所有权和投递消息被处理；没有新建处理弹窗。测量是完整解码耗时，不包括文件选择或显示绘制。Windows编解码器单次调用不能硬中断，取消安全等待其返回。

## 保留原有回归

绘画、修图、形状、选区和浮动变换/透视、完整清晰拖动、蒙版/组、12种调整层/6种效果/Camera Raw、快捷键、真实光标、项目覆盖/备份/异常/外部同步/多工程继续完整检查。逐标签计数核对0.81.0，无旧PASS断言减少，见validation-0.82.0-coverage.txt。格式15、174项动作、原ICO及308个vendor/upstream文件保持。

初次开发期窗口专项中断，排查发现旧文件选择器测试的计时器借用COM指针，在Show返回后新增后台消息泵里仍可能回调。测试改为COM强引用、停止计时器并保护关闭阶段；最终双语及四轮完整窗口运行均通过。没有删断言或提高栈上限，保留上一轮独立测试函数结构。

普通位图工作空间仍为sRGB 8位，不等于完整显示器色彩管理、专业打印、RAW或16位/HDR编辑。不宣称Mac逐像素相同。完整来源、Windows替代边界及官方文档见PORTING-IMAGE-DECODE.zh-CN.md。TESTING DK及4个examples/import-*测试文件用于人工检查。

最终EXE SHA256：294911e5ae4d6f9fe86faea62c7d38f976dbcdc952f1940cd7379e5520e4aa2a

## 最终实际测量

保留既有全分辨率拖动测量以核查旧交互；新导入记录为1600×1000 ICC+EXIF处理和消息泵，不是输入到画布延迟。

```text
BENCHMARK Clear drag kind=0 median=6.2866 p95=13.1149 ms held650ms frames=37 inputs=38
BENCHMARK Clear drag kind=1 median=15.6089 p95=16.7096 ms held650ms frames=31 inputs=41
BENCHMARK Clear drag kind=2 median=7.0623 p95=11.9125 ms held650ms frames=35 inputs=41
BENCHMARK Clear drag kind=3 median=6.15 p95=12.0778 ms held650ms frames=41 inputs=42
BENCHMARK Clear drag kind=4 median=8.8739 p95=11.1198 ms held650ms frames=44 inputs=45
BENCHMARK Clear drag kind=5 median=8.2585 p95=22.962 ms held650ms frames=36 inputs=41
BENCHMARK Clear drag kind=6 median=5.9431 p95=15.6346 ms held650ms frames=40 inputs=41
BENCHMARK Clear drag kind=7 median=6.1299 p95=10.9541 ms held650ms frames=36 inputs=38
BENCHMARK Clear legacy route=0 median=12.1494 p95=12.6186 ms held650ms frames=40 inputs=41
BENCHMARK Clear legacy route=1 median=12.0064 p95=12.6214 ms held650ms frames=40 inputs=41
BENCHMARK Clear legacy route=2 median=12.2632 p95=17.6329 ms held650ms frames=40 inputs=41
BENCHMARK normalized import 1600x1000 ICC + EXIF ms=173.171 pumpMessages=1
BENCHMARK Clear drag kind=0 median=6.0282 p95=11.7677 ms held650ms frames=39 inputs=40
BENCHMARK Clear drag kind=1 median=14.6393 p95=15.5353 ms held650ms frames=34 inputs=41
BENCHMARK Clear drag kind=2 median=6.7621 p95=11.7951 ms held650ms frames=36 inputs=42
BENCHMARK Clear drag kind=3 median=6.1258 p95=11.7908 ms held650ms frames=40 inputs=41
BENCHMARK Clear drag kind=4 median=8.4933 p95=9.7293 ms held650ms frames=39 inputs=40
BENCHMARK Clear drag kind=5 median=8.1415 p95=11.894 ms held650ms frames=36 inputs=41
BENCHMARK Clear drag kind=6 median=6.6882 p95=27.6917 ms held650ms frames=36 inputs=37
BENCHMARK Clear drag kind=7 median=6.0682 p95=12.5445 ms held650ms frames=39 inputs=41
BENCHMARK Clear legacy route=0 median=12.0934 p95=12.4982 ms held650ms frames=37 inputs=38
BENCHMARK Clear legacy route=1 median=11.9311 p95=12.7338 ms held650ms frames=41 inputs=42
BENCHMARK Clear legacy route=2 median=12.0617 p95=12.6084 ms held650ms frames=39 inputs=40
BENCHMARK normalized import 1600x1000 ICC + EXIF ms=169.525 pumpMessages=1
```
