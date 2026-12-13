# 思源笔记搜索 · Win顺 插件

在 Win顺 里打 `siyuan 关键词`（或 `思源 关键词`，老写法 `sy 关键词` 也行），直接搜思源笔记（SiYuan）的块和文档；Enter 在思源里跳到那一块，Ctrl+Enter 复制正文，Shift+Enter 复制块引用，结果右侧能看到全文，另有一个可保存、可测试连接的设置窗口。

C++17 写的原生 exe（零第三方依赖），按 Win顺 官方插件机制实现：插件文件夹 + `plugin.json` + stdin/stdout 的 JSON-RPC。

## 自动构建

推 `v<版本>` 标签会触发 [`.github/workflows/release.yml`](.github/workflows/release.yml)：`windows-latest` 上用 MSVC + CMake 构建、跑不依赖思源的离线测试、打包 `.wsplugin`、附到该标签的 Release，并在运行摘要里给出插件库条目。本地等价命令：`build.bat` + `build\bin\protocol-test.exe tabortao.siyuan-search --offline`。

## 功能

- **触发词**：`siyuan 项目管理` / `思源 项目管理`（关键字 + 空格），或 `siyuan项目管理` / `思源项目管理`（触发词紧跟中文时由正则命中）；`sy 项目管理`、`sy项目管理` 作为老写法保留，`siyuanapi`、`system`、`sys` 这类输入不会被抢走
- **两条搜索路径**：思源内核 API `POST /api/search/fullTextSearchBlock` 为主，`siyuan.exe search` 读库为后备（思源没开也能搜）
- **自动探测**：内核端口（`port.json` + 6806）、token（`conf.json`）、工作空间、`siyuan.exe` 路径，探到一次不再反复问
- **设置窗口**：看当前生效的地址与来源、改六个配置项、一键重置为自动、测试 API / 命令行哪条通和耗时
- **不编造结果**：连不上、token 错、无结果、空关键词各有明确提示行和下一步
- 只读：不写笔记、不改思源配置、不替你启动思源

## 快速安装

1. 把 `tabortao.siyuan-search\`（`plugin.json` + `siyuan-search.exe`）复制到 `%LOCALAPPDATA%\WinShun\plugins\tabortao.siyuan-search\`；
   或 `"%ProgramFiles%\WinShun\bin\ws.exe" plugin install "D:\Code\C\winshun-siyuan-search\tabortao.siyuan-search"`。
2. Win顺 → **设置 › 插件 › 已安装** → 打开「思源笔记搜索」的开关 → 确认 `network`、`processes`、`ui`、`files:read` 四条权限。
3. 搜索框里打 `siyuan 关键词`（或 `思源 关键词`、`sy 关键词`），或直接打开插件卡片上的「设置」按钮。

从源码构建：

```bat
build.bat
```

## 文档

- [docs/使用说明.md](docs/使用说明.md) —— 怎么用、每个参数的默认值与调法、安装/删除/升级、故障排查
- [docs/开发说明.md](docs/开发说明.md) —— Win顺 的 C++ 插件形态与设置窗口机制、协议、代码结构、构建、验证（16 个场景）
- [docs/发布说明.md](docs/发布说明.md) —— 官方插件库提交流程与自检清单
- [ChangeLog.md](ChangeLog.md) —— 变更日志
- [docs/plugins.md](docs/plugins.md)、[docs/plugin.schema.json](docs/plugin.schema.json) —— 官方协议与清单 schema 副本

## 目录

```
src\           插件源码（main.cpp、siyuan.h/.cpp、version.rc）
third_party\   官方 C++ SDK winshun.h
tools\         protocol-test：按宿主协议跑一遍的验证工具
docs\          使用 / 开发 / 发布文档
tabortao.siyuan-search\   装进 Win顺 的插件文件夹（文件夹名 = 插件 id）
```

## 许可

MIT，见 [LICENSE](LICENSE)。作者：tabortao。