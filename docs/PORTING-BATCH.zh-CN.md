# 多选复制与删除移植记录（0.10.0）

固定基线：Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT，Copyright (c) 2026 Wonder Assembly LLC。

| 原作者源码 | Windows 对应 |
| --- | --- |
| Document/SelectionClipboard.swift：copiedLayerIDs、duplicateLayers、insertCopy | src/layer_batch.h：剔除已选组内的重复根、复制后代、UUID 重映射、按面板顺序汇集副本、主项映射 |
| Document/LayerGroups.swift：placeLayer | 既有 placeLayer：移动复制根到最高所选原层的父组，维护剪贴连续性 |
| Document/EditorSession.swift：deleteSelectedLayers | app.cpp：捕获整个选择集、按钮与 Ctrl+J/Delete、多选动态菜单、一次提交 |
| Document/LiveLayerMask.swift：deleteWithLiveMaskChoice、finishDeletingLayers | layer_batch.h 与既有 bakeClipping：先确定全部移除范围，从同一完整快照烘焙存活依赖，再删除和解除引用 |
| CompositorTests/LayerTests.swift：图层/组复制、右键及撤销意图 | tests/batch_tests.h 和 app.cpp 原生窗口 smoke；新增非连续、跨组、多根和容量失败检查 |

Apple 的 ImageLayer/NSAlert 由既有 C++ Layer/共享像素缓冲和 Win32 TaskDialog 替代。Ctrl 对应 Command。没有引入 Qt 或新增运行库。

## 复制规则

- 选中的组包含全部后代；同时选中的子层不再重复复制。每个复制子树内重新映射父组和剪贴来源 UUID；子树外的来源引用按原版保留。
- 单个根的副本插在原根上方。多个根的副本按面板层级顺序汇集到最高选中原根的父组，放在其上方。原根不改名、不换父组；仅副本根加“副本 / copy”后缀。
- 复制后选中全部副本根，主项优先映射原主项；主项是选中组的后代时回退到第一个被复制根。复制组沿用折叠状态。
- 图片和蒙版缓冲最初共享；既有绘画/填充/蒙版编辑产生新缓冲，不改写原层。全部副本作为一次历史提交。撤销/重做按原版主项恢复规则回到单选，不持久化多选集合。
- 汇集副本调用原版方向的 placeLayer，会维护/解除不连续剪贴关系；跨组后父组透明度/蒙版和混合背景可能不同。不承诺复制后的整幅画面保持不变，也不会跨独立复制根重映射所有剪贴来源。

## 删除规则

- 删除所选根及全部后代，后代重复选中不会重复删除；未选且不在已选组内的层保留。
- 先计算全部移除 UUID，只有存活图层引用这些 UUID 时才弹出保留效果/解除关系/取消。被一起删除的依赖不需要弹窗。
- “保留效果”从删除前同一快照把剪贴遮盖写入存活依赖的像素；保留其自身蒙版和属性。删除来源本身的颜色，因此不保证整幅合成图不变。“解除关系”显示依赖的原始像素；取消不改文档、选择或历史。
- 主项回退按原版原始文档顺序删除时的邻层规则计算，所有删除只提交一次。删空得到有效透明画布，可保存重开。

## Windows 边界

沿用当前最多 256 层和 6400 万来源像素的预算。复制先在候选文档验证；超限整次拒绝，原文档/选择/历史不变，避免只复制部分图层。原版上限是 10000 层，这属于明确的平台预览限制。

当前仅新增多选复制、删除。多选显隐、透明度、变换和鼠标拖拽排序尚未接入；相关单层操作继续保护。像素选区/跨文档剪贴板仍未实现，Ctrl+J 复制整层。没有 Mac 运行环境，尚未做 Mac 像素对照。
