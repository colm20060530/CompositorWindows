# 0.89.0 PSD可编辑文字验证

最终MSVC x64编译无C/C++警告或错误，核心4788项通过。中英文导入窗口各354项通过；完整中文窗口结果见下方原始计数。完整英文全套、独立DPI布局全套、双语进程重启全套本轮未重跑，不引用历史通过数作为本版结果。

新增核心72项：PSD/PSB、Unicode/换行与emoji、PostScript字体名、生产DirectWrite像素、锚点/旋转/翻转/段落、字距/行距与DPI不重乘、原蒙版坐标、全部损失报告、缓存转换、取消/像素预算、递归深度、常见辅助描述符类型、重复键、EngineData转义/注释/损坏、非法Unicode和所有TySh截断前缀。项目实际保存重开后比较文字样式、完整像素，再次编辑并撤销重做。

原生窗口新增31项：生产Open/Import入口、实际RichEdit中文输入、持续按住字号拖动的每帧预览、最新值合并、取消/确认/全分辨率、一次撤销重做、真实.comp保存重开及合成像素、PSB整组撤销、报告逐项中英文说明和取消事务。原有完整中文文字工具回归同时覆盖带蒙版、描边、投影的组合场景。正常支持文件不弹报告，读取只在状态栏显示。

检查了中英文实际画布及报告截图：标题/中英段落/旋转文字显示，报告正文滚动与底部按钮排列正常。PrintWindow截图中的经典标题栏颜色不用于判断真实DWM外观。verify.ps1通过PowerShell语法解析。

## 本机观测

```
validation-0.89.0-import-zh-CN: PSD_TEXT open_to_visible_ms=32
validation-0.89.0-import-zh-CN: PSD_TEXT held_size_preview n=8 median_ms=31 max_ms=31
validation-0.89.0-import-zh-CN: TOTAL 354 UI checks passed; language=zh-CN
validation-0.89.0-import-en: PSD_TEXT open_to_visible_ms=46
validation-0.89.0-import-en: PSD_TEXT held_size_preview n=8 median_ms=31 max_ms=32
validation-0.89.0-import-en: TOTAL 354 UI checks passed; language=en
validation-0.89.0-test-zh-CN: PSD_TEXT open_to_visible_ms=63
validation-0.89.0-test-zh-CN: PSD_TEXT held_size_preview n=8 median_ms=31 max_ms=47
validation-0.89.0-test-zh-CN: TEXT_LATENCY size held n=12 median_ms=31 max_ms=47
validation-0.89.0-test-zh-CN: TEXT_LATENCY combined effects held n=8 median_ms=47 max_ms=47
validation-0.89.0-test-zh-CN: TOTAL 4882 UI checks passed; language=zh-CN
```

字号检查在鼠标仍按住时逐次等待生产预览并强制窗口绘制；计时包含测试调度，不是硬件扫描输出或所有PSD文件性能保证。文字编辑使用既有最新请求合并和原尺寸字形绘制，不通过降低图像分辨率制造流畅感。

首轮中文专项停于新测试将14×0.1与字面1.4作精确相等比较。修正为最新完整样式相等，并对小数使用1e-12误差；没有弱化最新请求身份检查。初始记录保存在validation-0.89.0-import-zh-CN-initial.txt。最终重新编译后双语专项通过。

## 限制

固定原作者1.4.6的TySh模块范围；混合样式只保留首种并报告，竖排/剪切/不等比等显式转缓存像素。损坏描述符整份拒绝，比原版宽松缓存回退更保守。DirectWrite替代CoreText，暂无真实Mac/Photoshop同字体逐像素对照。例子为独立构造PSD/PSB夹具，不是外部Adobe兼容认证。来源见PORTING-PSD-TEXT.zh-CN.md。

最终程序SHA256：423cf2851ace439fc35aa4e3d5ed9a8e1a0aa365fcf15bd68a301169dd5b532d
