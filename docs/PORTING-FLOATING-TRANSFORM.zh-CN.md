# 选区像素自由变换（0.64.0）

固定上游Compositor 1.4.6，提交fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Wonder Assembly LLC。upstream只读，翻译保存在src，原ICO不变。

## 对应源码

- Document/FloatingSelection.swift：canTransformSelection、beginSelectionTransform、floatingSelectionTransform、mergeFloatingTransform、cancelFloatingTransform、FloatingMerge.merge → floating_transform.h及transform_handles_ui.h。
- Document/SelectionClipboard.swift的renderSelectedPixels → 既有layerViaSelectionCopy，提取文档坐标的原始颜色及选区/羽化覆盖，不把图层不透明度或蒙版烘焙两次。
- Document/SelectionEdits.swift的clearSelectedPixels → 从不可变原图按选区覆盖切孔，可逐行取消；源资产保持供Esc和历史恢复。
- Document/LayerTransform.swift、Rendering/TransformOverlay.swift及Document/EditorSession.swift → 复用LayerHandleEdit八点/旋转/比例/Alt中心/数字输入/采样/翻转/键盘控制；Alt拖主体先提交，再复制源图层，与作者beginDuplicateTransform顺序相同。

## 算法与事务

选择图像单层并按Ctrl+T后，保留完整原文档和UI选择状态，在原层上方插入临时浮动像素层。所有草稿从同一不可变原始快照计算，不重复切孔或累计重采样。光标手柄与虚线使用后台完成帧的同一变换；虚线几何先仿射映射再描边，保持线宽与虚线节距，不随非等比例缩放拉粗。

FloatingMerge把浮动像素通过文档坐标映回原源网格；仿照CGRect连续applying，在每次映射取得轴向包围盒，向外取整并与原网格求并集。完整分辨率提交保持原源层旋转、翻转与采样。普通网格蒙版同范围增长，外边补255白；独立放置蒙版资产和位置不变。图层ID、名称、父组、可见、不透明度、混合和剪贴引用保留。图层效果也保留：作者该处ImageLayer重建没有传effects，Windows为避免默默丢失已支持元数据而显式保留。可编辑形状在真正修改像素后按既有栅格编辑规则转普通像素；取消和无变化直接返回原形状资产。

选区按原浮动放置的逆矩阵接草稿矩阵映射：整数平移走精确偏移，其他仿射逆采样4×4几何子像素，保留原羽化半径并重建软覆盖。Enter/应用、工具切换、图层切换或保存合回源层，一次历史。Esc、草稿Undo、捕获丢失或失败恢复原资产，不提交半成品；未改变放置直接恢复，避免羽化边缘切合引入接缝。列表点击先记录原目标ID，再移除临时层，避免行号变化误选。

## Windows替代与边界

CoreGraphics路径和位图上下文由预乘BGRA CPU逆采样、稀疏4×4位块、Direct2D轮廓替代，未验证Mac逐像素一致。后台预览的源栅格最长边上限1536；合并后复用顶层普通混合目标的不变背景，其他层栈走完整合成。确认及输出保持全分辨率；大图草稿和确认的细节分辨率可不同，但放置相同。64M源像素、32M单表面、16384边长和256层限制在分配前校验；变换选区另有稀疏块/几何预算，超限回原文档并报错。

不创建处理弹窗；准备、合并和软选区重建共用状态栏任务与Esc取消。171项自定义动作与Windows工程格式15保持，浮动层只存在于会话中；保存前合并，不增加临时层字段。蒙版、多图层和组的Ctrl+T沿用其既有整体变换。Ctrl拖角的任意扭曲/透视、对象/主体选择仍未接入。

自动化检查以独立位置/颜色预期、逆变换与源元数据、取消和一次历史为依据，并非只测试实现调用返回。人工验收见TESTING CN节；最终构建、窗口及封包证据见VALIDATION-0.64.0.md。
