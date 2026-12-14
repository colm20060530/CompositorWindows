# 剪贴蒙版源码移植记录（0.7.0）

基线为本地 upstream 的 Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`。模块依据源码行为逐项翻译为 C++；没有运行 Mac 版逐像素对照，不能称为完全相同。

## 对应来源

| 原作者源码 | Windows 对应 |
| --- | --- |
| Document/LiveLayerMask.swift：依赖图校验、切换/释放、插入采用关系、删除来源与烘焙 | src/clipping_model.h、layer_groups.cpp、clipping_render.h、app.cpp |
| Rendering/LiveMaskRenderer.swift：递归透明度依赖及连续共享底层合成 | src/clipping_render.h |
| Rendering/BrushPixels.c：解除预乘、恢复底层 alpha 的整数公式 | src/clipping_render.h |
| UI/NativeLayerList.swift：Alt 点击图层底部条带、剪贴标记 | src/app.cpp、editor_ui.h |
| IO/ProjectStore.swift：maskSourceID 与版本字段 | src/io.cpp |
| CompositorTests/LiveMaskTests.swift、GroupTests.swift：图关系与合成测试意图 | tests/clipping_tests.h |

原项目与相关第三方许可随源码/便携包保留。Apple 绘图上下文由本项目 CPU 像素采样与既有混合函数替代；Win32 负责窗口、菜单、快捷键和删除选择对话框。

## 实现规则

- 上层引用下层 UUID；来源的像素 alpha、普通蒙版、透明度和递归依赖共同决定遮盖。来源隐藏后仍可供应遮盖；颜色不决定形状。
- 连续同级上层共享底层时先在底层范围内合成，再恢复底层 alpha，避免半透明边缘被反复乘暗。外层使用底层的混合模式；组蒙版按既有穿透规则应用。
- 创建使用下方同级普通层，已有剪贴组中继承共同来源；释放下方剪贴成员会一起释放其上方连续成员。移动/编组会处理已不连续的关系，复制组时重映射组内 UUID。
- 删除来源的保留选项只把依赖遮盖写入目标像素，保留目标自身蒙版、透明度和变换。来源自身颜色被删除；并不保证删除可见底层后整张合成图不变。所有目标从删除前同一份文档计算，可一步撤销。
- 工程保存 maskSourceID，至少版本 5（现有组/蒙版字段可能需要版本 8）。无效 UUID、自引用、循环、缺失来源及组引用明确拒绝；导入合法非连续依赖不擅自清除。
- 原图采样缓存保持完整分辨率，最多约 32 MiB；依赖覆盖和蒙版每帧重新计算。缓存与无缓存序列像素校验一致。

## 尚未覆盖

组不能直接作为剪贴来源/目标；没有任意来源选择器、鼠标拖拽排序、多选或合并。Alt 条带暂未增加专用光标。没有引入 PSD、调整图层或进阶选区。缩放插值与 Apple 系统混合滤镜的 Mac 像素一致性仍未验证。
