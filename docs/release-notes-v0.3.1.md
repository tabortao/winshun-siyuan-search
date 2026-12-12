# v0.3.1

`tabortao.siyuan-search` 0.3.1 —— 在 Win顺 里输入 `siyuan 关键词`（或 `思源 关键词`，老写法 `sy 关键词` 也行）搜索思源笔记（SiYuan）的块与文档，Enter 在思源里跳到那一块。

- 包名：`tabortao.siyuan-search-0.3.1.wsplugin`
- 包大小：230,968 字节
- SHA256：`bedf1738659eeff61353aa4c46492906354b0ab95214ec6b5c1d54080d713c7e`
- 包内：`plugin.json`、`siyuan-search.exe`、`README.md`
- 运行环境：Windows x64，Win顺 ≥ 0.25.0；含未审核的原生 exe（C++17，仅依赖 WINHTTP / KERNEL32 / WS2_32）

## 新增

- 新增 `siyuan` 与 `思源` 触发词，支持 `siyuan 关键词`、`思源 关键词` 以及不带空格的 `siyuan关键词`、`思源关键词`。
- 设置窗口增加「怎么用」说明，列出全部触发词与结果行按键。

## 变更

- 清单里的 `keywords` 改为 `siyuan` 与 `思源`；`sy` 不再作为关键字，改为仅在代码里识别的私有别名，老写法 `sy 关键词`、`sy关键词` 保持兼容。
- 插件描述与各处文档统一改为新的触发词。

## 说明

`siyuanapi`、`siyuans`、`system`、`sys` 这类输入不会被新触发词抢走：中文紧邻触发只在触发词紧跟中文字符时命中，其余情况请用关键字模式（例如 `siyuan docker`）。

本包内含编译后的 exe，按官方规则以**未审核原生插件**（`unreviewed-native`）收录；插件只读访问思源：读取 `conf.json` 的 API token、读取工作空间数据库（命令行后备），不修改笔记、不改配置、不启动思源。

权限：`network`（连本机思源内核 127.0.0.1）、`processes`（启动 `siyuan.exe` 做命令行后备）、`ui`（设置窗口由主程序渲染）、`files:read`（只读 `~/.config/siyuan/*` 与工作空间的 `conf.json`）。