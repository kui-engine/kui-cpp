// API 巡览：HTTP 客户端与进程内的 DevTools（examples/api_tours/network_devtools）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/network_devtools/。
// 宿主用 kui::HttpClient 的同步、工作线程回调、主线程回调三种请求访问窗口自己的 DevTools 服务（回环 HTTP：/json/version），制造传输错误
// （没人监听的端口、非法 URL、取消），读 DevTools 服务的端口与地址，跑原始 CDP 命令，注入鼠标 / 按键 / 输入法输入并读盒模型。
// 不需要外网。每条检查在 #tour-log 写一行；异步回答全部到齐后 #tour-result 是「PASS n/n」。面板按钮手动重复这些调用。
//
// 这份源码同时编成原生 C++（kui_api_network_devtools）与 C++ Wrapper（kui_cpp_api_network_devtools）：进程内 CDP 命令与盒模型走
// ../../native/common/tour_runtime.h 的 devToolsCommand / boxModel，注入走 injectMouse / injectWheel / injectKey / injectIme，
// 输入框的值走 demo_runtime.h 的 controlValue。HttpClient、DevToolsServer、EventDispatcher 的检查器两边同名同形。
// 只有 Wrapper 有的（C ABI 的约定，原生 API 没有对应）：dt.dispatch_command-buffer-too-small（应答写不进小缓冲区时返回
// KUI_ERR_BUFFER_TOO_SMALL）与 dt.dispatch_mouse_event-invalid-type（不认识的鼠标事件类型返回 KUI_ERR_INVALID_ARG），原生侧 skip，
// 用例不单独断言这两行；所以原生 PASS 比其余四路少 2。
#include <kui/kui.h>

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>

#ifndef KUI_CPP_WRAPPER
#include <kui/net/http_client.h>
#endif

#include "../../native/common/tour_runtime.h"

namespace {

using kui::tour::cat;
using kui::tour::check;
using kui::tour::contains;
using kui::tour::kStatusOk;
using kui::tour::statusOf;

constexpr const char* kEntryId = "api_tours/network_devtools";

kui::Document* g_doc = nullptr;
kui::Window* g_window = nullptr;

// 异步检查还在等回调的个数；最后一个到了才写判定（或由看门狗把没到的记失败再写）。
int g_pending = 0;
bool g_readyDone = false;
bool g_finished = false;

void finishOnce() {
    if (g_finished) return;
    g_finished = true;
    kui::tour::finish();
}

void settle() {
    if (--g_pending == 0 && g_readyDone) finishOnce();
}

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (kui::Element* element = byId(id)) element->setTextContent(text);
}

// ---- 应答读数 ----------------------------------------------------------------------------------------

struct Reply {
    int status = 0;
    std::string contentType;
    std::string error;
    std::string body;  // 前 599 字节，同 C 版的缓冲区
    std::size_t bodyLen = 0;
};

Reply takeReply(const kui::HttpClient::Response& response) {
    Reply reply;
    reply.status = response.statusCode;
    reply.contentType = response.contentType;
    reply.error = response.error;
    reply.bodyLen = response.body.size();
    reply.body.assign(response.body.begin(), response.body.end());
    if (reply.body.size() > 599) reply.body.resize(599);
    return reply;
}

bool isJsonVersion(const Reply& reply) {
    return reply.status == 200 && contains(reply.contentType, "application/json") && !reply.body.empty() &&
           reply.body[0] == '{' && contains(reply.body, "\"Browser\":\"KUI/") && reply.error.empty();
}

void showReply(const std::string& prefix, const Reply& reply) {
    setText("http-out", cat(prefix, " status=", reply.status, " type=",
                            reply.contentType.empty() ? std::string("-") : reply.contentType, " bytes=", reply.bodyLen,
                            reply.error.empty() ? "" : " error=", reply.error));
    setText("http-body", reply.body.empty() ? std::string("-") : reply.body);
}

// ---- 对回环 DevTools 服务的 HTTP ---------------------------------------------------------------------

