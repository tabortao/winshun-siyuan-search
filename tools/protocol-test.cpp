// protocol-test.cpp — runs the plugin the way Win顺 runs it.
//
// Win顺 starts a resident plugin's exe and speaks JSON-RPC 2.0 over its
// stdin/stdout. This tool does the same (one process per scenario), so the
// plugin can be checked without the launcher: the manifest, the query paths,
// the CLI fallback, the error rows, actions and details.
//
//     protocol-test.exe <plugin folder> [<which scenarios>]

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <regex>
#include <string>
#include <vector>

#include "siyuan.h" // first: it brings in <winsock2.h> ahead of <windows.h>
#include "winshun.h"

#include <windows.h>

namespace {

using winshun::Json;

struct Host {
    PROCESS_INFORMATION process{};
    HANDLE toChild = nullptr;
    HANDLE fromChild = nullptr;
    HANDLE fromErr = nullptr;
    std::string buffer;
    std::string err;
    long long nextId = 1;

    ~Host() { kill(); }

    bool start(const std::wstring& exe)
    {
        SECURITY_ATTRIBUTES inherit{};
        inherit.nLength = sizeof inherit;
        inherit.bInheritHandle = TRUE;

        HANDLE inRead = nullptr, inWrite = nullptr, outRead = nullptr, outWrite = nullptr, errRead = nullptr,
               errWrite = nullptr;
        if (!::CreatePipe(&inRead, &inWrite, &inherit, 0) || !::CreatePipe(&outRead, &outWrite, &inherit, 0)
            || !::CreatePipe(&errRead, &errWrite, &inherit, 0))
            return false;
        ::SetHandleInformation(inWrite, HANDLE_FLAG_INHERIT, 0);
        ::SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
        ::SetHandleInformation(errRead, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOW startup{};
        startup.cb = sizeof startup;
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = inRead;
        startup.hStdOutput = outWrite;
        startup.hStdError = errWrite;

        std::wstring command = L"\"" + exe + L"\"";
        std::vector<wchar_t> writable(command.begin(), command.end());
        writable.push_back(L'\0');
        const BOOL ok = ::CreateProcessW(exe.c_str(), writable.data(), nullptr, nullptr, TRUE,
                                         CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process);
        ::CloseHandle(inRead);
        ::CloseHandle(outWrite);
        ::CloseHandle(errWrite);
        if (!ok) {
            ::CloseHandle(inWrite);
            ::CloseHandle(outRead);
            ::CloseHandle(errRead);
            return false;
        }
        toChild = inWrite;
        fromChild = outRead;
        fromErr = errRead;
        return true;
    }

    void kill()
    {
        if (process.hProcess) {
            ::TerminateProcess(process.hProcess, 0);
            ::WaitForSingleObject(process.hProcess, 2000);
            ::CloseHandle(process.hProcess);
            ::CloseHandle(process.hThread);
            process = {};
        }
        for (HANDLE* handle : {&toChild, &fromChild, &fromErr}) {
            if (*handle) {
                ::CloseHandle(*handle);
                *handle = nullptr;
            }
        }
    }

    void pump()
    {
        for (auto [pipe, sink] : {std::pair<HANDLE, std::string*>{fromChild, &buffer},
                                  std::pair<HANDLE, std::string*>{fromErr, &err}}) {
            DWORD available = 0;
            while (pipe && ::PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr) && available > 0) {
                char chunk[8192];
                DWORD got = 0;
                const DWORD want = available < sizeof chunk ? available : static_cast<DWORD>(sizeof chunk);
                if (!::ReadFile(pipe, chunk, want, &got, nullptr) || got == 0)
                    break;
                sink->append(chunk, got);
            }
        }
    }

    bool send(const std::string& line)
    {
        const std::string text = line + "\n";
        DWORD moved = 0;
        return ::WriteFile(toChild, text.data(), static_cast<DWORD>(text.size()), &moved, nullptr)
            && moved == text.size();
    }

    // One whole line from the plugin; nullopt on timeout or when it exited.
    std::optional<std::string> readLine(int timeoutMs)
    {
        const auto started = std::chrono::steady_clock::now();
        for (;;) {
            if (const std::size_t nl = buffer.find('\n'); nl != std::string::npos) {
                std::string line = buffer.substr(0, nl);
                buffer.erase(0, nl + 1);
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                return line;
            }
            pump();
            if (::WaitForSingleObject(process.hProcess, 0) == WAIT_OBJECT_0) {
                pump();
                if (buffer.empty())
                    return std::nullopt;
            }
            const auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(
                                    std::chrono::steady_clock::now() - started)
                                    .count();
            if (waited > timeoutMs)
                return std::nullopt;
            ::Sleep(5);
        }
    }

