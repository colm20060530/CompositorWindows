# 图层组模块移植记录：0.4.0

2026-10-09。固定原版基线 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，Compositor 1.4.6。原作者 Copyright (c) 2026 Wonder Assembly LLC，MIT。这里翻译原作者的层级和几何算法；Win32 窗口交互、CPU 像素合成入口与文件操作为平台适配。

## 源码对应

| 原版文件 / 函数 | Windows 对应 | 移植内容 |
| --- | --- | --- |
| `Document/LayerGroups.swift`，LayerHierarchy.entries / validate、LayerOpacity.effective | `src/layer_groups.cpp`，validateHierarchy / layerEntries | 父组关系、递归显示/绘制顺序、继承显隐、不透明度相乘、64 层祖先约束 |
| LayerGroups.swift，addGroup / groupSelectedLayers / ungroupLayers | addGroup / ungroup | 新建组、包裹当前层或组、取消编组时将直接子层插回原位置；目前仅单选编组 |
| LayerGroups.swift，canPlaceLayer / placeLayer / moveActiveLayerOutOfGroup | placeLayer、MoveInto / MoveOut 命令 | 菜单移入/移出、禁止放入自己或后代，移出时排在原父组上方 |
| `Document/EditorSession.swift`，moveActiveLayer | moveSibling | 仅在同级之间移动，子树按层级一起改变绘制位置 |
| `Document/SelectionClipboard.swift`，insertCopy | duplicateSubtree | 复制整棵子树，重新分配 ID/父 ID，源像素保持共享只读，编辑时再分离 |
| EditorSession.swift，groupTransformMembers / groupTransformBox | 同名 C++ 函数 | 汇总可见且已有像素的后代，计算四角包围盒；隐藏子层不参与 |
| `Document/LayerTransform.swift`，following / placing | followingTransform / transformGroup | 平移直接传递；缩放、旋转用仿射基向量对应原矩阵，保留水平翻转和最接近原来的角度；不均匀缩放已旋转图层时按原版舍弃剪切 |
| `Document/LayerFlip.swift`，mirrored / flipLayers | flipGroup | 围绕组包围盒中轴镜像，反转子层旋转方向 |
| `CompositorTests/GroupTests.swift`、GroupingSelectionTests.swift | `tests/groups_tests.h`、app.cpp::smokeChecks | 嵌套、折叠、排序、移出、整组删除撤销、单层/组包裹、层级异常拒绝、工程往返；多选/蒙版/画布尺寸相关部分未计为已移植 |
| `docs/project-format.md`，v2 / v8 | `src/io.cpp` | v2 的 parentID/isGroup，v8 的组不透明度；组无图片、混合模式必须 Normal |

原源码见[固定提交](https://github.com/robbietilton/Compositor/tree/fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3)。Windows 持续保留原项目许可证。

## 已实现的规则

图层仍以平面数组存储，parentID 建立树；数组顺序只定义同级的从底到顶顺序。合成按树遍历，即使工程数组里的子层与组记录不相邻，也不会错误穿插到其他组上方。面板反向遍历同级，父组行在子层行之前。

组是穿透容器，不生成独立离屏合成表面。每个子层保留自己的混合模式，仍可与组外底图混合。组 50%、内组 50%、子层 50% 的有效不透明度是 12.5%；子层属性框仍读 50%。两个重叠子层分别乘组不透明度，与先压平再乘透明度不是同一种结果，测试专门区分了两者。

取消编组与原作者一致：删除组自身属性，直接子层接到原父级。因此取消一个 50% 不透明度的组会改变画面；应使用撤销恢复。嵌套子组及其后代结构保留。

组的整体变换针对可见的有像素后代，组文件夹记录自身的 transform 不作为父子坐标系。空白未绘画子层、隐藏子层不参与，符合原作者筛选逻辑。变换不重采样或改写源图；拖动过程使用固定初始快照，一次拖动一步撤销。提交后重新计算轴对齐包围盒，组角度栏回到 0，子层旋转结果保留。

折叠状态属于会话界面，不写入工程也不产生撤销。通过组箭头折叠时选中组；撤销恢复选中的后代时自动展开其祖先。嵌套视觉缩进最多显示四级宽度，以便窄面板仍能显示名称，数据层级上限不因此缩短。

## 文件与验证边界

- 无组工程继续写版本 3；含组工程写版本 8。读取 1–11 版本中的受支持子集，检查旧版本不得带非默认组透明度。UUID 父引用按大小写等价处理。
- 拒绝缺失父组、非组父节点、重复 ID、循环、过深层级、带图片的组、非 Normal 的组混合模式；仍拒绝蒙版、调整层、文字等未知字段。
- 保持当前 Windows 的 256 节点上限（组也计数），没有照搬原作者 10,000 节点容量承诺。
- 未实现多选编组、鼠标拖拽排序/拖入、合并组、组蒙版与剪贴蒙版。移入/移出通过图层菜单和右键菜单操作。
- 工程往返和渲染测试在 Windows 内完成，未在 Mac 原程序做双向打开或逐像素对照。此前 24 种混合模式的 Apple 滤镜替代差异仍存在，见 `PORTING-BLENDS.zh-CN.md`。

验证结果见 `VALIDATION-0.4.0.md`；人工步骤见 `TESTING.zh-CN.md` 的 H1–H8。
