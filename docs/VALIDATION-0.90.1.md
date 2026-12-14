# 0.90.1 验证记录

MSVC C++17 /MT构建无C/C++编译警告。核心4938项覆盖12种作者已知但未解析的PSD调整、PSD/PSB两种长度、有效及孤立剪贴、多项损失、严格接口拒绝、矛盾标记拒绝、源文件不变及工程保存重开。

中英文各415项原生导入专项覆盖转换报告文字、默认取消、实际取消及继续导入、图层与剪贴状态、PSB组导入及撤销重做和精确保存重开。完整中文窗口回归见下方记录，包含原有图层、选区、滤镜、蒙版、工程及鼠标交互。实际检查中英文报告截图。

```
import-zh-CN: PSD_VECTOR effects_mask_held_resize n=8 median_ms=16 max_ms=32
import-zh-CN: TOTAL 415 UI checks passed; language=zh-CN
import-en: PSD_VECTOR effects_mask_held_resize n=8 median_ms=16 max_ms=16
import-en: TOTAL 415 UI checks passed; language=en
test-zh-CN: PSD_VECTOR effects_mask_held_resize n=8 median_ms=16 max_ms=16
test-zh-CN: TOTAL 4965 UI checks passed; language=zh-CN
```

本轮没有修改拖动渲染算法；回归中的PSD形状叠加蒙版、描边、投影，按住鼠标8次缩放，逐次检查最新蓝框和预览。计时含消息调度和同步窗口重画，不是硬件显示延迟保证。本版没有重跑完整英文、全DPI和重启检查。

此次实现明确的有损转换，并未解析12类调整参数；转换确认可以取消。没有真实Photoshop大样本、Mac逐像素对照，不声称完整兼容。来源与边界见PORTING-PSD-FALLBACKS.zh-CN.md。

最终程序SHA256：d006b666eafd2a3013f2ca0aaabf86f6a002817d00e4dd77b905e49c12f5bdf2
