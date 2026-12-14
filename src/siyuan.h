// siyuan.h — talking to SiYuan (思源笔记) from the Win顺 plugin.
//
// Two read-only ways in, the same order the plugin uses:
//   1. the kernel's HTTP API, POST /api/search/fullTextSearchBlock;
//   2. the CLI that ships with SiYuan, `siyuan search <words> -w <workspace>
//      -f json`, which reads the workspace database directly and therefore
//      still works while SiYuan is closed.
//
// Nothing here writes to the workspace, edits conf.json or starts SiYuan.
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

// Before winshun.h (which brings in <windows.h>): a later <winsock2.h> would
// collide with the old <winsock.h>, and windows.h keeps the first one it sees.
#include <winsock2.h>
#include <ws2tcpip.h>

#include <optional>
#include <string>
#include <vector>

#include "winshun.h"

namespace sy {

enum class Kind { None, Unreachable, Auth, Api, Cli, All, Cancelled };

struct Error {
    Kind kind = Kind::None;
    std::string title;
    std::string detail;
    std::vector<Error> errors; // the attempts behind an Error::All
};

// Where the kernel, the token, the workspace and the CLI were found.
struct Conn {
    std::string base;       // http://127.0.0.1:8263 — empty when none answers
    bool explicitBase = false;
    std::string explicitAddress; // what the user typed, for the error message
    std::string token;
    bool explicitToken = false; // the token setting had a value (else conf.json)
    std::string workspace;
    std::string cli;
    bool hasBase() const { return !base.empty(); }
    bool hasCli() const { return !cli.empty() && !workspace.empty(); }
};

struct Row {
    std::string id;
    std::string title;
    std::string text;     // the block's text, highlights removed
    std::string content;  // text, cut to 2000 characters, for the content pane
    std::string subtitle;
    std::string doc;
    std::string notebook;
    std::string path;
    std::string updated; // 2026-12-11 09:29
};

struct Result {
    std::vector<Row> rows;
    long long total = 0;
    std::string backend; // "api" | "cli"
};

// ---- small helpers ------------------------------------------------------------

std::string trim(const std::string& s);
// SiYuan's inline HTML (and its entities) turned into one line of plain text.
std::string plain(const std::string& raw);
// 20261211092946 -> "2026-12-11 09:29"; anything else -> "".
std::string when(const std::string& stamp);
// A UTF-8 string cut to `limit` characters (never inside one).
std::string head(const std::string& s, std::size_t limit);

std::optional<std::string> readTextFile(const std::wstring& path);
bool isDirectory(const std::wstring& path);
bool isFile(const std::wstring& path);

// ---- discovery ----------------------------------------------------------------

// Ports recorded in ~/.config/siyuan/port.json, the ones whose kernel process
// is still alive first. Duplicates dropped.
std::vector<int> configPorts();
std::string workspacePath(const std::string& setting);
std::string tokenFromConf(const std::string& workspace);
std::string cliPath(const std::string& setting);

// Probe-and-cache: ports, token and paths rarely change between keystrokes.
Conn connection(const winshun::Json& settings, bool refresh = false);
void forget();
// Is this address this machine (localhost, 127.0.0.0/8, ::1)? Only there does
// the token read from conf.json get sent.
bool isLoopbackAddress(const std::string& base);

// settings helpers (values arrive as JSON from the host)
std::string settingText(const winshun::Json& settings, const char* key);
int settingInt(const winshun::Json& settings, const char* key, int fallback);

// ---- connection test (the settings window's 测试连接) -----------------------

struct Probe {
    bool ok = false;
    long long ms = 0;
    std::string detail; // what answered: kernel version, block count
    std::string error;  // why not, when !ok
};

struct Test {
    Conn conn;  // the probed connection, for the window's "current" block
    Probe api;  // POST /api/system/version through the kernel
    Probe cli;  // siyuan.exe sql "SELECT COUNT(*) FROM blocks"
};

// Both backends tried once, timed, without touching the connection cache.
Test test(const winshun::Json& settings);

// ---- search -------------------------------------------------------------------

// Rows for `keyword`; nullopt with `error` filled when nothing could be had.
std::optional<Result> search(const winshun::Json& settings, const std::string& keyword, int limit,
                             Error& error, int timeoutMs = 2200);

} // namespace sy