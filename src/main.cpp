// 思源笔记搜索 —— Win顺 插件（C++，常驻）。
//
// 输入 `siyuan 关键词`、`思源关键词`（或 `sy 关键词`）就在思源笔记里搜索块和文档：
// Enter 在思源里跳到那一块，Ctrl+Enter 复制正文，Shift+Enter 复制块引用。
//
// The process speaks the Win顺 resident protocol (JSON-RPC 2.0, one line per
// message, UTF-8) on stdin/stdout; winshun.h wraps that. Diagnostics go to
// stderr, which Win顺 writes to plugins.log.

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <iterator>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "siyuan.h"
#include "winshun.h"

namespace {

const char* ICON = "ph:notebook";
const char* WARN = "ph:warning";
const char* GEAR = "ph:gear";

// The version shown in the window is the one in the exe's own VERSIONINFO, so it
// can never fall behind version.rc again (it once said 0.3.0 for three releases).
std::string ownVersion()
{
    wchar_t path[MAX_PATH * 2];
    const DWORD n = ::GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    if (n == 0 || n >= std::size(path))
        return {};
    DWORD size = ::GetFileVersionInfoSizeW(path, nullptr);
    if (size == 0)
        return {};
    std::vector<char> buffer(size);
    if (!::GetFileVersionInfoW(path, 0, size, buffer.data()))
        return {};
    VS_FIXEDFILEINFO* info = nullptr;
    UINT infoSize = 0;
    if (!::VerQueryValueW(buffer.data(), L"\\", reinterpret_cast<void**>(&info), &infoSize)
        || info == nullptr || infoSize < sizeof(VS_FIXEDFILEINFO))
        return {};
    const unsigned major = HIWORD(info->dwProductVersionMS);
    const unsigned minor = LOWORD(info->dwProductVersionMS);
    const unsigned patch = HIWORD(info->dwProductVersionLS);
    return std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch);
}

const std::string& version()
{
    static const std::string value = ownVersion();
    return value;
}

const char* BACKEND_LABEL_API = "思源内核 API";
const char* BACKEND_LABEL_CLI = "siyuan 命令行";

std::vector<winshun::Action> actions()
{
    return {
        {"open", "打开笔记", "Enter"},
        {"copy", "复制正文", "Ctrl+Enter"},
        {"copyref", "复制块引用", "Shift+Enter"},
        {"settings", "设置"},  // no key: right-click menu only
    };
}

winshun::Item hint(const std::string& title, const std::string& subtitle = {})
{
    return winshun::Item("hint", title, subtitle).withIcon(ICON).invalid();
}

// A row that takes the user's next step: opening this plugin's settings window.
// Enter on it (or "打开" in the content pane, which equals Enter) opens the
// window the plugin renders through the host (`settingsWindow` + `ui_open`).
winshun::Item setupRow()
{
    return winshun::Item("setup", "思源笔记设置",
                         "地址、token、工作空间、条数、测试连接")
        .withIcon(GEAR)
        .withPreview("Enter 打开设置窗口；也可以在任意一行上右键 › 设置")
        .withActions({{"settings", "设置", "Enter"}})
        .withData(winshun::Json(winshun::Json::Object {{"kind", "settings"}}));
}

winshun::Items withSetup(winshun::Items rows)
{
    rows.push_back(setupRow());
    return rows;
}

