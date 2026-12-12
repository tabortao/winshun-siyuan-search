<!-- 标题：新增 tabortao.siyuan-search（思源笔记搜索，未审核原生） -->

新增一个社区插件条目：`plugins/tabortao.siyuan-search.json`（只新增这一个文件，未改动其他条目）。

## 插件是什么

在 Win顺 里输入 `sy 关键词`（或 `sy关键词`）搜索思源笔记（SiYuan）的块与文档：Enter 用 `siyuan://blocks/<id>` 跳到那一块，Ctrl+Enter 复制正文，Shift+Enter 复制块引用，内容面板显示块全文。搜索以思源内核 API `POST /api/search/fullTextSearchBlock` 为主路径，不通时退回 `siyuan.exe search`（读工作空间数据库，思源没开也能搜）；端口、token、工作空间、CLI 路径自动探测，也可在插件自己的设置窗口里改（设置窗口由主程序 hostUi 渲染）。

## 包与来源

- 仓库（公开）：https://github.com/tabortao/winshun-siyuan-search
- Release：https://github.com/tabortao/winshun-siyuan-search/releases/tag/v0.3.0
- 资产：`tabortao.siyuan-search-0.3.0.wsplugin`，230,304 字节
- SHA256：`13766ac7812af15c24235224e5f75787ddf3e5e5ee3873b9078d5d84a2d5c36c`
- 包内：`plugin.json`、`siyuan-search.exe`、`README.md`

## 未审核原生插件

包里含编译好的 C++ exe（`siyuan-search.exe`，C++17，仅依赖系统 WINHTTP / KERNEL32 / WS2_32，未附带任何第三方 DLL），按规则以 `review: "unreviewed-native"` 收录。作者不主张已审核，也未标 `official`/`reviewed`。

插件只读访问思源：读取 `conf.json` 的 API token、读取工作空间数据库（命令行后备），不写笔记、不改配置、不启动思源进程常驻。声明权限：`network`（连本机内核 127.0.0.1）、`processes`（启动 `siyuan.exe` 做后备查询）、`ui`（设置窗口由主程序渲染）、`files:read`（只读 `~/.config/siyuan/*` 与工作空间 `conf.json`）。

## 生成的条目（`python tools/entry.py <资产URL> --category search --category productivity`）