    // Sends a request and waits for its answer, skipping notifications.
    std::optional<Json> call(const std::string& method, const Json& params, int timeoutMs)
    {
        const long long id = nextId++;
        Json request(Json::Object {{"jsonrpc", "2.0"},
                                   {"id", id},
                                   {"method", method},
                                   {"params", params}});
        if (!send(request.dump()))
            return std::nullopt;
        for (;;) {
            const auto line = readLine(timeoutMs);
            if (!line)
                return std::nullopt;
            const auto message = Json::parse(*line);
            if (!message || !message->isObject())
                continue;
            if (message->has("method")) {
                answerTool(*message);
                continue;
            }
            if ((*message)["id"].toInt(-1) != id)
                continue;
            if (message->has("error"))
                return Json(Json::Object {{"error", (*message)["error"]}});
            return (*message)["result"];
        }
    }

    // Announcements the plugin sends: winshun/tool calls (answered here, the way
    // the host does), and notifications such as winshun/settings/update or
    // ui/event, which are recorded for the assertions.
    Json::Array tools;
    Json::Array notifications;

    void answerTool(const Json& message)
    {
        const std::string method = message["method"].toString();
        const Json& params = message["params"];
        if (method == "winshun/tool") {
            tools.push_back(Json(Json::Object {{"name", params["name"].toString()},
                                               {"arguments", params["arguments"]}}));
            if (message.has("id")) {
                Json reply(Json::Object {{"jsonrpc", "2.0"},
                                         {"id", message["id"]},
                                         {"result", Json(Json::Object {})}});
                send(reply.dump());
            }
            return;
        }
        notifications.push_back(Json(Json::Object {{"method", method}, {"params", params}}));
    }

    // Reads on until a tool call of that name shows up (answering every call).
    bool waitTool(const std::string& name, Json& arguments, int timeoutMs, std::size_t from = 0)
    {
        const auto started = std::chrono::steady_clock::now();
        std::size_t seen = from;
        for (;;) {
            while (seen < tools.size()) {
                const Json& tool = tools[seen++];
                if (tool["name"].toString() == name) {
                    arguments = tool["arguments"];
                    return true;
                }
            }
            if (std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - started).count() > timeoutMs)
                return false;
            const auto line = readLine(200);
            if (!line)
                continue;
            const auto message = Json::parse(*line);
            if (message && message->isObject() && message->has("method"))
                answerTool(*message);
        }
    }

    // Reads on until a notification of that method shows up.
    bool waitNotification(const std::string& method, Json& params, int timeoutMs)
    {
        const auto started = std::chrono::steady_clock::now();
        std::size_t seen = 0;
        for (;;) {
            while (seen < notifications.size()) {
                const Json& note = notifications[seen++];
                if (note["method"].toString() == method) {
                    params = note["params"];
                    return true;
                }
            }
            if (std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - started).count() > timeoutMs)
                return false;
            const auto line = readLine(200);
            if (!line)
                continue;
            const auto message = Json::parse(*line);
            if (message && message->isObject() && message->has("method"))
                answerTool(*message);
        }
    }

    void event(const std::string& type, const std::string& id, const Json& values)
    {
        Json::Object params;
        params["windowId"] = Json("main");
        params["type"] = Json(type);
        if (!id.empty())
            params["id"] = Json(id);
        if (values.isObject())
            params["values"] = values;
        send(Json(Json::Object {{"jsonrpc", "2.0"},
                                {"method", "ui/event"},
                                {"params", Json(std::move(params))}}).dump());
    }
};

int failures = 0;
std::string current;

void check(bool ok, const std::string& what)
{
    if (ok)
        return;
    ++failures;
    std::printf("      · %s\n", what.c_str());
}

std::string itemText(const Json& item, const char* key)
{
    return item[key].toString();
}

bool anyTitle(const Json::Array& items, const std::string& needle)
{
    for (const Json& item : items) {
        if (itemText(item, "title").find(needle) != std::string::npos)
            return true;
    }
    return false;
}

