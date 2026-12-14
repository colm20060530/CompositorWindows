# 导入尺寸：来源、Windows增强与数据边界

基线：Compositor 1.4.6，固定提交 fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3。参考 `upstream/Compositor/Document/EditorSession.swift` 的 ImageLayer(asset:)、importImages、drainImports、insert(asset:centeredAt:)。

作者普通位图导入使用原图宽高，居中放入现有文档；文档不存在时，以图片宽高建立文档。它不会因现有文档的普通图片导入自动改变画布。SVG有独立适配路径，不能用来概括PNG/JPEG；本轮也不新增SVG支持。

Windows保留“打开图片”建立同尺寸独立文档的现有行为。在“导入图层”中增加Win32原生 IFileOpenDialog / IFileDialogCustomize 尺寸选择。用户确认的默认增强是等比缩小过大图片：scale=min(1, canvasWidth/imageWidth, canvasHeight/imageHeight)。保留双精度放置尺寸及居中位置，不提前取整造成比例误差；小图不放大。“原尺寸”保持原来的Windows居中行为。两种模式均保留全部解码像素及画布尺寸，通过既有 insertLayer/commit 插入当前组或同级，并一次撤销。

`src/import_size.h` 仅计算Placement并创建共享原图的图层；不重采样、不裁切源数据。`src/import_ui.h` 提供文件选择和双语说明，模式在图片成功解码、验证并提交之后才写入。取消和失败不修改偏好。`src/io.cpp` 以原子写入保存 `.import-size` 配置，缺失或无效时默认fit，写入失败仅状态栏提醒；该偏好属于程序而非工程。WM_DROPFILES对现有文档导入使用相同模式。工程格式15、174个快捷键动作和用户ICO不变。

验证覆盖比例、长/竖图、仅一边超出、极窄图、小图/等大图、分数尺寸、原尺寸画布外像素、组插入、撤销重做、保存/覆盖/重开逐像素结果，以及真实文件窗口的可见控件/组合框通知、取消、Unicode路径、拖放及独立进程偏好恢复。没有Mac实机逐像素对照；这项新增默认行为明确不记作与作者完全一致。
