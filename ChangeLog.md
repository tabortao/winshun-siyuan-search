# 变更日志

本文件按 [Keep a Changelog 中文版](https://keepachangelog.com/zh-CN/1.1.0/) 组织，版本号遵循[语义化版本](https://semver.org/lang/zh-CN/)：不兼容的改动升 MAJOR，新增功能升 MINOR，问题修复升 PATCH。

## [Unreleased]

## [0.4.2] - 2026-12-13

### Fixed

- 查找 `siyuan.exe` 只查 `%LOCALAPPDATA%` 与 `%PROGRAMFILES%`，不再扫盘符。
- 从 `conf.json` 读到的 token 只发给本机地址。
- 命令行后备的搜索词放在 `--` 之后，`-` 开头的词不会被当成选项。
- 设置窗口的版本号改为读 exe 自己的版本信息。
- 设置窗口与搜索线程共用的连接缓存加锁。
- 插件库的更新说明改为中英文分开、不写会过期的包大小。

## [0.4.1] - 2026-12-13

### Changed

- 打包恢复 zip 压缩，安装包体积从 483,160 字节回落到约 230 KB。
- 插件图标重新量化验证后保持 256×256、1,682 字节（无需改动）。

## [0.4.0] - 2026-12-13

### Added

- 新增 GitHub Actions 自动构建与发布：推 `v<版本>` 标签即构建、跑离线测试、打包并附到该标签的 Release。
- 新增离线测试模式（`protocol-test --offline`），CI 无需思源即可验证清单、触发词正则、文本处理与协议握手。
- 新增插件图标（`icon.png`），并在清单里声明。

### Changed

- 打包改用仓库内的 `tools/pack.py`，按官方 `tools/build.py` 的规则产出 `.wsplugin`，并用官方 `check.py` 校验。
- 插件包内 README 补齐联网地址与发送内容、源码版本、构建方式三节。
- 版本升到 0.4.0（清单、exe 版本信息）。

## [0.3.1] - 2026-12-12

### Added

- 新增 `siyuan` 与 `思源` 触发词，支持 `siyuan 关键词`、`思源 关键词` 以及不带空格的 `siyuan关键词`、`思源关键词`。
- 设置窗口增加「怎么用」说明，列出全部触发词与结果行按键。

### Changed

- 清单里的 `keywords` 改为 `siyuan` 与 `思源`；`sy` 不再作为关键字，改为仅在代码里识别的私有别名，与老写法 `sy 关键词`、`sy关键词` 保持兼容。
- 插件描述与各处文档统一改为新的触发词。

## [0.3.0] - 2026-12-12

### Added

- 插件设置窗口：清单声明 `settingsWindow` 后，插件卡片多一个「设置」按钮，打开由 Win顺 主程序渲染的原生窗口，可读写六个配置项（搜索方式、思源地址、token、工作空间、siyuan.exe、最多结果数）。
- 设置窗口显示当前生效的地址、token 来源（设置项或 `conf.json`）、工作空间与命令行路径，并提供「重置为自动」与「测试连接」（分别报告内核 API 与命令行的可用性和耗时）。
- 结果列表末尾增加「设置」一行，任意结果行的右键菜单增加「设置」，都能直接打开设置窗口。
- 项目结构整理：用户与开发文档归入 `docs/`，补充 `LICENSE`、`.gitignore` 与本变更日志。

### Changed

- 配置项 `token` 的类型由 `password` 改为 `text`：Win顺 的 `updateSettings` 不允许写回 `password` 类型，改后设置窗口才能保存 token。
- 结果行数上限以外的行为不变：搜索仍以思源内核 API 为主路径、`siyuan.exe search` 为后备。

## [0.2.0] - 2026-12-12

### Added

- 以 C++17 重写整插件（常驻 exe，实现 Win顺 的 stdin/stdout JSON-RPC 协议），零第三方依赖，只链接系统 `WINHTTP`、`WS2_32`。
- 思源连接自动探测：端口（`port.json` 中进程存活的端口，其次 6806，先做 TCP 连通检查）、token（工作空间 `conf/conf.json`）、工作空间（`workspace.json`）、`siyuan.exe` 路径。
- 命令行后备：内核不可用时改用 `siyuan.exe search … -f json`，思源未运行也能搜。
- 结果按键：Enter 打开 `siyuan://blocks/<id>`、Ctrl+Enter 复制正文、Shift+Enter 复制块引用；内容详情面板显示文档、路径与全文。
- 明确的失败提示：空关键词、无结果、连不上内核、token 无效各有说明行，并提供跳转插件设置的入口。
- 协议验证工具 `protocol-test`，按宿主真实管道运行插件。

### Changed

- 插件 id 与作者改为 `tabortao` / `tabortao.siyuan-search`，插件文件夹、清单、exe 版本信息与安装目录同步改名。

### Removed

- 删除 Python 实现及其 SDK 副本（`legacy/python`），项目内不再保留任何 `.py`。

## [0.1.0] - 2026-12-12

### Added

- 初版插件：在 Win顺 中输入 `sy 关键词` 搜索思源笔记，支持关键字触发与 `sy中文` 正则触发，结果可打开、复制正文与块引用。

### Removed

- 该版本的 Python 实现已在 0.2.0 被 C++ 实现完全取代并移除。

[Unreleased]: https://github.com/tabortao/winshun-siyuan-search/compare/v0.4.0...HEAD
[0.4.2]: https://github.com/tabortao/winshun-siyuan-search/releases/tag/v0.4.2
[0.4.1]: https://github.com/tabortao/winshun-siyuan-search/releases/tag/v0.4.1
[0.4.0]: https://github.com/tabortao/winshun-siyuan-search/releases/tag/v0.4.0
[0.3.1]: https://github.com/tabortao/winshun-siyuan-search/releases/tag/v0.3.1
[0.3.0]: https://github.com/tabortao/winshun-siyuan-search/releases/tag/v0.3.0
