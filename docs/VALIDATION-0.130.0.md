# 0.130.0 SVG 内嵌 PNG／JPEG

## 本批实现

继续实现固定基线 ImageImporter.decodeSVG 的单次栅格化导入，加入自带 Base64 PNG／JPEG 的 image 元素、SVG1／SVG2 href、比例适应／拉伸／slice、定位／旋转、clipPath、透明度、CSS、局部 use 与矢量混排。导入结果仍为普通像素图层，不新增窗口或改变深色 UI。

先校验 URI、Base64、签名、尺寸及资源总量，再用普通 WIC 图片路径统一 EXIF／ICC／预乘透明度，规范为内存 PNG 后交给 Direct2D。COM 作用域覆盖规范化阶段，新增未预先初始化 COM 的独立工作线程测试；内存 PNG 编码按 64 行处理并检查取消，避免额外复制整幅像素数组。

输入仍限 16 MiB，内嵌 image 元素最多 256 个，累计解码 3200 万像素、规范 PNG 128 MiB、内部展开 XML 192 MiB。最终图片继续使用既有单边／像素和工程预算；外链、其他 MIME、内嵌 SVG、文字和滤镜仍拒绝。详细来源、平台替代及边界见 PORTING-SVG.zh-CN.md。

## 检查与修正

初次核心 5880 项通过；增加资源数量预检查后 5881 项通过；补齐独立线程 COM 初始化后，最终 `final-build.log` 核心 5882 项通过。包含新增 59 项嵌入图像与内存 PNG 检查：实际像素／透明度、三种比例模式与对齐、变换／裁切／混排、SVG1／2 引用、八种 JPEG EXIF、ICC 一致性、输入损坏、编码／几何拒绝、输出与资源预算、取消及独立线程。

首轮实际窗口检查发现示例右侧裁切与 use 的 x／y 定位坐标叠加，未符合预期图案；将示例裁切移到外层组后，通过中文完整导入专项 739 项。未改变渲染算法去迁就错误样例。初次与修正后的记录分别为 `initial-import-zh-CN.png.checks.txt`／`.error.txt` 和 `sample-fixed-import.png.checks.txt`，均保留于 `build/svg-image-validation-0.130.0/`。

已查看实际原生窗口截图：左侧四色透明 PNG、中间 JPEG 三色竖条且上下透明、右侧半透明圆形裁切均符合清单，灰色边框与深色工作区正常。包内提供正例 `examples/svg-embedded-images-demo.svg` 和明确无效的 `examples/svg-embedded-image-invalid.svg`，人工清单接续原文件 GE 节。

最终 EXE 的中英文导入专项各 739 项、首屏／显隐专项各 134 项均通过，包含实际打开、内存虚拟文件解码、原生文件选择器导入、Explorer 拖入、原始／适应尺寸、透明裁切、损坏数据整份拒绝、取消、撤销／重做、保存重开与原 SVG 字节不变。正式日志为 `release-import-*.png.checks.txt` 和 `release-import-first-*.png.checks.txt`。

| 实际窗口操作 | 中文 | 英文 |
| --- | --- | --- |
| 内嵌 PNG／JPEG 示例打开至完成画布重绘 | 24.4 ms | 26.6 ms |
| 启动原生导入选择器至完成示例画布重绘 | 659.7 ms | 598.0 ms |
| 3840×2031 PNG 导入至首次显示 | 50.7 ms | 55.6 ms |
| 6000×4000 PNG 导入至首次显示 | 128.9 ms | 115.3 ms |
| 八层 3072×3072 工程打开至首屏 | 336.7 ms | 340.0 ms |

选择器计时包含自动操作文件窗口的等待，不能当作按下确定后的解码耗时。其余计时从实际生产入口开始，等待渲染完成并重绘原生画布；均为同机合成素材的单轮测量，不包含人的选择时间或显示器扫描延迟，不保证其他素材耗时相同。

首轮完整包自检在中文 `system capture cancellation never warps the native pointer` 检查失败，进程退出码 2，核心与双语布局已通过。该检查读取实际桌面指针；没有将失败归因于用户操作，也没有修改产品指针行为或放宽检查。保留 `package-verify.log`／`first-package-verify.txt` 及首次运行的检查日志。

第二轮相同 EXE 的指针检查及中文完整窗口 5532 项通过，随后中文重启回归在 `text masked shadow stroke tracking preview updates while held` 失败，记录在 `package-reverify.log`／`second-package-verify.txt`。没有弱化文字拖动的按住期间更新要求。两项首次失败原因仍未确定。相同 EXE 的第三轮完整一键自检最终显示 `AUTOMATED CHECKS PASSED`：核心 5882 项、中英文完整窗口各 5532 项、双语 100%／125%／150% 布局各 15759 项、RAW 文件窗口各 134 项及中英文重启恢复全部通过。最终日志为 `package-reverify-2.log`／`package-verified.txt`；首次与第二次失败检查另存为 `first-failure-*`／`second-failure-*`。完整复测通过不等于已确定首次失败的原因。

测试工程、配置和截图均位于 D 盘项目目录；交付前清理无用生成素材，保留原始日志。旧版便携包和用户原始文件不覆盖。