Json settings(std::initializer_list<std::pair<std::string, Json>> overrides = {})
{
    Json value(Json::Object {
        {"backend", "auto"},
        {"apiUrl", ""},
        {"token", ""},
        {"workspace", ""},
        {"cliPath", ""},
        {"maxResults", 20},
    });
    for (const auto& [key, item] : overrides)
        value.set(key, item);
    return value;
}

struct Run {
    Host host;
    Json result;

    bool up(const std::wstring& exe, const Json& settingsValue)
    {
        if (!host.start(exe)) {
            check(false, "起不来进程");
            return false;
        }
        Json params(Json::Object {{"protocolVersion", "1"},
                                  {"winshun", "0.86.0"},
                                  {"pluginDir", "."},
                                  {"dataDir", "."},
                                  {"locale", "zh"},
                                  {"theme", "light"},
                                  {"settings", settingsValue},
                                  {"capabilities", Json(Json::Object {{"details", true}, {"hostUi", true}})}});
        const auto answer = host.call("initialize", params, 8000);
        check(answer.has_value(), "initialize 没有回答");
        if (answer)
            result = *answer;
        return answer.has_value();
    }

    bool query(const std::string& text, const std::string& trigger = "keyword", const std::string& raw = {},
               int limit = 200, const std::string& kw = "sy")
    {
        Json params(Json::Object {
            {"queryId", 1},
            {"command", "search"},
            {"trigger", trigger},
            {"keyword", trigger == "keyword" ? kw : ""},
            {"text", text},
            {"raw", raw.empty() ? text : raw},
            {"limit", limit},
        });
        const auto started = std::chrono::steady_clock::now();
        const auto answer = host.call("query", params, 12000);
        const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - started)
                                 .count();
        if (!answer) {
            check(false, "query 没有回答");
            return false;
        }
        result = *answer;
        std::printf("      %.0f ms，%d 条\n", static_cast<double>(ms), static_cast<int>(result["items"].toArray().size()));
        return true;
    }

    const Json::Array& items() const { return result["items"].toArray(); }

    bool close()
    {
        const auto answer = host.call("shutdown", Json(Json::Object {}), 3000);
        check(answer.has_value(), "shutdown 没有回答");
        const DWORD waited = ::WaitForSingleObject(host.process.hProcess, 3000);
        check(waited == WAIT_OBJECT_0, "shutdown 之后进程没有退出");
        DWORD code = 1;
        ::GetExitCodeProcess(host.process.hProcess, &code);
        check(code == 0, "退出码不是 0");
        return failures == 0;
    }
};

// ---------------------------------------------------------------- scenarios

void scenarioKeyword(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    if (run.query("笔记")) {
        const auto& items = run.items();
        check(items.size() >= 3, "关键词「笔记」结果太少");
        check(!items.empty() && !itemText(items.front(), "id").empty(), "结果没有 id");
        bool clean = true;
        for (const Json& item : items) {
            const std::string title = itemText(item, "title");
            if (title.find("<mark>") != std::string::npos || title.find("</mark>") != std::string::npos)
                clean = false;
            if (!item["data"]["backend"].toString().empty() && item["data"]["backend"].toString() != "api")
                clean = false;
        }
        check(clean, "标题里还留着 <mark>，或者没走内核 API");
        check(!itemText(items.front(), "subtitle").empty(), "没有第二行（文档 · 笔记本 · 时间）");
        check(!itemText(items.front(), "copy").empty(), "没有 copy");
    }
    run.close();
}

void scenarioChinese(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    if (run.query("同步失败")) {
        const auto& items = run.items();
        check(!items.empty(), "中文关键词没有结果");
        check(anyTitle(items, "同步"), "第一条不像命中的块");
        check(items.front()["data"].isObject(), "没有 data");
    }
    run.close();
}

void scenarioNoSpace(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    if (run.query("sy笔记", "regex", "sy笔记")) {
        const auto& items = run.items();
        check(!items.empty() && itemText(items.front(), "id") != "hint", "正则触发（sy笔记）没有结果");
    }
    run.close();
}

void scenarioEmpty(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    if (run.query("")) {
        const auto& items = run.items();
        check(items.size() == 1 && itemText(items.front(), "id") == "hint", "空关键词没有给出提示行");
    }
    run.close();
}

void scenarioNoResult(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    if (run.query("zzqqxx没有这个词")) {
        check(anyTitle(run.items(), "没有找到"), "空结果没有说没有找到");
    }
    run.close();
}

