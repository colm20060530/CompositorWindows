# 0.94.0 验证与来源

本轮核心专项 23 项通过；中英文窗口专项各 120 项通过，覆盖真实照片识别、预览开关、取消、蒙版和原始像素保留、撤销重做及工程保存重开。512×512 示例在测试电脑上首次约 260 ms、后续约 160 ms，不代表所有设备和图片的速度。

原版 Document/SubjectRemoval.swift 调用 Apple Vision；Windows 使用 U2NetP 模型和 ONNX Runtime CPU 推理，是平台替代而非原模型。当前实现基础模式；高级边缘参数和点击单个对象尚未完成，未经 Mac 效果对照。示例照片来源 scikit-image astronaut，NASA 照片，公开领域：https://raw.githubusercontent.com/scikit-image/scikit-image/v0.19.3/skimage/data/_fetchers.py 。模型源：https://github.com/xuebinqin/U-2-Net ，权重来自 https://github.com/danielgatis/rembg ，许可文件随包附带。

完整核心回归在隔离剪贴板测试站处受沙箱限制而停止；申请执行该测试的自动审批因额度限制失败。完整窗口回归及独立无运行库 Windows 机器尚未验证。