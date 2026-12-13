# v0.4.0

`tabortao.siyuan-search` 0.4.0 —— 在 Win顺 里输入 `siyuan 关键词`（或 `思源 关键词`，老写法 `sy 关键词` 也行）搜索思源笔记（SiYuan）的块与文档，Enter 在思源里跳到那一块。

## 新增

- GitHub Actions 自动构建与发布：推 `v<版本>` 标签即构建、跑离线测试、打包 `.wsplugin` 并附到该标签的 Release。
- 离线测试模式（`protocol-test --offline`）：不装思源也能验证清单、触发词正则、文本处理与协议握手。
- 插件图标 `icon.png`，清单里已声明。

## 变更

- 打包改用仓库内 `tools/pack.py`，按官方 `tools/build.py` 的规则产出包，并用官方 `check.py` 校验。
- 插件包内 README 补齐联网地址与发送内容、源码版本、构建方式三节。
- 版本升到 0.4.0（清单与 exe 版本信息一致）。

## 说明

本包内含编译后的 exe，按官方规则以**未审核原生插件**（`unreviewed-native`）收录。插件只读访问思源：读取 `conf.json` 的 API token、读取工作空间数据库（命令行后备），不修改笔记、不改配置、不启动思源；联网只连本机 `127.0.0.1` 上的思源内核，没有任何遥测。

权限：`network`（连本机内核）、`processes`（启动 `siyuan.exe` 做后备查询）、`ui`（设置窗口由主程序渲染）、`files:read`（只读 `~/.config/siyuan/*` 与工作空间 `conf.json`）。