void scenarioFallback(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings({{"apiUrl", "http://127.0.0.1:1"}})))
        return;
    if (run.query("笔记")) {
        const auto& items = run.items();
        check(!items.empty(), "API 不通时命令行没有兜住");
        check(!items.empty() && items.front()["data"]["backend"].toString() == "cli", "后备没有走命令行");
    }
    run.close();
}

void scenarioUnreachable(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings({{"apiUrl", "http://127.0.0.1:1"}, {"backend", "api"}})))
        return;
    if (run.query("笔记")) {
        const auto& items = run.items();
        check(!items.empty() && items.front()["valid"].toBool(true) == false, "失败时没有给出提示行");
        check(anyTitle(items, "连不上"), "没有说连不上思源笔记");
        bool fake = false;
        for (const Json& item : items) {
            if (item["data"].isObject() && item["data"].has("backend")) // the 设置 row has data too
                fake = true;
        }
        check(!fake, "失败时不该编造结果");
    }
    run.close();
}

void scenarioBadToken(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings({{"backend", "api"}, {"token", "wrong-token-for-test"}})))
        return;
    if (run.query("笔记")) {
        check(anyTitle(run.items(), "token 不对"), "token 不对时没有说清楚");
    }
    run.close();
}

void scenarioActions(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    if (!run.query("笔记"))
        return;
    if (run.items().empty())
        return;
    const Json item = run.items().front();
    const std::string id = itemText(item, "id");

    const auto opened = run.host.call("action", Json(Json::Object {
                                                     {"command", "search"},
                                                     {"action", "open"},
                                                     {"text", "笔记"},
                                                     {"item", item},
                                                 }),
                                      5000);
    if (opened) {
        const auto& effects = (*opened)["effects"].toArray();
        check(!effects.empty(), "open 没有 effects");
        check(!effects.empty() && effects.front()["url"].toString() == "siyuan://blocks/" + id,
              "open 打开的不是 siyuan://blocks/" + id);
    } else {
        check(false, "open 没有回答");
    }

    const auto copied = run.host.call("action", Json(Json::Object {
                                                      {"command", "search"},
                                                      {"action", "copy"},
                                                      {"text", "笔记"},
                                                      {"item", item},
                                                  }),
                                      5000);
    if (copied) {
        const auto& effects = (*copied)["effects"].toArray();
        bool hasCopy = false;
        for (const Json& effect : effects) {
            if (effect["type"].toString() == "copy" && !effect["text"].toString().empty())
                hasCopy = true;
        }
        check(hasCopy, "copy 没有复制正文");
    } else {
        check(false, "copy 没有回答");
    }

    const auto referenced = run.host.call("action", Json(Json::Object {
                                                          {"command", "search"},
                                                          {"action", "copyref"},
                                                          {"text", "笔记"},
                                                          {"item", item},
                                                      }),
                                          5000);
    if (referenced) {
        const auto& effects = (*referenced)["effects"].toArray();
        bool hasRef = false;
        for (const Json& effect : effects) {
            const std::string text = effect["text"].toString();
            if (effect["type"].toString() == "copy" && text.rfind("((", 0) == 0)
                hasRef = true;
        }
        check(hasRef, "copyref 没有复制 ((块 ID \"标题\"))");
    } else {
        check(false, "copyref 没有回答");
    }
    run.close();
}

void scenarioDetails(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    if (!run.query("笔记"))
        return;
    if (run.items().empty())
        return;
    const auto answer = run.host.call("details", Json(Json::Object {
                                                      {"item", run.items().front()},
                                                      {"text", "笔记"},
                                                  }),
                                      5000);
    if (answer) {
        const std::string text = (*answer)["text"].toString();
        check(text.find("文档：") != std::string::npos, "details 没有文档标题");
        check(text.size() > 10, "details 正文太短");
    } else {
        check(false, "details 没有回答");
    }
    run.close();
}

// 新触发词：关键字模式 siyuan / 思源
void scenarioSiyuanKeyword(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    if (run.query("项目管理", "keyword", {}, 200, "siyuan")) {
        const auto& items = run.items();
        check(!items.empty() && itemText(items.front(), "id") != "hint", "siyuan 关键字没有结果");
        check(items.front()["data"].isObject(), "siyuan 关键字没有 data");
    }
    run.close();
}