// Errors never pretend to have results: each row says what to do next.
winshun::Items errorRows(const sy::Error& error)
{
    if (error.kind == sy::Kind::Auth) {
        winshun::Items rows;
        rows.push_back(winshun::Item("error", "思源的 token 不对",
                                     "在插件设置里填 API token，或留空让它从工作空间的 conf/conf.json 读")
                           .withIcon(WARN)
                           .invalid());
        rows.push_back(winshun::Item("token", "思源 › 设置 › 关于 › API token",
                                     "复制那一串填进插件设置的 API token")
                           .withIcon(ICON)
                           .invalid());
        rows.push_back(winshun::Item("cli", "或者把搜索方式改成 siyuan 命令行",
                                     "命令行直接读数据库，不需要 token")
                           .withIcon(ICON)
                           .invalid());
        return withSetup(std::move(rows));
    }

    if (error.kind == sy::Kind::All) {
        winshun::Items rows;
        bool unreachable = false;
        for (const sy::Error& attempt : error.errors) {
            if (attempt.kind == sy::Kind::Unreachable)
                unreachable = true;
        }
        if (unreachable) {
            rows.push_back(winshun::Item("error", "连不上思源笔记",
                                         "思源没开？打开思源后再搜一次；也可以让插件改用命令行")
                               .withIcon(WARN)
                               .invalid());
        }
        for (const sy::Error& attempt : error.errors) {
            if ((attempt.kind == sy::Kind::Cli || attempt.kind == sy::Kind::Api) && !attempt.title.empty()) {
                rows.push_back(winshun::Item(attempt.kind == sy::Kind::Cli ? "error-cli" : "error-api",
                                             attempt.title, attempt.detail.empty() ? "" : attempt.detail)
                                   .withIcon(WARN)
                                   .invalid());
            }
        }
        rows.push_back(winshun::Item("cli", "改用命令行：设置 › 插件 › 思源笔记 › 搜索方式 › siyuan 命令行",
                                     "思源关着也能搜（读工作空间的数据库），只是慢一点")
                           .withIcon(ICON)
                           .invalid());
        return withSetup(std::move(rows));
    }

    if (error.kind == sy::Kind::Cli) {
        winshun::Items rows;
        rows.push_back(winshun::Item("error", error.title,
                                     error.detail.empty() ? "在插件设置里填 siyuan.exe 和工作空间路径"
                                                          : error.detail)
                           .withIcon(WARN)
                           .invalid());
        return withSetup(std::move(rows));
    }

    winshun::Items rows;
    rows.push_back(winshun::Item("error", error.title.empty() ? "没能搜索思源笔记" : error.title,
                                 error.detail)
                       .withIcon(WARN)
                       .invalid());
    return withSetup(std::move(rows));
}

// The trigger word is not part of the query: `siyuan 项目管理`, `思源项目管理`,
// `sy项目管理` (regex triggers) → "项目管理". `sy` stays as a private alias.
std::string keywordOf(const winshun::Query& q)
{
    const std::string text = winshun::trim(q.text);
    if (q.trigger != "regex")
        return text;
    for (const std::string* body : {&q.raw, &q.text}) {
        std::string value = winshun::trim(*body);
        if (value.size() < 2)
            continue;
        std::size_t lead = 0; // bytes of the trigger word
        if (value.size() >= 6 && value.compare(0, 6, "siyuan") == 0) {
            lead = 6;
        } else if (value.size() >= 6 && value.compare(0, 6, "\xE6\x80\x9D\xE6\xBA\x90") == 0) { // 思源 (U+601D U+6E90)
            lead = 6;
        } else {
            std::string head = value.substr(0, 2);
            for (char& ch : head)
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            if (head != "sy")
                continue;
            lead = 2;
        }
        std::string rest = value.substr(lead);
        for (;;) {
            if (!rest.empty() && (rest.front() == ' ' || rest.front() == '	' || rest.front() == ':'))
                rest.erase(0, 1);
            else if (rest.size() >= 3 && static_cast<unsigned char>(rest[0]) == 0xEF
                && static_cast<unsigned char>(rest[1]) == 0xBC
                && static_cast<unsigned char>(rest[2]) == 0x9A) // full-width colon
                rest.erase(0, 3);
            else
                break;
        }
        return winshun::trim(rest);
    }
    return text;
}

int limitOf(const winshun::Json& settings, int hostLimit)
{
    int wanted = sy::settingInt(settings, "maxResults", 20);
    wanted = std::max(5, std::min(50, wanted));
    if (hostLimit <= 0)
        hostLimit = 200;
    return std::max(1, std::min(wanted, hostLimit));
}


// ---- the settings window ------------------------------------------------------
//
// Win顺 的官方形态（docs/plugins.md）：清单写 "settingsWindow": true 后，卡片上
// 多一个「设置」按钮，点击时宿主发 showSettings；插件用 hostUi（ui_open/ui_update，
// 需要 ui 权限）让主程序渲染自己的窗口。tool() 不能在本进程的协议线程（serve()）
// 里调，否则回答永远到不了，所以窗口的所有调用都在下面这个工作线程里做。

