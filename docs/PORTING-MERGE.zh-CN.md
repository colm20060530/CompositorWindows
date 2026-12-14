# 图层合并移植记录（0.8.0）

基线：Compositor 1.4.6，固定提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT，Copyright (c) 2026 Wonder Assembly LLC。

## 源码对应

| 原版 | Windows |
| --- | --- |
| Document/LayerMerge.swift：mergePlan、mergeLayers | src/layer_merge.h，由 layer_groups.cpp 引入 |
| Document/Filters.swift：PixelFilter.trimmed；Rendering/BrushPixels.c：alpha bounds | 在画布合成结果中扫描非零 alpha，复制包围矩形，保持左上角文档坐标 |
| UI/NativeLayerList.swift 与 CompositorTests/LayerTests.swift 的动态合并菜单 | app.cpp、editor_ui.h：动态标题、禁用状态、图层菜单和右键菜单 |
| Command-E | Ctrl+E；Ctrl+Shift+E 仍为 PNG 导出；文本输入焦点不触发合并 |
| CGContext / drawLiveComposite | Windows 既有 CPU composite，独立子文档中保留范围内组与剪贴关系 |

本轮翻译原版单选向下合并、组子树合并。原版多选分支等待 Windows 多选功能接入，不算已完成。没有加入“合并可见图层”或“拼合图像”。

## 数据与渲染规则

- 普通层找向下同级普通层；下方是组或不存在则禁用。合并组需要至少一个普通后代，包含隐藏层与嵌套组记录，隐藏内容不参与绘制但会被移除。
- 隔离合并范围，去掉指向范围外的 parentID/maskSourceID；保留范围内组透明度、蒙版、剪贴，合成到透明画布。
- 裁去零 alpha 空边；全透明结果保留全画布像素和位置，遵循原版 PixelFilter.trimmed 的空裁切回退。
- 生成新 UUID、Normal/100%/显示的像素层，不保留已经写入像素的普通蒙版或剪贴来源。名称采用下层/组名称，父组采用活动层原父组，按原锚点减去已移除前序记录数插回层栈。
- 留下的图层若引用被移除的任意剪贴来源，改为引用合并结果。其他层 UUID、像素缓冲与顺序保持。成功后一次提交，失败前不修改文档。

合并不是把整张画布截图切回来。隔离范围与穿透渲染会导致外部底图混合、外部剪贴、低透明度父组等情况下的整幅外观变化。这是固定源码的行为边界，不承诺全部组合画面不变。照片与绘画被合并后，橡皮无法区分原照片和笔迹。

## 保存往返修复

合并圆形半透明边缘暴露原有 WIC PBGRA 转换的 1 级误差。本轮保留 WIC 解码/PNG 编码，显式使用对称整数转换：读取 straight BGRA 后 `round(channel * alpha / 255)`，保存时 `round(premultiplied * 255 / alpha)`（alpha=0 写零）。检查所有 32,896 种合法预乘通道/alpha 组合及重复五次 PNG 保存，保证本项目合法 BGRA8 预乘像素精确往返。外部半透明图片的预乘舍入可能与旧版 WIC 相差 1；不声明 ICC 精确色彩管理。

Mac 原程序逐像素对照、多选、合并后的可逆编辑模式仍未验证或未实现。