// siyuan项目管理（正则触发，无空格）
void scenarioSiyuanNoSpace(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    if (run.query("siyuan项目管理", "regex", "siyuan项目管理")) {
        const auto& items = run.items();
        check(!items.empty() && itemText(items.front(), "id") != "hint", "siyuan项目管理 没有结果");
        bool stripped = true; // 触发词不该被当成关键词
        if (!items.empty() && itemText(items.front(), "title").find("siyuan") != std::string::npos)
            stripped = false;
        check(stripped, "siyuan 还留在关键词里");
    }
    run.close();
}

// 思源项目管理（正则触发）+ 老写法 sy 项目管理
void scenarioSiyuanChinese(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    if (run.query("思源项目管理", "regex", "思源项目管理")) {
        const auto& items = run.items();
        check(!items.empty() && itemText(items.front(), "id") != "hint", "思源项目管理 没有结果");
        bool stripped = true;
        for (const Json& item : items) {
            if (itemText(item, "title").find("思源项目管理") != std::string::npos && items.size() > 1)
                stripped = true;
        }
        (void)stripped;
    }
    if (run.query("sy 项目管理", "regex", "sy 项目管理")) {
        const auto& items = run.items();
        check(!items.empty() && itemText(items.front(), "id") != "hint", "sy 项目管理 没有结果");
    }
    run.close();
}

// 清单里的触发正则本身：该触发的触发，不该触发的（system / siyuanapi）不触发
void scenarioTriggerRegex(const std::wstring& exe)
{
    const std::wstring folder = exe.substr(0, exe.find_last_of(L"\\/"));
    const auto text = sy::readTextFile(folder + L"\\plugin.json");
    check(text.has_value(), "plugin.json 读不到");
    if (!text)
        return;
    const auto manifest = Json::parse(*text);
    check(manifest && manifest->isObject(), "plugin.json 不是 JSON");
    if (!manifest)
        return;

    const auto& commands = (*manifest)["commands"].toArray();
    check(!commands.empty(), "commands 是空的");
    if (commands.empty())
        return;
    const Json command = commands.front();
    const Json& keyword = command["keyword"];
    bool hasSiYuan = false, hasChinese = false, hasSy = false;
    for (const Json& k : keyword.isArray() ? keyword.toArray() : Json::Array()) {
        const std::string v = k.toString();
        if (v == "siyuan")
            hasSiYuan = true;
        else if (v == "思源")
            hasChinese = true;
        else if (v == "sy")
            hasSy = true;
    }
    check(hasSiYuan, "关键字里没有 siyuan");
    check(hasChinese, "关键字里没有 思源");
    check(!hasSy, "关键字里还留着 sy（会和别的插件撞车）");

    std::vector<std::wstring> regexes;
    for (const Json& t : command["triggers"].isArray() ? command["triggers"].toArray() : Json::Array()) {
        const std::string r = t["regex"].toString();
        if (!r.empty())
            regexes.push_back(winshun::wide(r));
    }
    check(!regexes.empty(), "清单里没有正则触发");
    auto hits = [&regexes](const std::wstring& input) {
        for (const std::wstring& r : regexes) {
            try {
                if (std::regex_match(input, std::wregex(r)))
                    return true;
            } catch (const std::exception&) {
            }
        }
        return false;
    };
    check(hits(L"siyuan项目管理"), "siyuan项目管理 不触发");
    check(hits(L"思源项目管理"), "思源项目管理 不触发");
    check(hits(L"sy项目管理"), "sy项目管理 不触发");
    check(hits(L"sy 项目管理"), "sy 项目管理 不触发");
    check(!hits(L"siyuanapi"), "siyuanapi 误触发");
    check(!hits(L"siyuans"), "siyuans 误触发");
    check(!hits(L"system"), "system 误触发");
    check(!hits(L"sys"), "sys 误触发");
}

// Only the protocol handshake: initialize then shutdown. Needs no SiYuan,
// no network, no token — what CI can always run.
void scenarioProtocol(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    const Json& result = run.result;
    check(result.isObject(), "initialize 的回答不是对象");
    check(result["name"].toString() == "思源笔记搜索", "插件的名字不对");
    run.close();
}