winshun::Json node(const std::string& type, winshun::Json::Object props)
{
    props["type"] = winshun::Json(type);
    return winshun::Json(std::move(props));
}

winshun::Json kvItems(const sy::Conn& conn, const std::string& backend)
{
    winshun::Json::Array items;
    auto add = [&items](const std::string& label, const std::string& value, const char* tone) {
        items.push_back(winshun::Json(winshun::Json::Object {
            {"label", winshun::Json(label)},
            {"value", winshun::Json(value.empty() ? std::string("—") : value)},
            {"mono", winshun::Json(true)},
            {"tone", winshun::Json(tone)},
        }));
    };
    add("搜索方式", backend, "default");
    if (conn.hasBase()) {
        add("内核地址", conn.base, "ok");
        add("地址来源", conn.explicitBase ? "设置里填的" : "port.json 自动探测", "muted");
    } else {
        add("内核地址", "没有探到", "warn");
        add("地址来源", conn.explicitBase ? "设置里填的（连不上）" : "自动探测失败", "muted");
    }
    if (conn.token.empty())
        add("token", "没有（API 会返回 401）", "warn");
    else if (!conn.explicitToken && !sy::isLoopbackAddress(conn.base))
        add("token", "来自 conf.json，只发给本机；这个地址不发", "warn");
    else
        add("token", conn.explicitToken ? "设置里填的" : "来自 conf.json", "default");
    add("工作空间", conn.workspace, conn.workspace.empty() ? "warn" : "default");
    add("siyuan.exe", conn.cli, conn.cli.empty() ? "warn" : "default");
    return winshun::Json(std::move(items));
}

std::string backendLabel(const std::string& backend)
{
    if (backend == "api")
        return "只用 API";
    if (backend == "cli")
        return "强制命令行";
    return "自动（API 优先，命令行后备）";
}

std::string textOf(const winshun::Json& values, const char* key, const std::string& fallback)
{
    const winshun::Json& value = values[key];
    if (value.isString())
        return winshun::trim(value.toString());
    if (value.isNumber())
        return std::to_string(static_cast<long long>(value.toNumber()));
    return fallback;
}

long long numberOf(const winshun::Json& values, const char* key, long long fallback)
{
    const winshun::Json& value = values[key];
    if (value.isNumber())
        return static_cast<long long>(value.toNumber());
    if (value.isString()) {
        try {
            return std::stoll(value.toString());
        } catch (...) {
            return fallback;
        }
    }
    return fallback;
}

// The six settings as they would be after the window's edits.
winshun::Json merged(const winshun::Json& settings, const winshun::Json& values)
{
    winshun::Json out = settings;
    auto put = [&out](const char* key, winshun::Json value) { out.set(key, std::move(value)); };
    put("backend", winshun::Json(textOf(values, "backend", sy::settingText(settings, "backend"))));
    put("apiUrl", winshun::Json(textOf(values, "apiUrl", sy::settingText(settings, "apiUrl"))));
    put("token", winshun::Json(textOf(values, "token", sy::settingText(settings, "token"))));
    put("workspace", winshun::Json(textOf(values, "workspace", sy::settingText(settings, "workspace"))));
    put("cliPath", winshun::Json(textOf(values, "cliPath", sy::settingText(settings, "cliPath"))));
    const long long limit = std::max(5LL, std::min(50LL, numberOf(values, "maxResults", 20)));
    put("maxResults", winshun::Json(limit));
    return out;
}

// What updateSettings() sends back to Win顺: only declared settings, and a
// `number` has to arrive as a number. (password/folder/file/hotkey cannot be
// written this way, so the token setting is declared as text.)
winshun::Json writable(const winshun::Json& settings)
{
    return winshun::Json(winshun::Json::Object {
        {"backend", winshun::Json(sy::settingText(settings, "backend"))},
        {"apiUrl", winshun::Json(sy::settingText(settings, "apiUrl"))},
        {"token", winshun::Json(sy::settingText(settings, "token"))},
        {"workspace", winshun::Json(sy::settingText(settings, "workspace"))},
        {"cliPath", winshun::Json(sy::settingText(settings, "cliPath"))},
        {"maxResults", winshun::Json(std::max(5, std::min(50, sy::settingInt(settings, "maxResults", 20))))},
    });
}

