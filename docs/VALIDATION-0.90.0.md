# 0.90.0 验证记录

最终二进制由安装的MSVC、C++17、/MT编译，build.ps1 -Test通过，未出现C/C++编译警告。新增PSD/PSB矢量形状和明确确认的路径转换；范围与源码对应见PORTING-PSD-VECTOR.zh-CN.md。

## 已执行

- 核心：4874项。包含作者真实形状描述符、两种文件格式、闭合曲线、填充/描边、菱形不误识别、空心路径、像素蒙版坐标、派生蒙版不重复应用、所有新块截断前缀、预算与单位拒绝、源文件不变及工程精确往返。
- 最终英文导入专项：401项，真实文件选择器、转换报告接受/取消、分组导入、编辑、撤销及保存重开。
- 最终完整中文窗口回归：见下方实际计数；覆盖之前的文字、菜单、绘画、选区、图层/蒙版/效果及保存工作流。
- 初轮中文导入专项401项通过；之后补上缺失RGB填充拒绝、空心路径和非像素单位核心检查，再编译并执行上述最终英文及完整中文验证。没有把初轮结果当作最终二进制的中文专项结果。
- 目测检查最终中英文形状画布与转换报告截图，确认完整形状、坐标、缩略图与报告文字。无新进度弹窗；真正的数据损失确认仍显示转换报告。

没有重跑独立完整英文、全量DPI布局及进程重启套件。真实Mac/Photoshop像素对比未进行；本机夹具通过不代表完整外部PSD兼容认证。

## 按住鼠标的预览

960×640示例的导入圆角矩形，叠加非均匀像素蒙版、描边和投影。按住角点连续8次变换，逐次检查鼠标捕获、最新变换token、蓝框放置与生产画布更新，随后验证完整分辨率合成、取消、撤销/重做和精确工程往返。

```
import-zh-CN-initial: PSD_VECTOR open_to_visible_ms=47
import-zh-CN-initial: PSD_VECTOR effects_mask_held_resize n=8 median_ms=16 max_ms=16
import-zh-CN-initial: TOTAL 401 UI checks passed; language=zh-CN
import-en-final: PSD_VECTOR open_to_visible_ms=47
import-en-final: PSD_VECTOR effects_mask_held_resize n=8 median_ms=16 max_ms=16
import-en-final: TOTAL 401 UI checks passed; language=en
test-zh-CN-final: PSD_VECTOR open_to_visible_ms=63
test-zh-CN-final: PSD_VECTOR effects_mask_held_resize n=8 median_ms=16 max_ms=16
test-zh-CN-final: TOTAL 4951 UI checks passed; language=zh-CN
```

计时包含事件调度、生产预览和同步窗口重画，不是显示器扫描输出测量，也不保证所有大尺寸PSD文件都有相同耗时。沿用现有原尺寸变换预览；不靠模糊图像降低拖动成本。

最终程序SHA256：24d4e7e1c942bf45900c0285a32611d29ca4e27c04fca67835922c9a1c597147
