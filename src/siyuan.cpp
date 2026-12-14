#include "siyuan.h"

#include <windows.h>
#include <winhttp.h>

#pragma comment(lib, "ws2_32.lib")

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <map>
#include <mutex>
#include <string>
#include <vector>

using winshun::Json;

namespace sy {
namespace {

// ---------------------------------------------------------------- text

void appendUtf8(std::string& out, unsigned cp)
{
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

// &amp; &quot; &#123; &#x1f600; and friends, once.
std::string unescape(const std::string& s)
{
    if (s.find('&') == std::string::npos)
        return s;
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size();) {
        if (s[i] != '&') {
            out.push_back(s[i++]);
            continue;
        }
        const std::size_t stop = s.find(';', i + 1);
        if (stop == std::string::npos || stop - i > 10) {
            out.push_back(s[i++]);
            continue;
        }
        const std::string name = s.substr(i + 1, stop - i - 1);
        bool ok = true;
        if (name == "amp") out += '&';
        else if (name == "lt") out += '<';
        else if (name == "gt") out += '>';
        else if (name == "quot") out += '"';
        else if (name == "apos") out += '\'';
        else if (name == "nbsp") out += ' ';
        else if (name.size() > 1 && name[0] == '#') {
            unsigned cp = 0;
            bool hex = name.size() > 2 && (name[1] == 'x' || name[1] == 'X');
            try {
                cp = static_cast<unsigned>(std::stoul(name.substr(hex ? 2 : 1), nullptr, hex ? 16 : 10));
            } catch (...) {
                ok = false;
            }
            if (ok && cp > 0 && cp <= 0x10FFFF)
                appendUtf8(out, cp);
            else
                ok = false;
        } else {
            ok = false;
        }
        if (!ok)
            out += '&'; // an entity we do not know: keep it as typed
        else
            i = stop + 1;
        if (!ok)
            ++i;
    }
    return out;
}

bool isSpaceByte(unsigned char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

} // namespace

std::string trim(const std::string& s)
{
    std::size_t a = 0, b = s.size();
    while (a < b && isSpaceByte(static_cast<unsigned char>(s[a])))
        ++a;
    while (b > a && isSpaceByte(static_cast<unsigned char>(s[b - 1])))
        --b;
    return s.substr(a, b - a);
}

std::string plain(const std::string& raw)
{
    if (raw.empty())
        return {};
    const std::string text = unescape(raw);
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == '<') { // <mark>, </mark>, <br> … anything short enough to be a tag
            const std::size_t close = text.find('>', i + 1);
            if (close != std::string::npos && close - i <= 60 && text.find('<', i + 1) > close) {
                std::string tag = text.substr(i + 1, close - i - 1);
                for (char& ch : tag)
                    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                if (tag != "mark" && tag != "/mark")
                    out.push_back(' '); // a highlight wraps words; it does not split them
                i = close + 1;
                continue;
            }
        }
        if (c == 0xE2 && i + 2 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0x80
            && static_cast<unsigned char>(text[i + 2]) == 0x8B) { // U+200B
            i += 3;
            continue;
        }
        if (c == 0xC2 && i + 1 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0xA0) { // NBSP
            out.push_back(' ');
            i += 2;
            continue;
        }
        if (c == 0xE3 && i + 2 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0x80
            && static_cast<unsigned char>(text[i + 2]) == 0x80) { // U+3000
            out.push_back(' ');
            i += 3;
            continue;
        }
        out.push_back(text[i]);
        ++i;
    }
    // collapse runs of spaces, and trim
    std::string clean;
    clean.reserve(out.size());
    bool space = false;
    for (char ch : out) {
        if (isSpaceByte(static_cast<unsigned char>(ch))) {
            if (!clean.empty())
                space = true;
            continue;
        }
        if (space) {
            clean.push_back(' ');
            space = false;
        }
        clean.push_back(ch);
    }
    return clean;
}

std::string when(const std::string& stamp)
{
    if (stamp.size() < 12)
        return {};
    for (int i = 0; i < 12; ++i) {
        const unsigned char c = static_cast<unsigned char>(stamp[static_cast<std::size_t>(i)]);
        if (c < '0' || c > '9')
            return {};
    }
    return stamp.substr(0, 4) + "-" + stamp.substr(4, 2) + "-" + stamp.substr(6, 2) + " "
        + stamp.substr(8, 2) + ":" + stamp.substr(10, 2);
}

std::string head(const std::string& s, std::size_t limit)
{
    std::size_t chars = 0;
    for (std::size_t i = 0; i < s.size();) {
        if (chars == limit)
            return s.substr(0, i) + "…";
        const unsigned char c = static_cast<unsigned char>(s[i]);
        std::size_t step = 1;
        if ((c & 0xE0) == 0xC0) step = 2;
        else if ((c & 0xF0) == 0xE0) step = 3;
        else if ((c & 0xF8) == 0xF0) step = 4;
        i += step;
        ++chars;
    }
    return s;
}

// ---------------------------------------------------------------- files

