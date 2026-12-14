更新 `plugins/tabortao.siyuan-search.json` 到 0.4.2（只改这一个文件，未动其他条目）。该插件已在 PR #78 首次收录（0.4.1），本次是版本更新。

## 插件是什么

在 Win顺 里输入 `siyuan 关键词`（或 `思源 关键词`）搜索思源笔记（SiYuan）的块与文档：Enter 用 `siyuan://blocks/<id>` 跳到那一块，Ctrl+Enter 复制正文，Shift+Enter 复制块引用 `((块ID "标题"))`，内容面板显示块全文。老写法 `sy 关键词` 仍可用，但 `sy` 不再占用关键字（`siyuanapi`、`system` 这类输入不会被抢走）。

## 0.4.2 改了什么

修复 6 个问题，其中前三条与安全直接相关：

- 查找 `siyuan.exe` 只查 `%LOCALAPPDATA%` 与 `%PROGRAMFILES%`，删掉了 C:–H: 盘扫描：插着 U 盘、或别人能在某个盘根目录建文件夹时，不会再启动那里的 exe。
- 从本机 `conf.json` 自动读到的 API token 只发给本机地址（127.0.0.0/8、localhost、::1）；填了别的电脑的地址时不再发送。
- 命令行后备把搜索词放在 `--` 之后，以 `-` 开头的词不会被当成选项。
- 设置窗口的版本号改为读 exe 自己的 VERSIONINFO，不再停留在旧号。
- 设置窗口线程与搜索线程共用的连接缓存加锁，两者同时使用不再有数据竞争。
- 插件库的“更新内容”改为简短中英双语，且不再写会过期的包大小。

## 权限与理由

| 权限 | 为什么需要 |
|---|---|
| `network` | 访问本机思源内核的 HTTP API（默认 `127.0.0.1` 上的端口，可改） |
| `processes` | 启动 `siyuan.exe search` 作为后备（只读查询，不写工作空间） |
| `ui` | 用 Win顺 主程序渲染插件自己的设置窗口 |
| `files:read` | 只读 `%USERPROFILE%\.config\siyuan\*` 与工作空间的 `conf\conf.json`，用于发现端口、token 与工作空间 |

## 联网与数据

只与**本机**通信，不连任何外部服务器：内核 API（`POST /api/search/fullTextSearchBlock`、`/api/notebook/lsNotebooks`、`/api/system/version`，请求头带思源的 `Authorization: Token`）与本机 `siyuan.exe` 的 `search`/`sql` 子命令。

## 包与来源

- Release：https://github.com/tabortao/winshun-siyuan-search/releases/tag/v0.4.2
- 包：`tabortao.siyuan-search-0.4.2.wsplugin`，228,385 字节
- SHA256：`122f88b823a7c166b05652ce2e5e709ff1240a6e2eb6ba0fbde5b1669f7616fe`
- 源码：tag `v0.4.2`，提交 `bde8f9d42000277b0ce2e97b6873dd44ea09ef8f`
- 构建：GitHub Actions（`.github/workflows/release.yml`，windows-latest + MSVC + CMake + Ninja），构建记录 https://github.com/tabortao/winshun-siyuan-search/actions/runs/49187907273
- 本地等价构建：`build.bat`；测试：`protocol-test` 22 个场景全通过（其中 `--offline` 4 项在 CI 跑）

## 条目 JSON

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
  "version": "0.4.2",
  "url": "https://github.com/tabortao/winshun-siyuan-search/releases/download/v0.4.2/tabortao.siyuan-search-0.4.2.wsplugin",
  "sha256": "122f88b823a7c166b05652ce2e5e709ff1240a6e2eb6ba0fbde5b1669f7616fe",
  "size": 228385,
  "name": {
    "zh": "思源笔记搜索",
    "en": "SiYuan search"
  },
  "description": {
    "zh": "输入 siyuan / 思源 + 关键词搜思源笔记的块和文档，Enter 在思源里跳到那一块",
    "en": "Search SiYuan notes with siyuan / 思源 + words; Enter jumps to the block in SiYuan"
  },
  "author": "tabortao",
  "license": "MIT",
  "homepage": "https://github.com/tabortao/winshun-siyuan-search",
  "keywords": [
    "siyuan",
    "思源"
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
  "releaseDate": "2026-12-14T00:53:37Z",
  "dateAdded": "2026-12-12T11:42:17Z",
  "notes": {
    "zh": "修复 6 个问题：\n\n- 查找 `siyuan.exe` 只查 `%LOCALAPPDATA%` 与 `%PROGRAMFILES%`，不再扫 C:–H: 盘，避免跑到别人或 U 盘上的程序。\n- 从 `conf.json` 自动读到的 token 只发给本机地址；填别的电脑地址时不发送。\n- 命令行后备把搜索词放在 `--` 之后，以 `-` 开头的词不会再被当成选项。\n- 设置窗口的版本号改为读 exe 自己的版本信息，不再停留在旧号。\n- 设置窗口与搜索线程的连接缓存加锁，两者同时使用不再有数据竞争。\n- 插件库的更新说明改为中英文分开、只写改动。",
    "en": "Fix 6 issues:\n\n- `siyuan.exe` is now looked for only in `%LOCALAPPDATA%` and `%PROGRAMFILES%`; the C:–H: drive scan is gone, so it cannot run a program from some other folder or a USB stick.\n- A token read from `conf.json` is sent only to this machine; with another computer's address filled in it is not sent.\n- The CLI fallback puts the search words after `--`, so words starting with `-` are no longer taken as options.\n- The settings window reads its version from the exe's own version resource instead of a stale constant.\n- The connection cache shared by the settings window and the search thread is now locked.\n- The update notes in the plugin library are split into Chinese and English and list only what changed."
  }
}
```

## 未审核原生

包内含 `siyuan-search.exe`（C++17，静态 CRT，仅依赖 `WINHTTP.dll` / `KERNEL32.dll` / `WS2_32.dll`），`entry.py` 已自动标上 `review: "unreviewed-native"`。源码公开、带 MIT 许可证、构建记录在 Actions 上可查；这只是未审核标记，不代表安全认证。

## 校验

`python tools/check.py --online tabortao.siyuan-search` → **0 处错误**，本条目关键字冲突警告 0 条（仅剩“未审核原生插件”的制度性提示）。
