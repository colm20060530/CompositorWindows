# 0.41.0 四个色调调整模块最终验证

2026-10-15，MSVC 2019 Release/x64、Win32/Direct2D/WIC。固定上游 Compositor 1.4.6；源算法和 Windows 适配见 PORTING-TONAL-ADJUSTMENTS.zh-CN.md，用户步骤 TESTING BK 节。

## 最终结果

- 核心 **1707 项通过**，比 0.40.1 新增 47 项。Exposure 精确恒等、线性 +1stop≈176/Gamma2≈181/offset.1≈89 参考；BlackWhite 六默认102/153/102/153/51/204、中性色128、独立正负权重和蓝色着色、零着色饱和度；ColorBalance 原9轴/默认恒等/真RGB通道/阴影中间调曲线/保持明度；GradientMap 红蓝端点/128中间值/反向/54红182绿18蓝 Rec.709 及非法颜色；四项的串并行羽化逐字节相等、全部Alpha范围、取消、不可变源、元数据、相同确认和工程往返。
- 中英文原生窗口各 **1681 项通过**，比 0.40.1 各新增95项。四个本地化面板/菜单和127项冲突检查、3曝光字段/8黑白字段/3组独立9轴/渐变双色与反向、字段通知和非法值、Gamma对数与单项默认、原图后台预览/实际生产合成帧、预览开关、嵌套颜色窗口取消/直接确定/父编辑锁定、默认前景背景及不强制保存色位、数值与缓存条带即时绘制/松手捕获、确定/取消/Esc、独立回忆/无叠加、曝光平衡重开重置/确认恢复原图/一步撤销、重做/选择/空选区/蒙版拒绝。既有Hue、曲线、色阶及其他全部旧检查通过。
- 两语言各再新启动一次，完整窗口回归及语言/常用色/快捷键/自动选层/吸附/参考线标尺/网格/面板偏好恢复通过，末尾 AUTOMATED CHECKS PASSED。最终编译无警告，build.ps1 -Test 也以持有的真实进程退出码0与完整TOTAL行通过。
- 已查看中英文四个面板截图：Exposure/ColorBalance/GradientMap收紧高度，BlackWhite八字段完整；彩条、色块、选择组、选项、预览/重置/确认/取消没有本次新增截断。截图 tonal-0.41.0-zh-CN-1～4.png / tonal-0.41.0-en-1～4.png。

日志 build-0.41.0.txt / validation-0.41.0.txt，原文件 build/build-0.41.0-release.log / build/verify-0.41.0-final.log。测试使用真实窗口、生产算法/渲染、窗口消息及既有桌面指针检查，未宣称每项都是物理鼠标操作；全DPI/多屏、复杂大图持续帧率和Mac实际像素一致性未全面验证。预览遵循原通用FilterEdit的2048上限，全尺寸确认仍使用原资产。

## 分组实现与本轮修正

先接入原C/曝光表，核心1707通过，再接入共享事务与四个窗口。最初C文件的原Unicode注释有代码页警告，使用C编译 /utf-8 而未改原算法；核心变量遮蔽改名。新增窗口测试的比较辅助未在该作用域、两变量遮蔽，编译发现并修正。首轮双语各1665及重启通过。

随后按内容收紧三个面板高度，补充捕获/即时数值和最近事务重置检查，最终双语各1681通过。编译脚本两次核心管道日志中途结束，未取得完整TOTAL；不将它们称为通过，原因为何不能仅凭日志断定。改成独立标准输出/错误日志后发现Start-Process返回进程对象的退出码为空，虽然日志已有1707TOTAL，脚本仍拒绝通过；最终改为直接持有System.Diagnostics.Process、异步读两流、验证真实退出码与TOTAL，成功后才清理临时工程，失败保留现场。最终重新构建/核心与全部窗口回归通过。过程日志 build/build-0.41.0-core.log、ui.log、native.log、native-repair.log、final.log、verify-0.41.0.log 保留，不把最初编译或脚本失败追溯为成功。

## 来源与发布

vendor/TonalPixels.c SHA256 `bd9e3b3fe021759e898dde3efc80f87f04ade42fdb8dfd057b5a247d5b28d362`，是原AdjustPixels.c渐变函数和完整黑白/tonal_weights/色彩平衡块的逐字提取，除版权/include前缀外无改算式；打包核验原块字符串完全相等。现有LevelsPixels.c与上游SHA256仍394dd9bf976dc48f752390d903d48d1d1af017edc9693fd9d88461119c5da0f1。Windows新副本按行交换R/B成RGBA调用原C再换回BGRA；Exposure三个相同通道LUT直接使用原levels_apply。并行、选择覆盖和控件是明确Windows适配。

最终EXE **2,465,792字节**（约2.35 MiB），SHA256 `82cd04c01e0908cde17bdd55e0b254ac0518b2b95d9f7c195f807c1e0b379c3a`；原ICO不改并确认其像素资源嵌入EXE。便携包/独立版本EXE复制相同受测二进制，包CRC、实际解压关键哈希、本批源码/原算法检查见 build/package-0.41.0.txt；清单 releases/CompositorWindows-0.41.0-SHA256.txt。解压副本以同一哈希核对，不额外声称一次窗口执行。

本批普通层像素调整，工程存像素、会话回忆不跨重启。黑白/渐变默认即有转换效果，重置恢复默认转换；曝光/平衡默认恒等能在匹配最近事务时恢复原图。非破坏调整层、工程参数持久化、更多渐变停止点、非模态拾色与Mac对照未实现。BlackWhite Ctrl+Alt+Shift+B、ColorBalance Ctrl+B是Windows Photoshop常用键适配；作者四菜单没有设默认，曝光/渐变留空，127项动作均可自定义。