```json
{
  "id": "tabortao.siyuan-search",
  "repo": "tabortao/winshun-siyuan-search",
  "autoUpdate": true,
  "review": "unreviewed-native",
  "categories": [
    "search",
    "productivity"
  ],
  "version": "0.3.0",
  "url": "https://github.com/tabortao/winshun-siyuan-search/releases/download/v0.3.0/tabortao.siyuan-search-0.3.0.wsplugin",
  "sha256": "13766ac7812af15c24235224e5f75787ddf3e5e5ee3873b9078d5d84a2d5c36c",
  "size": 230304,
  "name": {
    "zh": "思源笔记搜索",
    "en": "SiYuan search"
  },
  "description": {
    "zh": "输入 sy + 关键词搜思源笔记的块和文档，Enter 在思源里跳到那一块",
    "en": "Search SiYuan notes with sy + words; Enter jumps to the block in SiYuan"
  },
  "author": "tabortao",
  "license": "MIT",
  "homepage": "https://github.com/tabortao/winshun-siyuan-search",
  "keywords": [
    "sy"
  ],
  "permissions": [
    "processes",
    "ui",
    "network",
    "files:read"
  ],
  "runtime": {
    "mode": "resident",
    "program": "siyuan-search.exe"
  },
  "minWinShun": "0.25.0",
  "releaseDate": "2026-12-12T11:38:16Z",
  "dateAdded": "2026-12-12T11:42:17Z",
  "notes": {
    "zh": "`tabortao.siyuan-search` 0.3.0 —— 在 Win顺 里输入 `sy 关键词` 搜索思源笔记（SiYuan）的块与文档，Enter 在思源里跳到那一块。\n\n- 包名：`tabortao.siyuan-search-0.3.0.wsplugin`\n- 包大小：230,304 字节\n- SHA256：`13766ac7812af15c24235224e5f75787ddf3e5e5ee3873b9078d5d84a2d5c36c`\n- 运行环境：Windows x64，Win顺 ≥ 0.25.0；包内含 plugin.json、siyuan-search.exe 与 README.md；含未审核的原生 exe（`siyuan-search.exe`，C++17，仅依赖 WINHTTP / KERNEL32 / WS2_32）\n\n## 新增\n\n- 插件设置窗口：卡片上的「设置」按钮打开由 Win顺 主程序渲染的原生窗口，可读写六个配置项（搜索方式、思源地址、token、工作空间、siyuan.exe、最多结果数）。\n- 设置窗口显示当前生效的地址、token 来源（设置项或 `conf.json`）、工作空间与命令行路径，并提供「重置为自动」与「测试连接」（分别报告内核 API 与命令行的可用性和耗时）。\n- 结果列表末尾增加「设置」一行，任意结果行的右键菜单增加「设置」，都能直接打开设置窗口。\n- 项目结构整理：用户与开发文档归入 `docs/`，补充 `LICENSE`、`.gitignore` 与变更日志。\n\n## 变更\n\n- 配置项 `token` 的类型由 `password` 改为 `text`：Win顺 的 `updateSettings` 不允许写回 `password` 类型，改后设置窗口才能保存 token。\n- 搜索路径与结果行为不变：仍以思源内核 API `POST /api/search/fullTextSearchBlock` 为主路径、`siyuan.exe search` 为后备。\n\n## 说明\n\n本仓库的包内含编译后的 exe，按官方规则以**未审核原生插件**（`unreviewed-native`）收录；插件只读访问思源：读取 `conf.json` 的 API token、读取工作空间数据库（命令行后备），不修改笔记、不改配置、不启动思源。\n\n权限：`network`（连本机思源内核 127.0.0.1）、`processes`（启动 `siyuan.exe` 做命令行后备）、`ui`（设置窗口由主程序渲染）、`files:read`（只读 `~/.config/siyuan/*` 与工作空间的 `conf.json`）。",
    "en": "`tabortao.siyuan-search` 0.3.0 —— 在 Win顺 里输入 `sy 关键词` 搜索思源笔记（SiYuan）的块与文档，Enter 在思源里跳到那一块。\n\n- 包名：`tabortao.siyuan-search-0.3.0.wsplugin`\n- 包大小：230,304 字节\n- SHA256：`13766ac7812af15c24235224e5f75787ddf3e5e5ee3873b9078d5d84a2d5c36c`\n- 运行环境：Windows x64，Win顺 ≥ 0.25.0；包内含 plugin.json、siyuan-search.exe 与 README.md；含未审核的原生 exe（`siyuan-search.exe`，C++17，仅依赖 WINHTTP / KERNEL32 / WS2_32）\n\n## 新增\n\n- 插件设置窗口：卡片上的「设置」按钮打开由 Win顺 主程序渲染的原生窗口，可读写六个配置项（搜索方式、思源地址、token、工作空间、siyuan.exe、最多结果数）。\n- 设置窗口显示当前生效的地址、token 来源（设置项或 `conf.json`）、工作空间与命令行路径，并提供「重置为自动」与「测试连接」（分别报告内核 API 与命令行的可用性和耗时）。\n- 结果列表末尾增加「设置」一行，任意结果行的右键菜单增加「设置」，都能直接打开设置窗口。\n- 项目结构整理：用户与开发文档归入 `docs/`，补充 `LICENSE`、`.gitignore` 与变更日志。\n\n## 变更\n\n- 配置项 `token` 的类型由 `password` 改为 `text`：Win顺 的 `updateSettings` 不允许写回 `password` 类型，改后设置窗口才能保存 token。\n- 搜索路径与结果行为不变：仍以思源内核 API `POST /api/search/fullTextSearchBlock` 为主路径、`siyuan.exe search` 为后备。\n\n## 说明\n\n本仓库的包内含编译后的 exe，按官方规则以**未审核原生插件**（`unreviewed-native`）收录；插件只读访问思源：读取 `conf.json` 的 API token、读取工作空间数据库（命令行后备），不修改笔记、不改配置、不启动思源。\n\n权限：`network`（连本机思源内核 127.0.0.1）、`processes`（启动 `siyuan.exe` 做命令行后备）、`ui`（设置窗口由主程序渲染）、`files:read`（只读 `~/.config/siyuan/*` 与工作空间的 `conf.json`）。"
  }
}
```

## 校验

- `python tools/entry.py …`：通过，写出 `plugins/tabortao.siyuan-search.json`（未手工改 hash）
- `python tools/check.py --online tabortao.siyuan-search`：**0 处错误**；与本条目相关的警告两条：关键字 `sy` 与 `anghost.translate` 撞车（用户可在设置里改）、未审核原生插件的既有提示
- 包已回下载核对：HTTP 200、230,304 字节、SHA256 与条目一致；解压含 `plugin.json`/`siyuan-search.exe`/`README.md`
- 插件侧验证：自带的协议测试 16 个场景全部通过；exe 版本信息 0.3.0
