// 多 target 统一发现：本进程开三个窗口，每个窗口各自 Window::startDevTools(端口) 监听一个独立端口（默认 9229 / 9230 / 9231，被占用时引擎顺延到后面空闲的端口）。
// 每个 DevTools 服务器启动时把自己登记进「跨进程发现表」（系统临时目录里的 kui-devtools 文件夹，窗口关闭 / 服务器停止时摘掉），
// 所以向**任意一个**端口要 `GET /json`，都会聚合返回本机全部活跃的 KUI target——浏览器的 chrome://inspect、Playwright、MCP 只要知道一个地址。
//   * 三个窗口载入同一张 page.html：标签写「App N of 3」，角上写本窗口的 DevTools 端口与客户端数，中间写本窗口的发现地址（不带令牌）；
//   * 每个窗口向**自己的端口**要一次 /json（kui::HttpClient::fetchSync，本机回环，超时 1.5 秒），把找到的本应用窗口（id 是 kui-<端口>）列成表，
//     汇总写「Found N of 3 windows of this app」，另写本机上别的 KUI target 有几个（别的应用、已经退出但没清掉的残留项）；
//     点 Refresh、每 2 秒、以及某个窗口关闭之后都会重新问一遍——窗口关了，它的 target 就从各个窗口的表里消失；
//   * /json 里每个 target 还带着带访问令牌的调试地址，页面只展示 id，不展示地址（令牌等于钥匙）。
// 环境变量 KUI_EXAMPLE_DEVTOOLS_PORT=P（验证脚本的测试开关）把整组端口挪到 P、P + 1、P + 2；没设就是 9229 起。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/net/http_client.h>

#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "../devtools_runtime.h"