winshun::Json valuesOf(const winshun::Json& settings)
{
    return winshun::Json(winshun::Json::Object {
        {"backend", winshun::Json(sy::settingText(settings, "backend"))},
        {"apiUrl", winshun::Json(sy::settingText(settings, "apiUrl"))},
        {"token", winshun::Json(sy::settingText(settings, "token"))},
        {"workspace", winshun::Json(sy::settingText(settings, "workspace"))},
        {"cliPath", winshun::Json(sy::settingText(settings, "cliPath"))},
        {"maxResults", winshun::Json(sy::settingInt(settings, "maxResults", 20))},
    });
}

std::string testText(const sy::Test& result)
{
    auto line = [](const std::string& name, const sy::Probe& probe) {
        std::string out = name + (probe.ok ? "  ✓  " : "  ✗  ") + std::to_string(probe.ms) + " ms";
        if (!probe.detail.empty())
            out += "  ·  " + probe.detail;
        if (!probe.error.empty())
            out += "  ·  " + probe.error;
        return out;
    };
    std::string out = line("思源内核 API", result.api);
    out += "\n" + line("siyuan 命令行", result.cli);
    return out;
}

class SiYuanSearch final : public winshun::Plugin {
protected:
    winshun::Items query(const winshun::Query& q) override
    {
        m_lastQuery = q.queryId;
        const winshun::Json& settings = this->settings();
        const std::string keyword = keywordOf(q);
        if (keyword.empty())
            return {hint("搜索思源笔记：先打关键词", "例如 siyuan 项目管理、思源 周报（sy 也可以）")};

        const int limit = limitOf(settings, q.limit);
        sy::Error error;
        const auto found = sy::search(settings, keyword, limit, error);
        if (!found)
            return errorRows(error);

        if (found->rows.empty())
            return {hint("「" + keyword + "」没有找到", "换一个词试试，或者先在思源里确认这条笔记存在")};

        const std::string backendLabel =
            found->backend == "cli" ? BACKEND_LABEL_CLI : BACKEND_LABEL_API;
        const bool details = capabilities()["details"].toBool();
        winshun::Items items;
        items.reserve(found->rows.size());
        for (const sy::Row& row : found->rows) {
            std::vector<std::string> previewParts;
            for (const std::string& part : {row.doc, row.path, row.updated, backendLabel}) {
                if (!part.empty())
                    previewParts.push_back(part);
            }
            std::string preview;
            for (std::size_t i = 0; i < previewParts.size(); ++i)
                preview += (i ? "\n" : "") + previewParts[i];

            winshun::Item item(row.id, row.title, row.subtitle);
            item.withIcon(ICON)
                .withCopy(row.text.empty() ? row.title : row.text)
                .withPreview(preview)
                .withData(winshun::Json(winshun::Json::Object {
                    {"id", row.id},
                    {"title", row.title},
                    {"text", row.text},
                    {"content", row.content},
                    {"doc", row.doc},
                    {"path", row.path},
                    {"backend", found->backend},
                }))
                .withActions(actions());
            if (details)
                item.withDetails();
            items.push_back(std::move(item));
        }
        return withSetup(std::move(items));
    }

    // The same 20 seconds of cache for identical words.
    winshun::Json queryResult(const winshun::Query& q) override
    {
        return winshun::Json(winshun::Json::Object {
            {"items", winshun::itemsJson(query(q))},
            {"cache", 20},
        });
    }

