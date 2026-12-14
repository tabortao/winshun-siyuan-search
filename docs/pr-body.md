## 这个 PR 做什么

更新 `plugins/tabortao.siyuan-search.json` 到 0.4.2（该插件此前经 PR #78 首次收录为 0.4.1，本次是版本更新，只改这一个文件）。
仓库：https://github.com/tabortao/winshun-siyuan-search

在 Win顺 里输入 `siyuan 关键词`（或 `思源 关键词`）搜索思源笔记（SiYuan）的块与文档；Enter 用 `siyuan://blocks/<id>` 跳到那一块，Ctrl+Enter 复制正文，Shift+Enter 复制块引用。搜索以思源内核 HTTP API 为主、`siyuan.exe search` 为后备，端口 / token / 工作空间自动探测。

## 自查

- [x] 插件在我自己的公开仓库里，正式发布的 Release 上有 `<id>-<版本>.wsplugin`（用 [template/release.yml](https://github.com/LingCore/WinShun-plugins/blob/main/template/release.yml) 发最省事）
- [x] `plugins/<id>.json` 是 `python tools/entry.py <包的网址>` 生成的，或者从发布工作流的运行摘要里复制的，生成的字段没有手改
- [x] 这个 PR 只改了 `plugins/<id>.json`（老插件：只改了 `legacy/<id>/` 里的文件，并且升了 `version`）
- [x] 插件仓库里有 `README.md`：它做什么、要哪些权限、为什么要
- [x] 只申请用得到的权限；`network`、`processes`、`files:write` 等我在 README 里解释了
- [x] 我在 Win顺 里试过了（或用 `wsbench --plugin <文件夹> --query "..."`），能出结果、Enter 能用
- [x] `plugin.json` 里写了 `author` 和 `license`，代码我有权按这个许可证放出来

补充说明：

- Release 是正式发布（非 draft、非 prerelease），包由 `.github/workflows/release.yml` 在 windows-latest 上构建、跑离线测试后打包上传，构建记录见下。
- 条目由 `tools/entry.py` 对 Release 资产生成，`version`/`size`/`sha256`/`url` 都来自包本身；`review: unreviewed-native` 由工具按“含 exe/dll”自动加上。
- 0.4.1 起这个插件就是本机日常在用的版本；0.4.2 在本机跑通 `protocol-test` 22 个场景（含真实思源），并已装回本机插件目录。

## 权限

`network`、`processes`、`ui`、`files:read`（与 `plugin.json` 的 `permissions` 一致）。

| 权限 | 为什么需要 |
|---|---|
| `network` | 访问本机思源内核的 HTTP API（默认 `127.0.0.1` 上的端口，可改） |
| `processes` | 启动 `siyuan.exe search` 作为后备（只读查询，不写工作空间） |
| `ui` | 用 Win顺 主程序渲染插件自己的设置窗口 |
| `files:read` | 只读 `%USERPROFILE%\.config\siyuan\*` 与工作空间的 `conf\conf.json`，用于发现端口、token 与工作空间 |

## 0.4.2 改了什么

- 查找 `siyuan.exe` 只查 `%LOCALAPPDATA%` 与 `%PROGRAMFILES%`，删掉 C:–H: 盘扫描：不会再启动 U 盘或别人在盘根目录放的 exe。
- 从本机 `conf.json` 自动读到的 token 只发给本机地址（127.0.0.0/8、localhost、::1）；填了别的电脑地址时不发送。
- 命令行后备把搜索词放在 `--` 之后，以 `-` 开头的词不会被当成选项。
- 设置窗口版本号改为读 exe 自己的 VERSIONINFO；设置窗口与搜索线程共用的缓存加锁。

## 包与来源

- Release：https://github.com/tabortao/winshun-siyuan-search/releases/tag/v0.4.2
- 包：`tabortao.siyuan-search-0.4.2.wsplugin`，228,385 字节，SHA256 `122f88b823a7c166b05652ce2e5e709ff1240a6e2eb6ba0fbde5b1669f7616fe`
- 源码：tag `v0.4.2`，提交 `bde8f9d42000277b0ce2e97b6873dd44ea09ef8f`
- 构建记录：https://github.com/tabortao/winshun-siyuan-search/actions/runs/49187907273
- 依赖：仅系统自带 `WINHTTP.dll` / `KERNEL32.dll` / `WS2_32.dll`，C++17 静态 CRT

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

## 校验

`python tools/check.py --online tabortao.siyuan-search` → **0 处错误**，本条目关键字冲突警告 0 条（仅剩“未审核原生插件”的制度性提示）。
