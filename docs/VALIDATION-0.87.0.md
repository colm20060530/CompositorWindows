# 0.87.0 PSD 可编辑调整层验证

最终编译无C/C++警告或错误，核心4612项通过（新增48项）；中英文导入专项各287项通过（本批增加72项），完整中文窗口回归4815项通过。原始记录为build-0.87.0.txt、validation-0.87.0-import-zh-CN.txt、validation-0.87.0-import-en.txt、validation-0.87.0.txt。未重跑完整英文及双语重启全套，历史记录不冒充本版结果。

核心覆盖三类PSD/PSB调整参数与活对象、Gamma百分之一、着色参数分支和负色相、六色色带、稀疏version 1曲线、version 4点计数、Crv/Lvls扩展、曲线顺序/补端点、非法通道/重复点/截断/多调整类型拒绝；独立构造设置与整幅组合像素比较、蒙版网格和剪贴、嵌套组和重复导入身份、预算、.comp覆盖写入后重开、原像素与参数精确保留。

原生窗口覆盖实际文件选择、打开、组合效果预览、三种面板初始化、每种六次连续改参数时最新预览与实际画布像素一致、真实图层缩略图双击进入编辑、一笔撤销/重做、取消/重开、蒙版单独查看、PSB整体导入/撤销、损坏参数文件不替换当前工程。最终完整回归也执行了已有画笔滑块实际蓝色像素跟随断言，未改动该修复。

800×500、三种调整同时激活时，本机输入到完整组合预览发布的观测记录如下。此为参数变更及生产画布发布计时，不是文件窗口自动操作耗时；每种六次，不能当作所有图像/机器性能保证，也不是新加入的预览算法：
zh-CN: PSD_ADJUSTMENT_OPEN visible_ms=56.821
zh-CN: PSD_ADJUSTMENT_EDIT kind=0 worst_combined_visible_ms=30.8659 samples=6
zh-CN: PSD_ADJUSTMENT_EDIT kind=1 worst_combined_visible_ms=26.9665 samples=6
zh-CN: PSD_ADJUSTMENT_EDIT kind=2 worst_combined_visible_ms=25.363 samples=6
en: PSD_ADJUSTMENT_OPEN visible_ms=54.4811
en: PSD_ADJUSTMENT_EDIT kind=0 worst_combined_visible_ms=28.9597 samples=6
en: PSD_ADJUSTMENT_EDIT kind=1 worst_combined_visible_ms=29.4503 samples=6
en: PSD_ADJUSTMENT_EDIT kind=2 worst_combined_visible_ms=25.8245 samples=6

首轮已完成4609项核心及284项中文专项；之后增加稀疏通道/扩展与真实双击回归，并清除局部变量警告。上述最终结果来自重新编译后的二进制，未删失败断言。

仍是8位RGB与已声明PSD子集；文字、矢量、智能对象、效果等拒绝整份导入。所有文件为自建夹具，尚无Photoshop/Mac逐像素参考认证。来源及差异见PORTING-PSD-ADJUSTMENTS.zh-CN.md。
