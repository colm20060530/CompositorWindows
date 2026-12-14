# 0.64.3 对象双击与编辑状态修正

固定源码基线为Compositor 1.4.6，提交fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3；本轮未修改upstream/vendor。

## 来源核对

- Document/EditorSession.swift的canEditLayers明确要求transformEdit == nil；Selection.swift的canEditSelection/canModifySelection依赖它，featherSelection不是浮动行的双击动作。
- UI/NativeLayerList.swift的renameClickedLayer要求canEditLayers；双击缩略图命中可编辑调整层时打开参数，文字层进入文字编辑，其他名称目标进入重命名。文字移植仍未完成，本轮没有虚构入口。
- LayerEffects.swift的selectEffect要求canEditLayers，并用editing参数区分单击选中和双击参数。LayerGroups.swift的selectLayers仅在选择集合改变时提交变换，单击同一目标不应提交。
- EditorSession.selectTool切换工具时提交变换。Windows保留既有文件/工具/编辑目标切换的确认流程。

## Windows实现

删除0.64.2新增的featherFloatingTransform、外层entry快照、直接浮动羽化入口与双击羽化提示/测试。普通羽化仍复用原作者累计半径与覆盖算法，在退出变换后使用。

edit_permissions_ui.h统一分类待确认变换时受限制的选区、像素、调整/滤镜/效果、层栈、蒙版和常规属性操作；菜单/控件、命令和关键直接UI入口共同检查，避免只有表面置灰、快捷键仍提交草稿。界面状态记录并在重新同步前恢复，再按当前对象计算权限，防止确认/取消后遗留禁用状态。允许移动/缩放/旋转/数字变换、采样与导航，工具/目标切换仍有明确确认路径。

当前目标的普通点击和双击保持草稿，焦点回画布继续方向键微调；待确认状态提示先Enter确认或Esc取消，不承诺编辑某个固定操作。双击统一经openLayerRowEditor分派：图像/名称/组名称进入重命名，可编辑调整缩略图进入对应参数，效果子行进入对应效果。蒙版、链条、眼睛和组箭头保持独立命中区，避免误触名称/参数。

0.64.2的稳定原生列表、移除临时行后的图层ID衔接、后台等待前同步行索引继续保留；Windows双击时间/距离未改，全局不使用SetDoubleClickTime。首击仍正常选择，不人为延迟到双击超时。

Windows仍在右侧既有名称字段重命名；作者在行内编辑，这是原生控件适配边界。文件/工具/目标切换、独立蒙版目标解析沿用现有Windows流程；本轮不宣称逐条平台事件、Mac像素或项目互通完全一致。上轮性能缓存、旋转光标、状态栏安静计算、原ICO、格式15和171项快捷键保持。

## 验证范围

核心、双语原生及重启记录见VALIDATION-0.64.3.md及原始build/validation/integrity报告。新增原生检查覆盖浮动/整层待确认状态的全部受限制命令、菜单/控件、直接羽化/效果/调色/混合/透明度入口、当前行单双击不提交、取消恢复，以及真实SendInput经Windows生成DBLCLK时的浮动行无任意编辑、普通图像改名、调整缩略图参数/名称改名、效果参数和组改名/箭头。不是只用直接发送WM_LBUTTONDBLCLK代替输入验证。人工先测TESTING CQ节。
