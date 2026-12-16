// 控制台日志：KUI 有一个进程内的控制台缓冲区（kui::Console），DevTools 的 Console 面板显示的就是它。
//   * 写进去的有两路：页面脚本的 console.debug / info / warn / error（本页的 Lua），和引擎自己（图片加载成功 / 失败、脚本报错、非法的 DOM 操作……）；
//   * 宿主做三件事：打开控制台并决定「记录到哪一级」（Console::setMinLevel：低于这一级的消息引擎直接丢掉，不进缓冲区）、
//     把缓冲区读回来画在页面上（CDP 的 Console.getMessages，进程内派发，和 DevTools 面板读的是同一条命令）、清空（Console.clear）；
//   * 「Print to stderr」是 Console::setStderrOutput：消息同时打印到本程序的标准错误输出；
//   * DevTools 服务器在窗口创建后启动（Window::startDevTools），页面角上显示端口与已连接的客户端数；F12（Platform::setF12DevToolsEnabled）在系统浏览器里打开它，Console 面板里就是同样的消息。
//     页面不展示带访问令牌的完整地址（令牌等于钥匙）。
// 缓冲区是进程全局的，引擎自己的日志（渲染后端、图片……）也会出现在列表里。
// 页面是同目录的 page.html（各语言共用，含写日志的 Lua 脚本），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../devtools_runtime.h"

namespace {

constexpr const char* kEntryId = "native/devtools/01_console_log";
constexpr std::size_t kShownMax = 100;

struct Message {
    std::string level;      // debug / info / warn / error
    std::string category;
    std::string text;
    std::string time;
};

kui::Window* g_window = nullptr;
kui::Document* g_doc = nullptr;
std::string g_signature;    // 上一次画出来的内容摘要：没变就不重画

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }
void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string escapeHtml(const std::string& text) {
    std::string out;
    for (const char c : text) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c; break;
        }
    }
    return out;
}

// 多行消息（脚本报错带调用栈）在列表里只放第一行，后面写「(+N lines)」；完整文字在 DevTools 的 Console 面板里。
std::string summarize(const std::string& text) {
    const auto newline = text.find('\n');
    if (newline == std::string::npos) return text;
    const auto more = static_cast<int>(std::count(text.begin() + static_cast<std::ptrdiff_t>(newline), text.end(), '\n'));
    return text.substr(0, newline) + " (+" + std::to_string(more) + " lines)";
}

int levelRank(const std::string& level) {
    if (level == "debug") return 0;
    if (level == "info") return 1;
    if (level == "warn") return 2;
    return 3;
}

// 缓冲区里的全部消息（旧的在前）。
std::vector<Message> readMessages() {
    std::vector<Message> messages;
    const std::string response = kui::examples::devtools::devToolsCommand(*g_window, "Console.getMessages");
    for (const std::string& object : kui::examples::devtools::arrayObjects(response, "messages")) {
        Message message;
        message.level = kui::examples::devtools::jsonString(object, "level");
        message.category = kui::examples::devtools::jsonString(object, "category");
        message.text = kui::examples::devtools::jsonString(object, "message");
        message.time = kui::examples::devtools::jsonString(object, "timestamp");
        messages.push_back(message);
    }
    return messages;
}

// 角上的 DevTools 状态：端口与客户端数（令牌不展示）。
void renderDevToolsState() {
    const auto state = kui::examples::devtools::devToolsState(*g_window);
    auto* tag = byId("devState");
    if (!state.running) {
        tag->setClassName("kx-tag kx-tag-danger");
        tag->setTextContent("DevTools is not running");
        return;
    }
    tag->setClassName(state.clients > 0 ? "kx-tag kx-tag-success" : "kx-tag kx-tag-accent");
    tag->setTextContent("DevTools :" + std::to_string(state.port) + " · " + std::to_string(state.clients) +
                        (state.clients == 1 ? " client" : " clients"));
}

