# 0.51.0 蒙版面板操作移植

固定基线：Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3。原作者 Wonder Assembly LLC，MIT。

## 源码对应

| 原版源码 | Windows 实现 |
| --- | --- |
| Document/LayerMask.swift canCopyMask / copyMask | src/mask_transfer.h，源/目标不同、源有蒙版、目标为普通层；共享不可变 Gray8 资产，复制启用/链接状态及源蒙版的文档放置，不把它缩放到目标图层；已有蒙版直接替换 |
| UI/NativeLayerList.swift LayerThumbnailButton.dragMaskCopy | src/mask_drag_ui.h，Alt 按下不立即切换黑白查看，移动超过 3 个逻辑像素进入复制；松手未拖动才执行 Alt 单击查看；有效目标整行描边及加号，禁止目标鼠标提示；窗口捕获、自动滚动和 Esc/失焦/捕获丢失取消由 Win32 替代 AppKit 拖放 |
| NativeLayerList.Coordinator validateDrop / acceptDrop | 拖放到鼠标所在图层整行，不使用普通图层排序的插入线，不移动/复制整层；可从普通层或文件夹蒙版复制到普通层，禁止文件夹接收、自身及列表外放置 |
| UI/LayerMaskMenu.swift；LayerMask.swift addMask | 图层面板底部“添加图层蒙版”图标按钮及图层菜单：无选区全白，Alt 全黑；有选区显示选区，Alt 隐藏选区；复用既有软选区转换，并在同一步历史中消耗选区 |
| UI/NativeLayerList.swift linkButton / toggleMaskLink | 普通图层的图像与蒙版缩略图之间提供可点击链接间隙，链接时画链条，未链接为空白；复用已有链接/独立变换逻辑，一次撤销；文件夹不显示链接控件 |

## 数据及交互边界

复制不改源图、源蒙版和层级；目标原图片/形状元数据保持。新蒙版选中为编辑目标；来源的禁用状态也照样复制，禁用蒙版不会突然启用。后续画笔通过现有写时分离复制灰度数据，源层和历史快照不随目标绘画改变。撤销替换会恢复目标原蒙版，而非仅删除新蒙版。

复制后的 maskPlacement 是源蒙版当前文档放置，包含旋转和翻转。接收层尺寸、位置不同也保持孔洞的位置。链接状态从源继承；链接时后续移动接收层会带动蒙版，未链接时留在原位。保存复用已有 Gray8 PNG、maskPlacement、maskLinked、maskEnabled 字段，不引入新工程格式。无 Mac 实机像素或完整工程互通验证声明。

Alt 单击与拖动使用同一条捕获事务：小幅鼠标抖动仍算单击；一旦超过阈值，即使拖回自身，也只取消复制，不再误切黑白查看。按下 Alt 时的意图在整次拖动保持，途中松开 Alt 不会变成图层排序。复制反馈仅重画列表缓冲区；画布不跟随悬停反复合成。

底部按钮在已有蒙版、多选、无图层时禁用；文件夹可通过按钮新建蒙版，但按源规则不能作为复制接收目标。原“显示全部/隐藏全部”菜单不消耗选区，保留其显式全范围含义；新增按钮使用作者 addMask 的根据选区自动选择行为。新增 mask-add 动作可自定义快捷键，默认不抢占其他绑定；现有自定义设置保持。

尚未补齐蒙版全画布动态扩展、组蒙版独立变换/扭曲等其他差距；已有局部模糊工具可编辑蒙版，不将本批写成完整蒙版模块完成。验证和人工步骤分别见 VALIDATION-0.51.0.md、TESTING.zh-CN.md 的 BW 节。