std::optional<std::string> readTextFile(const std::wstring& path)
{
    const HANDLE file = ::CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return std::nullopt;
    std::string data;
    char chunk[16 * 1024];
    DWORD got = 0;
    for (;;) {
        if (!::ReadFile(file, chunk, sizeof chunk, &got, nullptr) || got == 0)
            break;
        data.append(chunk, got);
        if (data.size() > 16u * 1024u * 1024u)
            break;
    }
    ::CloseHandle(file);
    if (data.size() >= 3 && static_cast<unsigned char>(data[0]) == 0xEF
        && static_cast<unsigned char>(data[1]) == 0xBB && static_cast<unsigned char>(data[2]) == 0xBF)
        data.erase(0, 3);
    return data;
}

bool isDirectory(const std::wstring& path)
{
    const DWORD attr = ::GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool isFile(const std::wstring& path)
{
    const DWORD attr = ::GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

namespace {

std::optional<Json> readJson(const std::wstring& path)
{
    const auto text = readTextFile(path);
    if (!text)
        return std::nullopt;
    const auto parsed = Json::parse(*text);
    if (!parsed)
        return std::nullopt;
    return *parsed;
}

std::wstring homePath()
{
    wchar_t buffer[32768];
    const DWORD n = ::GetEnvironmentVariableW(L"USERPROFILE", buffer,
                                              static_cast<DWORD>(sizeof buffer / sizeof buffer[0]));
    if (n > 0 && n < sizeof buffer / sizeof buffer[0])
        return std::wstring(buffer, n);
    return {};
}

std::wstring configDir()
{
    const std::wstring home = homePath();
    return home.empty() ? std::wstring() : home + L"\\.config\\siyuan";
}

bool pidAlive(long long pid)
{
    if (pid <= 0)
        return false;
    const HANDLE process = ::OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(pid));
    if (!process)
        return false;
    ::CloseHandle(process);
    return true;
}

} // namespace

// ---------------------------------------------------------------- discovery

std::vector<int> configPorts()
{
    std::vector<int> alive, rest;
    const std::wstring file = configDir() + L"\\port.json";
    const auto conf = readJson(file);
    if (conf && conf->isObject()) {
        struct Entry {
            long long pid;
            int port;
        };
        std::vector<Entry> entries;
        for (const auto& [key, value] : conf->toObject()) {
            long long pid = 0;
            try {
                pid = std::stoll(key);
            } catch (...) {
                continue;
            }
            int port = 0;
            if (value.isNumber())
                port = static_cast<int>(value.toInt());
            else if (value.isString())
                port = std::atoi(value.toString().c_str());
            if (port > 0 && port < 65536)
                entries.push_back({pid, port});
        }
        // Newer processes have larger PIDs, so the live kernel tends to sort first.
        std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
            const bool aliveA = pidAlive(a.pid), aliveB = pidAlive(b.pid);
            if (aliveA != aliveB)
                return aliveA;
            return a.pid > b.pid;
        });
        for (const Entry& entry : entries)
            (pidAlive(entry.pid) ? alive : rest).push_back(entry.port);
    }
    std::vector<int> ports;
    for (const std::vector<int>* list : {&alive, &rest}) {
        for (int port : *list) {
            if (std::find(ports.begin(), ports.end(), port) == ports.end())
                ports.push_back(port);
        }
    }
    return ports;
}

std::string workspacePath(const std::string& setting)
{
    std::string wanted = trim(setting);
    if (wanted.size() >= 2 && wanted.front() == '"' && wanted.back() == '"')
        wanted = trim(wanted.substr(1, wanted.size() - 2));
    if (!wanted.empty() && isDirectory(winshun::wide(wanted)))
        return wanted;

    const auto conf = readJson(configDir() + L"\\workspace.json");
    if (conf && conf->isArray()) {
        const auto& list = conf->toArray();
        for (auto it = list.rbegin(); it != list.rend(); ++it) {
            const std::string path = it->toString();
            if (!path.empty() && isDirectory(winshun::wide(path)))
                return path;
        }
    }
    const std::wstring home = homePath();
    const std::vector<std::wstring> guesses = {home + L"\\SiYuan", home + L"\\Documents\\SiYuan"};
    for (const std::wstring& guess : guesses) {
        if (isDirectory(guess))
            return winshun::utf8(guess);
    }
    return {};
}

std::string tokenFromConf(const std::string& workspace)
{
    std::vector<std::wstring> paths;
    if (!workspace.empty())
        paths.push_back(winshun::wide(workspace) + L"\\conf\\conf.json");
    paths.push_back(configDir() + L"\\conf\\conf.json");
    for (const std::wstring& path : paths) {
        const auto conf = readJson(path);
        if (!conf || !conf->isObject())
            continue;
        const std::string token = trim((*conf)["api"]["token"].toString());
        if (!token.empty())
            return token;
    }
    return {};
}

