# 对象选择 Windows 移植

## 对照与边界

对照固定上游 `Document/ObjectSelection.swift`、`UI/LassoControls.swift` 和 `Rendering/EditorCanvas.swift`。保留 W 下魔棒 / 对象两种模式、Tab 切换、当前 / 全部图层、新建 / Shift 添加 / Alt 减去、-10～10 像素边缘偏移、抗锯齿、选区拖动、撤销与取消，并按作者命令面板提供独立的魔棒和对象入口。边缘收缩/扩张直接对应原版的 3×3 邻域规则。0.98.0 使用原作者 WandPixels 轮廓跟踪，按 ObjectSelection.swift 的 1.6 像素容差简化和三轮 Chaikin 平滑，保留轮廓方向，并用 Windows 4×4 子像素非零环绕扫描转换保留孔洞和多连通区域。关闭抗锯齿时保持原始二值轮廓。扫描转换替代 CoreGraphics，不能声称与 Mac 逐像素一致。轮廓复杂度超过预算时报告并保留原选区。

0.99.0 对照 ObjectSelection.swift 的 Core Image 保边放大阶段：Windows 以原图亮度引导的双边插值近似替代，处理模型低分辨率概率图，按 0.5 阈值输出二值蒙版；透明区域仍不选入。使用固定 0.15 亮度尺度及四邻域空间权重，不是 Core Image 的等价算法，低对比度、纹理复杂区域可能无改善或产生偏差。运算按行取消、并行处理，非边界像素快速跳过。

原版的 Apple Vision 前景实例识别无法直接在 Windows 使用。Windows 替代为 RTMDet-Ins Tiny COCO 本地实例分割，按点击位置在模型返回的实例中取最高置信度（阈值 0.30）；透明区域与无检测的区域按无对象处理。模型仅识别训练过的类别，可能漏掉其他对象或在遮挡、卡通、复杂背景中错选；这是有限替代而非 Apple Vision 的等价实现。一次输出上限 100 个实例。抗锯齿、边缘偏移和选区组合都在识别结果上执行。

模型来源：`https://huggingface.co/tori29umai/rtmdet-ins-onnx-person-masks`，其说明标注基于 OpenMMLab RTMDet-Ins COCO 检查点并采用 Apache-2.0。所用文件为 `models/tiny/rtmdet-ins_tiny_640x640.onnx`，24032356 字节，SHA-256 `99ee670820c4493aa13e20578b6a8e39781c319846dc41796a77765734beac5c`。仓库内保留 `vendor/object/LICENSE` 和 `vendor/object/NOTICE.md`，发布包携带相应许可和说明。

模型内嵌主程序资源，第一次使用时复制到程序目录 `.compositor-cache/subject-0.94.1`，离线运行；需程序目录可写。识别和选区构造在后台进行，较长任务的提示只出现在状态栏，Esc 取消；不修改原图像，选区应用到像素后的编辑结果随工程保存。
