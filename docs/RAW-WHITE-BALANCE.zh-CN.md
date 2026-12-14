# RAW 白平衡换算与验证（2026-10-31）

本文记录白平衡后端实现与验证。该后端现已接入 0.107.0 原生显影面板；交付范围见 RAW-RELEASE-0.107.0.zh-CN.md。

## 来源与模型

固定上游 `Compositor/IO/RawImporter.swift` 的参数语义：曝光 −3～3 EV，色温 2000～12000 K，色调 −150～150，重置回拍摄白平衡。Apple CIRAWFilter 没有可直接移植的 Windows 实现。

温度／色调与 CIE 1960 uv、xy 的换算适配 Adobe DNG SDK 1.4 `dng_temperature.cpp` 的 Robertson 表和算法，tint 距离比例为 −3000；原文件、许可证及表的出处保留在 `vendor/dng-temperature/`。来源固定为 Android 镜像修订 `ffee7a6`：
https://android.googlesource.com/platform/external/dng_sdk/+/ffee7a6/source/dng_temperature.cpp

相机转换使用 LibRaw 实际选中的 `rgb_cam` 和初始 `pre_mul`，组成 `XYZ_from_camera = XYZ_from_sRGB × rgb_cam × diag(pre_mul)`。对该矩阵求逆，将指定白点转换为相机响应，取倒数并按第一绿色通道归一化。RGBG 的第二绿色通道保留可用的拍摄增益比例。矩阵和初始系数必须在首次显影前保存，不能使用已被 LibRaw 显影归一化的 `pre_mul`。对应源码为 `vendor/libraw/src/utils/utils_dcraw.cpp::cam_xyz_coeff` 和 `src/preprocessing/raw2image.cpp::raw2image_start`。

LibRaw 官方对矩阵、拍摄增益与色温估计差异的说明：
https://www.libraw.org/node/2091

## 接口及边界

- `RawDecodeSession::whiteBalance()` 提供不可变能力信息和可选的拍摄白平衡估计；`RawLinearImage.whiteBalance` 将这些信息带回工作线程结果，未来界面无需在主线程再次解包。
- `renderTemperatureTint()` 将温度／色调转换为相机通道增益，然后使用原重复显影路径；`RawPreviewRequest.temperatureTint` 已接入异步最新请求队列。
- 默认／重置使用空的 `temperatureTint` 和 `cameraGains`，继续调用 LibRaw 的拍摄白平衡路径。绝不从显示的近似 Kelvin 数字反算重置像素。两种手动白平衡模式同时指定时拒绝请求。
- 只对有有效颜色标定的三色 RGB RAW 提供 Kelvin 控制。缺失／奇异矩阵、四原色、Foveon、已应用白平衡的 sRAW 不提供该能力。没有可靠拍摄增益或文件使用独立白块时不虚构拍摄色温。
- 色温是当前解码矩阵下的估计，不保证等于相机菜单或 Apple/Adobe 产品的读数。没有实现 DNG 双光源随色温重新插值整个相机配置，也没有进行色卡精度验证。
- 有效输入范围不代表范围内所有组合都可实现。例如很低色温配合强正 tint 可落到非物理 xy；部分白点对特定相机产生非正响应或过大增益。这些请求明确报错，不静默夹紧或生成无效像素。未来界面需要保留上一张有效预览并解释限制。
- 拍摄估计超出滑块范围时保留真实估计，不擅自夹紧；重置仍然有效。上层不得将滑块位置误当作拍摄值。

## 验证

可在本机 MSVC 环境重现：

```powershell
powershell -ExecutionPolicy Bypass -File .\test-raw-output.ps1
powershell -ExecutionPolicy Bypass -File .\build-raw.ps1
powershell -ExecutionPolicy Bypass -File .\build-raw.ps1 -Sample <你的RAW文件>
```

不传 Sample 时，使用 Python 标准库生成本项目原创的 192×128 Bayer DNG，运行结束后删除该临时文件；所有生成物在本项目 D: 目录内。测试还比较源文件 SHA256，确保显影未写回源文件。

- 白平衡数学测试 114 项通过：D65 独立参考点、4000 K 表值、非对角矩阵、第二绿色通道、缺失拍摄增益、奇异／无效矩阵、越界／NaN／无穷、非物理极端组合拒绝。所测网格有效点的往返最大误差约 0.347 K、0.00148 tint；这是数值自洽性，不是照片颜色准确度。
- 原 15 项输出测试通过；异步合并、错误／重试、停止和主动取消测试通过。
- 原创 DNG 验证 −3、−1、+1 EV 对暗部中性块分别约为 1/8、1/2、2 倍；+3 EV 可用，超范围拒绝。高亮彩色块验证负曝光使用最终 RGB 裁切前的数据，不是将已裁切图像乘以 1/8；这不表示恢复传感器已饱和数据。
- Canon EOS 5D Mark II 5634×3752 实拍样本通过温度／色调调节、手动增益等价、逐像素精确重置、预览／全尺寸切换、参数拒绝、预取消、异步参数及冲突后重试。Kodak DC50 768×512 通过原有显影、手动通道增益、曝光及重置测试；最终严格能力检查将其标记为无可确认的 RGB 标定，因而不提供 Kelvin 换算或拍摄色温估计，不能计入 Kelvin 测试通过样本。源文件 SHA256 不变。临时实拍样本来自 rawpy 测试集（CC BY-NC-SA），验证后删除，不进入发行包。
- 针对略大于目标尺寸的 RAW，修正了过早使用半尺寸显影导致预览偏小的问题：仅当原长边至少为目标长边的两倍才启用 `half_size`，随后在线性光下缩到目标尺寸。
- 产品重新构建到 `build/raw-regression`，未覆盖 `dist`。首次回归因沙箱不能创建隔离剪贴板窗口站而中止；同一测试二进制在允许创建该窗口站的环境中完整通过 **5292 项**，没有跳过测试。证据保留在 `build/raw-core-validation.log`。

实拍的多次显影总耗时不能当作界面延迟。仍缺 X-Trans 和更多标定配置覆盖、连续拖动到可见预览的测量、增强曲线、预览面板／确认导入、批量入口、分发许可及最终回归。
