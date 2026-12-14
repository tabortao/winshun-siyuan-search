修复 6 个问题：

- 查找 `siyuan.exe` 只查 `%LOCALAPPDATA%` 与 `%PROGRAMFILES%`，不再扫 C:–H: 盘，避免跑到别人或 U 盘上的程序。
- 从 `conf.json` 自动读到的 token 只发给本机地址；填别的电脑地址时不发送。
- 命令行后备把搜索词放在 `--` 之后，以 `-` 开头的词不会再被当成选项。
- 设置窗口的版本号改为读 exe 自己的版本信息，不再停留在旧号。
- 设置窗口与搜索线程的连接缓存加锁，两者同时使用不再有数据竞争。
- 插件库的更新说明改为中英文分开、只写改动。

Fix 6 issues:

- `siyuan.exe` is now looked for only in `%LOCALAPPDATA%` and `%PROGRAMFILES%`; the C:–H: drive scan is gone, so it cannot run a program from some other folder or a USB stick.
- A token read from `conf.json` is sent only to this machine; with another computer's address filled in it is not sent.
- The CLI fallback puts the search words after `--`, so words starting with `-` are no longer taken as options.
- The settings window reads its version from the exe's own version resource instead of a stale constant.
- The connection cache shared by the settings window and the search thread is now locked.
- The update notes in the plugin library are split into Chinese and English and list only what changed.
