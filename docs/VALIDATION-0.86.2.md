# 0.86.2 滑块连续拖动修复

最终编译无C/C++警告或错误，核心4564项通过；中英文交互桌面画笔专项各179项通过。本批未重跑完整窗口/双语重启全套；历史完整中文基线见0.86.0，不冒充本版重跑。

0.86.1只测试程序设置位置及HSCROLL通知，未覆盖原生轨道按下后的连续鼠标路径。本次在控件子类里处理按下、捕获、移动、松手、取消与失焦；点轨道直接定位并拖动，不走原生分页步进。百分比内部滑动范围提高到10000档，保留整数显示与1%键盘步长，原画笔算法和工程格式不改动。

新增25项窗口检查：四条滑块分别从滑钮以外的轨道按下，保持捕获连续逐像素移动64次、不中断反向、越出左边界、松手释放、Esc恢复起点；每条必须出现至少60个不同位置且模型同步。四条均达到64个不同位置。保留上一版数值双向同步、方向键、双语/DPI布局与原有右键圆圈/指针回归。

逐次更新包含滑钮立即绘制，以下为同机耗时，不能当作全画布绘画或所有机器性能承诺：
zh-CN: BRUSH_SLIDER 100_live_updates_ms=14.6396
zh-CN: BRUSH_DRAG id=360 distinct=64 worst_update_ms=0.1002
zh-CN: BRUSH_DRAG id=361 distinct=64 worst_update_ms=0.139
zh-CN: BRUSH_DRAG id=362 distinct=64 worst_update_ms=0.0617
zh-CN: BRUSH_DRAG id=363 distinct=64 worst_update_ms=0.0602
en: BRUSH_SLIDER 100_live_updates_ms=13.7052
en: BRUSH_DRAG id=360 distinct=64 worst_update_ms=0.1135
en: BRUSH_DRAG id=361 distinct=64 worst_update_ms=0.0618
en: BRUSH_DRAG id=362 distinct=64 worst_update_ms=0.1416
en: BRUSH_DRAG id=363 distinct=64 worst_update_ms=0.1203

证据：build-0.86.2.txt、validation-0.86.2-brush-zh-CN.txt、validation-0.86.2-brush-en.txt。
