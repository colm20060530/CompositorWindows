# 0.38.0 色阶原图取样移植

固定基线 Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT，Wonder Assembly LLC。MSVC / Win32 / Direct2D / WIC，不新增 GUI 依赖；用户原图标保持。

## 源码对应

- Document/LevelsAutomatic.swift LevelsSample、LevelsSettings.sampling → src/levels_ops.h LevelsSample / sampledLevels。黑场设置 min(white-1,max(0,RGB×255))，白场设置 max(black+1,min(255,RGB×255))；灰场对严格 0<fraction<1 的通道设置 log(fraction)/log(0.5)，随后按 LevelRange 归一化。RGB 总范围重置，独立通道输出恢复 0 / 255；灰场区间外通道直接跳过，保留其原参数，遵循作者 guard 的顺序。当前 UI 通道不切换。
- sampleLevels(at:) → levelsOriginalSample / sampleLevelsCanvas。画布坐标经过当前层逆变换，取 floor 源像素，反预乘成逻辑 RGB，一次除 Alpha。读取调整前原资产，不用窗口预览/合成、不受图层透明度/蒙版/混合/其他图层影响。拒绝画布外、层外、透明像素及非有限点；支持旋转/缩放/翻转。采样位置不被选区限制，最终调整仍沿用原选区映射。
- UI/LevelsSheet.swift 的三支按钮/持久 sampleMode、EditorCanvas.swift 的点击 → LevelsSheet sampleMode、LevelsCanvasProc。点击选中吸管再次停止；自动和重置退出模式。背景画布可操作，当前文件/图层/绘画/变换命令及拖入文件在事务期间受保护；即使直接收到主窗口命令也不能改文档。按钮文字更新与 SS_OWNERDRAW 沿用 0.37.2 防闪烁。

## Win32 窗口适配

原先禁用父窗口的模态实现会同时禁用画布，无法取样。现保留独立窗口消息泵和同步确认边界，父窗口保持可响应，记录并禁用编辑控件/菜单，仅允许画布、缩放与状态显示；结束时恢复原启用状态。窗口默认靠右，可以拖动标题栏露出图像；三按钮与提示在既有窗口高度内排布。画布临时子类只处理取样/视图动作，任何取样外点击都不进入绘画、选区或变换；中键平移独立处理，避免旧 finishDrag 的 sync 重新启用编辑控件。滚轮及可自定义的既有 Fit / Actual / Zoom 动作保持；全局工具键盘预处理在此事务内跳过，窗口自己的 levelsMessage 只处理确认/取消/预览及安全视图键，其他鼠标/计时/完成消息必须继续分发。

原图取样是对已有 Windows BGRA / localPoint 的平台实现，替代 Apple cropping/CGContext；没有 Mac 逐像素对照。未新增可改键动作，仍为 121 项。持久非破坏色阶调整层、完整非模态多文档工作流和其他滤镜仍未实现；最近确认参数的会话边界见 PORTING-LEVELS.zh-CN.md。

测试依据 CompositorTests/LevelsTests.swift 的 autoAlgorithmsAndEyedropperCalibration 与 eyedropperSamplesOriginalAndRejectsTransparentPixels，另外覆盖 Win32 原生命令锁定、消息循环分发、平移松手、预览/取消/确认与撤销，最终结果见 VALIDATION-0.38.0.md。不以原生消息测试替代所有实际桌面场景验收。