kui::HttpClient* g_client = nullptr;  // 活到进程结束
kui::HttpClient* g_cancelClient = nullptr;
std::string g_versionUrl;
const char* const kClosedUrl = "http://127.0.0.1:1/";  // 1 号端口没人监听

// 工作线程回调：回调跑在 HTTP 工作线程上，只拷一份应答、用 Platform::postToMainThread 交给主线程。
bool startWorkerFetch(kui::HttpClient& client, const std::string& url, const std::string& name, bool selfCheck) {
    try {
        client.fetchAsync(url, [name, selfCheck](kui::HttpClient::Response response) {
            Reply reply = takeReply(response);
            kui::Platform::postToMainThread([name, selfCheck, reply] {
                if (!selfCheck) {
                    showReply("worker + cancel_all:", reply);
                    return;
                }
                if (name == "http.fetch_async") {
                    check(name, isJsonVersion(reply),
                          cat("status ", reply.status, " type '", reply.contentType, "' error '", reply.error, "'"));
                } else {
                    check(name, reply.status == 0 && !reply.error.empty(),
                          cat("status ", reply.status, " error '", reply.error, "'"));
                }
                settle();
            });
        }, 3.0);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

// 主线程回调的请求；请求没被接受时返回 false。
bool startMainFetch(const std::string& url, std::function<void(const Reply&)> done) {
    try {
        g_client->fetchAsyncOnMainThread(url, [done](kui::HttpClient::Response response) { done(takeReply(response)); }, 3.0);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

void checkHttp() {
    g_client = new kui::HttpClient();
    check("http.client_create", g_client != nullptr, "no client");
    const int status = statusOf([] { g_client->setUserAgent("kui-api-tour/1.0"); });
    check("http.set_user_agent", status == kStatusOk, cat("status ", status));
    g_cancelClient = new kui::HttpClient();

    Reply reply = takeReply(g_client->fetchSync(g_versionUrl, 3.0));
    check("http.fetch_sync", isJsonVersion(reply),
          cat("http ", reply.status, " type '", reply.contentType, "' error '", reply.error, "'"));
    check("http.response_get_content_type", reply.contentType == "application/json",
          cat("content type '", reply.contentType, "'"));

    reply = takeReply(g_client->fetchSync("not a url", 3.0));
    check("http.response_get_error-bad-url", reply.status == 0 && !reply.error.empty(),
          cat("http ", reply.status, " error '", reply.error, "'"));
    check("http.response_get_body-empty-on-error", reply.bodyLen == 0, cat("body of ", reply.bodyLen, " bytes"));

    if (startMainFetch(g_versionUrl, [](const Reply& answer) {
            check("http.fetch_async_on_main_thread", g_readyDone && isJsonVersion(answer),
                  cat("after ready ", g_readyDone ? 1 : 0, ", status ", answer.status, " type '", answer.contentType,
                      "' error '", answer.error, "'"));
            showReply("GET /json/version (main thread):", answer);
            settle();
        })) {
        g_pending++;
    } else {
        check("http.fetch_async_on_main_thread", false, "request not accepted");
    }
    if (startMainFetch(kClosedUrl, [](const Reply& answer) {
            check("http.response_get_error-closed-port", answer.status == 0 && !answer.error.empty() && answer.bodyLen == 0,
                  cat("status ", answer.status, " error '", answer.error, "' bytes ", answer.bodyLen));
            settle();
        })) {
        g_pending++;
    } else {
        check("http.response_get_error-closed-port", false, "request not accepted");
    }
    if (startWorkerFetch(*g_client, g_versionUrl, "http.fetch_async", true)) {
        g_pending++;
    } else {
        check("http.fetch_async", false, "request not accepted");
    }
    // 立刻取消的请求仍然回答一次，带着错误。
    if (startWorkerFetch(*g_cancelClient, kClosedUrl, "http.cancel_all", true)) {
        g_pending++;
        const int cancel = statusOf([] { g_cancelClient->cancelAll(); });
        if (cancel != kStatusOk) check("http.cancel_all-status", false, cat("status ", cancel));
    } else {
        check("http.cancel_all", false, "request not accepted");
    }
}

// ---- DevTools：端口、地址、原始 CDP 命令 ----------------------------------------------------------------

kui::u16 g_port = 0;

void devtoolsPort() {
    kui::DevToolsServer* server = g_window->devToolsServer();
    if (!server || !server->isRunning()) {
        // 运行器没启动（没设 KUI_EXAMPLE_DEVTOOLS_PORT）：自己启动一个，端口 0 挑空闲的。
        server = g_window->startDevTools(0);
    }
    g_port = server ? server->port() : 0;
    g_versionUrl = cat("http://127.0.0.1:", g_port, "/json/version");
}

void checkDevtoolsCommands() {
    const std::string envPort = kui::examples::environmentValue("KUI_EXAMPLE_DEVTOOLS_PORT");
    check("dt.window_get_devtools_port",
          g_port != 0 && (envPort.empty() || std::atoi(envPort.c_str()) == static_cast<int>(g_port)),
          cat("port ", g_port, " (KUI_EXAMPLE_DEVTOOLS_PORT=", envPort, ")"));

    // 浏览器打开 DevTools 用的地址：http://localhost:<端口>，开着令牌检查时带 ?token=…（令牌不写进页面）。
    const std::string url = g_window->devToolsUrl();
    const std::string expected = cat("http://localhost:", g_port);
    const bool urlOk = url.compare(0, expected.size(), expected) == 0 &&
                       (url.size() == expected.size() || url[expected.size()] == '?');
    check("dt.window_get_devtools_url", urlOk,
          cat("url '", url.substr(0, expected.size() + 1), "...' (expected to start with ", expected, ")"));

    std::string text;
    int status = statusOf([&] {
        text = kui::tour::devToolsCommand(*g_doc, "{\"id\":1,\"method\":\"DOM.setAttribute\",\"params\":{\"selector\":"
                                                  "\"#cdp-target\",\"name\":\"data-cdp\",\"value\":\"via-command\"}}");
    });
    kui::Element* target = byId("cdp-target");
    const std::string attr = target ? std::string(target->getAttribute("data-cdp")) : std::string();
    check("dt.dispatch_command", status == kStatusOk && contains(text, "\"id\":1") && !contains(text, "\"error\"") &&
                                     attr == "via-command",
          cat("status ", status, " attr '", attr, "' response ", text.substr(0, 120)));

    status = statusOf([&] { text = kui::tour::devToolsCommand(*g_doc, "{\"id\":2,\"method\":\"Nope.nothing\"}"); });
    check("dt.dispatch_command-unknown-method", status == kStatusOk && contains(text, "\"error\""),
          cat("status ", status, " response ", text.substr(0, 120)));

#ifdef KUI_CPP_WRAPPER
    // kui_c.h：应答写不进调用方的缓冲区时返回 KUI_ERR_BUFFER_TOO_SMALL 并给出需要的长度。Wrapper 的 String 结果把这一层藏起来了，
    // 这里直接调那个 C 函数（Wrapper 公开 Document::cHandle()）。
    char small[8] = {};
    std::size_t length = 0;
    const KuiStatus tooSmall =
        kui_devtools_dispatch_command(g_doc->cHandle(), "{\"id\":3,\"method\":\"Page.getLayoutMetrics\"}", small, sizeof small, &length);
    check("dt.dispatch_command-buffer-too-small", tooSmall == KUI_ERR_BUFFER_TOO_SMALL && length >= sizeof small,
          cat("status ", static_cast<int>(tooSmall), " length ", length));
#else
    kui::tour::skip("dt.dispatch_command-buffer-too-small", "a C ABI buffer contract; the native call returns a std::string");
#endif
}

// ---- DevTools 令牌检查：给不会带令牌的工具关掉，再打开 ---------------------------------------------------

void checkTokenAuth() {
    kui::DevToolsServer* server = g_window->devToolsServer();
    if (!server) {
        check("dt.set_devtools_token_auth", false, "the DevTools server is not running");
        return;
    }
    std::string error;
    try {
        server->setTokenAuth(false);
        server->setTokenAuth(true);
    } catch (const std::exception& thrown) {
        error = thrown.what();
    }
    check("dt.set_devtools_token_auth", error.empty(), cat("error '", error, "'"));
}

// ---- 注入输入：监听器记下到了什么 ------------------------------------------------------------------------

int g_clicks = 0;
int g_wheels = 0;
float g_moveX = 0, g_moveY = 0;
std::string g_firstKey;
std::string g_firstCode;
bool g_shiftSeen = false;

void bindListeners() {
    if (kui::Element* target = byId("inj-target")) {
        target->addEventListener("click", [](kui::Event&) { setText("inj-target", cat("clicks=", ++g_clicks)); });
    }
    if (kui::Element* box = byId("wheel-box")) {
        box->addEventListener("wheel", [](kui::Event&) { setText("wheel-box", cat("wheel=", ++g_wheels)); });
        box->addEventListener("mousemove", [](kui::Event& event) {
            if (auto* mouse = dynamic_cast<kui::MouseEvent*>(&event)) {
                g_moveX = mouse->clientX();
                g_moveY = mouse->clientY();
            }
        });
    }
    if (kui::Element* input = byId("inj-input")) {
        input->addEventListener("keydown", [](kui::Event& event) {
            auto* key = dynamic_cast<kui::KeyboardEvent*>(&event);
            if (!key) return;
            if (g_firstKey.empty()) {
                g_firstKey = key->key();
                g_firstCode = key->code();
            }
            if (key->shiftKey()) g_shiftSeen = true;
        });
    }
}

void centerOf(const char* id, float* x, float* y) {
    kui::Element* element = byId(id);
    const kui::Rect rect = element ? element->boundingClientRect() : kui::Rect{};
    *x = rect.x + rect.width * 0.5f;
    *y = rect.y + rect.height * 0.5f;
}

void focus(const char* id) {
    if (kui::Element* element = byId(id)) element->focus();
}

std::string inputValue(const char* id) { return kui::examples::controlValue(byId(id)); }

void injectClick(const char* id) {
    float x, y;
    centerOf(id, &x, &y);
    kui::tour::injectMouse(*g_doc, kui::tour::MouseAction::Down, x, y, kui::tour::MouseKey::Left, 1);
    kui::tour::injectMouse(*g_doc, kui::tour::MouseAction::Up, x, y, kui::tour::MouseKey::Left, 1);
}

void injectWheel() {
    float x, y;
    centerOf("wheel-box", &x, &y);
    kui::tour::injectWheel(*g_doc, x, y, 0.0f, 120.0f);
}

// 每个字母按下 / 键入 / 抬起，像键盘一样。
void injectText(const char* letters) {
    using kui::tour::KeyAction;
    for (; *letters; ++letters) {
        const std::string key(1, *letters);
        const std::string code = cat("Key", static_cast<char>(*letters - 'a' + 'A'));
        kui::tour::injectKey(*g_doc, KeyAction::Down, key, code);
        kui::tour::injectKey(*g_doc, KeyAction::Char, key, code, 0, key);
        kui::tour::injectKey(*g_doc, KeyAction::Up, key, code);
    }
}

// 开始、一段组合中的文字，然后上屏（"ni" -> U+4F60）。
void injectIme() {
    kui::tour::injectIme(*g_doc, kui::tour::ImeAction::Start);
    kui::tour::injectIme(*g_doc, kui::tour::ImeAction::Update, "ni");
    kui::tour::injectIme(*g_doc, kui::tour::ImeAction::Commit, "\xe4\xbd\xa0");
}

bool close01(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }

void checkInjection() {
    injectClick("inj-target");
    check("dt.dispatch_mouse_event-click", g_clicks == 1, cat("clicks ", g_clicks));

    float x, y;
    centerOf("wheel-box", &x, &y);
    const int status = statusOf([&] { kui::tour::injectMouse(*g_doc, kui::tour::MouseAction::Move, x + 3.0f, y + 2.0f); });
    check("dt.dispatch_mouse_event-move", status == kStatusOk && close01(g_moveX, x + 3.0f) && close01(g_moveY, y + 2.0f),
          cat("status ", status, " moved to (", x + 3.0f, ", ", y + 2.0f, "), listener saw (", g_moveX, ", ", g_moveY, ")"));
    injectWheel();
    check("dt.dispatch_mouse_event-wheel", g_wheels == 1, cat("wheel events ", g_wheels));
#ifdef KUI_CPP_WRAPPER
    // kui_c.h：不认识的鼠标事件类型返回 KUI_ERR_INVALID_ARG（原生的注入是分开的几个函数，没有「类型」参数，无对应）。
    // Wrapper 把它抛成 kui::Error：status() 是那个错误码，what() 是「调用名: 错误码的说明文字」（kui_status_message），
    // 与用同一错误码、同一调用名构造的 kui::Error 一字不差。
    int invalid = kStatusOk;
    std::string message;
    try {
        g_doc->dispatchMouse(static_cast<KuiCMouseEventType>(9), 0.0f, 0.0f);
    } catch (const kui::Error& error) {
        invalid = static_cast<int>(error.status());
        message = error.what();
    }
    const std::string expected = kui::Error(KUI_ERR_INVALID_ARG, "Document::dispatchMouse").what();
    check("dt.dispatch_mouse_event-invalid-type", invalid == kui::tour::kStatusInvalidArg && message == expected,
          cat("status ", invalid, " message '", message, "' (expected '", expected, "')"));
#else
    kui::tour::skip("dt.dispatch_mouse_event-invalid-type", "a C ABI argument check; native injection has one call per event kind");
#endif

    focus("inj-input");
    injectText("kui");
    std::string value = inputValue("inj-input");
    check("dt.dispatch_key_event", value == "kui" && g_firstKey == "k" && g_firstCode == "KeyK",
          cat("value '", value, "', first keydown key '", g_firstKey, "' code '", g_firstCode, "'"));
    kui::tour::injectKey(*g_doc, kui::tour::KeyAction::Down, "Shift", "ShiftLeft", kui::tour::kModShift);
    kui::tour::injectKey(*g_doc, kui::tour::KeyAction::Up, "Shift", "ShiftLeft", kui::tour::kModShift);
    check("dt.dispatch_key_event-modifiers", g_shiftSeen, "keydown listener saw no Shift");

    focus("ime-input");
    injectIme();
    value = inputValue("ime-input");
    check("dt.dispatch_ime_event", value == "\xe4\xbd\xa0", cat("value '", value, "'"));
}

// ---- 盒模型：四个四边形与包围盒对照 -----------------------------------------------------------------------

float quadW(const kui::Point* quad) { return quad[1].x - quad[0].x; }
float quadH(const kui::Point* quad) { return quad[2].y - quad[0].y; }
bool closeTo(float a, float b) { return a - b < 0.5f && b - a < 0.5f; }

void checkBoxModel() {
    kui::tour::BoxQuads b;
    const bool found = kui::tour::boxModel(*g_doc, "#box-target", b);
    kui::Element* element = byId("box-target");
    const kui::Rect rect = element ? element->boundingClientRect() : kui::Rect{};
    check("dt.get_box_model", found && closeTo(b.width, 120.0f) && closeTo(b.height, 40.0f) && closeTo(quadW(b.padding), 140.0f) &&
                                  closeTo(quadW(b.border), 148.0f) && closeTo(quadH(b.border), 68.0f) &&
                                  closeTo(quadW(b.margin), 160.0f) && closeTo(b.content[0].x - b.border[0].x, 14.0f),
          cat("found ", found, " content ", b.width, "x", b.height, " padding ", quadW(b.padding), " border ", quadW(b.border),
              "x", quadH(b.border), " margin ", quadW(b.margin)));
    check("dt.get_box_model-vs-bounding-rect",
          closeTo(b.border[0].x, rect.x) && closeTo(b.border[0].y, rect.y) && closeTo(quadW(b.border), rect.width) &&
              closeTo(quadH(b.border), rect.height),
          cat("border quad (", b.border[0].x, ", ", b.border[0].y, ") vs rect (", rect.x, ", ", rect.y, " ", rect.width, "x",
              rect.height, ")"));
    kui::tour::BoxQuads missing;
    const bool foundMissing = kui::tour::boxModel(*g_doc, "#no-such-box", missing);
    check("dt.get_box_model-missing", !foundMissing, "a box model for #no-such-box");
}

// ---- 面板按钮 ------------------------------------------------------------------------------------------

void showCdp(const char* json) {
    std::string response;
    const int status = statusOf([&] { response = kui::tour::devToolsCommand(*g_doc, json); });
    setText("cdp-out", cat("status=", status, " ", response.substr(0, 300)));
}

void onHttpMain() {
    startMainFetch(g_versionUrl, [](const Reply& reply) { showReply("GET (main thread):", reply); });
}

void onHttpSync() {
    Reply reply;
    try {
        reply = takeReply(g_client->fetchSync(g_versionUrl, 3.0));
    } catch (const std::exception& error) {
        reply.error = error.what();
    }
    showReply("GET (sync):", reply);
}

void onHttpClosed() {
    startMainFetch(kClosedUrl, [](const Reply& reply) { showReply("closed port:", reply); });
}

void onHttpBad() {
    Reply reply;
    try {
        reply = takeReply(g_client->fetchSync("not a url", 3.0));
    } catch (const std::exception& error) {
        reply.error = error.what();
    }
    showReply("bad URL:", reply);
}

void onHttpCancel() {
    if (startWorkerFetch(*g_cancelClient, kClosedUrl, "button", false)) g_cancelClient->cancelAll();
}

void onInjClick() {
    injectClick("inj-target");
    setText("inj-out", cat("injected click -> clicks=", g_clicks));
}

void onInjType() {
    focus("inj-input");
    injectText("kui");
    setText("inj-out", "typed -> value=" + inputValue("inj-input"));
}

void onInjIme() {
    focus("ime-input");
    injectIme();
    setText("inj-out", "IME -> value=" + inputValue("ime-input"));
}

void onInjWheel() {
    injectWheel();
    setText("inj-out", cat("injected wheel -> wheel=", g_wheels));
}

std::string whole(float value) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.0f", static_cast<double>(value));
    return buf;
}

void onBox() {
    kui::tour::BoxQuads b;
    kui::tour::boxModel(*g_doc, "#box-target", b);
    kui::Element* element = byId("box-target");
    const kui::Rect rect = element ? element->boundingClientRect() : kui::Rect{};
    setText("box-out", cat("content=", whole(b.width), "x", whole(b.height), " padding=", whole(quadW(b.padding)), "x",
                           whole(quadH(b.padding)), " border=", whole(quadW(b.border)), "x", whole(quadH(b.border)),
                           " margin=", whole(quadW(b.margin)), "x", whole(quadH(b.margin)), " | rect=", whole(rect.width), "x",
                           whole(rect.height)));
}

// ---- Inspect Element：检查器开关、回调与 DevTools 推送 ------------------------------------------------------

void onInspectToggle() {
    kui::EventDispatcher* events = g_window->eventDispatcher();
    if (!events) return;
    const bool enabled = !events->isInspectorEnabled();
    events->setInspectorEnabled(enabled);
    setText("inspect-out", enabled ? "inspector=on" : "inspector=off");
}

void onInspectPush() {
    kui::DevToolsServer* server = g_window->devToolsServer();
    if (!server) {
        setText("inspect-out", "pushed #box-target: no server");
        return;
    }
    const int status = statusOf([&] { server->pushInspectElement(byId("box-target")); });
    setText("inspect-out", status == kStatusOk ? std::string("pushed #box-target: ok") : cat("pushed #box-target: status ", status));
}

void onInspectOpen() {
    kui::DevToolsServer* server = g_window->devToolsServer();
    if (!server) {
        setText("inspect-out", "browser: no server");
        return;
    }
    const int status = statusOf([&] { server->launchBrowser(); });
    setText("inspect-out", status == kStatusOk ? std::string("browser: opened") : cat("browser: status ", status));
}

// 选了「Inspect Element」：在这里显示元素，并在已连接的 DevTools 里选中它。
void onInspectElement(kui::Element* element, kui::f32 x, kui::f32 y) {
    setText("inspect-out", cat("inspected #", element ? std::string(element->id()) : std::string("?"), " at ", whole(x), ",", whole(y)));
    if (kui::DevToolsServer* server = g_window->devToolsServer()) {
        statusOf([&] { server->pushInspectElement(element); });
    }
}

// 2.6 秒内还没回答的异步检查记失败，然后写判定。
void watchdog() {
    if (g_finished) return;
    if (g_pending > 0) check("http.async-answers", false, cat(g_pending, " request(s) never answered"));
    finishOnce();
}

// 点 #id 运行 handler（按钮不存在记一条失败的检查）。
void onClick(const char* id, void (*handler)()) {
    kui::Element* button = byId(id);
    if (!button) {
        check(cat("ui.", id), false, "button missing");
        return;
    }
    button->addEventListener("click", [handler](kui::Event&) {
        try {
            handler();
        } catch (const std::exception& error) {
            std::fprintf(stderr, "kui_api_network_devtools: %s\n", error.what());
        }
    });
}

}  // namespace

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = "KUI API — HTTP client & DevTools commands",
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    if (!host.load(kEntryId)) return 2;
    host.start();
    g_window = window.get();
    g_doc = window->document();
    kui::tour::begin(*g_doc);
    kui::tour::bindThemeButton(*g_doc);

    bindListeners();
    devtoolsPort();
    kui::tour::runGroup("http", checkHttp);
    kui::tour::runGroup("dt", checkDevtoolsCommands);
    kui::tour::runGroup("dt", checkTokenAuth);
    kui::tour::runGroup("dt", checkInjection);
    kui::tour::runGroup("dt", checkBoxModel);
    g_readyDone = true;
    if (g_pending == 0) finishOnce();
    kui::Platform::setTimeout([] { watchdog(); }, 2600);

    onClick("btn-http-main", onHttpMain);
    onClick("btn-http-sync", onHttpSync);
    onClick("btn-http-closed", onHttpClosed);
    onClick("btn-http-bad", onHttpBad);
    onClick("btn-http-cancel", onHttpCancel);
    onClick("btn-cdp-attr", [] {
        showCdp("{\"id\":11,\"method\":\"DOM.setAttribute\",\"params\":{\"selector\":\"#cdp-target\",\"name\":\"data-cdp\","
                "\"value\":\"button\"}}");
    });
    onClick("btn-cdp-metrics", [] { showCdp("{\"id\":12,\"method\":\"Page.getLayoutMetrics\"}"); });
    onClick("btn-cdp-unknown", [] { showCdp("{\"id\":13,\"method\":\"Nope.nothing\"}"); });
    onClick("btn-inj-click", onInjClick);
    onClick("btn-inj-type", onInjType);
    onClick("btn-inj-ime", onInjIme);
    onClick("btn-inj-wheel", onInjWheel);
    onClick("btn-box", onBox);
    onClick("btn-inspect-toggle", onInspectToggle);
    onClick("btn-inspect-push", onInspectPush);
    onClick("btn-inspect-open", onInspectOpen);
    if (kui::EventDispatcher* events = g_window->eventDispatcher()) events->setInspectCallback(onInspectElement);
    return kui::Platform::run();
}