    winshun::Effects action(const winshun::ActionRequest& request) override
    {
        const winshun::Json& item = request.item;
        const winshun::Json& data = item["data"];
        const std::string blockId = data["id"].isString() ? data["id"].toString() : item["id"].toString();
        const std::string title = data["title"].isString() ? data["title"].toString() : item["title"].toString();
        std::string body = data["content"].isString() ? data["content"].toString() : data["text"].toString();
        if (body.empty())
            body = item["copy"].toString();

        std::string verb = request.action.empty() ? "default" : request.action;
        for (char& ch : verb)
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));

        // The 设置 row and the right-click menu entry on any result.
        if (verb == "settings") {
            openSettings();
            return {winshun::effect::notify("已打开思源笔记设置"), winshun::effect::hide()};
        }

        if (verb == "copy")
            return {winshun::effect::copy(body.empty() ? title : body), winshun::effect::notify("已复制思源正文"),
                    winshun::effect::hide()};

        if (verb == "copyref") {
            std::string anchor = title.empty() ? "引用" : title;
            std::replace(anchor.begin(), anchor.end(), '"', '\'');
            const std::string reference =
                blockId.empty() ? body : "((" + blockId + " \"" + anchor + "\"))";
            return {winshun::effect::copy(reference), winshun::effect::notify("已复制块引用，粘进思源即可"),
                    winshun::effect::hide()};
        }

        if (blockId.empty())
            return {winshun::effect::notify("这一行没有块 ID，打不开"), winshun::effect::hide()};

        // siyuan:// is the link protocol SiYuan registers; ShellExecute hands it
        // to the running SiYuan and jumps to that block.
        return {winshun::effect::openUrl("siyuan://blocks/" + blockId), winshun::effect::hide()};
    }

    std::optional<winshun::Json> details(const winshun::Json& item, const std::string&) override
    {
        const winshun::Json& data = item["data"];
        const std::string body = data["content"].isString() ? data["content"].toString()
                                                            : data["text"].toString();
        std::vector<std::string> head;
        if (!data["doc"].toString().empty())
            head.push_back("文档：" + data["doc"].toString());
        if (!data["path"].toString().empty())
            head.push_back("路径：" + data["path"].toString());
        std::string text;
        for (std::size_t i = 0; i < head.size(); ++i)
            text += (i ? "\n" : "") + head[i];
        if (!text.empty())
            text += "\n\n";
        text += body;
        return winshun::Json(winshun::Json::Object {{"text", winshun::trim(text)}});
    }

    void cancel(long long queryId) override
    {
        if (m_lastQuery == queryId)
            m_lastQuery = 0;
    }

    // The address, the token or the workspace changed: probe again next time.
    void settingsChanged(const winshun::Json& settings) override
    {
        sy::forget();
        m_uiSettings = settings;
    }

    // The card's 「设置」 button (manifest: "settingsWindow": true), and the
    // 设置 row / right-click entry.
    void showSettings() override { openSettings(); }

    // Clicks and edits in the window the host renders for us.
    void uiEvent(const winshun::Json& event) override
    {
        winshun::Json::Object command {{"kind", "event"}, {"event", event}};
        post(winshun::Json(std::move(command)));
    }

    void shuttingDown() override { stopUi(); }

    std::string name() const override { return "思源笔记搜索"; }

