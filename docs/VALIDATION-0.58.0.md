# Compositor Windows 0.58.0 验证记录

来源和平台适配见PORTING-CONTENT-FILL.zh-CN.md，人工步骤见TESTING.zh-CN.md CF节。

- MSVC2019 x64 /O2 /MT /W4最终构建无C/C++警告，**2493项核心检查通过**。
- 中英文各 **2585项原生窗口检查通过**；各额外重启一次完整回归，验证偏好恢复，最终AUTOMATED CHECKS PASSED。完整记录见build-0.58.0.txt和validation-0.58.0.txt。
- 核心：直接复用未改原C；平坦背景精确恢复、条纹至少114/120匹配；确定性、原C直接输出一致、BGRA/RGBA置换等价；羽化只混合一次；透明/半透明来源排除、全选无来源拒绝、小图半径0、选区越界扩展/透明补边、旋转翻转/蒙版世界位置、均匀无变化、失败/取消/预算与工程/PNG往返。
- 原生：初始确定禁用、后台完成/源图不变、完整帧对照、禁止编辑但保留缩放/中键平移、缓存预览开关、同一缓存确认/一步撤销重做；实际Shift+Backspace进入、消息队列Enter确认；计算中取消、完成后Esc、全选无来源中文状态与确定禁止；无变化不产生历史，陈旧结果拒绝；通过实际取消选区命令更新菜单禁用状态。预览按钮使用中英文实际文本断言，截图检查完整可见。
- 原有蒙版扩展、采样、最大化自动适应、画笔/修图、图层、选区、滤镜、导出和快捷键完整回归通过。截图见zh-CN-content-fill-0.58.0.png及en-content-fill-0.58.0.png。

PE x64 version 0.58.0
EXE bytes: 3352576
EXE SHA256: d5bb5f14f76154cc856e4431e59fb030b0a2051ee6a0134ac01f8a0213183c48
Tests SHA256: 7d0df491f8fd645df291b5aeb7a6c57b8fba3d6c864617fd7d4a8b730ac86f9e
Original ICO payload verified: 1 entry
ICO SHA256: b27d00bbffbd1312933b56194e977c4010f251d6cb64da9b5151a7e116eda0f2
Existing vendor files unchanged vs 0.57.0: 21
ContentFill.c SHA256: d2e7164ea407e0b911d1cdba7f990051e33e08bfe7810a4e66e64768a3192e06
ContentFill.h SHA256: eb60b32fd413a07fb170f641cdb85bb30b28bf9abad743e4821a184fabeb1d28
Both new vendor files match pinned upstream byte for byte.

便携包与源码包逐项CRC和SHA256核验，版本化EXE等于本轮受测程序；未另行运行解压副本。151个可改键动作，新Shift+Backspace默认给旧显式绑定让位。未修改用户ICO或原有vendor文件，也未宣称Mac逐像素一致。

原内核无法中途取消，取消请求保持消息循环响应并等待当前C调用返回后丢弃结果；大图/大选区性能不是即时保证。工作区临时脚本和本轮失败测试现场交付前清理。