std::string cliPath(const std::string& setting)
{
    std::string wanted = trim(setting);
    if (wanted.size() >= 2 && wanted.front() == '"' && wanted.back() == '"')
        wanted = trim(wanted.substr(1, wanted.size() - 2));
    if (!wanted.empty() && isFile(winshun::wide(wanted)))
        return wanted;

    wchar_t found[MAX_PATH * 4];
    if (::SearchPathW(nullptr, L"siyuan.exe", nullptr, static_cast<DWORD>(std::size(found)), found, nullptr)
        > 0)
        return winshun::utf8(std::wstring(found));

    // Only the places the user installed SiYuan into, taken from the environment:
    // LOCALAPPDATA (a per-user install) first, then PROGRAMFILES. Scanning drive
    // letters found whatever sat in D:\Program Files\SiYuan — a folder anybody
    // who can write to D:\ could create, or worse a USB stick.
    struct Env {
        const wchar_t* name;
        std::vector<std::wstring> subdirs;
    };
    const std::vector<Env> envs = {
        {L"LOCALAPPDATA", {L"\\Programs\\SiYuan", L"\\SiYuan"}},
        {L"PROGRAMFILES", {L"\\SiYuan"}},
    };
    for (const Env& env : envs) {
        wchar_t root[32768];
        const DWORD n = ::GetEnvironmentVariableW(env.name, root,
                                                  static_cast<DWORD>(std::size(root)));
        if (n == 0 || n >= std::size(root))
            continue;
        for (const std::wstring& sub : env.subdirs) {
            const std::wstring path = std::wstring(root, n) + sub + L"\\resources\\kernel\\siyuan.exe";
            if (isFile(path))
                return winshun::utf8(path);
        }
    }
    return {};
}

std::string settingText(const Json& settings, const char* key)
{
    return trim(settings[key].toString());
}

int settingInt(const Json& settings, const char* key, int fallback)
{
    const Json& value = settings[key];
    if (value.isNumber())
        return static_cast<int>(value.toInt(fallback));
    if (value.isString()) {
        try {
            return std::stoi(trim(value.toString()));
        } catch (...) {
            return fallback;
        }
    }
    return fallback;
}

// ---------------------------------------------------------------- HTTP (WinHTTP)

