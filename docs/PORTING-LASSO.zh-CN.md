# 套索移植记录（0.22.0）

对照 Compositor 1.4.6，固定提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，Wonder Assembly LLC / MIT。上游只读，继续用 MSVC、C++17、Win32、Direct2D 和 WIC。

| 原版来源 | Windows 对应 | 已接入的行为 |
| --- | --- | --- |
| `Document/Selection.swift`：LassoDraft、extendLasso、removeLastLassoPoint、finishLasso | `src/lasso_ops.h`、`src/lasso_ui.h` | 自由/多边形套索，0.25 文档像素最小采样距离，浮点节点，逐点撤回、闭合及退化草稿处理 |
| `Rendering/EditorCanvas.swift`：套索鼠标事件、cancelOperation、draft 快捷键 | `src/lasso_ui.h`、`src/app.cpp` | 自由套索松手闭合，多边形回起点/双击/Enter 闭合；Backspace/Delete 撤节点，Esc 取消；按下时锁定 Shift 添加/Alt 减去，Alt 优先 |
| `Rendering/TransformOverlay.swift`：drawLassoDraft | `src/lasso_ui.h` | 黑白实线草稿、起点方块、跟随鼠标的多边形预览线；固定节点路径缓存，移动鼠标只更新预览边 |
| `UI/LassoControls.swift`、`EditorSession.swift`、`UI/KeyboardShortcuts.swift` | `src/pixel_selection_ui.h`、`src/editor_ui.h`、`src/shortcuts.h` | L 返回上次套索模式，Tab 切两种模式；形状、三种选择模式、消除锯齿、取消选择，双语和自定义键；现有动作共 91 个 |
| `CompositorTests/SelectionTests.swift` | `tests/lasso_tests.h`、`src/lasso_ui_tests.h` | 新建/添加/减去、画布裁切、三角形软/硬边、撤节点、历史和模式保持；增加 Windows 数值参考与原生窗口回归 |

套索闭合后复用 0.21.0 的像素选区、历史和实际编辑裁切。画笔、橡皮、蒙版绘画、填充、删除、反相、曝光遵循同一选区覆盖；Ctrl+A/D/Shift+I 仍可全选、取消、反选。新建模式下，从已有选择内部拖动只移动轮廓；方向键移动 1 像素，Shift+方向键 10 像素。移动选区内的图片像素尚未实现。

草稿阶段不修改图片、不新增撤销、不提交合成或重新上传图像。自由套索丢失焦点/捕获时取消；多边形草稿跨多次点击，并按作者规则保留于失焦和点击间平移。切工具、Tab 切模式或 Esc 取消草稿。Enter 只使用已经点击的节点，不把预览线末端当作新节点。至少三个节点且包围盒宽高均大于零才尝试闭合；无效草稿在新建模式下取消旧选择，添加/减去模式保留旧选择。Windows 在自由套索松手时补采最终坐标，避免末条输入未到达带来的缺点。

选择轮廓属于会话与历史状态，不写入 `.comp`，不会出现在 PNG；已经修改的图片和蒙版像素照常保存。裁剪、尺寸和整幅变换对选区的处理延续 0.21.0。

**平台替代边界：** 原版 CGPath 非零绕数填充与布尔运算由 Windows 活动边扫描、4×4 子像素位集合及并/差替代。包括凹多边形和自交路径，重复同向绕行不按奇偶规则挖空；关闭消除锯齿时使用像素中心。路径保持浮点坐标并裁切到画布。有限子像素精度、边界半开采样和覆盖率生成轮廓可能与 Apple 不同；未取得 Mac 实机逐像素证据，不宣称像素一致。

预览容量保护：最多 65536 节点、坐标绝对值不超过 100 万文档像素；单扫描行最多 4096 活动边，总计最多 800 万边交点计算，沿用 16384 个稀疏选区位块上限。超限拒绝提交，原选区和像素保留。正常闭合在主线程计算，上限保护不等于最大画布压力验收。实际性能与测试记录见 VALIDATION-0.22.0.md。

仍缺魔棒、对象/主体选择、选区像素移动/剪贴板、羽化/扩缩、从图层/蒙版载入选区、吸附，以及作者带加减标记的专用工具光标。当前显示通用十字光标。本轮只开放可用的两种套索，不代表完整选区模块完成。