// 重画计数与列表；内容没变（摘要相同）就什么也不做。
void render(bool force) {
    const std::vector<Message> messages = readMessages();
    const std::string showLevel = kui::examples::controlValue(byId("showLevel"));
    const int minRank = showLevel == "error" ? 3 : (showLevel == "warn" ? 2 : 0);

    int counts[4] = {0, 0, 0, 0};
    for (const Message& message : messages) ++counts[levelRank(message.level)];
    std::string signature = showLevel + "|" + std::to_string(messages.size());
    if (!messages.empty()) signature += "|" + messages.back().text + "|" + messages.back().time;
    if (!force && signature == g_signature) return;
    g_signature = signature;

    setText("cntDebug", std::to_string(counts[0]));
    setText("cntInfo", std::to_string(counts[1]));
    setText("cntWarn", std::to_string(counts[2]));
    setText("cntError", std::to_string(counts[3]));
    setText("cntTotal", std::to_string(messages.size()));

    std::string html;
    std::size_t shown = 0;
    for (auto it = messages.rbegin(); it != messages.rend() && shown < kShownMax; ++it) {
        if (levelRank(it->level) < minRank) continue;
        html += "<div class=\"line l-" + escapeHtml(it->level) + "\"><span class=\"lv\">" + escapeHtml(it->level) +
                "</span><span class=\"cat\">" + escapeHtml(it->category) + "</span><span class=\"msg\">" +
                escapeHtml(summarize(it->text)) + "</span><span class=\"ts\">" + escapeHtml(it->time) + "</span></div>";
        ++shown;
    }
    if (html.empty()) html = "<div class=\"empty\">Nothing to show.</div>";
    byId("output")->setInnerHTML(html);
}

kui::LogLevel recordLevel(const std::string& value) {
    if (value == "error") return kui::LogLevel::Error;
    if (value == "warn") return kui::LogLevel::Warn;
    if (value == "info") return kui::LogLevel::Info;
    return kui::LogLevel::Debug;
}

} // namespace

int main() {
    kui::Platform::init();

    // 控制台默认是关的：本例打开它，记录从 Info 起（引擎的默认级别）；Debug 级别的消息要在页面上把「Record from」调到 Debug 才记。
    auto& console = kui::Console::instance();
    console.setEnabled(true);
    console.setMinLevel(kui::LogLevel::Info);
    console.setStderrOutput(false);
    kui::Platform::setF12DevToolsEnabled(true);   // F12 起 DevTools 服务器并在系统浏览器里打开它

    auto window = kui::Window::create({
        .title  = "KUI — Console Logging",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window, 1, /*bindScript=*/false);

    auto* doc = window->document();
    g_window = window.get();
    g_doc = doc;

    // 页面里的写日志按钮是 Lua 脚本，所以窗口要有脚本引擎（构建里没有脚本时页面照常显示，只是写不了日志）。
#ifdef KUI_HAS_SCRIPTING
    auto engine = kui::ScriptEngine::create();
    if (engine) {
        engine->bindDocument(doc);
        window->setScriptEngine(engine.get());
    }
#endif
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
#ifdef KUI_HAS_SCRIPTING
    if (engine) engine->executeScripts();
#endif
    hooks.start();                                  // 验证脚本设了环境变量时按它指定的端口起 DevTools
    kui::examples::devtools::ensureDevTools(*window);

    render(true);
    renderDevToolsState();

    // 引擎自己的日志与页面脚本的日志都不经过宿主，所以定时读缓冲区；DevTools 客户端数也一起刷新。
    kui::Platform::setInterval([]() {
        render(false);
        renderDevToolsState();
    }, 200);

    byId("recordLevel")->addEventListener("change", [](kui::Event&) {
        kui::Console::instance().setMinLevel(recordLevel(kui::examples::controlValue(byId("recordLevel"))));
    });
    byId("showLevel")->addEventListener("change", [](kui::Event&) { render(true); });
    byId("mirror")->addEventListener("change", [](kui::Event&) {
        kui::Console::instance().setStderrOutput(kui::examples::controlChecked(byId("mirror")));
    });
    byId("clearBtn")->addEventListener("click", [](kui::Event&) {
        kui::examples::devtools::devToolsCommand(*g_window, "Console.clear");
        render(true);
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