namespace {

struct HttpResponse {
    int status = 0;
    std::string body;
};

HINTERNET session()
{
    static HINTERNET handle = [] {
        HINTERNET h = ::WinHttpOpen(L"WinShun-SiYuan-Search/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (h)
            ::WinHttpSetTimeouts(h, 800, 300, 600, 3000); // a dead port must not cost seconds
        return h;
    }();
    return handle;
}

// Does anything accept a connection there? Dead ports fail at once instead of
// costing the HTTP client a connect timeout each time a query is typed.
bool tcpAccept(const std::string& host, int port, int timeoutMs)
{
    static const bool started = [] {
        WSADATA data{};
        return ::WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    if (!started)
        return true;
    in_addr address{};
    if (::InetPtonA(AF_INET, host.c_str(), &address) != 1)
        return true; // a name: let WinHTTP resolve it
    const SOCKET socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket == INVALID_SOCKET)
        return true;
    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_port = ::htons(static_cast<unsigned short>(port));
    target.sin_addr = address;
    u_long nonBlocking = 1;
    ::ioctlsocket(socket, FIONBIO, &nonBlocking);
    bool open = false;
    if (::connect(socket, reinterpret_cast<sockaddr*>(&target), sizeof target) == 0) {
        open = true;
    } else if (::WSAGetLastError() == WSAEWOULDBLOCK) {
        fd_set writable;
        FD_ZERO(&writable);
        FD_SET(socket, &writable);
        timeval wait{0, timeoutMs * 1000};
        if (::select(0, nullptr, &writable, nullptr, &wait) > 0) {
            int error = 0;
            int length = sizeof error;
            ::getsockopt(socket, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &length);
            open = error == 0;
        }
    }
    ::closesocket(socket);
    return open;
}

bool splitBase(const std::string& base, std::string& host, int& port)
{
    std::string rest = base;
    bool secure = false;
    if (rest.rfind("http://", 0) == 0) {
        rest = rest.substr(7);
    } else if (rest.rfind("https://", 0) == 0) {
        secure = true;
        rest = rest.substr(8);
    }
    const std::size_t slash = rest.find('/');
    const std::string authority = slash == std::string::npos ? rest : rest.substr(0, slash);
    host = authority;
    port = secure ? 443 : 80;
    const std::size_t colon = authority.rfind(':');
    if (colon != std::string::npos) {
        host = authority.substr(0, colon);
        try {
            port = std::stoi(authority.substr(colon + 1));
        } catch (...) {
            return false;
        }
    }
    return !host.empty();
}

// Is this address this machine? The token read out of conf.json belongs to the
// local kernel; sending it to whatever address the user typed would hand it to
// another computer.
bool isLoopbackHost(const std::string& host)
{
    std::string lower;
    lower.reserve(host.size());
    for (char ch : host)
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    if (lower == "localhost" || lower == "127.0.0.1" || lower == "::1" || lower == "[::1]")
        return true;
    // 127.0.0.0/8 is the whole loopback range, but only as a plain IPv4 literal:
    // "127.0.0.1.example.com" is somebody else's machine.
    int parts = 0;
    bool digitsOnly = true;
    std::size_t i = 0;
    while (i < lower.size()) {
        std::size_t j = i;
        while (j < lower.size() && lower[j] >= '0' && lower[j] <= '9')
            ++j;
        if (j == i || j - i > 3)
            digitsOnly = false;
        ++parts;
        if (j < lower.size() && lower[j] == '.')
            ++j;
        else if (j < lower.size())
            digitsOnly = false;
        if (j == i)
            break;
        i = j;
        if (i == lower.size())
            break;
    }
    if (digitsOnly && parts == 4 && lower.rfind("127.", 0) == 0)
        return true;
    return false;
}

// The token to send to `base`: a token the user typed goes anywhere (that is
// what they asked for); one read from conf.json only goes to this machine.
std::string tokenFor(const Conn& conn, const std::string& base)
{
    if (conn.token.empty())
        return {};
    if (conn.explicitToken)
        return conn.token;
    std::string host;
    int port = 0;
    if (!splitBase(base, host, port))
        return {};
    return isLoopbackHost(host) ? conn.token : std::string();
}

// The kernel is on this machine, so no proxy: WINHTTP_ACCESS_TYPE_NO_PROXY.
bool httpPost(const std::string& url, const std::string& payload, const std::string& token,
              int timeoutMs, HttpResponse& out, std::string& why)
{
    HINTERNET sessionHandle = session();
    if (!sessionHandle) {
        why = "WinHttpOpen failed";
        return false;
    }

    std::string rest = url;
    bool secure = false;
    if (rest.rfind("http://", 0) == 0) {
        rest = rest.substr(7);
    } else if (rest.rfind("https://", 0) == 0) {
        secure = true;
        rest = rest.substr(8);
    }
    const std::size_t slash = rest.find('/');
    std::string authority = slash == std::string::npos ? rest : rest.substr(0, slash);
    const std::string path = slash == std::string::npos ? "/" : rest.substr(slash);
    std::string host = authority;
    int port = secure ? 443 : 80;
    const std::size_t colon = authority.rfind(':');
    if (colon != std::string::npos) {
        host = authority.substr(0, colon);
        try {
            port = std::stoi(authority.substr(colon + 1));
        } catch (...) {
            why = "bad port in " + url;
            return false;
        }
    }
    if (host.empty()) {
        why = "bad address " + url;
        return false;
    }

    const std::wstring whost = winshun::wide(host);
    HINTERNET connect = ::WinHttpConnect(sessionHandle, whost.c_str(),
                                         static_cast<INTERNET_PORT>(port), 0);
    if (!connect) {
        why = "connect failed";
        return false;
    }
    HINTERNET request = ::WinHttpOpenRequest(connect, L"POST", winshun::wide(path).c_str(), nullptr,
                                             WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                             secure ? WINHTTP_FLAG_SECURE : 0);
    if (!request) {
        ::WinHttpCloseHandle(connect);
        why = "open request failed";
        return false;
    }
    ::WinHttpSetTimeouts(request, 1200, 600, timeoutMs, timeoutMs);

    std::wstring headers = L"Content-Type: application/json\r\nAccept: application/json\r\n";
    if (!token.empty())
        headers += L"Authorization: Token " + winshun::wide(token) + L"\r\n";

    BOOL sent = ::WinHttpSendRequest(request, headers.c_str(), static_cast<DWORD>(headers.size()),
                                     const_cast<char*>(payload.data()),
                                     static_cast<DWORD>(payload.size()),
                                     static_cast<DWORD>(payload.size()), 0);
    if (!sent || !::WinHttpReceiveResponse(request, nullptr)) {
        why = "network error " + std::to_string(::GetLastError());
        ::WinHttpCloseHandle(request);
        ::WinHttpCloseHandle(connect);
        return false;
    }

    DWORD status = 0;
    DWORD size = sizeof status;
    ::WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                          WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    out.status = static_cast<int>(status);

    std::string body;
    char chunk[8192];
    DWORD got = 0;
    for (;;) {
        if (!::WinHttpReadData(request, chunk, sizeof chunk, &got) || got == 0)
            break;
        body.append(chunk, got);
        if (body.size() > 32u * 1024u * 1024u)
            break;
    }
    out.body = std::move(body);

    ::WinHttpCloseHandle(request);
    ::WinHttpCloseHandle(connect);
    return true;
}

// One API call. `answer` gets the parsed object; `error` says what went wrong.
bool apiCall(const Conn& conn, const std::string& path, const Json& payload, int timeoutMs,
             Json& answer, Error& error)
{
    HttpResponse response;
    std::string why;
    if (!httpPost(conn.base + path, payload.dump(), tokenFor(conn, conn.base), timeoutMs, response, why)) {
        error = {Kind::Unreachable, "连不上思源内核", conn.base + "（" + why + "）"};
        return false;
    }
    if (response.status == 401 || response.status == 403) {
        error = {Kind::Auth, "思源拒绝了这次请求（token 不对）",
                 "HTTP " + std::to_string(response.status)};
        return false;
    }
    if (response.status < 200 || response.status >= 300) {
        error = {Kind::Api, "思源接口返回 HTTP " + std::to_string(response.status), conn.base + path};
        return false;
    }
    const auto parsed = Json::parse(response.body);
    if (!parsed || !parsed->isObject()) {
        error = {Kind::Api, "思源的回应看不懂", response.body.substr(0, 120)};
        return false;
    }
    answer = *parsed;
    return true;
}

// Is there a kernel on this address? A wrong token still means "yes".
bool probe(const std::string& base, const std::string& token)
{
    HttpResponse response;
    std::string why;
    if (!httpPost(base + "/api/system/version", "{}", token, 300, response, why))
        return false;
    if (response.status == 401 || response.status == 403)
        return true;
    const auto parsed = Json::parse(response.body);
    return parsed && parsed->isObject() && parsed->has("data");
}

// ---------------------------------------------------------------- CLI

std::wstring quoteArg(const std::wstring& arg)
{
    if (arg.find_first_of(L" \t\n\v\"") == std::wstring::npos)
        return arg;
    std::wstring out = L"\"";
    for (std::size_t i = 0;; ++i) {
        std::size_t backslashes = 0;
        while (i < arg.size() && arg[i] == L'\\') {
            ++i;
            ++backslashes;
        }
        if (i == arg.size()) {
            out.append(backslashes * 2, L'\\');
            break;
        }
        if (arg[i] == L'"') {
            out.append(backslashes * 2 + 1, L'\\');
            out.push_back(L'"');
        } else {
            out.append(backslashes, L'\\');
            out.push_back(arg[i]);
        }
    }
    out.push_back(L'"');
    return out;
}

// Runs the CLI with no window, and reads both pipes while it works.
bool runCapture(const std::wstring& exe, const std::vector<std::wstring>& args, int timeoutMs,
                std::string& stdoutText, std::string& stderrText, DWORD& exitCode,
                std::string& why)
{
    SECURITY_ATTRIBUTES inherit{};
    inherit.nLength = sizeof inherit;
    inherit.bInheritHandle = TRUE;

    HANDLE outRead = nullptr, outWrite = nullptr, errRead = nullptr, errWrite = nullptr;
    if (!::CreatePipe(&outRead, &outWrite, &inherit, 0) || !::CreatePipe(&errRead, &errWrite, &inherit, 0)) {
        why = "CreatePipe failed";
        return false;
    }
    ::SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
    ::SetHandleInformation(errRead, HANDLE_FLAG_INHERIT, 0);

    std::wstring command = quoteArg(exe);
    for (const std::wstring& arg : args)
        command += L" " + quoteArg(arg);

    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    startup.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    startup.hStdOutput = outWrite;
    startup.hStdError = errWrite;
    startup.hStdInput = nullptr;

    PROCESS_INFORMATION process{};
    std::vector<wchar_t> writable(command.begin(), command.end());
    writable.push_back(L'\0');

    const BOOL started = ::CreateProcessW(exe.c_str(), writable.data(), nullptr, nullptr, TRUE,
                                          CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process);
    ::CloseHandle(outWrite);
    ::CloseHandle(errWrite);
    if (!started) {
        why = "CreateProcess failed " + std::to_string(::GetLastError());
        ::CloseHandle(outRead);
        ::CloseHandle(errRead);
        return false;
    }

    const auto startedAt = std::chrono::steady_clock::now();
    bool finished = false;
    for (;;) {
        for (auto [pipe, sink] : {std::pair<HANDLE, std::string*>{outRead, &stdoutText},
                                  std::pair<HANDLE, std::string*>{errRead, &stderrText}}) {
            DWORD available = 0;
            while (::PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr) && available > 0) {
                char chunk[8192];
                DWORD got = 0;
                const DWORD want = available < sizeof chunk ? available : static_cast<DWORD>(sizeof chunk);
                if (!::ReadFile(pipe, chunk, want, &got, nullptr) || got == 0)
                    break;
                sink->append(chunk, got);
            }
        }
        if (::WaitForSingleObject(process.hProcess, 0) == WAIT_OBJECT_0) {
            finished = true;
            // drain what is still in the pipes
            for (auto [pipe, sink] : {std::pair<HANDLE, std::string*>{outRead, &stdoutText},
                                      std::pair<HANDLE, std::string*>{errRead, &stderrText}}) {
                char chunk[8192];
                DWORD got = 0;
                while (::ReadFile(pipe, chunk, sizeof chunk, &got, nullptr) && got > 0)
                    sink->append(chunk, got);
            }
            break;
        }
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - startedAt)
                                 .count();
        if (elapsed > timeoutMs) {
            ::TerminateProcess(process.hProcess, 1);
            ::WaitForSingleObject(process.hProcess, 2000);
            why = "timeout";
            break;
        }
        ::Sleep(5);
    }
    ::GetExitCodeProcess(process.hProcess, &exitCode);
    ::CloseHandle(process.hThread);
    ::CloseHandle(process.hProcess);
    ::CloseHandle(outRead);
    ::CloseHandle(errRead);
    return finished;
}

