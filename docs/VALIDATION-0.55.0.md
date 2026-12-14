# Compositor Windows 0.55.0 验证记录

- MSVC2019 x64 Release /O2 /MT /W4完整构建通过，无C/C++警告。核心 **2374项通过**（新增24项），包括有限数值解析、各字段范围、宽高联动、中心缩放/源像素参照、不累计缩放及越界拒绝。
- 中英文各 **2484项原生窗口检查通过**，另为每种语言重新启动进程运行完整回归，并验证20常用色、快捷键、语言、布局、导航及吸附/参考线/网格/JPEG质量等偏好恢复。
- 新增实际窗口检查覆盖实时输入/字段焦点、分数值与方向键/Shift、成对尺寸同步、缩放中心及源尺寸参照、Enter提交/Esc取消、Ctrl+T持续事务、无效文本、输入法候选、六类标签横拖/重复落点/鼠标捕获、图层不透明度数值/滑块/拖动、组/多选/独立蒙版、一步撤销/重做和工程保存重开。原最小900逻辑像素窗口、100/125/150% DPI、面板宽度202/352及上下文参数栏检查继续通过。
- 首次受限核心执行不能创建隔离剪贴板桌面，改用原生环境后通过。旧语言切换回归发现未提交文本被刷新覆盖，已修正；标签捕获回归也用于检查实时刷新不能结束拖动。最终日志来自最终发布二进制，未用跳过旧检查作为通过依据。
- 中英文原生窗口截图已检查，见inspector-0.55.0-zh-CN.png / en.png。最终带版本EXE、便携ZIP中的EXE与测试文件逐字节核对；未另行宣称解压副本执行结果。

PE x64 and version 0.55.0 verified
EXE bytes: 3265024
EXE SHA256: 720fe751034c3acdd6b486c23235c32df1fb882f70bda0d8d17efc3b46fcc685
Tests SHA256: 600b85f274e0cbb89f3961b2a144a898bd718c46427b61ca0a4d24bfe47a5355
Original ICO resource payload verified: 1 entry
ICO SHA256: b27d00bbffbd1312933b56194e977c4010f251d6cb64da9b5151a7e116eda0f2
Vendor files unchanged against 0.54.0 source ZIP: 21
VS project XML and four new header entries verified

完整功能步骤见TESTING.zh-CN.md CB节，源码对应与范围见PORTING-INSPECTOR.zh-CN.md。窗口位置/颜色等旧设置格式不变，无新增快捷键（150项保持）。三档插值、扭曲、选区像素缩放/旋转未实现；没有Mac实机像素对照、ASAN或所有多显示器布局测试。

两个ZIP通过CRC及逐文件SHA256验证。临时任务脚本、失败现场位于D盘项目内，交付前清理；旧任务文件和用户工程不删除。
