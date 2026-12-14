# 0.131.0 工程保存预览

功能对照来自固定基线 `upstream/Compositor/IO/ImageExporter.swift` 的 `quickLookImages`、`ProjectController.swift` 的保存流程及 `ProjectStore.swift` 的包内路径。原版保存白底、最长边 1024 像素、质量 0.8 的 JPEG。Windows 复用项目合成器、WIC JPEG 编码与后台保存事务，给同一保存快照生成 `QuickLook/Preview.jpg`。缩小使用 [WIC Fant 采样](https://learn.microsoft.com/en-us/windows/win32/api/wincodec/ne-wincodec-wicbitmapinterpolationmode)。

在“文件 → 预览已保存工程…”选择 `.comp` 内的 `manifest.json`，Windows 原生窗口读取已经落盘的 JPEG，可预览未打开的工程。缩放按原比例，Esc 或关闭按钮返回当前画布。预览使用保存快照，因此能与未保存的编辑同时存在。已有项目的下次保存会生成或更新预览，旧版本仍保留在覆盖保存所创建的备份中。

预览与图层数据一起进入保存暂存目录，随后随整个工程替换。工程清单和外部变更指纹仍以图层资源为准，缺失或损坏的 JPEG 不影响工程打开。画布超过 800 万像素、源图和蒙版累计超过 3200 万像素，或画布像素数乘以可见非组图层数超过 6400 万时，后台保存省略预览；生成失败也按可选产物处理。读取端限制 JPEG 为 4 MiB，最长边 1024 像素。

早期核心测试使用带突变的 8×6 像素样本，覆盖保存后目标取样点的红色实测为 207，白底合成期望为 212，超过使用的 4 级误差阈值。落盘新旧 JPEG 的像素和备份均已核对。最终断言使用均匀色块内部取样，并要求新旧结果有清晰的颜色差。

最终构建核心 5890 项通过，覆盖保存快照、白底合成、比例缩小、隐藏图层、覆盖更新、省略过大预览，以及坏预览对项目读取和指纹的隔离。双语保存专项各 131 项通过。专项实际执行系统文件选择器和模态预览，验收预览窗口中央绘制的是磁盘上保存的颜色，并确认关闭后未保存笔迹、项目标签、撤销历史和磁盘指纹保持。初次窗口自动化未成功驱动旧选择器，改用工程内已有的系统选择器接口后通过。

首轮便携包中文完整窗口 5538 项通过，随后中文重启回归在 `real right click delivers both press and release through native message dispatch` 失败，进程退出码 2。保留 `package-verify.log`、`first-package-verify.txt` 及失败检查日志。根因尚未确定。

同一 EXE 的第二轮在中文 `native dark popup keyboard navigation selects 100 percent command` 失败，记录在 `package-reverify.log`、`second-package-verify.txt`。测试判定保持原样。

第三轮通过了前两项检查，随后在 `real external-change dialog receives bounded explicit user choice` 停止。该次日志显示工程外部更新已检测，在失败处应用进程 14740 未取得前台窗口，前台进程 ID 为 4412。记录保存在 `package-reverify-2.log`、`third-package-verify.txt`。之后使用相同正式 EXE 和原有检查入口按阶段复测，保留各阶段日志。

在互不重叠的同机对照中，0.130.0 与 0.131.0 的中英文外部变更专项均各通过 132 项，包括确认框的保留、重新载入和关闭动作。同一新版的更早专项曾在确认框或保留编辑检查失败，完整保留原始检查记录。新版本双语 RAW 和高像素首屏各通过 134 项，英文透视专项通过 206 项。2400 万像素导入为 114–133 毫秒，八层示例工程首屏为 320–324 毫秒，均为本机单轮测量。

最后一轮原样整包自检 `package-final-verify.log` 再次停在中文真实右键检查。在此之前核心、双语布局和独立专项已获得通过记录，中文完整窗口首轮通过 5538 项。英文完整窗口与完整双语重启这一轮均未取得最终通过，分段复测在独立透视或真实右键测试中退出。保留 `staged-verify.log`、各阶段输入日志和四轮自检结果。0.131.0 按预览版交付，一键自检完整通过留待后续验证。

原清单 GF 节提供从包内示例生成工程、对比保存前后的画面以及缺失预览时重开工程的步骤。
