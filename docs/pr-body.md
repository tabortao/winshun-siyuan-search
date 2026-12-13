新增一个社区插件条目：`plugins/tabortao.siyuan-search.json`（只新增这一个文件，未改动其他条目）。

## 插件是什么

在 Win顺 里输入 `siyuan 关键词`（或 `思源 关键词`）搜索思源笔记（SiYuan）的块与文档：Enter 用 `siyuan://blocks/<id>` 跳到那一块，Ctrl+Enter 复制正文，Shift+Enter 复制块引用 `((块ID "标题"))`，内容面板显示块全文。
老写法 `sy 关键词`、`sy关键词` 仍然可用，`sy` 只是代码里的私有别名、不再进 keywords，因此不会和其它插件的关键字撞车；`siyuanapi`、`system`、`sys` 这类输入不会被抢走。

搜索以思源内核 API `POST /api/search/fullTextSearchBlock` 为主路径，不通时退回 `siyuan.exe search`（读工作空间数据库，思源没开也能搜）；端口、token、工作空间与 CLI 路径自动探测，也可在插件自己的设置窗口里改、重置或测试连接。

## 权限（四项，逐条说明为什么需要）

- [x] `network` —— 访问**本机**思源内核的 HTTP API（默认 `127.0.0.1`）
- [x] `processes` —— 启动 `siyuan.exe` 作为搜索后备（只读查询，不写工作空间）
- [x] `ui` —— 用 Win顺 主程序渲染插件自己的设置窗口
- [x] `files:read` —— 只读 `%USERPROFILE%\.config\siyuan\*` 与 `%USERPROFILE%\SiYuan\conf\conf.json`，用来发现端口与 token

## 联网地址与发送内容

只连**本机**，不连任何外部服务器：

| 目标 | 地址 | 发送的内容 |
|---|---|---|
| 思源内核 HTTP API | `http://127.0.0.1:<端口>`（自动探测，默认候选 6806） | `POST /api/search/fullTextSearchBlock`（搜索词）、`POST /api/notebook/lsNotebooks`、`POST /api/system/version`（测试连接）；请求头带思源自己的 `Authorization: Token` |
| `siyuan.exe` 命令行 | 本机可执行文件，`CreateProcessW` 调用 | 参数 `search <搜索词> -w <工作空间> -f json`（后备搜索）、`sql <只读语句>`（测试连接）；不联网 |

不发送遥测，不上传笔记内容，不写工作空间。

## 源码与构建

- 源码仓库（公开，Issues 开着）：https://github.com/tabortao/winshun-siyuan-search
- 源码标签：`v0.4.1`，提交 `89fe0ed`
- 构建方式：GitHub Actions（`.github/workflows/release.yml`，windows-latest + MSVC + CMake + Ninja）从该标签构建、跑离线测试、打包并附到 Release；本地等价命令是 `build.bat`
- 构建记录（绿）：https://github.com/tabortao/winshun-siyuan-search/actions/runs/49055517998
- 许可证：MIT

## 包

- 包名：`tabortao.siyuan-search-0.4.1.wsplugin`
- 大小：225,483 字节
- SHA256：`214c35c29e03c230bcc911272a2e0e806edd7f403e714cf93a3cc0a977998602`
- 下载：https://github.com/tabortao/winshun-siyuan-search/releases/download/v0.4.1/tabortao.siyuan-search-0.4.1.wsplugin
- 包内含未审核的原生 exe（`siyuan-search.exe`，C++17，仅依赖系统自带 WINHTTP / KERNEL32 / WS2_32），因此按官方规则标注 `review: "unreviewed-native"`。托管源码、构建日志与哈希都不等于代码审核，本条目不声称已审核或安全认证。

