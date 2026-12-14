# 六种图层效果移植（0.62.0）

固定来源：Compositor 1.4.6，`fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3`，MIT，Copyright 2026 Wonder Assembly LLC。源码参照保留在upstream，Windows翻译位于src；本批没有修改vendor或用户ICO。

| 来源 | Windows实现及边界 |
| --- | --- |
| Document/LayerEffects.swift 的六类模型、visible/margin | layer_effects.h：描边默认4px/黑/100%/外侧；投影90°/20px/模糊20px/黑/50%；颜色叠加黑/100%；内阴影90°/10px/模糊10px/黑/50%；外发光20px/白/75%；内发光10px/白/75%。新建描边/颜色叠加另按addEffect取当前背景色。字段缺省enabled按源兼容规则为true。 |
| LayerEffectsRenderer.strokeCoverage / extreme | effects_render.h：源float覆盖、方形最大/最小形态学、两次滑动队列；reach=max(1,round(size))，外环grown−alpha，内环alpha−eroded。不是圆形膨胀；独立二维暴力扫描测试作为参考。 |
| offset / shadowCoverage / innerCoverage | 源图像坐标向下，dx=−cos(angle)×distance、dy=sin(angle)×distance。投影90°向下，内阴影使用1−移动模糊覆盖重着色，保留源alpha。亚像素偏移用Windows双线性覆盖采样替代Core Graphics绘制。 |
| outerGlowCoverage / innerGlowCoverage | 外发光blur(alpha)×(1−alpha)在图像后面；内发光1−blur(alpha)向内重着色，alpha不变。包括size=0时半透明像素的源行为。 |
| render / recolor | 合成顺序为投影、外发光、外描边；图像本身依次叠加颜色、内发光、内阴影；source-over到背后效果，再绘制内描边。叠加颜色不把阴影/描边一起染色，半透明像素采用预乘颜色/源alpha，不变成不透明色块。 |
| IO/ImageExporter.swift / LayerMask.clipImage | 先把自己的启用蒙版映射到源像素网格，包括独立位置/旋转/翻转和边缘背景，再生成效果。源网格烘焙按目标像素单位选蒙版采样，避免先按缩小后的文档尺寸降采样再放大。扩展图像保持原中心、角度、翻转和单位比例；渲染副本清除已烘焙的自身蒙版，避免遮两次。组蒙版随后作用，剪贴引用扩展后的效果alpha；bakeClipping也读取该覆盖。 |
| Rendering/MetalLayerEffects.swift / CoreImage Gaussian | 沿用Windows CPU空间核替代Apple API：sigma=size/2或blur/2，小sigma离散高斯、大sigma三次方差匹配盒滤波，边界clamp至扩展表面边缘。不是移植Metal/Apple内部核；未有Mac参考图，不宣称逐像素或CPU/Metal一致性。 |
| LayerEffectsRenderer.Cache | 每个渲染线程最多8个/64MiB输出缓存；源图/蒙版为弱引用，避免额外强持有原素材导致写时复制。键包含文档修订、图像内容版本、蒙版内容版本与启用、相对放置/采样及有效参数。无蒙版的单纯位移/旋转可复用源网格效果；像素或蒙版改变时重新计算。选区像素预览复用栅格、修图/模糊画笔与液化/涂抹预览均补充内容版本更新，确保下一段不会命中旧结果。 |
| UI/EffectsSheet.swift / EditorSession.addEffect/editEffect | effects_ui.h六个深色参数面板，启用、移除、重置、预览、颜色即时预览、数字/方向键与滑块，图层菜单子菜单进入。新建取消不留下效果，原效果取消恢复；拾色器取消恢复原浮点颜色。Windows使用不可变元数据草稿，确定一次历史；作者changeEffects逐步写入历史的内部方式没有照搬，以保留本项目已约定的一次确认/撤销。 |
| 工程Codable字段 | effects_io.h严格保存stroke/shadow/colorOverlay/innerShadow/outerGlow/innerGlow，含enabled/opacity/red/green/blue及对应类型字段。含effects写Windows格式15，旧无效果工程保留3–14规则。拒绝未知非空字段、错类型/范围、旧版本混入效果、组或调整层挂效果、超出扩展表面预算；加载成功后才替换现有工程。没有Mac双向互通结论。 |
| ColorOverlayTests / InnerGlowTests / OuterGlowTests | effects_tests.h覆盖默认/范围、半透明源测试、原CPU重着色/光晕规则、阴影方向、形态学独立参考、组合/蒙版/剪贴/合并/历史/元数据往返和拒绝；effects_ui_tests.h覆盖实际双语窗口与画布输出，不把窗口消息测试表述为全程物理鼠标测试。 |

原工具快捷键与164个旧动作保持，新加七个可改键动作，总计171；未查到源默认键的效果入口留空。图层详情fx表示该层存在效果，即使某种被停用；不是蒙版，不产生白色蒙版缩略图。菜单可再次编辑六种效果。

本批边界：尚未移植原作者NativeLayerList的fx展开子行、Alt拖动单项效果复制、LayerEffectsSurface的局部瓦片更新、EffectsPreviewCache的设备像素有界预览或Metal合成。Windows目前为完整源网格效果表面，保证预览/PNG/JPEG/合并使用相同最终结果；画笔改变像素或蒙版时完整失效，避免外部效果留下旧边缘，但大图/多效果重算有CPU开销。1280×800六种默认效果场景，实测示例首次约222ms、命中缓存约3ms；最终数字见验证日志，不能据此声称任意图片60fps。

保持既有16384单边、32百万单面、64百万源像素/蒙版总和和256图层限制；扩展效果表面也必须满足单面预算，不能静默忽略超限效果。文字、PSD/RAW及其他未实现模块不因本批完成而计为已支持。人工验收见TESTING.zh-CN.md的CJ节。
