# 思源笔记搜索（tabortao.siyuan-search）

在 [Win顺](https://github.com/LingCore/WinShun) 里输入 `siyuan 关键词`（或 `思源 关键词`，老写法 `sy 关键词` 也可以），直接搜索思源笔记（SiYuan）的块与文档；Enter 在思源里跳到那一块。

## 怎么用

| 输入 | 说明 |
|---|---|
| `siyuan 项目管理` / `思源 项目管理` | 关键字触发：触发词 + 空格 + 关键词 |
| `siyuan项目管理` / `思源项目管理` | 触发词紧跟中文时由正则触发 |
| `sy 项目管理` / `sy项目管理` | 老写法，仍然可用 |

`siyuanapi`、`siyuans`、`system`、`sys` 这类输入不会被抢走。

结果列表：标题是命中的块正文，第二行是「文档 · 笔记本 · 更新时间」。

| 按键 | 做什么 |
|---|---|
| `Enter` | 用 `siyuan://blocks/<块 ID>` 在思源里打开并定位到这一块 |
| `Ctrl+Enter` | 复制该块正文（纯文本，去掉高亮标记） |
| `Shift+Enter` | 复制块引用 `((块ID "标题"))` |
| 内容面板 | 选中结果时显示块全文（details） |

结果列表最后一行「思源笔记设置」、任意结果行右键的「设置」、插件卡片上的「设置」按钮，都能打开插件自己的设置窗口：可以改搜索方式、思源地址、API token、工作空间、`siyuan.exe` 路径、最多结果数，还能「重置为自动」和「测试连接」（分别报告内核 API 与命令行的可用性和耗时）。

## 搜索怎么走

1. **主路径**：思源内核 HTTP API `POST /api/search/fullTextSearchBlock`（只读）。
2. **后备**：`siyuan.exe search -w <工作空间> -f json -- <关键词>`，直接读工作空间数据库，思源没开时也能搜；搜索词放在 `--` 之后，以 `-` 开头的词不会被当成选项。
3. **自动探测**：内核端口（`~/.config/siyuan/port.json` 里活着的进程端口，再试 6806）、token（`<工作空间>/conf/conf.json` 的 `api.token`）、工作空间（`~/.config/siyuan/workspace.json`）、`siyuan.exe`（PATH、`%LOCALAPPDATA%\Programs\SiYuan`、`%PROGRAMFILES%\SiYuan` —— 不扫盘符，`D:` 这类盘上的同名目录不会被启动）。也可以在上面的设置窗口里手工指定，填了就优先。

搜索范围是块的全文索引，不搜附件/PDF 内容，不支持查询语法。

## 权限与用途

| 权限 | 为什么需要 |
|---|---|
| `network` | 访问本机思源内核的 HTTP API（默认 `127.0.0.1` 上的端口，可改） |
| `processes` | 启动 `siyuan.exe` 作为搜索后备（只读查询，不写工作空间） |
| `ui` | 用 Win顺 主程序渲染插件自己的设置窗口 |
| `files:read` | 只读 `%USERPROFILE%\.config\siyuan\*` 与 `%USERPROFILE%\SiYuan\conf\conf.json`，用来发现端口和 token |

## 联网连到哪里、发什么

插件只和**本机的思源内核**说话，不连任何外部服务器：

| 目标 | 地址 | 发送的内容 |
|---|---|---|
| 思源内核 HTTP API | `http://127.0.0.1:<端口>`（端口自动探测，默认候选 6806；也可在设置里填别的地址） | `POST /api/search/fullTextSearchBlock`（搜索词）、`POST /api/notebook/lsNotebooks`（取笔记本名）、`POST /api/system/version`（测试连接）；请求头带思源的 `Authorization: Token` |
| 思源命令行 | 本机 `siyuan.exe`（`search`/`sql` 子命令） | 关键词、工作空间路径；stdout 里的 JSON 结果 |

填了别的电脑的地址时，**从本机 `conf.json` 读到的 token 不会发过去**（只有自己填的 token 才会发到那个地址）——
换机器请在那个地址对应的思源里复制 token 填进来。

没有任何遥测、没有更新检查、不向作者或第三方发送数据。

## 源码版本与构建方式

- 源码：https://github.com/tabortao/winshun-siyuan-search （MIT）
- 本包对应的源码版本：tag `v0.4.2`，提交见该 tag 指向的 commit
- 构建方式：GitHub Actions 在 `windows-latest` 上从该 tag 构建（`.github/workflows/release.yml`），
  本地等价步骤见仓库 `build.bat`：`cmake -S . -B build -G Ninja` + MSVC（C++17），
  产物 `siyuan-search.exe`；测试用 `build\bin\protocol-test.exe <插件文件夹>`（`--offline` 为不依赖思源的离线检查）

## 要求与来源

- Windows x64，Win顺 ≥ 0.25.0
- 插件内含编译好的原生 exe（C++17，`siyuan-search.exe`），仅依赖系统自带的 `WINHTTP.dll` / `KERNEL32.dll` / `WS2_32.dll`
- 完整文档：https://github.com/tabortao/winshun-siyuan-search/tree/main/docs
- 许可证：MIT（仓库根目录 `LICENSE`）
