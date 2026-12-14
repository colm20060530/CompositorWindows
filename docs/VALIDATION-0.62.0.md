# 0.62.0 验证范围

MSVC2019 x64 `/O2 /MT /W4 /bigobj` 最终编译无警告。原始记录为build-0.62.0.txt、validation-0.62.0.txt、integrity-0.62.0.txt。

- 核心2840项通过，较0.61.0新增76项。六类默认/校验、半透明原作者测试、阴影角度、独立二维形态学参考、内外光晕、零尺寸半透明行为、叠加次序、蒙版先后、独立蒙版、旋转/翻转独立图像参考、组蒙版、剪贴覆盖/烘焙、原始网格后降采样、16块与整幅逐字节相同、透明度、缓存失效、连续Ctrl/Ctrl+Alt像素移动、模糊/蒙版修图原地更新、历史、格式15/未知字段拒绝、合并与既有全部回归。
- 中英文各3051项窗口检查通过，各自重启同样通过；包括六种面板原值、有效/无效参数、滑块/数字联动、布局与可见控件范围、颜色即时预览/两层取消、预览开关、撤销/重做、元数据重开与复制、无处理弹窗、主消息循环Esc及数字方向键、图像/蒙版实际绘画、连续涂抹预览与独立刷新源参考及完整导出相等。
- 原生测试按既有授权运行，包含窗口消息及原有实际鼠标位置/光标检查；不宣称所有新操作都由物理鼠标完成。隔离测试桌面的系统标题栏可能呈现基础系统外观，面板内容与菜单使用深色自绘。
- 两种语言六张面板和一张蒙版画布截图保留在qa-0.62.0；核对尺寸、文字/按钮可见性、颜色与轮廓、fx标识，不把程序自身像素比较当成Mac参考。
- 修正一个源网格边界：缩小图层先按源像素分辨率烘焙自身蒙版，再生成效果和降采样。独立遮罩预乘参考防止先低分辨率模糊细小轮廓。
- 一轮英文重启在仍通过旧色调参数检查时触及原60秒总时限；未记录功能断言失败，不能将时间关系直接当作根因。随着套件增加，窗口单轮上限改为90秒，最终以完整四轮通过记录为准。
- 同一最终EXE/诊断程序打包；PE x64/0.62.0、101组图标的全部原ICO图像载荷、全部vendor及原图标相对0.61.0源码包逐字节核对。
- ZIP完整性和每个条目SHA256与当前文件核对。便携包解压副本未另行运行，不能据此宣称其再次自测。

性能记录（固定测试机器与场景）：

```
BENCHMARK 1280x800 / six layer effects: cold 217 ms, cached 3 ms
BENCHMARK texture 5 1920x1080 / workers=1 / three-run median=89.2464 ms
BENCHMARK texture 5 1920x1080 / workers=8 / three-run median=23.0433 ms
BENCHMARK texture 6 1920x1080 / workers=1 / three-run median=301.134 ms
BENCHMARK texture 6 1920x1080 / workers=8 / three-run median=58.5538 ms
BENCHMARK finishing 7 1920x1080 / default workers / median=31.5714 ms
BENCHMARK finishing 8 1920x1080 / default workers / median=31.2883 ms
BENCHMARK spatial 9 1920x1080 / preview median=66.346 ms
BENCHMARK spatial 10 1920x1080 / preview median=79.6602 ms
BENCHMARK spatial 11 1920x1080 / preview median=97.4682 ms
BENCHMARK dither style 0 1920x1080 full preview median=26.1043 ms
BENCHMARK dither style 9 1920x1080 full preview median=40.0434 ms
BENCHMARK dither style 10 1920x1080 full preview median=104.769 ms
BENCHMARK gradient 1280x800: 8 ms
BENCHMARK content fill source stripe reconstruction: 120 / 120 pixels
BENCHMARK 1280x800 one image and three live adjustments: 48.6923 ms
BENCHMARK 1280x800 one image and five new tonal adjustments: 105.201 ms
BENCHMARK 1280x800 one image and grain gaussian noise motion adjustment stack: 108.714 ms
BENCHMARK soft 64px / 60 pointer segments: 24 ms
BENCHMARK 1280x800 / 4 full-frame layers: 13 ms
```

首次生成六种效果比命中缓存慢。当前完整源网格表面，尚未移植LayerEffectsSurface局部瓦片/设备有界预览；不承诺大图/连续参数变化或绘画60fps。原作者Core Image/Metal高斯以Windows CPU核替代，无Mac参考，不能宣称逐像素一致或双向工程互通。fx子行和Alt拖动复制尚未实现，见PORTING-LAYER-EFFECTS.zh-CN.md；六种核心效果可通过图层菜单编辑，人工验收见TESTING的CJ节。
