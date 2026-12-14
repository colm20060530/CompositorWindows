# 0.88.0 PSD转换报告验证

最终MSVC x64编译无C/C++警告或错误，核心4716项通过（增加104项）；中英文导入专项各323项通过（增加36项），双语布局各15060项通过，完整中文窗口4851项通过。完整英文及双语重启全套本轮未重跑；历史版本的通过或失败均不冒充本版结果。

原始记录为build-0.88.0.txt，以及validation-0.88.0-import-zh-CN.txt、validation-0.88.0-import-en.txt、validation-0.88.0-layout-zh-CN.txt、validation-0.88.0-layout-en.txt、validation-0.88.0-test-zh-CN.txt。

## 数据与事务

核心使用独立二进制夹具覆盖PSD/PSB、SoLd/SoLE缓存、三种效果标记、同层多项损失、未知普通层混合、Normal/其他组转穿透及真实组ID、像素蒙版与透明度/摆放、受支持调整层不栅格化、已知链接块与PSB长度、每个截断前缀、预算、取消、重复元数据、缺失缓存、冲突类型及未知渲染字段拒绝。严格API仍拒绝转换；暂存API返回完整且可验证的文档和报告。保存.comp重开比较像素/蒙版及结构，源PSD/PSB字节不改写。

原生窗口验证生产Open与文件选择Import入口、逐项Unicode/原混合代码、默认取消、只读报告、确认/关闭/Esc、正文Enter不确认、Continue按钮Enter确认、禁用编辑和标签切换、整份错误拒绝、独立未保存标签、PSB整组导入/一步撤销重做、工程保存重开、实际完整图层组合像素。还验证主窗口关闭与线程退出先取消报告、延迟退出及保留退出码，回调异常恢复编辑器所有权。

布局专项在100%、125%、150%创建实际原生控件，覆盖新报告按钮文字、边界、间距和Tab顺序，并保留旧面板检查。目测检查中英文报告与确认后的实际画布截图。软件截图由PrintWindow生成，经典标题栏配色不作为DWM当前外观结论。verify.ps1通过PowerShell语法解析，test.cmd继续执行新增导入及布局回归。

## 计时与限制

800×500、四条转换说明的本机观测：下列decode_to_review_window为读取到报告窗口创建，不是用户阅读时间；approval_to_complete_canvas为确认消息到完整图层组合发布，不是显示器扫描输出计时。工作流总耗时包含文件窗口、人工确认自动化、截图和保存，不能当作输入延迟。

```
import-zh-CN: PSD_ADJUSTMENT_EDIT kind=0 worst_combined_visible_ms=27.9921 samples=6
import-zh-CN: PSD_ADJUSTMENT_EDIT kind=1 worst_combined_visible_ms=26.0825 samples=6
import-zh-CN: PSD_ADJUSTMENT_EDIT kind=2 worst_combined_visible_ms=24.3532 samples=6
import-zh-CN: PSD_CONVERSION decode_to_review_window_ms=27.2334
import-zh-CN: PSD_CONVERSION approval_to_complete_canvas_ms=42.7224
import-en: PSD_ADJUSTMENT_EDIT kind=0 worst_combined_visible_ms=27.0191 samples=6
import-en: PSD_ADJUSTMENT_EDIT kind=1 worst_combined_visible_ms=32.5658 samples=6
import-en: PSD_ADJUSTMENT_EDIT kind=2 worst_combined_visible_ms=30.4179 samples=6
import-en: PSD_CONVERSION decode_to_review_window_ms=19.5111
import-en: PSD_CONVERSION approval_to_complete_canvas_ms=40.0722
```

本批没有新参数滑条或拖动算法；已有三种调整组合的连续预览检查仍每种六次，保留源设置与最新合成像素对照。一次本机观测不保证所有大文件/电脑速度。

转换报告不显示读取进度弹窗；普通支持文件不额外弹报告。文字、矢量等未知类型及缺失缓存仍整份拒绝。缓存导入不是智能对象原生编辑；效果和特殊混合变化必须明确批准，不能宣称保真Photoshop兼容。示例为自建夹具，没有真实Mac/Photoshop逐像素认证。来源与平台差异见PORTING-PSD-CONVERSIONS.zh-CN.md。

最终程序SHA256：a4704d9d9e3a855cb3573c04d2f4c4357f03d7a97fe3a4852fc082a62be453cd
