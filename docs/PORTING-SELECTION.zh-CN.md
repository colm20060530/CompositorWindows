# 图层多选移植记录（0.9.0）

固定基线：Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT，Copyright (c) 2026 Wonder Assembly LLC。

| 原作者源码 | Windows 对应 |
| --- | --- |
| Document/LayerGroups.swift：selectLayers、groupSelectedLayers | layer_selection.h：有效 UUID 集合、主项与最近共同父组；筛除被选祖先包含的根，维持子树 |
| UI/NativeLayerList.swift：列表多选、主项、右键选择及动态菜单 | app.cpp / editor_ui.h：Ctrl/Shift、键盘、高亮、会话状态、右键按下/弹出均保留已选集合 |
| Document/LayerMerge.swift：多选 mergePlan | layer_merge.h：选中组扩展后代、保留层栈顺序、按最高显式所选层命名/落位 |
| CompositorTests/LayerTests.swift：多选右键/动态合并菜单，GroupTests.swift：编组子树 | selection_tests.h 与真实窗口 smoke 检查 |

AppKit 表格由 Win32 owner-draw 列表适配；Windows Ctrl 对应 Command，Shift 对应范围选择。选择集和锚点保存在应用会话中，Document 继续只有主图层索引，工程保存只记住主图层 UUID。选择不产生文档修订、像素改动或撤销记录。

## 编组与合并

- 编组取所选根图层：已选组的后代不会再次作为根拉出。层级顺序决定根的顺序；沿祖先链找到最近共同父组，并放在该父组内最高被选分支的位置。普通后代、剪贴关系和共享像素缓冲仍保留，整次一步撤销。
- 多选合并先扩展所选组后代，在透明背景隔离渲染，保留所选范围内部的组/蒙版/剪贴。未选层不移除；最高显式选中项提供名称、父组和插入锚点，外部剪贴引用转向合并结果。透明裁边与 PNG 往返沿用 0.8.0。
- 原版会在合并结果层级无效时拒绝提交。Windows 对“被选子层提供父组，但该父组也在被合并删除集合中”的组合提前禁用，保留全部原数据。需要整组合并时直接选组。
- 隔离合并、跨组编组可能改变穿透透明度或与外部底图有关的外观，不保证所有层栈在合并/编组后像素不变。未在 Mac 原程序逐像素比对。

## 交付边界

已接入 Ctrl/Shift 点击、可见行全选、Shift 键盘范围、Ctrl 焦点/空格切换、Esc 单选、右键保留、双语、非连续合并与多选编组。批量删除/复制、变换、拖拽排序、透明度/显隐、像素绘画及蒙版编辑尚未接入多选，暂禁用相应操作，避免仅改主项。单选的原操作不受此限制。点击眼睛、组展开箭头或蒙版缩略图仍是单选目标控件操作。
