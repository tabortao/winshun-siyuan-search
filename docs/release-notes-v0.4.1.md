# v0.4.1

`tabortao.siyuan-search` 0.4.1 —— 在 Win顺 里输入 `siyuan 关键词`（或 `思源 关键词`，老写法 `sy 关键词` 也行）搜索思源笔记（SiYuan）的块与文档，Enter 在思源里跳到那一块。

- 包名：`tabortao.siyuan-search-0.4.1.wsplugin`
- 包大小：232,739 字节
- 包内：`plugin.json`、`siyuan-search.exe`、`README.md`、`icon.png`
- 运行环境：Windows x64，Win顺 ≥ 0.25.0；含未审核的原生 exe（C++17，仅依赖 WINHTTP / KERNEL32 / WS2_32）

## 变更

- 打包恢复 zip 压缩：安装包从 483,160 字节回落到 232,739 字节（0.4.0 为对齐官方 `tools/build.py` 的存储模式，470 KB 的 exe 被原样放进包里）。
- 插件图标重新量化验证后保持 256×256、1,682 字节，透明通道与视觉不变。
- 版本升到 0.4.1，`plugin.json` 与 exe 版本信息一致。

## 功能（与 0.4.0 相同）

- 触发词 `siyuan` / `思源`，老写法 `sy` 仍可用；`siyuanapi`、`system` 这类输入不会被抢走。
- 搜索以思源内核 API 为主、`siyuan.exe search` 为后备，端口 / token / 工作空间自动探测。
- Enter 打开 `siyuan://blocks/<id>`，Ctrl+Enter 复制正文，Shift+Enter 复制块引用。
- 插件自己的设置窗口：六个配置项、当前生效值、重置、测试连接。

## 说明

本包含编译好的原生 exe，按官方规则以“未审核原生插件”收录（`review: unreviewed-native`）。源码、许可证、构建记录都在仓库里，但托管源码与构建日志不等于代码审核。