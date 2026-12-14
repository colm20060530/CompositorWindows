# 0.46.0 辉光与 JPEG 导出

固定 Compositor 1.4.6，提交 fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3；MIT / Copyright 2026 Wonder Assembly LLC。基线为 Document/Filters.swift、UI/FilterSheet.swift、IO/ImageExporter.swift、UI/JPEGExportSheet.swift，测试意图来自 FinishingFilterTests.swift、JPEGExportTests.swift。现有原C内核未修改。

## 辉光 / 发光

滤镜菜单新增 Bloom / Glow，默认数量40、半径24，范围分别0～100和1～150像素；数量线性、半径对数，沿用作者 intensity=amount/50、模糊半径按预览比例缩放。复用已实现的补透明边、成对图像/几何预览、羽化选择、确认裁剪、蒙版世界位置和普通层像素事务。

原作者调用Apple CIBloom，没有公开C像素核心可直接编译。Windows的spatialblur::bloom明确是替代：在8位编码预乘域对四通道做已有CPU Gaussian，按amount/50加光；光晕Alpha包络使用blurRGB最大值×强度，alpha=originalAlpha+envelope×(1−originalAlpha/255)，各颜色相加后不超过新Alpha。这样亮色能向透明处扩散，黑色不凭空发光，原不透明区域保持Alpha255。它不是对CoreImage未公开内部阈值、颜色空间或混合公式的逐像素翻译。

补边ceil(3×半径+2)，预览先补边再最长2048缩小，确认全分辨率并裁空Alpha外沿，保持图层在文档的位置。数量0恒等，回忆事务时可恢复调整前资产和放置。蒙版/组/多选限制与普通空间滤镜相同；没有新增非破坏调整层。

## JPEG编码、背景和写入

文件菜单新增“导出JPEG…”，PNG原入口和Ctrl+Shift+E保持。后台先用生产composite对不可变文档快照渲染；全部可见图层、蒙版、混合与透明度以本版合成器已支持的结果导出。预乘像素按 c=oldPremultiplied+matte×(1−alpha) 在原8位编码域合到不透明背景；默认白色，选色复用现有20常用色位窗口。

ImageIO/CoreGraphics编码换成Windows内置WIC JPEG，质量0～1对应ImageQuality/VT_R4，默认0.85，保留文档像素尺寸和DPI。编码接口依据[Microsoft JPEG文档](https://learn.microsoft.com/en-us/windows/win32/wic/jpeg-format-overview)及[编码流程](https://learn.microsoft.com/en-us/windows/win32/wic/-wic-creating-encoder)。使用编码器默认色度抽样（通常4:2:0），未额外嵌入自定义ICC，也未新增ICC/HDR/16位颜色管理；输入为当前编辑器8位BGRA工作结果，不声称与Mac ImageIO同质量百分比逐字节相等。100质量仍是有损JPEG；透明区域通过所选底色合成，需保留透明度时用PNG。

编码后的实际字节再解码作为预览；导出使用完全同一份字节，大小显示为精确字节数，不是估算原图占用。编码在COM初始化后的后台线程运行；设置变更按作者200ms去抖，并串行合并待处理请求。保留上个预览等待新帧，但只允许当前参数对应的成功结果导出；旧任务结果不覆盖新参数。取消在准备/像素循环和编解码阶段之间检查，WIC内部一次编解码不保证可中途打断。

确认预览后记住质量（包括随后取消路径选择的情况，与作者确认预览即记忆一致），背景每次默认白色。质量存于现有语言配置旁的`.jpeg-quality`，坏值/缺失使用85，有限越界值读取时按源逻辑钳位；取消预览不写草稿。设置目录不可写时仍允许导出，但不保证重启记忆。

目标文件选择有覆盖确认，字节写入目标同目录的唯一`.saving-UUID`，写完关闭后MoveFileEx替换；失败只删本次临时文件，保留原目标。未新增系统文件协调/外部工程同步或跨文档工作流。

## 预览查看与边界

翻译作者Fit、100%、25/50/100/200/400/800%缩放阶梯和保留视图中心规则；100%为一个JPEG像素对应一个物理屏幕像素。拖动、滚轮平移，Shift滚轮横向，Ctrl滚轮缩放，双击Fit/100%切换；现有可改键的适应/100%/缩放动作也在导出面板内生效。放大用最近邻查看真实压缩细节，缩小时用GDI高质量缩放；Apple ScrollView替换为有边界的自绘视口。

作者解码预览最长8192，Windows当前解码完整导出图（仍受16384边长、3200万像素上限）；超大图会用更多内存。没有额外输出缩放选项；需改变导出尺寸先使用已有图像大小。面板打开/取消/确认均不修改工程像素、revision、保存标记或撤销历史，JPEG不能代替保存分层.comp。

两个动作可自定义快捷键，无新增默认绑定，共137项。真实文件选择/覆盖提示仍需人工检查；自动窗口测试用相同生产写入函数和可控目标路径验证字节一致。尚未验证Mac像素一致、全部DPI/多屏及最大图片长期性能。
