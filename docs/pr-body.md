# PR 标题

新增 tabortao.siyuan-search（思源笔记搜索，未审核原生）

# PR 正文

新增一个社区插件条目：`plugins/tabortao.siyuan-search.json`（仅新增这一个文件）。

## 插件是什么

在 Win顺 里输入 `sy 关键词`（或 `sy关键词`）搜索思源笔记（SiYuan）的块与文档：Enter 用 `siyuan://blocks/<id>` 跳到那一块，Ctrl+Enter 复制正文，Shift+Enter 复制块引用，内容面板可看全文。搜索以思源内核 API `POST /api/search/fullTextSearchBlock` 为主路径，不通时退回 `siyuan.exe search`（读工作空间数据库，思源没开也能搜）；端口、token、工作空间、CLI 路径都自动探测，也可在插件自己的设置窗口里改。

## 包与来源

- 仓库：https://github.com/tabortao/winshun-siyuan-search（公开，Issues 打开）
- Release：https://github.com/tabortao/winshun-siyuan-search/releases/tag/v0.3.0 （正式发布，非草稿/预发布）
- 包：`tabortao.siyuan-search-0.3.0.wsplugin`，228,594 字节
- SHA256：`9a8c492407e4e67021a812fd5347315b4ccc8fb188fd1f6e373d09f67a463ef5`

## 未审核原生

包内含编译后的 `siyuan-search.exe`（C++17，MSVC 编译，仅依赖系统 DLL：WINHTTP / KERNEL32 / WS2_32），按规则应带 `review: "unreviewed-native"`，条目里已带该标记。源码在同一仓库 `src/`，`build.bat` 可复现构建。

## 权限与行为

- `network`：只连本机思源内核（默认从 `~/.config/siyuan/port.json` 探测端口，常见 6806/8263）
- `processes`：命令行后备启动 `siyuan.exe`
- `ui`：设置窗口由 Win顺 主程序渲染
- `files:read`：只读 `~/.config/siyuan/*` 与工作空间 `conf.json` 里的 API token
- 只读：不写笔记、不改思源配置、不启动思源；不发任何数据到外部服务

## 条目 JSON 内容（即本次新增文件）

```json
{
  "id": "tabortao.siyuan-search",
  "repo": "tabortao/winshun-siyuan-search",
  "autoUpdate": true,
  "review": "unreviewed-native",
  "categories": ["search", "productivity"],
  "version": "0.3.0",
  "url": "https://github.com/tabortao/winshun-siyuan-search/releases/download/v0.3.0/tabortao.siyuan-search-0.3.0.wsplugin",
  "sha256": "9a8c492407e4e67021a812fd5347315b4ccc8fb188fd1f6e373d09f67a463ef5",
  "size": 228594,
  "name": {"zh": "思源笔记搜索", "en": "SiYuan search"},
  "description": {
    "zh": "输入 sy + 关键词搜思源笔记的块和文档，Enter 在思源里跳到那一块",
    "en": "Search SiYuan notes with sy + words; Enter jumps to the block in SiYuan"
  },
  "author": "tabortao",
  "license": "MIT",
  "homepage": "https://github.com/tabortao/winshun-siyuan-search",
  "keywords": ["sy"],
  "permissions": ["processes", "ui", "network", "files:read"],
  "runtime": {"mode": "resident", "program": "siyuan-search.exe"},
  "minWinShun": "0.25.0",
  "dateAdded": "2026-12-12T10:14:18Z"
}
```

> **注意**：上面的条目缺 `releaseDate`（由 `tools/entry.py` 从 Release 的 `published_at` 取）。Release 建好后请在该工具仓库里重跑一次生成正式条目：
> `python tools/entry.py https://github.com/tabortao/winshun-siyuan-search/releases/download/v0.3.0/tabortao.siyuan-search-0.3.0.wsplugin --category search --category productivity`
> 除 `releaseDate`（以及可选的 `notes`）外，其余字段都由官方 `check.fields_of()` 从包内真实数据算出，与预生成的一致。

## 校验

- `plugin.json`：官方 `schema/plugin.schema.json` 校验 0 错误
- 插件自测：`protocol-test` 16 个场景全 PASS（关键字 / 中文 / 无空格正则触发 / 空关键词 / 无结果 / CLI 后备 / 连不上 / token 错 / 三个动作 / details / 设置窗口 / 保存 / 重置 / 测试连接 / 入口行）
- 构建：MSVC 2022 + CMake 从零构建 0 error 0 warning
- 条目字段：用官方 `check.check_entry_fields()` 校验（除上述 `releaseDate` 缺口外无错误）