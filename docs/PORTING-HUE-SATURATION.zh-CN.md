# 0.40.0 色相/饱和度原算法与整批交互移植

固定上游 Compositor 1.4.6，提交 fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Wonder Assembly LLC。MSVC 2019、Win32、Direct2D/WIC；没有新增 Qt 或运行依赖，原圆角 ICO 不变。

## 源码对应

Document/HueSaturation.swift → src/hue_ops.h。主控及红/黄/绿/青/蓝/洋红七组 RangeAdjustment 独立保存；默认 HueBand 红色 315/345/15/45，其他中心每次加 60°。forward 模 360；内区权重 1，两肩线性降到 0。centered 保持核心/肩宽，include 扩近边、exclude 收近边，normalize 和 setHandle 维持原环绕及 350° 上限。invertRange 只反转当前范围，主控始终权重 1。每个原始色相按 0～360° 汇总七组贡献，不以已调整色相二次判断。着色从色相 0、饱和度 25 开始，关闭恢复普通默认。

原 HSL 转换、色相偏移、饱和度负值乘 (1+a)、正值除 (1−a)，+100 保持中性灰中性而彩色达到满饱和；明度按比例拉向白/黑。着色模式使用绝对色相和饱和度，包括灰色。33³、每点 4 个 float 的查表按原度数取整查询响应。vendor/LevelsPixels.c 的 cube_apply 未修改，进行反预乘/三线性插值/复预乘并保留 Alpha。Mac RGBA 蓝轴外循环/红轴内循环；Windows BGRA 红轴外循环/蓝轴内循环，输出也重排为 B/G/R，避免混淆红蓝。缓存带互斥锁、最多 8 个完整设置，与原 cubeLock/cubes 对应；CPU 原 C 核心，不宣称新增 GPU 后端。

UI/HueSaturationSheet.swift / SpectrumEditor / UI/CameraRawSlider.swift → src/hue_ui.h：三条彩色滑条/字段、标题拖动敏感度 1、双击单值恢复、普通与着色范围、七组切换、四边界命中/合法移动、72 段前后色谱、范围外切换、取样/添加/减去/定向调整的互斥和重复点击退出。渐变端点按作者 CameraRawSliderTrack 的 HSV/颜色常数适配 GDI。Windows 三种吸管用文字按钮替代 Apple SF Symbols；四个外边界标记用三角提高可辨认度，功能语义来自原码。数值非法时保留最后合法模型并禁用确定，是既有 Windows 输入保护。

Document/HueSaturation.swift sampledHue / sampleHueRange / beginHueTargeting / dragHueTargeting 与 Document/ColorPalette.swift sampleCompositeColor → visible composite 取样。采样包含预览、可见层、组、混合、蒙版和剪贴来源；反预乘后量化 8 位，HSV 饱和度 ≤0.02 或透明点忽略，画布外拒绝。Windows 为避免每次点击整幅合成，将文档像素位置平移到单像素画布，再用同一个生产合成器绘制 1×1；同步平移层及独立蒙版 placement，层级/引用保留。新增整幅合成对照覆盖旋转/翻转/剪贴/组透明度/独立蒙版。此取样与色阶原层取样语义不同，人工清单明确区分。

定向调整选权重最大的颜色范围，以按下时 hue/saturation 为基线；水平逻辑视图 delta/2，普通调饱和度、Ctrl 调色相（Mac Command）。不累积各移动事件；Ctrl 改变时使用当前位置重算。原注释写 one unit，代码与原测试实际使用 /2，本批遵循实际算法。捕获丢失、焦点离开和取消清理拖动；平移期间不触发定向操作。

## 事务与 Windows 适配

作者普通层 beginHueSaturation / HueSaturationEdit 与 LayerAdjustment 的非破坏路径共用算法。本批只实现普通图像层像素事务。src/levels_ui.h 的 hueMode 提供独立模型/控件，复用编辑锁定、后台工作、取消和全尺寸提交。Hue 使用作者 HueSaturationEdit.previewLimit 的单边 8000，曲线保持 2048、色阶保持 8000。CPU 双线性缩小替代 Apple medium 绘制；全尺寸确认以原源图重算。来源缺失、明确空选区、多选、组、隐藏层、蒙版目标拒绝，不提供假功能按钮。

