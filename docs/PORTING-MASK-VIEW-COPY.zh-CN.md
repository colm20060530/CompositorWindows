# 0.25.0 蒙版查看与通过选区复制图层移植记录

固定基线：Compositor 1.4.6，提交 fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Wonder Assembly LLC。

## 源码对应

- `Document/LayerMask.swift` 的 `toggleMaskAlone`、`Document/EditorSession.swift` 的 `viewsMaskAlone` / `maskAloneLayer`：独立查看状态与蒙版编辑目标，Alt 切换后仍编辑蒙版，改为图像目标或删除蒙版退出查看。
- `Rendering/EditorCanvas.swift` 的 `drawMaskAlone`：整画布不透明灰度、蒙版边缘黑白背景、跟随蒙版变换及正在进行的画笔预览；不受图层显隐、透明度、混合及蒙版禁用影响。
- `UI/NativeLayerList.swift` 的 `toggleMaskAlone` / `dragMaskCopy`、`UI/LayerMaskMenu.swift` 的 `MaskAloneBadgeView`：Alt 点击缩略图切换，画布底部有返回按钮。Windows 使用真正的画布子窗口按钮，并把命令和绘制消息交给主窗口处理；原 Option 对应 Alt。Ctrl 缩略图选择优先保留；Shift 单击启停蒙版。
- `Document/SelectionClipboard.swift` 的 `renderSelectedPixels`、`layerViaCopy`、`addPixelLayer`：有选区 Ctrl+J 复制原始像素，裁到画布和真实选区边界，在当前层上方/同一父组建立普通像素层，并同一步取消选区。无选区仍调用现有整层复制。新名字选用当前未占用的 Layer 编号。
- 对应测试意图来自 `CompositorTests/MaskAloneTests.swift` 与 `SelectionClipboardTests.swift` 的 `layerViaCopyCopiesTheSelectionOrDuplicatesTheLayer`。没有调用 Mac 测试环境，因此不声称 Mac 逐像素对照通过。

## Windows 实现与界限

`core.cpp` 的 `maskPreview` / `maskPreviewRegion` 重用现有 Gray8 变换采样器。查看在后台生成，绘画中按受影响区域直接刷新；边缘底色改变时刷新整画布。正常合成和 PNG 导出继续使用文档本身，查看状态不写入工程或撤销历史；真实蒙版绘画仍进入历史。

`selection_copy_ops.h` 翻译原版选区位置、新层、命名和保留源规则。CGContext 绘制替换为既有 Windows 双线性/最近邻采样，选区用 4×4 子像素覆盖乘到预乘 BGRA 四通道。布尔减去保守包围盒先按实际覆盖收紧；有效空选区、画布外选择和无源图片保持无操作。新图层不继承或烘焙源蒙版、透明度、混合、显隐或剪贴关系；复制蒙版时产生普通不透明灰度像素，再乘选区覆盖。组本身不在此命令中扁平化。

复制通过现有后台任务执行；图层数量、画布和源像素预算在替换实时文档前验证，取消/失败不提交。Ctrl+J 跟随“复制图层”的自定义按键，在有选区时转为选区复制；独立“通过选区复制图层”也可绑定另一按键。原显式复制按钮/复制图层命令仍调用整层复制，独立菜单命令用于选区复制。

新增三个可自定义动作：单独显示图层蒙版、返回图像、通过选区复制图层；命令编号只追加，原稳定配置 ID 和默认键不改，共 100 个动作。

本轮未实现系统剪贴板 Copy/Cut/Paste、合并复制、跨文档复制、选区像素移动/变换、羽化/扩缩、Alt 拖拽将蒙版复制到其他层。原生返回按钮沿用当前 Windows 深色按钮样式，未逐像素复刻 Mac 胶囊外观。采样核、缩小质量、复杂亚像素边缘与 Mac 输出的一致性仍未验证。

羽化/扩缩需要连续软覆盖与圆角路径偏移，必须一起验证选区、画笔、蒙版、填充、反选及重复操作，已提前提示用户建议使用 Astra 处理下一批。