std::string notebookNameFromWorkspace(const std::string& workspace, const std::string& box)
{
    if (workspace.empty() || box.empty())
        return {};
    const std::wstring path = winshun::wide(workspace) + L"\\data\\" + winshun::wide(box)
        + L"\\.siyuan\\conf.json";
    const auto conf = readJson(path);
    return conf ? plain((*conf)["name"].toString()) : std::string();
}

// ---------------------------------------------------------------- caches

struct Cache {
    std::string key;
    Conn conn;
    std::chrono::steady_clock::time_point at{};
};

Cache& cache()
{
    static Cache value;
    return value;
}

// The settings window runs on its own thread and asks for the same connection
// the search thread is using, so both caches below have exactly one lock.
std::mutex& cacheMutex()
{
    static std::mutex value;
    return value;
}

struct BooksCache {
    std::map<std::string, std::string> names;
    std::chrono::steady_clock::time_point at{};
};

BooksCache& books()
{
    static BooksCache value;
    return value;
}

constexpr auto CONN_TTL = std::chrono::seconds(120);
constexpr auto BOOKS_TTL = std::chrono::seconds(300);

Conn build(const Json& settings)
{
    Conn conn;
    const std::string explicitBase = settingText(settings, "apiUrl");
    conn.explicitBase = !explicitBase.empty();
    conn.workspace = workspacePath(settingText(settings, "workspace"));
    conn.token = settingText(settings, "token");
    conn.explicitToken = !conn.token.empty();
    if (conn.token.empty())
        conn.token = tokenFromConf(conn.workspace);
    conn.cli = cliPath(settingText(settings, "cliPath"));

    std::vector<std::string> candidates;
    if (conn.explicitBase) {
        std::string base = explicitBase;
        while (!base.empty() && base.back() == '/')
            base.pop_back();
        conn.explicitAddress = base;
        candidates.push_back(base);
    } else {
        for (int port : configPorts()) {
            if (candidates.size() >= 6)
                break;
            candidates.push_back("http://127.0.0.1:" + std::to_string(port));
        }
        candidates.push_back("http://127.0.0.1:6806");
    }
    for (const std::string& candidate : candidates) {
        std::string host;
        int port = 0;
        if (splitBase(candidate, host, port)
            && !tcpAccept(host, port, conn.explicitBase ? 300 : 40))
            continue; // nothing listens: no point asking WinHTTP, which waits seconds
        const auto t0 = std::chrono::steady_clock::now();
        const bool ok = probe(candidate, tokenFor(conn, candidate));
        const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - t0).count();
        winshun::debug("siyuan: probe " + candidate + (ok ? " ok " : " - ") + std::to_string(ms) + " ms");
        if (ok) {
            conn.base = candidate;
            break;
        }
    }
    winshun::debug("siyuan: base=" + (conn.base.empty() ? "(none)" : conn.base)
                   + " token="
                   + (conn.token.empty()
                          ? "(none)"
                          : tokenFor(conn, conn.base).empty() ? "(read from conf.json, not sent to this address)"
                                                               : "(set)")
                   + " workspace=" + (conn.workspace.empty() ? "(none)" : conn.workspace)
                   + " cli=" + (conn.cli.empty() ? "(none)" : conn.cli));
    return conn;
}

