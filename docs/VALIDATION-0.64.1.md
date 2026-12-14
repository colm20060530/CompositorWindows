# 0.64.1 选区拖动性能和旋转光标验证

MSVC2019 x64最终构建无警告，核心3124项、中文原生窗口3245项、英文原生窗口3245项通过。两种语言重启恢复检查均通过，原始记录见build-0.64.1.txt、validation-0.64.1.txt和integrity-0.64.1.txt。

## 性能证据

同一进程、2048×1536渐变图片、400×300选区、50%画布，三种手势各8个计时帧，预热不计入：

```
BENCHMARK 2048x1536 / 400x300 selection / move: previous 175.447 ms/frame; optimized 4.22849 ms/frame
BENCHMARK 2048x1536 / 400x300 selection / resize: previous 179.631 ms/frame; optimized 4.92166 ms/frame
BENCHMARK 2048x1536 / 400x300 selection / rotate: previous 178.98 ms/frame; optimized 4.85065 ms/frame
```

实际原生窗口以四次连续输入到完成显示帧为一组，手势0移动、1缩放、2旋转；下面先中文再英文：

```
BENCHMARK native 2048x1536 live gesture 0: 9.36838 ms/input+display
BENCHMARK native 2048x1536 live gesture 1: 9.0838 ms/input+display
BENCHMARK native 2048x1536 live gesture 2: 8.12955 ms/input+display
BENCHMARK native 2048x1536 live gesture 0: 11.0062 ms/input+display
BENCHMARK native 2048x1536 live gesture 1: 9.05007 ms/input+display
BENCHMARK native 2048x1536 live gesture 2: 7.6797 ms/input+display
```

计时是这台电脑和指定输入的结果，不是任意工程帧率保证。光标、文本控件更新、渲染交付包含在原生窗口计时中；核心计算对比不含显示器扫描和物理鼠标采样。复杂层栈、效果、巨大选区或持续网格扩展仍可能较慢。

## 正确性与交互

- 1:1预览网格逐像素对照原完整合并，覆盖任意角度、翻转、三档采样、非整数尺寸、羽化、蒙版及原图层旋转/翻转；局部重绘逐像素对照完整合成，覆盖新旧位置、滤波边缘及跨边界重绘。
- 断言同一交互只建立一次切孔/蒙版缩小缓存，小选区仅重采样自身覆盖，固定2倍网格不会使不变区域抖动；发布帧不可写共享，返回原位后重新完整绘制。
- 原生窗口验证连续移动/角点缩放/旋转、捕获期间图像/虚线/手柄同帧、松手所选精度细化，细化后Enter像素一致；大图多次手势仍可Esc一次恢复原像素、选区和历史。既有确认/取消、Undo/Redo、保存重开和工具/图层切换完整回归。
- 原生旋转柄悬停及捕获的GetCursor均为自建弧形箭头；DPI1和DPI2分别缓存、热点居中，读取实际alpha位图作视觉检查。test-results/zh-CN-rotation-cursor.png和en-rotation-cursor.png为光标资源截图，其他窗口截图与双语回归日志一并保留。
- 所有旧功能、处理状态栏与不弹处理框保护回归通过。171项快捷键、格式15及原ICO不变；EXE固定版本与图标负载核对，固定上游/vendor与0.64.0源包300文件逐字节一致。

Windows替代算法及完整边界见PORTING-FLOATING-PERFORMANCE.zh-CN.md，人工验收先测TESTING CO节。未增加Ctrl拖角透视/扭曲，未建立Mac逐像素或双向工程互通证据。