## 条目 JSON（`tools/entry.py` 生成，未手改）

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
  "version": "0.4.1",
  "url": "https://github.com/tabortao/winshun-siyuan-search/releases/download/v0.4.1/tabortao.siyuan-search-0.4.1.wsplugin",
  "sha256": "214c35c29e03c230bcc911272a2e0e806edd7f403e714cf93a3cc0a977998602",
  "size": 225483,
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
  "releaseDate": "2026-12-13T02:17:56Z",
  "dateAdded": "2026-12-12T11:42:17Z",
  "notes": {
    "zh": "`tabortao.siyuan-search` 0.4.1 —— 在 Win顺 里输入 `siyuan 关键词`（或 `思源 关键词`，老写法 `sy 关键词` 也行）搜索思源笔记（SiYuan）的块与文档，Enter 在思源里跳到那一块。\n\n- 包名：`tabortao.siyuan-search-0.4.1.wsplugin`\n- 包大小：232,739 字节\n- 包内：`plugin.json`、`siyuan-search.exe`、`README.md`、`icon.png`\n- 运行环境：Windows x64，Win顺 ≥ 0.25.0；含未审核的原生 exe（C++17，仅依赖 WINHTTP / KERNEL32 / WS2_32）\n\n## 变更\n\n- 打包恢复 zip 压缩：安装包从 483,160 字节回落到 232,739 字节（0.4.0 为对齐官方 `tools/build.py` 的存储模式，470 KB 的 exe 被原样放进包里）。\n- 插件图标重新量化验证后保持 256×256、1,682 字节，透明通道与视觉不变。\n- 版本升到 0.4.1，`plugin.json` 与 exe 版本信息一致。\n\n## 功能（与 0.4.0 相同）\n\n- 触发词 `siyuan` / `思源`，老写法 `sy` 仍可用；`siyuanapi`、`system` 这类输入不会被抢走。\n- 搜索以思源内核 API 为主、`siyuan.exe search` 为后备，端口 / token / 工作空间自动探测。\n- Enter 打开 `siyuan://blocks/<id>`，Ctrl+Enter 复制正文，Shift+Enter 复制块引用。\n- 插件自己的设置窗口：六个配置项、当前生效值、重置、测试连接。\n\n## 说明\n\n本包含编译好的原生 exe，按官方规则以“未审核原生插件”收录（`review: unreviewed-native`）。源码、许可证、构建记录都在仓库里，但托管源码与构建日志不等于代码审核。\n## 源码与构建\n\n- 源码标签：`v0.4.1`，提交 `89fe0ed93438cc6538f1ad4071c6d4147fac8584`\n- 构建：GitHub Actions（本仓库 `.github/workflows/release.yml`，windows-latest + MSVC + CMake + Ninja）\n- 构建记录：https://github.com/tabortao/winshun-siyuan-search/actions/runs/49055517998\n- 本地等价构建：`build.bat`（CMake + MSVC）；测试 `build/bin/protocol-test.exe tabortao.siyuan-search`\n- 包：`tabortao.siyuan-search-0.4.1.wsplugin`，sha256 `214c35c29e03c230bcc911272a2e0e806edd7f403e714cf93a3cc0a977998602`",
    "en": "`tabortao.siyuan-search` 0.4.1 —— 在 Win顺 里输入 `siyuan 关键词`（或 `思源 关键词`，老写法 `sy 关键词` 也行）搜索思源笔记（SiYuan）的块与文档，Enter 在思源里跳到那一块。\n\n- 包名：`tabortao.siyuan-search-0.4.1.wsplugin`\n- 包大小：232,739 字节\n- 包内：`plugin.json`、`siyuan-search.exe`、`README.md`、`icon.png`\n- 运行环境：Windows x64，Win顺 ≥ 0.25.0；含未审核的原生 exe（C++17，仅依赖 WINHTTP / KERNEL32 / WS2_32）\n\n## 变更\n\n- 打包恢复 zip 压缩：安装包从 483,160 字节回落到 232,739 字节（0.4.0 为对齐官方 `tools/build.py` 的存储模式，470 KB 的 exe 被原样放进包里）。\n- 插件图标重新量化验证后保持 256×256、1,682 字节，透明通道与视觉不变。\n- 版本升到 0.4.1，`plugin.json` 与 exe 版本信息一致。\n\n## 功能（与 0.4.0 相同）\n\n- 触发词 `siyuan` / `思源`，老写法 `sy` 仍可用；`siyuanapi`、`system` 这类输入不会被抢走。\n- 搜索以思源内核 API 为主、`siyuan.exe search` 为后备，端口 / token / 工作空间自动探测。\n- Enter 打开 `siyuan://blocks/<id>`，Ctrl+Enter 复制正文，Shift+Enter 复制块引用。\n- 插件自己的设置窗口：六个配置项、当前生效值、重置、测试连接。\n\n## 说明\n\n本包含编译好的原生 exe，按官方规则以“未审核原生插件”收录（`review: unreviewed-native`）。源码、许可证、构建记录都在仓库里，但托管源码与构建日志不等于代码审核。\n## 源码与构建\n\n- 源码标签：`v0.4.1`，提交 `89fe0ed93438cc6538f1ad4071c6d4147fac8584`\n- 构建：GitHub Actions（本仓库 `.github/workflows/release.yml`，windows-latest + MSVC + CMake + Ninja）\n- 构建记录：https://github.com/tabortao/winshun-siyuan-search/actions/runs/49055517998\n- 本地等价构建：`build.bat`（CMake + MSVC）；测试 `build/bin/protocol-test.exe tabortao.siyuan-search`\n- 包：`tabortao.siyuan-search-0.4.1.wsplugin`，sha256 `214c35c29e03c230bcc911272a2e0e806edd7f403e714cf93a3cc0a977998602`"
  }
}
```

## 校验

```
$ python tools/check.py --online tabortao.siyuan-search
检查了 62 个条目、3 个老插件：0 处有错误，13 条警告
```

与本条目相关的“关键字撞车”警告为 **0** 条（原 `sy` 关键字已改为 `siyuan` + `思源`）。插件自身测试：`protocol-test` 22 个场景全部通过，其中 `--offline` 的 4 项不依赖思源，CI 每次发布都跑；`plugin.json` 过官方 schema 0 错误。