std::map<std::string, std::string> notebooksApi(const Conn& conn, int timeoutMs)
{
    auto& store = books();
    {
        const std::lock_guard<std::mutex> lock(cacheMutex());
        const auto now = std::chrono::steady_clock::now();
        if (!store.names.empty() && now - store.at < BOOKS_TTL)
            return store.names;
    }
    Json answer;
    Error error;
    std::map<std::string, std::string> names;
    if (apiCall(conn, "/api/notebook/lsNotebooks", Json(Json::Object {}), timeoutMs, answer, error)) {
        for (const Json& book : answer["data"]["notebooks"].toArray()) {
            const std::string id = book["id"].toString();
            if (!id.empty())
                names[id] = plain(book["name"].toString());
        }
    }
    {
        const std::lock_guard<std::mutex> lock(cacheMutex());
        store.names = names;
        store.at = std::chrono::steady_clock::now();
    }
    return names;
}

// ---------------------------------------------------------------- search backends

bool apiSearch(const Conn& conn, const std::string& keyword, int limit, int timeoutMs,
               std::vector<Json>& blocks, long long& total, Error& error)
{
    Json payload(Json::Object {
        {"query", keyword},
        {"page", 1},
        {"pageSize", limit},
        {"method", 0},
        {"orderBy", 0},
        {"groupBy", 0},
    });
    Json answer;
    if (!apiCall(conn, "/api/search/fullTextSearchBlock", payload, timeoutMs, answer, error))
        return false;
    const long long code = answer["code"].toInt(0);
    if (code != 0) {
        error = {Kind::Api, "思源搜索接口报错", answer["msg"].toString()};
        return false;
    }
    const Json& data = answer["data"];
    const Json& list = data["blocks"].isArray() ? data["blocks"] : data["documents"];
    blocks = list.toArray();
    total = data["matchedBlockCount"].toInt(static_cast<long long>(blocks.size()));
    return true;
}

