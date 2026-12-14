# 0.32.0 移动工具自动选层

固定基线：Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT，Wonder Assembly LLC。使用本机 MSVC、Win32、Direct2D/WIC，保留原图标及既有变换/滑块修复。

## 源码对应

- `Compositor/Document/EditorSession.swift` 的 `transformAutoSelect` → 默认关闭，Windows 保存为工作区偏好；不属于文档内容或历史。
- `Compositor/UI/TransformInspector.swift` 的自动选择开关 → 移动工具顶部按钮与视图菜单。顶部有效状态为保存值与 Ctrl 状态异或；Ctrl 按住时暂时反转，松开恢复。Win32 参数栏重新紧凑排列，保持窄窗口中的字段可用。
- `Compositor/Rendering/EditorCanvas.swift` 的 `transformPressLayer` → `src/move_auto_select.h` 的 `movePressTarget`。按有效可见图像层的层级绘制顺序找最高命中；包含旋转的矩形判断，不采样源 alpha、图层不透明度或蒙版。有效隐藏父组内的图层排除，折叠状态不影响命中。
- `Compositor/Document/LayerGroups.swift` 的绘制层列表与 `extendSelection` → 复用 Windows `layerEntries` 和新增 `selectMoveTarget`。普通点击替换选择；Ctrl+Shift 添加或移出，最后一个选择不移除。移出主层后，Windows 按面板顺序确定主层，而原版集合的首元素没有稳定顺序。
- `CompositorTests/TransformTests.swift` 的 `autoSelectCanBeDisabledAndCommandClickOverridesIt`、`autoSelectPicksForegroundLayerStackedOnSelectedBackground`，以及 `TransformPressTests.swift` 的 `commandFlipsAutoSelectWhileHeld`、`commandShiftClickAddsALayerWithAutoSelectOn` → 新增核心及原生窗口检查。Mac Command 映射为 Windows Ctrl，Option 映射 Alt。

## 选择、拖动与历史

组或多选在共享外框内部保留已有选择；关闭自动选择后 Ctrl 点击可临时选中组内子层。普通图像内点击在有效自动选择开启时优先选中位于其上方的命中图层。空白处按作者规则可能继续使用当前有效图像层，不能据此宣称“点击空白取消图层选择”。

已有 Ctrl+T 持续草稿时禁止重新命中图层，优先编辑当前目标。缩放/旋转手柄优先于自动选层，Ctrl 手柄自由扭曲仍拒绝。自动选择后移动使用既有事务，原图像素不重采样；Alt 拖动复制新选中的目标，复制和移动统一撤销。改变选择不新增历史，Esc 取消移动后保留新选择。实际主层改变时按原版规则退出旧蒙版编辑/单独查看。

工作区 layout 配置追加第三字段：图层面板宽度、显示变换控件、自动选择。旧一/二字段配置兼容，首次未保存自动选择时默认关闭。新增稳定动作 ID `auto-select`，默认未绑定，快捷键动作共 109 项；固定鼠标组合没有改为可自由配置的鼠标手势。

## 边界

本批没有引入像素 alpha 命中、选层候选弹出菜单或“图层/组”模式选择器。选区像素缩放/旋转、组蒙版独立手柄、自由扭曲、吸附和 GPU 变换预览仍待后续实现。算法语义来自固定源码基线，未进行 Mac 运行结果对照，不声明全部交互或逐像素一致。验证见 `VALIDATION-0.32.0.md`，人工清单见 TESTING 的 AX 节。
