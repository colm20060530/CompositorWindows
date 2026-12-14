# 0.83.0 新建画布验证

2026-10-23，MSVC2019 x64，最终编译无警告。核心4399项通过（比0.82.0增加66项），中英文完整窗口各4556项通过（各新增21项），两种语言分别在另一个进程重跑完整窗口和偏好恢复，最终AUTOMATED CHECKS PASSED。导入/新建专项每种语言160项，含启动前缀，不与完整总数相加。最终测试后未重新编译。

## 本轮覆盖

四单位与DPI换算、作者A4与Letter例子、小数逗号/空白、非法数值及尺寸组合预算；12预设、默认值、两位小数和单位切换；透明/白/黑背景逐像素、活动空层、300 DPI工程保存重开、创建前取消；JPEG/TIFF等八种EXIF方向的元数据建议、PNG/DIBV5/DIB和格式回退、实际原生隔离剪贴板不改序号。窗口检查真实深色预设菜单的键盘选4K和资源释放、输入验证与最新摘要、真实File/New模态消息循环创建/取消、独立标签与背景显示、工程重开。

核心原生剪贴板检查使用独立窗口站；UI用内存通道，不修改用户交互剪贴板。第一次受限环境无法创建隔离窗口站，随后在允许该测试权限的环境完成全部检查。开发期有一次旧菜单检查和一次新预设菜单专项未通过，未删断言；预设驱动补充结束阶段保护及状态记录，最终双语专项与四轮完整回归通过。没有把最初未通过的运行当作最终证据。

新建没有图像滤镜拖动预览。本轮测量50次连续修改宽度到实际摘要控件重绘的中位数/P95/最大值，包含同步输入处理和RedrawWindow，不等于桌面物理扫描延迟。总模态耗时包含脚本、菜单和截图，不作为交互延迟。保留旧完整分辨率图像拖动测量，以核查这批没有改变它们。白/黑背景用状态栏后台任务，可取消；透明空层不分配整幅像素。

## 旧功能与边界

逐标签计数核对0.82.0，无旧PASS断言减少，见validation-0.83.0-coverage.txt。继续覆盖绘画/修图/选区/透视变换/蒙版/组/12调整层/6效果/Camera Raw、真实光标与后台状态任务，以及保存覆盖/备份/外部同步/异常保护和多工程。原ICO和308个vendor/upstream文件逐字节不变；工程15及174动作保持。

单位显示保留作者两位小数的舍入行为，Windows单边16384及总3200万像素预算仍生效；UI胶囊适配为明确的下拉框。此批不包含文字/PSD/RAW、全局标尺单位或Mac像素/排版验证。来源与细节见PORTING-NEW-CANVAS.zh-CN.md；用户测试TESTING DL节。

最终EXE SHA256：39e0e6ca2c13e40c90572c1485703d4588461542d124670cc22ebb527f57ff6d

## 最终实际测量

```text
BENCHMARK Clear drag kind=0 median=6.1765 p95=11.4831 ms held650ms frames=39 inputs=40
BENCHMARK Clear drag kind=1 median=15.239 p95=16.0191 ms held650ms frames=31 inputs=38
BENCHMARK Clear drag kind=2 median=7.1662 p95=11.6161 ms held650ms frames=32 inputs=38
BENCHMARK Clear drag kind=3 median=6.0864 p95=9.4817 ms held650ms frames=39 inputs=40
BENCHMARK Clear drag kind=4 median=9.0612 p95=12.7799 ms held650ms frames=37 inputs=38
BENCHMARK Clear drag kind=5 median=8.0563 p95=11.4819 ms held650ms frames=38 inputs=43
BENCHMARK Clear drag kind=6 median=6.0937 p95=11.8542 ms held650ms frames=40 inputs=41
BENCHMARK Clear drag kind=7 median=6.1709 p95=11.7571 ms held650ms frames=38 inputs=39
BENCHMARK Clear legacy route=0 median=12.1375 p95=29.16 ms held650ms frames=40 inputs=41
BENCHMARK Clear legacy route=1 median=11.9156 p95=12.2965 ms held650ms frames=42 inputs=43
BENCHMARK Clear legacy route=2 median=12.267 p95=15.6975 ms held650ms frames=45 inputs=46
BENCHMARK new canvas field-to-painted-summary 3840x2160 preset median-ms=0.2057 p95-ms=0.3762 max-ms=0.5551
BENCHMARK new canvas modal checks total-ms=328 (includes automation and screenshot; not input latency)
BENCHMARK Clear drag kind=0 median=6.0686 p95=11.6693 ms held650ms frames=39 inputs=40
BENCHMARK Clear drag kind=1 median=14.783 p95=16.2672 ms held650ms frames=30 inputs=37
BENCHMARK Clear drag kind=2 median=7.2742 p95=11.5376 ms held650ms frames=37 inputs=43
BENCHMARK Clear drag kind=3 median=6.0288 p95=11.3998 ms held650ms frames=38 inputs=39
BENCHMARK Clear drag kind=4 median=9.1909 p95=10.7235 ms held650ms frames=38 inputs=39
BENCHMARK Clear drag kind=5 median=8.2577 p95=16.8565 ms held650ms frames=37 inputs=42
BENCHMARK Clear drag kind=6 median=6.094 p95=10.7765 ms held650ms frames=43 inputs=44
BENCHMARK Clear drag kind=7 median=6.2013 p95=12.0354 ms held650ms frames=37 inputs=40
BENCHMARK Clear legacy route=0 median=12.0699 p95=12.6412 ms held650ms frames=40 inputs=41
BENCHMARK Clear legacy route=1 median=12.1632 p95=12.3663 ms held650ms frames=44 inputs=45
BENCHMARK Clear legacy route=2 median=12.1145 p95=12.377 ms held650ms frames=43 inputs=44
BENCHMARK new canvas field-to-painted-summary 3840x2160 preset median-ms=0.2098 p95-ms=0.3069 max-ms=0.4118
BENCHMARK new canvas modal checks total-ms=328 (includes automation and screenshot; not input latency)
```
