# 0.89.1 菜单滚动与文字滑块验证

本批为用户指定的Windows界面改进。现有HMENU仍维护菜单文字、命令ID、禁用和勾选状态；原生顶部菜单入口接入带滚动的自绘弹出窗口，处理鼠标捕获、窗口边界、滚轮余量、右侧滑钮、嵌套子菜单与键盘导航。顶部菜单高度最多600逻辑像素，同时按当前显示器工作区限制。字号、字距、行距以等宽列排列，各自标签/数值框与连续滑块对齐。字号使用1–2000px对数范围，常用小字号更易细调。

## 验证结果

最终MSVC x64编译无C/C++警告或错误，核心4788项通过。最终原生窗口计数：

- type / zh-CN: 190
- type / en: 190
- test / zh-CN: 4919

中英文专项覆盖真实顶部非客户区点击及Alt+L入口、排队滚轮、滚动条拖动、Home/End自动显示目标行、Enter命令ID、嵌套子菜单/Esc、清理捕获及文档不被改动。文字覆盖明确字号标签、三档DPI滑块排列、抓住滑钮不跳、连续按住8帧真实字形发布、Esc取消、整段拖动一次本地撤销、数值到滑钮联动及字距/行距。完整中文同时保留PSD文字/保存、图层、蒙版、效果和其他旧窗口回归。

没有重跑完整英文、独立全量DPI布局和进程重启套件，不把历史结果计入本版。目测检查中英文菜单及文字参数截图。字号拖动测试在带蒙版、描边和投影的现有文字场景运行，不依赖松手后才生成预览。

## 本机计时

```
type-zh-CN: TEXT_LATENCY size held n=12 median_ms=31 max_ms=31
type-zh-CN: TEXT_LATENCY combined effects held n=8 median_ms=31 max_ms=47
type-zh-CN: TEXT_SLIDER held n=8 median_ms=31 max_ms=47
type-zh-CN: TOTAL 190 UI checks passed; language=zh-CN
type-en: TEXT_LATENCY size held n=12 median_ms=31 max_ms=32
type-en: TEXT_LATENCY combined effects held n=8 median_ms=32 max_ms=47
type-en: TEXT_SLIDER held n=8 median_ms=47 max_ms=47
type-en: TOTAL 190 UI checks passed; language=en
test-zh-CN: TEXT_LATENCY size held n=12 median_ms=31 max_ms=31
test-zh-CN: TEXT_LATENCY combined effects held n=8 median_ms=32 max_ms=47
test-zh-CN: TEXT_SLIDER held n=8 median_ms=47 max_ms=47
test-zh-CN: TOTAL 4919 UI checks passed; language=zh-CN
```

预览时间包含消息调度、等待合成与窗口重画，非显示器扫描输出测量。保持原尺寸字形与原有合成算法；超出文字图像上限的拖动在状态栏提示，不连续弹出错误窗口。字体排版及保存格式沿用0.89.0，本批不增加PSD语义。原ICO资源保持。截图和最终原始日志随源码证据保留。

最终程序SHA256：d860c5b620636b175129a2f0dab64ff9a7ded9f2de87b571f58ee2165d5644b5