// The manifest details the plugin library cares about, without any host.
void scenarioManifestDetails(const std::wstring& exe)
{
    const std::wstring folder = exe.substr(0, exe.find_last_of(L"\\/"));
    const auto text = sy::readTextFile(folder + L"\\plugin.json");
    check(text.has_value(), "plugin.json 读不到");
    if (!text)
        return;
    const auto manifest = Json::parse(*text);
    check(manifest && manifest->isObject(), "plugin.json 不是 JSON");
    if (!manifest)
        return;

    check((*manifest)["author"].toString() == "tabortao", "author 不是 tabortao");
    check((*manifest)["license"].toString() == "MIT", "license 不是 MIT");
    check((*manifest)["homepage"].toString().rfind("https://", 0) == 0, "homepage 不是 https 链接");
    const std::string minimum = (*manifest)["minWinShun"].toString();
    check(minimum == "0.25.0", "minWinShun 不是 0.25.0");
    check(minimum >= "0.22.0", "minWinShun 低于未审核原生要求的 0.22.0");

    const std::string icon = (*manifest)["icon"].toString();
    check(!icon.empty(), "没有顶层 icon");
    check(icon.size() > 4 && icon.substr(icon.size() - 4) != ".svg", "icon 不能是 SVG");
    check(::GetFileAttributesW((folder + L"\\" + winshun::wide(icon)).c_str()) != INVALID_FILE_ATTRIBUTES,
          "icon 文件不在插件文件夹里");

    check((*manifest)["settingsWindow"].toBool(), "没有开 settingsWindow");
    check(::GetFileAttributesW((folder + L"\\README.md").c_str()) != INVALID_FILE_ATTRIBUTES,
          "插件文件夹里没有 README.md（官方 check 要求）");

    // 结果行上的动作必须声明齐：open / copy / copyref / settings
    const auto& actions = (*manifest)["commands"].toArray().empty()
        ? Json(Json(Json::Array {}))
        : (*manifest)["commands"].toArray().front()["actions"];
    bool open = false, copy = false, copyref = false, gear = false;
    for (const Json& a : actions.isArray() ? actions.toArray() : Json::Array()) {
        const std::string id = a["id"].toString();
        if (id == "open")
            open = true;
        else if (id == "copy")
            copy = true;
        else if (id == "copyref")
            copyref = true;
        else if (id == "settings")
            gear = true;
    }
    check(open && copy && copyref, "清单缺 open / copy / copyref 动作");
    check(gear, "清单缺 settings 动作");
}

// The text helpers on their own: entities, <mark>, truncation, timestamps.
void scenarioText(const std::wstring&)
{
    check(sy::plain("<mark>思源</mark>笔记") == "思源笔记", "plain 没有去掉 <mark>");
    check(sy::plain("&#123;&quot;a&quot;:1&#125;") == "{\"a\":1}", "plain 没有还原实体");
    check(sy::plain("a &amp; b&nbsp;c") == "a & b c", "plain 没有还原 &amp; / &nbsp;");
    check(sy::plain("第一行\n第二行") == "第一行 第二行", "plain 没有并成一行");
    check(sy::head("中文字符串", 2) == "中文…", "head 按字符截断不对");
    check(sy::head("abc", 10) == "abc", "head 把短字符串截了");
    check(sy::when("20261211092946") == "2026-12-11 09:29", "when 格式化不对");
    check(sy::when("nope").empty(), "when 把不是时间的东西当成了时间");
    check(sy::trim("  a  ") == "a", "trim 不对");

    // The token read from conf.json must never travel to another machine.
    check(sy::isLoopbackAddress("http://127.0.0.1:8263"), "127.0.0.1 没被当成本机");
    check(sy::isLoopbackAddress("http://127.5.6.7:6806"), "127.0.0.0/8 里别的地址没被当成本机");
    check(sy::isLoopbackAddress("http://localhost:6806"), "localhost 没被当成本机");
    check(sy::isLoopbackAddress("http://[::1]:6806"), "::1 没被当成本机");
    check(!sy::isLoopbackAddress("http://192.168.1.9:6806"), "局域网地址被当成了本机");
    check(!sy::isLoopbackAddress("https://notes.example.com"), "外部域名被当成了本机");
    check(!sy::isLoopbackAddress("http://127.0.0.1.evil.com:6806"), "伪装成本机的域名被放过了");
}

