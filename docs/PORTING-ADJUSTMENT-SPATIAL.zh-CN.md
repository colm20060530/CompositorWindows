# 颗粒、杂色和模糊调整层（0.61.0）

固定来源为Compositor 1.4.6，提交 `fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT。连同0.59/0.60，本批接入固定基线12种调整层类型中的最后4种；不等于所有图层功能、UI细节、Mac工程互通或像素一致性已完成。

| 作者源码 | Windows实现与边界 |
| --- | --- |
| Document/LayerAdjustment.swift | adjustment_ops.h追加Grain/Add Noise/Gaussian Blur/Motion Blur，旧枚举值保持。使用元数据，不伪造图片。Gaussian调整层默认10，而既有普通像素滤镜默认1；动感默认0°/10px，杂色10%/均匀/彩色，颗粒25/1.5/50。 |
| Document/ImageAdjustments.swift GrainSettings、Filters.swift Add Noise | 原vendor/TonalPixels.c的adjust_grain与NoisePixels.c的noise_add_at继续直接编译；RGBA/BGRA适配，传入文档坐标、单位比例1和保存的uint32种子。创建颗粒/杂色层各生成随机种子，重复渲染/改参数/缩放不重抽，复制保留同图案。 |
| Document/AdjustmentEditing.swift | 复用四种既有深色面板，通过immutable LayerAdjustment元数据预览/确认，未进入普通像素调色会话回忆。重开原值、预览关闭原参数、取消/关闭/Esc恢复、无改动不新增历史。重置默认参数且保留种子；新建后取消保留默认层。 |
| Rendering/LiveMaskRenderer.swift adjust / drawComposite | adjustment_surface.h翻译逐层整幅中间表面的工作顺序。普通调整下方合成，正常混合的模糊会扩散颜色和alpha；蒙版/有效透明度插值全部4通道。非正常混合先分别解除原图/模糊图的预乘，再混合颜色，恢复原alpha。 |
| 同上，连续剪贴栈 | 基底自己的蒙版与透明度→保存alpha→原C layer_unpremultiply_opaque（含透明处转不透明黑）→依次绘画/调整→原C layer_restore_alpha→文件夹蒙版/基底混合。模糊可取样相邻颜色，但剪贴后不能泄漏出原基底透明度。 |
| Document/Filters.swift Gaussian/Motion | 沿用0.44.0已验证的Windows CPU空间核替代Apple Core Image，透明边缘不clamp，输出裁在当前画布。小sigma离散高斯，大sigma方差匹配三次盒滤波，动感采用剪切方向与方差匹配近似。保留原参数范围和角度方向，不宣称Core Image逐像素或核形状一致。 |
| LayerAdjustment.samplingMargin / canvas局部失效 | Windows当前为完整画布中间表面，局部请求只拷贝请求区，保证分块无缝。画笔/修图及选区像素移动遇到可见模糊时完整失效，覆盖串联模糊的全部扩散范围；重复旧/新全幅区域只计算一次。非模糊场景仍用原局部流式路径。尚未实现原作者的有界halo表面或GPU管线。 |
| UI/NativeLayerList.swift / symbols | 四种创建入口、右键/缩略图编辑、名称重命名和原有蒙版操作；GDI绘制3×3颗粒、点环、模糊与动感标识以替代SF Symbols。源底部调整快捷菜单仍待UI对齐，功能通过图层菜单可访问。 |
| 工程字段 | 格式14：grainSettings含amount/size/roughness/seed，Add Noise保存noiseAmount/noiseGaussian/noiseMonochromatic/noiseSeed，模糊保存blurRadius或motionAngle/motionDistance。旧8种仍按12/13保存。未知/不匹配字段、非法范围/类型、负/溢出/小数种子、旧版本混入新类型明确拒绝。默认缺省字段按源fallback处理；无Mac双向兼容结论。 |
| 原AdjustmentEditorTests共享面板测试 | adjustment_spatial_tests.h / adjustment_spatial_ui_tests.h：完整C输出、透明扩散、alpha恢复、剪贴/组蒙版、种子持久化、分块/整图、实际编辑器/创建/重置/取消/撤销、完整画布与导出、缩放和快速调参、短暂处理窗口监测。原0.44空间核独立数学回归继续执行。 |

164项自定义快捷键，4个新增动作默认不绑定，旧用户配置与PS方向的默认键保持。圆角ICO及所有vendor文件保持。扩大原生回归单编译单元后MSVC提示C1128，构建脚本和VS工程添加`/bigobj`；无新库或运行时依赖，仍MSVC/Win32/Direct2D/WIC。

完整表面避免错误边缘裁剪，但比点操作更耗CPU/内存。每层中间表面用完释放，不保留每层全尺寸缓存；复杂层栈、大图、画笔落在模糊层下方可能慢，当前不保证60fps。后台预览只保留最新待处理任务，取消/退出要等当前合成安全返回。本批未做动态内存预算和GPU加速。图层样式、文字、PSD/RAW等仍未接入，容量和sRGB/BGRA限制保持。
