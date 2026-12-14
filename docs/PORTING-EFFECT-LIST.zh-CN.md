# 图层效果列表移植（0.63.0）

固定上游为Compositor 1.4.6，提交fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3；本轮未更新基线。所有新实现位于src/和tests/，上游和vendor文件保持。

| 作者源码 | Windows对应及行为 |
| --- | --- |
| UI/NativeLayerList.swift LayerEffectRow、LayerCell.selectEffect | effect_list_ops.h构造按原六种kind顺序的独立子行，editor_ui.h/effect_list_ui.h绘制层级、独立高亮、眼睛和禁用颜色。单击选中所属层并清除蒙版/多选目标，双击打开同一kind的现有参数面板；眼睛不改变其他层/效果选择。 |
| Document/LayerEffects.swift selectedEffect/selectEffect/toggleEffect/removeSelectedEffect | 不可变LayerEffects副本，只更新一种元数据；Delete、底部删除和效果右键删除共用既有历史提交，移除最后一项归一为空。有效选择绑定活动图层ID和存在的kind；图层/蒙版/画布选择切换清除高亮，选中效果优先于像素取消选区。 |
| LayerEffectRow.mouseDown/mouseDragged、Coordinator.validateDrop/acceptDrop、canCopyEffect/copyEffect | macOS Option映射Windows Alt；超过3逻辑像素阈值并仍按Alt才开始，开始后保留copy语义。单项拖动快照式标签、加号、目标蓝框、无效光标、边缘自动滚动；仅不同的有图像资源的普通/形状层可作目标，组/调整层/空资源拒绝。复制包括禁用参数，只替换同kind，保留目标其他效果、像素、蒙版、剪贴关系；目标选中该效果。 |
| 原NSTableView的52+24×效果数行高 | Windows LISTBOX单项原生高度最多255物理像素，不能把六项合成一个高行。Windows保留现有60逻辑像素图层主体，增加24逻辑像素的独立短子行；逻辑layerEntries仍只含图层，所有原生索引在绘制/选择/图层拖动/蒙版拖动处转换。150%、200%、300%、400%行高通过隐藏原生控件读回测试。不是完整多显示器DPI手动验收。 |
| 原生选中/拖动生命周期 | Esc、焦点/捕获丢失、WM_CANCELMODE、文档ID或修订变化均取消复制；Alt单击无拖动仅选中。点击效果行不启动整层重排，已有整层/蒙版拖动经过效果子行仍结束原事务；防止鼠标卡住或误复制。独立子行无需新增工程字段。 |

效果编辑继续本项目既定的草稿预览、确定一次提交、取消不留新效果；作者内部逐步历史实现没有照搬。复制相同设置不创建空历史，仍选择目标项。复制前验证效果扩展预算，失败不改变当前文档。

保留171个自定义快捷键动作，Delete沿用既有可改键删除命令的上下文分派；未新增虚构PS默认键。保存格式仍15，当前高亮与拖动状态不持久化。用户原ICO保持字节一致。

本轮补的是列表交互，不是Metal或效果瓦片渲染移植；图层像素/蒙版绘画使效果完整表面失效的边界仍在。既有Windows高斯/系统采样替代不宣称Mac逐像素一致，工程未验证Mac双向互通。文字、PSD/RAW仍未实现。人工验收见TESTING的CL，最终证据见VALIDATION-0.63.0.md。