// The card's 「设置」 button: showSettings must lead to a host-rendered window
// (ui_open) with the six settings, the current values and the three buttons.
void scenarioSettings(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    run.host.call("showSettings", Json(Json::Object {}), 5000);
    Json spec;
    if (!run.host.waitTool("ui_open", spec, 8000)) {
        check(false, "showSettings 之后没有发 ui_open");
        run.close();
        return;
    }
    const std::string title = spec["title"].toString();
    check(title.find("设置") != std::string::npos, "窗口标题不像设置页");
    const std::string body = spec["body"].dump();
    for (const char* id : {"backend", "apiUrl", "token", "workspace", "cliPath", "maxResults", "effective",
                           "testout"})
        check(body.find(std::string("\"") + id + "\"") != std::string::npos,
              std::string("窗口里没有控件 ") + id);
    const std::string footer = spec["footer"].dump();
    for (const char* id : {"save", "reset", "test"})
        check(footer.find(std::string("\"") + id + "\"") != std::string::npos,
              std::string("窗口底部没有按钮 ") + id);
    // 当前生效的值看得见：探到的地址、来源、工作空间、siyuan.exe
    check(body.find("8263") != std::string::npos || body.find("port.json") != std::string::npos,
          "没显示探测到的地址或来源");
    std::printf("      ui_open：%s\n", title.c_str());
    run.close();
}

// Editing the form and pressing 保存: the values go back to the host, which is
// what writes Setting.* into WinShun.ini.
void scenarioSave(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    run.host.call("showSettings", Json(Json::Object {}), 5000);
    Json spec;
    if (!run.host.waitTool("ui_open", spec, 8000)) {
        check(false, "没有打开窗口");
        run.close();
        return;
    }
    Json values(Json::Object {{"backend", "cli"},
                              {"apiUrl", "http://127.0.0.1:9999"},
                              {"token", "tok-123"},
                              {"workspace", "F:\\SiYuan"},
                              {"cliPath", ""},
                              {"maxResults", 33}});
    run.host.event("change", "maxResults", values);
    run.host.event("click", "save", values);
    Json params;
    if (run.host.waitNotification("winshun/settings/update", params, 8000)) {
        const Json& sent = params["settings"];
        check(sent["backend"].toString() == "cli", "保存没有把 backend 送回去");
        check(sent["apiUrl"].toString() == "http://127.0.0.1:9999", "保存没有把 apiUrl 送回去");
        check(sent["token"].toString() == "tok-123", "保存没有把 token 送回去");
        check(sent["maxResults"].toInt(0) == 33, "保存没有把 maxResults 送回去");
        check(sent["maxResults"].isNumber(), "maxResults 不是数字，宿主会忽略它");
        std::printf("      settings/update：backend=%s maxResults=%d\n", sent["backend"].toString().c_str(),
                    static_cast<int>(sent["maxResults"].toInt(0)));
    } else {
        check(false, "保存没有发 winshun/settings/update");
    }
    run.close();
}

// 重置为自动：六个设置回到默认值。
void scenarioReset(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings({{"backend", "cli"}, {"apiUrl", "http://127.0.0.1:1"}, {"token", "x"},
                               {"workspace", "F:\\SiYuan"}, {"maxResults", 40}})))
        return;
    run.host.call("showSettings", Json(Json::Object {}), 5000);
    Json spec;
    if (!run.host.waitTool("ui_open", spec, 8000)) {
        check(false, "没有打开窗口");
        run.close();
        return;
    }
    run.host.event("click", "reset", Json(Json::Object {}));
    Json params;
    if (run.host.waitNotification("winshun/settings/update", params, 8000)) {
        const Json& sent = params["settings"];
        check(sent["backend"].toString() == "auto", "重置后 backend 不是 auto");
        check(sent["apiUrl"].toString().empty(), "重置后 apiUrl 不是空");
        check(sent["token"].toString().empty(), "重置后 token 不是空");
        check(sent["maxResults"].toInt(0) == 20, "重置后 maxResults 不是 20");
    } else {
        check(false, "重置没有发 winshun/settings/update");
    }
    run.close();
}

// 测试连接：两条路各一行，带耗时。
void scenarioTest(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    run.host.call("showSettings", Json(Json::Object {}), 5000);
    Json spec;
    if (!run.host.waitTool("ui_open", spec, 8000)) {
        check(false, "没有打开窗口");
        run.close();
        return;
    }
    run.host.event("click", "test", Json(Json::Object {}));
    Json patch;
    if (run.host.waitTool("ui_update", patch, 20000)) {
        const std::string text = patch.dump();
        check(text.find("思源内核 API") != std::string::npos, "测试结果里没有 API 那行");
        check(text.find("siyuan 命令行") != std::string::npos, "测试结果里没有命令行那行");
        check(text.find("ms") != std::string::npos, "测试结果没有耗时");
        std::printf("      ui_update：%s\n", patch["patch"]["testout"]["text"].toString().c_str());
    } else {
        check(false, "测试连接没有更新界面");
    }
    run.close();
}

