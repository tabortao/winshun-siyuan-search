# v0.3.0

`tabortao.siyuan-search` 0.3.0 —— 在 Win顺 里输入 `sy 关键词` 搜索思源笔记（SiYuan）的块与文档，Enter 在思源里跳到那一块。

- 包名：`tabortao.siyuan-search-0.3.0.wsplugin`
- 包大小：230,304 字节
- SHA256：`13766ac7812af15c24235224e5f75787ddf3e5e5ee3873b9078d5d84a2d5c36c`
- 运行环境：Windows x64，Win顺 ≥ 0.25.0；包内含 plugin.json、siyuan-search.exe 与 README.md；含未审核的原生 exe（`siyuan-search.exe`，C++17，仅依赖 WINHTTP / KERNEL32 / WS2_32）

## 新增

- 插件设置窗口：卡片上的「设置」按钮打开由 Win顺 主程序渲染的原生窗口，可读写六个配置项（搜索方式、思源地址、token、工作空间、siyuan.exe、最多结果数）。
- 设置窗口显示当前生效的地址、token 来源（设置项或 `conf.json`）、工作空间与命令行路径，并提供「重置为自动」与「测试连接」（分别报告内核 API 与命令行的可用性和耗时）。
- 结果列表末尾增加「设置」一行，任意结果行的右键菜单增加「设置」，都能直接打开设置窗口。
- 项目结构整理：用户与开发文档归入 `docs/`，补充 `LICENSE`、`.gitignore` 与变更日志。

## 变更

- 配置项 `token` 的类型由 `password` 改为 `text`：Win顺 的 `updateSettings` 不允许写回 `password` 类型，改后设置窗口才能保存 token。
- 搜索路径与结果行为不变：仍以思源内核 API `POST /api/search/fullTextSearchBlock` 为主路径、`siyuan.exe search` 为后备。

## 说明

本仓库的包内含编译后的 exe，按官方规则以**未审核原生插件**（`unreviewed-native`）收录；插件只读访问思源：读取 `conf.json` 的 API token、读取工作空间数据库（命令行后备），不修改笔记、不改配置、不启动思源。

权限：`network`（连本机思源内核 127.0.0.1）、`processes`（启动 `siyuan.exe` 做命令行后备）、`ui`（设置窗口由主程序渲染）、`files:read`（只读 `~/.config/siyuan/*` 与工作空间的 `conf.json`）。