private:
    long long m_lastQuery = 0;

    // ---- the settings window, on its own thread -------------------------------
    //
    // tool() must not be called on the protocol thread: the answer is delivered
    // by serve()'s loop, which would be blocked inside showSettings(). Everything
    // the window needs therefore runs on the thread below.

    void openSettings()
    {
        winshun::Json::Object command {{"kind", "open"}, {"settings", settings()}};
        post(winshun::Json(std::move(command)));
    }

    void post(winshun::Json command)
    {
        {
            const std::lock_guard<std::mutex> lock(m_uiMutex);
            if (m_uiStopped)
                return;
            m_uiQueue.push_back(std::move(command));
            if (!m_uiThread.joinable())
                m_uiThread = std::thread(&SiYuanSearch::uiLoop, this);
        }
        m_uiCv.notify_one();
    }

    void stopUi()
    {
        m_uiCancel.store(true);
        {
            const std::lock_guard<std::mutex> lock(m_uiMutex);
            m_uiStopped = true;
            m_uiQueue.clear();
        }
        m_uiCv.notify_all();
        if (m_uiThread.joinable())
            m_uiThread.detach();
    }

    void uiLoop()
    {
        for (;;) {
            winshun::Json command;
            {
                std::unique_lock<std::mutex> lock(m_uiMutex);
                m_uiCv.wait(lock, [this] { return m_uiStopped || !m_uiQueue.empty(); });
                if (m_uiStopped)
                    return;
                command = std::move(m_uiQueue.front());
                m_uiQueue.pop_front();
            }
            const std::string kind = command["kind"].toString();
            if (kind == "open")
                showWindow(command["settings"]);
            else if (kind == "event")
                handleEvent(command["event"]);
        }
    }

    // The window's contents: current values and where they came from, the six
    // settings, and a test-connection button.
    winshun::Json windowSpec()
    {
        const winshun::Json settings = merged(m_uiSettings, m_uiValues);
        const sy::Conn conn = sy::connection(settings);
        const std::string backend = sy::settingText(settings, "backend");

        winshun::Json::Array sections;
        sections.push_back(node("section", {
            {"title", winshun::Json("怎么用")},
            {"children", winshun::Json(winshun::Json::Array {
                 node("text", {{"id", winshun::Json("usage")},
                               {"selectable", winshun::Json(true)},
                               {"text", winshun::Json("触发词：siyuan 项目管理、思源 项目管理；也可以不带空格：siyuan项目管理、思源项目管理。老写法 sy 项目管理、sy项目管理 仍然可用。Enter 在思源里打开，Ctrl+Enter 复制正文，Shift+Enter 复制块引用。")}}),
             })},
        }));
        sections.push_back(node("section", {
            {"title", winshun::Json("当前生效")},
            {"subtitle", winshun::Json("插件这次真正用到的地址、token、工作空间和命令行；改了设置点保存后重新探测")},
            {"children", winshun::Json(winshun::Json::Array {
                 node("kv", {{"id", winshun::Json("effective")},
                             {"items", kvItems(conn, backendLabel(backend))}}),
             })},
        }));

        winshun::Json::Array fields;
        fields.push_back(node("choice", {
            {"id", winshun::Json("backend")},
            {"label", winshun::Json("搜索方式")},
            {"description", winshun::Json("自动：先问内核，连不上再读库；只用 API：连不上就报错；强制命令行：不看内核端口")},
            {"value", winshun::Json(backend.empty() ? std::string("auto") : backend)},
            {"options", winshun::Json(winshun::Json::Array {
                 winshun::Json(winshun::Json::Object {{"value", winshun::Json("auto")},
                                                      {"label", winshun::Json("自动（API 优先，命令行后备）")}}),
                 winshun::Json(winshun::Json::Object {{"value", winshun::Json("api")},
                                                      {"label", winshun::Json("只用 API（连不上就报错）")}}),
                 winshun::Json(winshun::Json::Object {{"value", winshun::Json("cli")},
                                                      {"label", winshun::Json("强制命令行（读工作空间数据库）")}}),
             })},
        }));
        fields.push_back(node("input", {
            {"id", winshun::Json("apiUrl")},
            {"label", winshun::Json("思源地址")},
            {"description", winshun::Json("留空自动探测；填了就优先用它，例如 http://127.0.0.1:8263")},
            {"placeholder", winshun::Json(conn.hasBase() ? conn.base : std::string("http://127.0.0.1:6806"))},
            {"value", winshun::Json(sy::settingText(settings, "apiUrl"))},
        }));
        fields.push_back(node("input", {
            {"id", winshun::Json("token")},
            {"label", winshun::Json("API token")},
            {"description", winshun::Json("留空则从工作空间 conf/conf.json 的 api.token 读；思源 › 设置 › 关于 › API token")},
            {"placeholder", winshun::Json("留空自动读 conf.json")},
            {"value", winshun::Json(sy::settingText(settings, "token"))},
        }));
        fields.push_back(node("input", {
            {"id", winshun::Json("workspace")},
            {"label", winshun::Json("工作空间")},
            {"description", winshun::Json("命令行后备用；留空自动探测（workspace.json）")},
            {"placeholder", winshun::Json(conn.workspace.empty() ? std::string("例如 F:\\SiYuan") : conn.workspace)},
            {"value", winshun::Json(sy::settingText(settings, "workspace"))},
        }));
        fields.push_back(node("input", {
            {"id", winshun::Json("cliPath")},
            {"label", winshun::Json("siyuan.exe")},
            {"description", winshun::Json("留空自动查找（PATH、Program Files\\SiYuan\\resources\\kernel）")},
            {"placeholder", winshun::Json(conn.cli.empty() ? std::string("siyuan.exe") : conn.cli)},
            {"value", winshun::Json(sy::settingText(settings, "cliPath"))},
        }));
        fields.push_back(node("slider", {
            {"id", winshun::Json("maxResults")},
            {"label", winshun::Json("最多结果数")},
            {"description", winshun::Json("5–50；也受 Win顺 自己的每屏上限约束")},
            {"min", winshun::Json(5)},
            {"max", winshun::Json(50)},
            {"step", winshun::Json(1)},
            {"decimals", winshun::Json(0)},
            {"unit", winshun::Json("条")},
            {"value", winshun::Json(sy::settingInt(settings, "maxResults", 20))},
        }));
        sections.push_back(node("section", {
            {"title", winshun::Json("配置")},
            {"subtitle", winshun::Json("保存后由 Win顺 写进 WinShun.ini 的 [Plugin.tabortao.siyuan-search] 段（Setting.*）")},
            {"children", winshun::Json(std::move(fields))},
        }));
        sections.push_back(node("section", {
            {"title", winshun::Json("测试连接")},
            {"children", winshun::Json(winshun::Json::Array {
                 node("text", {{"id", winshun::Json("testout")},
                               {"variant", winshun::Json("mono")},
                               {"tone", winshun::Json("muted")},
                               {"selectable", winshun::Json(true)},
                               {"text", winshun::Json("还没测过：点下面的「测试连接」")}}),
                 node("text", {{"variant", winshun::Json("caption")},
                               {"tone", winshun::Json("faint")},
                               {"text", winshun::Json("API 走 POST /api/system/version（验端口和 token），命令行走 siyuan.exe sql（验程序和工作空间）")}}),
             })},
        }));

        winshun::Json::Array buttons;
        buttons.push_back(node("button", {{"id", winshun::Json("save")},
                                          {"text", winshun::Json("保存")},
                                          {"icon", winshun::Json("ph:check")},
                                          {"variant", winshun::Json("primary")}}));
        buttons.push_back(node("button", {{"id", winshun::Json("reset")},
                                          {"text", winshun::Json("重置为自动")},
                                          {"icon", winshun::Json("ph:arrow-counter-clockwise")},
                                          {"variant", winshun::Json("subtle")}}));
        buttons.push_back(node("button", {{"id", winshun::Json("test")},
                                          {"text", winshun::Json("测试连接")},
                                          {"icon", winshun::Json("ph:plug")},
                                          {"variant", winshun::Json("subtle")}}));
        buttons.push_back(node("button", {{"text", winshun::Json("关闭")},
                                          {"close", winshun::Json(true)}}));

        return winshun::Json(winshun::Json::Object {
            {"id", winshun::Json("main")},
            {"title", winshun::Json("思源笔记搜索 · 设置")},
            {"subtitle", winshun::Json(std::string("tabortao.siyuan-search ") + version())},
            {"icon", winshun::Json(ICON)},
            {"width", winshun::Json(760)},
            {"height", winshun::Json(640)},
            {"body", winshun::Json(winshun::Json::Array {
                 node("column", {{"spacing", winshun::Json(14)},
                                 {"children", winshun::Json(std::move(sections))}}),
             })},
            {"footer", winshun::Json(winshun::Json::Object {
                 {"actions", winshun::Json(std::move(buttons))}})},
        });
    }

    void showWindow(const winshun::Json& settings)
    {
        if (!hasHostUi()) {
            // 旧版 Win顺 没有主程序渲染的窗口：退回到插件卡片上的设置表单。
            notifyUser("这个 Win顺 版本不支持插件自己的设置窗口，请在插件卡片里改设置");
            return;
        }
        m_uiSettings = settings.isObject() ? settings : this->settings();
        if (!m_uiValues.isObject())
            m_uiValues = valuesOf(m_uiSettings);
        m_uiOpen = true;
        openUi(windowSpec(), &m_uiCancel);
    }

    void refreshEffective(const winshun::Json& settings)
    {
        const sy::Conn conn = sy::connection(settings);
        winshun::Json::Object effective;
        effective["items"] = kvItems(conn, backendLabel(sy::settingText(settings, "backend")));
        winshun::Json::Object patch;
        patch["effective"] = winshun::Json(std::move(effective));
        winshun::Json::Object spec;
        spec["id"] = winshun::Json("main");
        spec["patch"] = winshun::Json(std::move(patch));
        updateUi(winshun::Json(std::move(spec)), &m_uiCancel);
    }

    void notice(const std::string& text, const char* tone)
    {
        winshun::Json::Object notice;
        notice["text"] = winshun::Json(text);
        notice["tone"] = winshun::Json(tone);
        winshun::Json::Object spec;
        spec["id"] = winshun::Json("main");
        spec["notice"] = winshun::Json(std::move(notice));
        updateUi(winshun::Json(std::move(spec)), &m_uiCancel);
    }

    void handleEvent(const winshun::Json& event)
    {
        const std::string type = event["type"].toString();
        if (type == "close") {
            m_uiOpen = false;
            return;
        }
        if (event["values"].isObject())
            m_uiValues = event["values"];
        if (type != "click")
            return;

        const std::string id = event["id"].toString();
        if (id == "save") {
            const winshun::Json settings = merged(m_uiSettings, m_uiValues);
            updateSettings(writable(settings));
            sy::forget();
            m_uiSettings = settings;
            refreshEffective(settings);
            notice("已保存，下一次搜索生效", "ok");
            return;
        }
        if (id == "reset") {
            m_uiValues = winshun::Json(winshun::Json::Object {
                {"backend", winshun::Json("auto")},
                {"apiUrl", winshun::Json("")},
                {"token", winshun::Json("")},
                {"workspace", winshun::Json("")},
                {"cliPath", winshun::Json("")},
                {"maxResults", winshun::Json(20)},
            });
            const winshun::Json settings = merged(m_uiSettings, m_uiValues);
            updateSettings(writable(settings));
            sy::forget();
            m_uiSettings = settings;
            winshun::Json::Object values;
            values["id"] = winshun::Json("main");
            values["values"] = m_uiValues;
            updateUi(winshun::Json(std::move(values)));
            refreshEffective(settings);
            notice("已恢复自动探测", "ok");
            return;
        }
        if (id == "test") {
            const winshun::Json settings = merged(m_uiSettings, m_uiValues);
            const sy::Test result = sy::test(settings);
            const bool ok = result.api.ok || result.cli.ok;
            winshun::Json::Object line;
            line["text"] = winshun::Json(testText(result));
            line["tone"] = winshun::Json(ok ? "ok" : "error");
            winshun::Json::Object patch;
            patch["testout"] = winshun::Json(std::move(line));
            winshun::Json::Object spec;
            spec["id"] = winshun::Json("main");
            spec["patch"] = winshun::Json(std::move(patch));
            updateUi(winshun::Json(std::move(spec)), &m_uiCancel);
            return;
        }
    }

    std::mutex m_uiMutex;
    std::condition_variable m_uiCv;
    std::deque<winshun::Json> m_uiQueue;
    std::thread m_uiThread;
    bool m_uiStopped = false;
    bool m_uiOpen = false;
    // Set on shutdown: a worker waiting for a tool answer returns at once,
    // because that answer comes from serve(), which is already stopping.
    std::atomic_bool m_uiCancel{false};
    winshun::Json m_uiSettings;
    winshun::Json m_uiValues;
};

} // namespace

// wmain: the plugin takes no command-line arguments (everything comes from
// stdin as UTF-8 JSON), but the entry point stays wide so any future arguments
// are Unicode; paths and CLI arguments are converted with winshun::wide().
int wmain()
{
    // Deliberately not destroyed: the settings worker is detached on shutdown
    // (it can only finish after serve() declares the tool channel closed), and
    // the process exits right after serve() returns.
    auto* plugin = new SiYuanSearch();
    return plugin->serve();
}