// 结果里有一行「设置」；在任意一行右键选「设置」也能打开。
void scenarioEntry(const std::wstring& exe)
{
    Run run;
    if (!run.up(exe, settings()))
        return;
    if (!run.query("笔记"))
        return;
    bool found = false;
    for (const Json& item : run.items())
        if (itemText(item, "id") == "setup")
            found = true;
    check(found, "结果里没有「设置」那一行");
    bool menu = false;
    for (const Json& action : run.items().front()["actions"].toArray())
        if (action["id"].toString() == "settings")
            menu = true;
    check(menu, "结果行的右键菜单里没有「设置」");

    Json item = run.items().front();
    const auto answer = run.host.call("action", Json(Json::Object {{"command", "search"},
                                                                 {"action", "settings"},
                                                                 {"trigger", "keyword"},
                                                                 {"text", "笔记"},
                                                                 {"item", item}}),
                                      5000);
    check(answer.has_value(), "右键「设置」没有回答");
    Json spec;
    check(run.host.waitTool("ui_open", spec, 8000), "右键「设置」没有打开设置窗口");
    run.close();
}

} // namespace

int main(int argc, char** argv)
{
    ::SetConsoleOutputCP(CP_UTF8);
    const std::wstring folder = argc > 1 ? winshun::wide(argv[1]) : L"tabortao.siyuan-search";
    const std::wstring exe = folder + L"\\siyuan-search.exe";
    bool offline = false;
    std::string filter;
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--offline")
            offline = true;
        else
            filter = arg;
    }

    // The manifest: what Win顺 checks before it starts anything.
    const auto manifestText = sy::readTextFile(folder + L"\\plugin.json");
    check(manifestText.has_value(), "plugin.json 读不到");
    if (manifestText) {
        const auto manifest = Json::parse(*manifestText);
        check(manifest && manifest->isObject(), "plugin.json 不是 JSON");
        if (manifest) {
            check(manifest->has("manifest") && manifest->has("id") && manifest->has("version")
                      && manifest->has("commands"),
                  "plugin.json 缺必填字段");
            check((*manifest)["runtime"]["mode"].toString() == "resident", "runtime.mode 不是 resident");
            check((*manifest)["runtime"]["program"].toString() == "siyuan-search.exe",
                  "runtime.program 没有指向 siyuan-search.exe");
            check(::GetFileAttributesW(exe.c_str()) != INVALID_FILE_ATTRIBUTES, "插件文件夹里没有 exe");
        }
    }

    struct Case {
        const char* name;
        void (*run)(const std::wstring&);
    };
    const Case cases[] = {
        {"keyword", scenarioKeyword},   {"chinese", scenarioChinese},       {"nospace", scenarioNoSpace},
        {"empty", scenarioEmpty},       {"noresult", scenarioNoResult},     {"fallback", scenarioFallback},
        {"unreachable", scenarioUnreachable}, {"badtoken", scenarioBadToken}, {"actions", scenarioActions},
        {"details", scenarioDetails}, {"text", scenarioText}, {"settings", scenarioSettings},
        {"save", scenarioSave},       {"reset", scenarioReset}, {"test", scenarioTest},
        {"entry", scenarioEntry}, {"siyuankw", scenarioSiyuanKeyword}, {"siyuanns", scenarioSiyuanNoSpace},
        {"siyuancn", scenarioSiyuanChinese}, {"triggers", scenarioTriggerRegex},
        {"manifestd", scenarioManifestDetails}, {"protocol", scenarioProtocol},
    };

    // --offline: only what a bare Windows runner can check — no SiYuan, no
    // network, no token. The rest needs a running SiYuan and stays local.
    const char* const offlineOnly[] = {"manifestd", "triggers", "text", "protocol"};

    for (const Case& one : cases) {
        if (!filter.empty() && std::string(one.name).find(filter) == std::string::npos)
            continue;
        if (offline) {
            bool keep = false;
            for (const char* name : offlineOnly) {
                if (std::string(one.name) == name)
                    keep = true;
            }
            if (!keep)
                continue;
        }
        const int before = failures;
        std::printf("%-12s ", one.name);
        one.run(exe);
        std::printf("%s\n", failures == before ? "PASS" : "FAIL");
    }

    std::printf("\n%s\n", failures == 0 ? "全部通过" : "有失败");
    return failures == 0 ? 0 : 1;
}