# 0.39.0 曲线原算法和控制点移植

固定上游 Compositor 1.4.6，fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3，MIT / Wonder Assembly LLC。MSVC、Win32、Direct2D/WIC，不引入 Qt；原图标不改。

## 原源码对应

Document/Curves.swift → src/curves_ops.h CurvePoint / CurvesSettings。四通道各 2–32 个点，输入端点固定 0/255，输入严格升序，输出在 0–255，必须有限。逐段三次 Hermite 插值：端点导数用端段割线，内部同向导数用相邻割线的调和平均，换向或零割线时导数为零，结果裁在 0–255。按独立通道后 RGB 的顺序组成 256 项查表，物理 Windows BGRA 按蓝/绿/红重排，直接调用既有原 C levels_apply，不改其反预乘和 Alpha 规则。内部斜率仅计算所需相邻项，数学表达式保持，无 Apple 输出像素对照。

UI/CurvesControls.swift → src/curves_ui.h。命中距离按色调坐标 hypot<14；空白点仅在 x>1、x<254、与已有 x 距离>1 且少于 32 点时添加，排序后选中；拖动内部点限制在相邻输入±1，端点只动输出；仅内部点可删除，当前曲线单独重置，通道切换清除选择/拖动。Windows 另外提供输入/输出数值编辑、全部重置和原图/效果预览，非法输入保留最后合法模型并禁用确认。失效区域包含端点外侧圆点边缘，避免残留。按钮及状态采用既有防闪烁绘制。

## Windows 事务适配与边界

作者同时有普通层 Image → Curves（CompositorApp.swift，Command+M）、Document/Filters.swift 的 beginFilter(.curves) / FilterKind.curves / updateFilter / commitFilter，以及非破坏 LayerAdjustment 路径。UI/FilterSheet.swift 将普通层曲线接到同一个 CurvesControls。本批对照普通层像素路径及其原测试移植；不宣称非破坏调整层已完成。

与色阶共用 src/levels_ui.h 的浮动编辑锁定、原图后台预览、串行最新代号滤镜、取消/协作停止、全尺寸确认以及菜单/画布保护；curveMode 分支提供独立 CurvesSettings 和界面。曲线跟随作者通用 FilterEdit.previewLimit，预览单边最多 2048；色阶继续保持原 8000 上限。Windows 复用 CPU 双线性缩小替代 Apple 绘制，保留图层位置与选区映射；全尺寸提交始终使用原资产。大型复杂层栈持续帧率尚未验证。作者 Filter.run 在 CurvesSettings.apply 后调用 PixelAdjust.blend 限制选区，本批通过 Windows 既有选择/羽化覆盖适配这一顺序。只替换源图像，保留图层身份/变换/蒙版/混合/透明度、选区和历史；像素结果无变化时跳过提交。

CurvesRecall 复用色阶资产/几何/选择匹配条件，单独保存最近曲线事务的原图、弱引用已应用资产和四通道控制点。在同一会话、相同文档/图层资产/变换/画布/选择时重开恢复，重新编辑仍从那次调整前原图重算，避免叠加。取消保留进入窗口状态；重置并确定可恢复原图，一步撤销；参数不写入 .comp，文件只保存像素结果。色阶和曲线各最多保留一个最近事务；若另一操作改变图像，旧事务自然不匹配。

Ctrl+M 对应作者 CompositorApp.swift 普通层曲线的 Command+M，也与 Photoshop Windows 习惯一致；属于 Windows 新接入且可自定义的动作。动作总数 122；旧稳定 ID、用户改键、色阶 Ctrl+L 和原图标保持。尚未实现非破坏曲线调整层、多文档曲线事务、曲线取样吸管或预设导入导出。

核心根据 CompositorTests/AdjustmentLayerTests.swift 的 curvesIdentityAndImageCommandPreserveAlpha 及调整层测试意图增加独立 Hermite 参考、通道查表/透明、选择/羽化、固定端点/32 点/输入顺序、取消/撤销/保存检查。原生窗口验证新交互及共用色阶回归；结果见 VALIDATION-0.39.0.md，人工步骤见 TESTING 的 BH 节。
