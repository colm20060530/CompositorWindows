# 移除背景与选区

对照固定上游 `Document/Filters.swift` 的 `commitBackgroundMask` 和 `Document/SubjectRemoval.swift`：先合并已有蒙版与主体蒙版，再按选区覆盖度将结果与原蒙版混合；没有已有蒙版时使用全白基底。无选区时仍处理整个图层。选区映射到图层源像素，含旋转、翻转和羽化；独立放置的已有蒙版按 Windows 既有规则采样到图层网格。

识别仍使用离线 U2NetP 模型替代 Apple Vision；高级细化采用已有 CPU 引导滤波与高斯近似，不能声称与 Mac 逐像素一致。处理结果不修改源图，确定后为可编辑蒙版及一步历史；取消不提交。
