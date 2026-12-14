# 0.62.1 预览性能修复验证

最终MSVC2019 x64构建无警告，核心2868项通过；中文窗口3083项、英文窗口3083项及各自重启全部通过。原始记录为build-0.62.1.txt、validation-0.62.1.txt与integrity-0.62.1.txt。

- 0.62.0全部核心回归保留；新增形状背景只建立一次、连续扩展/缩小/跳跃恢复旧区域、发布帧不可变、修订失效、上层遮挡/非正常混合回退、组蒙版/透明度、临时效果图不覆盖源图、独立显示尺寸层栈参考和比例拒绝。
- 原生1600×1000窗口检查连续12次U矩形指针更新、12次效果滑块更新、快速角度/模糊变化的最终状态、面板关闭后完整分辨率像素与独立合成相等及一次撤销。检查包含窗口消息/绘制与已有实际鼠标位置测试，不能称为全部物理鼠标操作。
- 同一二进制中的完整重算路径与缓存预览路径比较。下面是固定场景样本，包含预览采样策略差异；不是对原Mac版或所有图片的帧率保证。

```
BENCHMARK 1600x1000 rectangle drag / 16 frames: complete 53.166 ms/frame; cached 4.79595 ms/frame
BENCHMARK 1600x1000 shadow opacity / 16 frames: complete 14.9826 ms/frame; bounded cached 5.25038 ms/frame
BENCHMARK native 1600x1000 U rectangle / 12 pointer updates: 6.75873 ms/update
BENCHMARK native 1600x1000 shadow opacity / 12 updates: 10.4569 ms/update
BENCHMARK native 1600x1000 U rectangle / 12 pointer updates: 6.46033 ms/update
BENCHMARK native 1600x1000 shadow opacity / 12 updates: 9.78605 ms/update
```

交互时按显示尺寸临时输出，确认/保存/导出使用完整原图和参数；平滑/区域平均预览不宣称与Apple逐像素相同。可见上层、复杂目标混合/剪贴以及超过缓存范围时保留完整合成回退。冷启动背景准备、大图及多效果仍有开销。

原图标文件、PE101组全部ICO图像载荷和vendor相对0.62.0原样核对。便携包/源码包逐项CRC及SHA256核对，打包的是本次已验证EXE和诊断程序；未另宣称解压副本再次运行。测试临时脚本与失败候选产物在项目D盘内，交付后清理。人工复测见TESTING的CK节。