跟随作者“正在运行的任务完成并展示，再处理最新请求”的合并规则，Hue 在持续拖动时展示已完成帧，避免每次参数变动都丢弃完成帧而饿死预览；最新任务停手后达到最后设置。关闭预览、确认、取消及恒等无效果时不显示过期工作。其他色阶/曲线原有最新代号规则保持。父窗口/按钮/动态文本使用既有缓冲绘制和不变文字跳过更新，未改图像或历史。

确认只替换 image，保留 identity、placement、mask、maskPlacement、parent、opacity、blend、maskSourceID 和选择；羽化覆盖在源像素→文档映射后混合原图与调整结果。一次撤销/重做及 .comp 只保存像素结果，无新增工程字段。相同像素和尺寸确认跳过历史。

HueRecall 独立记录最近 Hue 事务的原图、弱引用已应用图、七组参数/色域/着色/反选及选择/变换/画布条件。相同会话/资产条件下重开恢复，相同确认不叠加；重置可从缓存恢复原图，取消保留进入状态。曲线和色阶的回忆不能借给 Hue。记忆不跨重启、工程重开或源资产/选择/变换变化，不等于非破坏调整层。

Ctrl+U 对应作者 Command+U 及 Windows Photoshop 习惯；通过快捷键设置可修改，稳定 ID hue-saturation，共 123 项动作，旧分配保持。

## 验证与边界

tests/hue_tests.h 对照 CompositorTests/HueSaturationTests.swift 的默认恒等、红→绿、灰/黑白、着色/Alpha、色域/反选、采样/定向、选区与撤销意图，并验证 BGRA 轴、原 C 核心、全 Alpha、变换/羽化、复合单像素采样、缓存、取消、重置、工程保存和预览尺寸。src/hue_ui_tests.h 在真实窗口验证控件、通知、捕获、完成帧/最新合并、各模块状态隔离、会话回忆、非法值、确认/取消、定向/取样、编辑锁定以及旧功能。最终数值和证据见 VALIDATION-0.40.0.md，用户步骤见 TESTING 的 BI 节。

尚未完成非破坏 Hue 调整层、参数工程持久化、多文档、预设文件导入导出、Mac 实际导出图逐像素对照。三维插值具有原版同类误差，不能用解析 HSL 公式的每个字节相等冒充 Mac 像素一致；复杂大图层栈的持续帧率、全 DPI/多屏也未宣称验收。

## 0.40.1 响应优化

保持完整预览上限 8000、原 C 核心及全尺寸确认不变。hueImage 对较大资产按独立扫描线分带并行，最多 8 带，自动数量为可用逻辑线程减 2，单带至少 32 行；少于 262144 像素仍单线程。每带保留原 C 与选择覆盖算式，取消按行检查，future 全部完成/退出后才返回或传播错误，源图只读。并行/串行在一般七范围、反选、所有 Alpha、着色及羽化椭圆逐字节相等；参考作者 BrushRaster.inBands 的调度意图。

Hue 新参数合并为一个普通优先级 HuePreviewReady 消息启动工作，工作完成通知同样通过消息；16 毫秒定时器保留作准备/异常与通知竞态的兜底，不让连续输入只能等待低优先级 WM_TIMER。参数模型仍按每个事件更新；字段及缓存渐变在手势内每 16 毫秒最多即时重绘一次，松手强制刷新最终状态。完成的合成帧在浮动调整窗口期间 UpdateWindow 及时显示，其他编辑流程不强制同步。并非在 UI 线程执行整幅滤镜。

三条彩条的栅格缓存只在 DPI 宽度、颜色范围、着色状态或绝对着色色相变化时重建，平常拖动/重画复用，并从逐像素 GDI 调用改为三次位图绘制。动态数字和状态文字仍仅在实际改变时写入，不重画所有无变化子控件。

竖线表示完整权重边界，三角表示渐变肩部边界。红色横跨色谱两端，默认屏幕排序是 15°竖线、45°三角、315°三角、345°竖线；原“中间/外侧”是把环绕区间误说成屏幕位置，程序形状映射正确，已改人工说明并增加窗口图例。性能与最终回归见 VALIDATION-0.40.1.md / TESTING BJ 节。
