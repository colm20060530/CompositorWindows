# 0.86.3 蓝色滑钮绘制跟随修复

最终编译无C/C++警告或错误，核心4564项通过；中英文窗口专项各195项通过。未重跑完整窗口/双语重启全套，历史基线不冒充本版结果。

上一版只检查捕获、逻辑位置与数值同步，没有验证实际蓝色绘制位置。TBM_SETPOS(FALSE)配合自绘仍读取原生缓存的滑钮矩形，可能出现参数已变而滑钮留在旧位置。本版自绘、命中和拖动共享一份从当前值/范围/客户区计算的几何，不再用原生缓存滑钮RECT。抓住已绘制的滑钮时保留偏移且不重算初值，避免按下跳动。

新增16项检查：对四条滑块分别连续发送64个鼠标位置，调用真实WM_PRINTCLIENT绘制到32位DIB，扫描实际RGB(100,165,231)蓝色像素，检查其中心与鼠标偏差不超过1像素，并出现至少60个不同的实际绘制位置。四条均为64个。检查松手后的实际绘制位置，以及按下可见滑钮不改初值、抓取偏移跟随。WM_PAINT与WM_PRINTCLIENT共用相同绘制函数；本检查并非只对几何函数或参数值作比较。

首轮停在既有菜单焦点检查choice=0，失败日志为validation-0.86.3-menu-first-failure.txt；未改菜单断言，重新运行完整相同专项后双语通过。额外人工系统鼠标录屏未作通过声明。

实测记录（更新耗时不等于全画布处理耗时）：
zh-CN: BRUSH_THUMB id=360 painted_distinct=64 max_error_px=1
zh-CN: BRUSH_DRAG id=360 distinct=64 worst_update_ms=0.064
zh-CN: BRUSH_THUMB id=361 painted_distinct=64 max_error_px=1
zh-CN: BRUSH_DRAG id=361 distinct=64 worst_update_ms=0.1748
zh-CN: BRUSH_THUMB id=362 painted_distinct=64 max_error_px=1
zh-CN: BRUSH_DRAG id=362 distinct=64 worst_update_ms=0.1186
zh-CN: BRUSH_THUMB id=363 painted_distinct=64 max_error_px=1
zh-CN: BRUSH_DRAG id=363 distinct=64 worst_update_ms=0.2112
en: BRUSH_THUMB id=360 painted_distinct=64 max_error_px=1
en: BRUSH_DRAG id=360 distinct=64 worst_update_ms=0.3752
en: BRUSH_THUMB id=361 painted_distinct=64 max_error_px=1
en: BRUSH_DRAG id=361 distinct=64 worst_update_ms=0.2556
en: BRUSH_THUMB id=362 painted_distinct=64 max_error_px=1
en: BRUSH_DRAG id=362 distinct=64 worst_update_ms=0.3295
en: BRUSH_THUMB id=363 painted_distinct=64 max_error_px=1
en: BRUSH_DRAG id=363 distinct=64 worst_update_ms=0.2618