bool cliSearch(const Conn& conn, const std::string& keyword, int limit, int timeoutMs,
               std::vector<Json>& blocks, long long& total, Error& error)
{
    const std::wstring exe = winshun::wide(conn.cli);
    // Flags first, then `--`, then the words: a query that starts with '-' would
    // otherwise be read as yet another option.
    const std::vector<std::wstring> args = {
        L"search",
        L"-w",
        winshun::wide(conn.workspace),
        L"-f",
        L"json",
        L"-s",
        std::to_wstring(limit),
        L"--",
        winshun::wide(keyword),
    };
    std::string out, err;
    DWORD code = 0;
    std::string why;
    const bool finished = runCapture(exe, args, timeoutMs, out, err, code, why);
    if (!finished && why == "timeout") {
        error = {Kind::Cli, "思源命令行没有在预期时间内返回", "siyuan search " + keyword};
        return false;
    }
    if (!finished) {
        error = {Kind::Cli, "思源命令行没能启动", why};
        return false;
    }
    const std::string text = trim(out);
    if (code != 0 || text.empty() || text.front() != '{') {
        std::string detail = trim(err.empty() ? text : err);
        if (detail.size() > 200)
            detail = head(detail, 200);
        error = {Kind::Cli, "思源命令行搜索失败", detail};
        return false;
    }
    const auto parsed = Json::parse(text);
    if (!parsed || !parsed->isObject()) {
        error = {Kind::Cli, "思源命令行的输出看不懂", text.substr(0, 120)};
        return false;
    }
    blocks = (*parsed)["blocks"].toArray();
    total = (*parsed)["matchedBlockCount"].toInt(static_cast<long long>(blocks.size()));
    return true;
}

std::vector<Row> rows(const std::vector<Json>& blocks, const std::map<std::string, std::string>& books,
                      int limit)
{
    std::vector<Row> out;
    for (const Json& block : blocks) {
        if (static_cast<int>(out.size()) >= limit)
            break;
        Row row;
        row.id = block["id"].toString();
        row.text = plain(block["fcontent"].toString());
        if (row.text.empty())
            row.text = plain(block["content"].toString());
        if (row.text.empty())
            row.text = plain(block["name"].toString());
        row.title = row.text.empty() ? plain(block["hPath"].toString()) : head(row.text, 160);
        if (row.title.empty())
            row.title = row.id;
        row.doc = plain(block["ial"]["title"].toString());
        if (row.doc.empty())
            row.doc = plain(block["alias"].toString());
        row.path = plain(block["hPath"].toString());
        row.updated = when(block["updated"].toString());
        if (row.updated.empty())
            row.updated = when(block["created"].toString());
        const std::string box = block["box"].toString();
        const auto found = books.find(box);
        if (found != books.end())
            row.notebook = found->second;
        std::vector<std::string> parts;
        if (!row.doc.empty() && row.doc != row.title)
            parts.push_back(row.doc);
        if (!row.notebook.empty())
            parts.push_back(row.notebook);
        if (!row.updated.empty())
            parts.push_back(row.updated);
        for (std::size_t i = 0; i < parts.size(); ++i)
            row.subtitle += (i ? " · " : "") + parts[i];
        row.content = head(row.text, 2000);
        out.push_back(std::move(row));
    }
    return out;
}

} // namespace

bool isLoopbackAddress(const std::string& base)
{
    std::string host;
    int port = 0;
    return splitBase(base, host, port) && isLoopbackHost(host);
}

// ---------------------------------------------------------------- test