namespace {

constexpr const char* kEntryId = "native/devtools/07_multi_target_discovery";
constexpr int kAppCount = 3;
constexpr kui::u16 kDefaultBasePort = 9229;
constexpr kui::u32 kRefreshMs = 2000;
constexpr double kFetchTimeoutSeconds = 1.5;

namespace dt = kui::examples::devtools;

struct App {
    kui::Window* window = nullptr;
    kui::Document* doc = nullptr;
    unsigned port = 0;          // 本窗口 DevTools 实际监听的端口（0 = 没起来）
    bool open = true;
};
App g_apps[kAppCount];
unsigned g_basePort = kDefaultBasePort;

void setText(App& app, const char* id, const std::string& text) {
    if (auto* element = app.doc->getElementById(id)) element->setTextContent(text);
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

kui::HttpClient& client() {
    static kui::HttpClient instance;
    return instance;
}

// 向这个窗口自己的端口要一遍 /json，画表与汇总。
void refresh(int index) {
    App& app = g_apps[index];
    if (!app.open || app.port == 0) return;
    const auto response = client().fetchSync("http://127.0.0.1:" + std::to_string(app.port) + "/json", kFetchTimeoutSeconds);
    if (response.statusCode != 200) {
        setText(app, "status", "Could not read /json from this window's DevTools" + (response.error.empty() ? std::string() : ": " + response.error));
        return;
    }
    const std::string body(response.body.begin(), response.body.end());
    const std::vector<std::string> targets = dt::splitObjects(body, 0);

    std::string rows;
    int found = 0;
    for (const std::string& target : targets) {
        const std::string id = dt::jsonString(target, "id");
        for (int i = 0; i < kAppCount; ++i) {
            const std::string port = std::to_string(g_apps[i].port != 0 ? g_apps[i].port : g_basePort + static_cast<unsigned>(i));
            if (id != "kui-" + port) continue;
            ++found;
            rows += std::string("<div class=\"res") + (i == index ? " here" : "") + "\"><span class=\"c-port\">" + escapeHtml(port) + "</span><span class=\"c-id\">" +
                    escapeHtml(id) + "</span><span class=\"c-who\">App " + std::to_string(i + 1) + (i == index ? " · this window" : "") + "</span></div>";
            break;
        }
    }
    if (rows.empty()) rows = "<div class=\"none\">No window of this app answered.</div>";
    app.doc->getElementById("rows")->setInnerHTML(rows);
    setText(app, "found", "Found " + std::to_string(found) + " of " + std::to_string(kAppCount) + " windows of this app");
    setText(app, "others", "Other KUI targets on this machine: " + std::to_string(static_cast<int>(targets.size()) - found));
    setText(app, "status", "");
}

void refreshAll() {
    for (int i = 0; i < kAppCount; ++i) refresh(i);
}

} // namespace

int main() {
    kui::Platform::init();
    kui::Platform::setF12DevToolsEnabled(true);   // F12 起 DevTools 服务器并在系统浏览器里打开它

    const std::string env = kui::examples::environmentValue("KUI_EXAMPLE_DEVTOOLS_PORT");
    if (!env.empty()) g_basePort = static_cast<unsigned>(std::atoi(env.c_str()));

    // 三个窗口并排错开摆放（左上角附近），否则它们会叠在同一个位置。
    const auto monitor = kui::Platform::primaryMonitor();
    const int left = static_cast<int>(monitor.workArea.x) + 40;
    const int top = static_cast<int>(monitor.workArea.y) + 40;

    std::vector<kui::Unique<kui::Window>> windows;
    std::vector<std::unique_ptr<kui::examples::TestHooks>> hooks;
    for (int i = 0; i < kAppCount; ++i) {
        auto window = kui::Window::create({
            .title  = "KUI — Multi-Target Discovery (App " + std::to_string(i + 1) + ")",
            .width  = 800,
            .height = 600,
        });
        window->setPosition(left + i * 48, top + i * 40);
        hooks.push_back(std::make_unique<kui::examples::TestHooks>(*window, i + 1));
        g_apps[i].window = window.get();
        g_apps[i].doc = window->document();
        if (!kui::examples::loadExamplePage(*g_apps[i].doc, kEntryId)) return 2;
        windows.push_back(std::move(window));
    }

    for (int i = 0; i < kAppCount; ++i) {
        App& app = g_apps[i];
        hooks[static_cast<std::size_t>(i)]->start();     // 验证脚本设了环境变量时已按「基准端口 + i」起好
        app.port = dt::ensureDevTools(*app.window, static_cast<kui::u16>(g_basePort + static_cast<unsigned>(i)));
        setText(app, "who", "App " + std::to_string(i + 1) + " of " + std::to_string(kAppCount));
        setText(app, "address", app.port != 0 ? "http://127.0.0.1:" + std::to_string(app.port) + "/json" : "DevTools did not start");
        setText(app, "range", "Any of the ports " + std::to_string(g_basePort) + " to " + std::to_string(g_basePort + kAppCount - 1) + " answers with the same list.");
        dt::renderDevToolsTag(*app.window);

        app.doc->getElementById("refreshBtn")->addEventListener("click", [i](kui::Event&) { refresh(i); });
        app.doc->getElementById("themeBtn")->addEventListener("click", [i](kui::Event&) {
            auto* root = g_apps[i].doc->documentElement();
            const bool dark = root->getAttribute("data-theme") != "light";
            root->setAttribute("data-theme", dark ? "light" : "dark");
            setText(g_apps[i], "themeBtn", dark ? "Dark theme" : "Light theme");
        });
        // 窗口关了：不再碰它；停掉它的 DevTools（服务器停止时从发现表里摘掉；Window 对象还在，不停的话服务器会一直监听、target 一直留在表里），
        // 稍等一下让别的窗口重新问一遍。
        app.window->addEventListener("close", [i](kui::Event&) {
            g_apps[i].open = false;
            if (auto* server = g_apps[i].window->devToolsServer()) server->stop();
            kui::Platform::setTimeout([]() { refreshAll(); }, 400);
        });
    }
    refreshAll();

    kui::Platform::setInterval([]() {
        for (int i = 0; i < kAppCount; ++i) {
            if (!g_apps[i].open) continue;
            dt::renderDevToolsTag(*g_apps[i].window);
            refresh(i);
        }
    }, kRefreshMs);

    return kui::Platform::run();
}
