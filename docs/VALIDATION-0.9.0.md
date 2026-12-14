# 0.9.0 验证记录

日期：2026-10-10。MSVC 2019，Win32 / Direct2D / WIC，Release/x64、静态运行库。主程序 1,000,448 字节（约 1.000 MB），保留圆角 ICO、深色菜单与现有渲染路径。

- build.ps1 -Test：326 项核心检查（原 292 + 新增 34 项选择/多选合并/编组）。验证可见范围/锚点、切换主项、空选与过期 ID、右键规则、非连续合并的层序与名称、隐藏层、组后代、层级异常拒绝、外部剪贴引用、最近共同父组、重复祖先/后代、工程往返及撤销。
- verify.ps1 -KeepScreenshots：中英文各 180 项真实窗口检查（原 153 + 27）。实际鼠标 Ctrl/Shift、右键按下/弹出、Ctrl+A/Shift 方向键/Ctrl 空格、动态菜单、禁用/保护、语言切换、保存、多选合并/编组、一次撤销与重做均通过。新进程语言和面板宽度恢复通过。
- Visual Studio solution Release/x64 构建通过；最终便携 ZIP 解压后重复完整无需编译器的自检。
- 验证日志：validation-0.9.0.txt、build-0.9.0.txt、源码包 portable-validation-0.9.0.txt。截图：UI-0.9.0.zh-CN-selection.png、UI-0.9.0.en-selection.png。截图中禁用的编辑控件与提示演示多选保护。

未接入的批量操作见 PORTING-SELECTION.zh-CN.md。没有 Mac 像素参考，没有重新声称未实测的性能数字。原绘画局部合成、蒙版缓存与 PNG 精确往返检查继续通过。