Test test(const Json& settings)
{
    Test out;
    out.conn = build(settings);

    if (out.conn.hasBase()) {
        HttpResponse response;
        std::string why;
        const auto t0 = std::chrono::steady_clock::now();
        const bool sent = httpPost(out.conn.base + "/api/system/version", "{}",
                                   tokenFor(out.conn, out.conn.base), 900,
                                   response, why);
        out.api.ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::steady_clock::now() - t0).count();
        if (!sent) {
            out.api.error = why;
        } else if (response.status == 401 || response.status == 403) {
            out.api.error = "HTTP " + std::to_string(response.status) + "：token 不对";
        } else if (response.status < 200 || response.status >= 300) {
            out.api.error = "HTTP " + std::to_string(response.status);
        } else {
            const auto parsed = Json::parse(response.body);
            const std::string version = parsed ? (*parsed)["data"].toString() : std::string();
            if (version.empty()) {
                out.api.error = "回应看不懂：" + response.body.substr(0, 80);
            } else {
                out.api.ok = true;
                out.api.detail = "内核 " + version;
            }
        }
    } else {
        out.api.error = "没有可用的端口（port.json 里没有活着的内核，6806 也不通）";
    }

    if (out.conn.hasCli()) {
        std::string stdoutText;
        std::string stderrText;
        DWORD exitCode = 1;
        std::string why;
        const auto t0 = std::chrono::steady_clock::now();
        const bool finished = runCapture(
            winshun::wide(out.conn.cli),
            {L"sql", L"SELECT COUNT(*) AS n FROM blocks", L"-w", winshun::wide(out.conn.workspace),
             L"-f", L"json"},
            8000, stdoutText, stderrText, exitCode, why);
        out.cli.ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::steady_clock::now() - t0).count();
        const auto parsed = Json::parse(stdoutText);
        if (!finished) {
            out.cli.error = why == "timeout" ? "8 秒没有返回" : why;
        } else if (exitCode != 0) {
            out.cli.error = trim(stderrText).empty() ? "退出码 " + std::to_string(exitCode)
                                                     : head(trim(stderrText), 120);
        } else if (!parsed || !parsed->isArray() || parsed->toArray().empty()) {
            out.cli.error = "输出看不懂：" + head(stdoutText, 80);
        } else {
            const long long count = parsed->toArray().front()["n"].toInt(0);
            out.cli.ok = true;
            out.cli.detail = std::to_string(count) + " 个块";
        }
    } else {
        out.cli.error = "找不到 siyuan.exe 或工作空间";
    }
    return out;
}


Conn connection(const Json& settings, bool refresh)
{
    const std::string key = settingText(settings, "apiUrl") + "\n" + settingText(settings, "token") + "\n"
        + settingText(settings, "workspace") + "\n" + settingText(settings, "cliPath");
    auto& store = cache();
    {
        const std::lock_guard<std::mutex> lock(cacheMutex());
        const auto now = std::chrono::steady_clock::now();
        if (!refresh && !store.key.empty() && store.key == key && now - store.at < CONN_TTL)
            return store.conn;
    }
    // Probing happens outside the lock: two threads may do it at the same time,
    // which only costs one extra request, and neither blocks the other.
    Conn built = build(settings);
    {
        const std::lock_guard<std::mutex> lock(cacheMutex());
        store.conn = built;
        store.key = key;
        store.at = std::chrono::steady_clock::now();
    }
    return built;
}

void forget()
{
    const std::lock_guard<std::mutex> lock(cacheMutex());
    auto& store = cache();
    store.key.clear();
    store.at = {};
    auto& booksStore = books();
    booksStore.names.clear();
    booksStore.at = {};
}

std::optional<Result> search(const Json& settings, const std::string& keyword, int limit, Error& error,
                             int timeoutMs)
{
    std::string mode = settingText(settings, "backend");
    for (char& ch : mode)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (mode != "api" && mode != "cli")
        mode = "auto";
    std::vector<Error> errors;

    if (mode != "cli") {
        Conn conn = connection(settings);
        if (conn.hasBase()) {
            std::vector<Json> blocks;
            long long total = 0;
            Error failure;
            if (apiSearch(conn, keyword, limit, timeoutMs, blocks, total, failure)) {
                return Result{rows(blocks, notebooksApi(conn, timeoutMs), limit), total, "api"};
            }
            errors.push_back(failure);
            if (failure.kind != Kind::Auth)
                connection(settings, true); // the port may have moved to another kernel
        } else if (mode == "api") {
            if (!conn.explicitAddress.empty())
                errors.push_back({Kind::Unreachable, "连不上思源笔记", conn.explicitAddress});
            else
                errors.push_back({Kind::Unreachable, "没有找到正在运行的思源内核",
                                  "可以在插件设置里填内核地址，例如 http://127.0.0.1:6806"});
        }
    }

    if (mode != "api") {
        Conn conn = connection(settings);
        if (conn.hasCli()) {
            std::vector<Json> blocks;
            long long total = 0;
            Error failure;
            if (cliSearch(conn, keyword, limit, std::max(timeoutMs, 2600), blocks, total, failure)) {
                std::map<std::string, std::string> books;
                for (const Json& block : blocks) {
                    const std::string box = block["box"].toString();
                    if (!box.empty() && books.find(box) == books.end())
                        books[box] = notebookNameFromWorkspace(conn.workspace, box);
                }
                return Result{rows(blocks, books, limit), total, "cli"};
            }
            errors.push_back(failure);
        } else {
            errors.push_back({Kind::Cli,
                              std::string("没有找到") + (conn.cli.empty() ? "siyuan.exe" : "思源工作空间"),
                              "可以在插件设置里填 siyuan.exe 路径和工作空间路径"});
        }
    }

    if (!errors.empty()
        && std::all_of(errors.begin(), errors.end(), [](const Error& e) { return e.kind == Kind::Auth; })) {
        error = {Kind::Auth, "思源的 token 不对", errors.front().detail, errors};
        return std::nullopt;
    }
    error = {Kind::All, "没能搜索思源笔记", "", errors};
    return std::nullopt;
}

} // namespace sy