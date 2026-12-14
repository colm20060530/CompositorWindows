# 最近项目（0.68.0）源码对应

固定基线为Compositor 1.4.6，提交fa41b9b6693b8e1b3a01a13a9ea112edd8e008e3。没有修改upstream或vendor。

| 作者源码 | Windows对应 |
|---|---|
| IO/RecentProjects.swift note、refresh、clear | src/recent_projects.h、recent_projects_ui.h：成功打开/保存工程才记录，最近使用排序，过滤不存在的项目，清空记录 |
| CompositorApp.swift文件菜单Open Recent及Clear Menu、canStart | 文件→打开最近项目，位于打开与导入之间；原生深色子菜单、键盘导航、空列表禁用清空；编辑事务期间统一禁用并在命令入口再次保护 |
| RecentProjects.swift应用激活后Task刷新 | WM_ACTIVATE投递主消息循环刷新，不在激活回调内加载工程或重建图片；菜单打开期间冻结路径与命令对应关系 |
| IO/ProjectController.swift保存与打开成功后的note | 普通保存、另存为、打开manifest/工程目录及命令行打开工程共用成功入口；导入图片、打开单张图片、导出和失败操作不记录 |
| ProjectController.swift确认替换时保存了同一路径后重读snapshot | 保存代数变化且打开路径等于保存路径时重新loadProject，防止用确认保存前读取的旧快照覆盖新内容 |

macOS由NSDocumentController保存最近项目，并与Dock共享。Windows没有复用Apple API，改为可执行文件旁的`CompositorWindows.language.recent-projects.json`（使用--settings时跟随指定设置路径）。UTF-8、有版本号、最多20条、临时文件同目录原子替换；这项上限和存储位置属于Windows适配，不是作者的固定上限。中文、emoji、空格和路径大小写去重可往返；manifest与工程目录归为同一记录。同名工程显示父目录，&作为字面字符显示。

刷新仅检查目录与manifest存在，不预读所有工程像素。丢失的条目从菜单隐藏，但保留在设置中，路径恢复后可重新出现。实际打开仍用完整工程校验；损坏工程不会替换当前文档。清空只写空记录列表，不删除工程或当前文档。设置损坏时保留原文件、只使用会话内记录，并在状态栏提示；写入失败不撤销已成功的工程保存。菜单没有新增默认快捷键，现有172项可改键和工程格式15保持。

本批没有实现多工程标签、跨工程复制、文件监视或自动保存。普通打开仍替换单个活动文档并执行未保存确认；不宣称Mac工作区、Dock整合或安全作用域访问已经移植。
