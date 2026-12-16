// 异步 HTTP：每点一次 Send GET 就新建一个 HttpClient（User-Agent "KUI native network example/1.0"），用 fetchAsyncOnMainThread(地址, 回调, 超时) 发出一个 GET——回调在界面线程
// 里执行，可以直接改页面，等的时候窗口照常响应。「Send ×3」对同一个地址并发发三个请求（三个客户端），Cancel（每行一个）取消那一个请求（对它的客户端调 cancelAll），Cancel all 取消全部在途请求。
// 超时框（秒，默认 15，解析不出或不大于 0 按 15，超过 60 按 60）是 fetchAsyncOnMainThread 的参数。请求列表最新在前、最多留 6 个（满了就丢掉最老的、已经结束的那个；还在途的不丢）：
// 每行 #序号 · 地址 · 状态 · 耗时 · [Cancel]；状态：Pending（等待中，耗时每 100 ms 走一次，一位小数的秒）/ "<状态码> · <字节数> B"（有响应，不论状态码；2xx 绿、其余 1xx / 3xx / 4xx 黄、5xx 红）/
// Failed（连不上、超时…，红）/ Cancelled（点过 Cancel 之后该请求以错误结束，灰）；结束后的耗时是宿主用 Platform::now() 量的毫秒（取整）。
// 下面显示最近一个结束的请求的响应：状态行 "#N · HTTP <码> · <字节数> bytes · <内容类型>" / "#N · Request failed" / "#N · Cancelled"，正文前 1800 个字节（空正文 "(empty body)"，失败写错误文字，取消写 "The request was cancelled."）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/net/http_client.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <memory>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/network/02_async_request";
constexpr size_t kShownBodyBytes = 1800;
constexpr size_t kMaxRequests = 6;
constexpr int kTickMs = 100;

enum class Phase { Pending, Done, Failed, Cancelled };

struct Req {
    int id = 0;
    std::string url;
    std::shared_ptr<kui::HttpClient> client;
    Phase phase = Phase::Pending;
    int code = 0;
    size_t bytes = 0;
    std::string type;
    std::string preview;     // 正文前 1800 字节
    std::string error;
    double startMs = 0;
    long ms = 0;
    bool cancelRequested = false;
};

struct State {
    kui::Document* doc = nullptr;
    std::deque<Req> reqs;    // 最新在前
    int nextId = 0;
    int lastDone = 0;        // 最近一个结束的请求的序号；0 = 还没有
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

std::string fixed(double value, int digits) {
    char buffer[48];
    std::snprintf(buffer, sizeof buffer, "%.*f", digits, value);
    return buffer;
}

std::string escapeHtml(const std::string& text) {
    std::string out;
    for (char ch : text) {
        if (ch == '&') out += "&amp;";
        else if (ch == '<') out += "&lt;";
        else if (ch == '>') out += "&gt;";
        else if (ch == '"') out += "&quot;";
        else out += ch;
    }
    return out;
}

Req* find(int id) {
    for (auto& r : g.reqs) if (r.id == id) return &r;
    return nullptr;
}

const char* phaseClass(const Req& r) {
    switch (r.phase) {
        case Phase::Pending: return "pending";
        case Phase::Cancelled: return "cancelled";
        case Phase::Failed: return "bad";
        case Phase::Done: return r.code >= 200 && r.code < 300 ? "ok" : (r.code >= 500 && r.code < 600 ? "bad" : "warn");
    }
    return "";
}

std::string stateText(const Req& r) {
    switch (r.phase) {
        case Phase::Pending: return "Pending";
        case Phase::Cancelled: return "Cancelled";
        case Phase::Failed: return "Failed";
        case Phase::Done: return std::to_string(r.code) + " · " + std::to_string(r.bytes) + " B";
    }
    return "";
}

std::string timeText(const Req& r) {
    if (r.phase == Phase::Pending) return fixed((kui::Platform::now() - r.startMs) / 1000.0, 1) + " s";
    return std::to_string(r.ms) + " ms";
}

void renderSummary() {
    int pending = 0, done = 0, failed = 0, cancelled = 0;
    for (const auto& r : g.reqs) {
        if (r.phase == Phase::Pending) ++pending;
        else if (r.phase == Phase::Done) ++done;
        else if (r.phase == Phase::Failed) ++failed;
        else ++cancelled;
    }
    setText("summary", std::to_string(g.reqs.size()) + " requests · " + std::to_string(pending) + " pending · " + std::to_string(done) + " done · " +
                           std::to_string(failed) + " failed · " + std::to_string(cancelled) + " cancelled");
}

// 整个列表重画（只在请求增减或状态变化时；等待中那一行的耗时由定时器单独改文字，按钮不会被重画打断）。
void renderRequests() {
    std::string html;
    for (const auto& r : g.reqs) {
        html += std::string("<div class=\"req ") + phaseClass(r) + "\" id=\"req" + std::to_string(r.id) + "\"><span class=\"rid\">#" + std::to_string(r.id) +
                "</span><span class=\"rurl\">" + escapeHtml(r.url) + "</span><span class=\"rstate\">" + stateText(r) + "</span><span class=\"rtime\" id=\"rt" +
                std::to_string(r.id) + "\">" + timeText(r) + "</span>";
        if (r.phase == Phase::Pending) html += "<button class=\"kx-btn kx-btn-sm cancel\" type=\"button\" data-id=\"" + std::to_string(r.id) + "\">Cancel</button>";
        html += "</div>";
    }
    if (html.empty()) html = "<p class=\"empty\">No requests yet.</p>";
    byId("requests")->setInnerHTML(html);
    renderSummary();
}

void renderDetail() {
    const Req* r = find(g.lastDone);
    if (!r) return;
    const std::string head = "#" + std::to_string(r->id) + " · ";
    if (r->phase == Phase::Done) {
        setText("detailLine", head + "HTTP " + std::to_string(r->code) + " · " + std::to_string(r->bytes) + " bytes · " + r->type);
        setText("response", r->bytes == 0 ? std::string("(empty body)") : r->preview);
    } else if (r->phase == Phase::Failed) {
        setText("detailLine", head + "Request failed");
        setText("response", r->error);
    } else {
        setText("detailLine", head + "Cancelled");
        setText("response", "The request was cancelled.");
    }
}

void onResponse(int id, const kui::HttpClient::Response& response) {
    Req* r = find(id);
    if (!r) return;   // 已经被挤出列表
    r->ms = std::lround(kui::Platform::now() - r->startMs);
    if (!response.error.empty()) {
        r->phase = r->cancelRequested ? Phase::Cancelled : Phase::Failed;
        r->error = response.error;
    } else {
        r->phase = Phase::Done;
        r->code = response.statusCode;
        r->bytes = response.body.size();
        r->type = response.contentType;
        const size_t count = response.body.size() < kShownBodyBytes ? response.body.size() : kShownBodyBytes;
        r->preview.assign(response.body.begin(), response.body.begin() + count);
    }
    g.lastDone = id;
    renderRequests();
    renderDetail();
}

double timeoutSeconds() {
    double timeout = std::atof(kui::examples::controlValue(byId("timeout")).c_str());
    if (!(timeout > 0)) timeout = 15.0;
    if (timeout > 60.0) timeout = 60.0;
    return timeout;
}

void startRequest(const std::string& url, double timeout) {
    Req r;
    r.id = ++g.nextId;
    r.url = url;
    r.client = std::make_shared<kui::HttpClient>();
    r.client->setUserAgent("KUI native network example/1.0");
    r.startMs = kui::Platform::now();
    const int id = r.id;
    auto client = r.client;
    g.reqs.push_front(std::move(r));
    // 满了就丢掉最老的、已经结束的；还在途的不丢（列表会暂时多于 6 个）。
    while (g.reqs.size() > kMaxRequests && g.reqs.back().phase != Phase::Pending) g.reqs.pop_back();
    client->fetchAsyncOnMainThread(url, [id](kui::HttpClient::Response response) { onResponse(id, response); }, timeout);
    renderRequests();
}

void cancelRequest(int id) {
    Req* r = find(id);
    if (!r || r->phase != Phase::Pending) return;
    r->cancelRequested = true;
    r->client->cancelAll();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Async HTTP Request",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;

    byId("send")->addEventListener("click", [](kui::Event&) { startRequest(kui::examples::controlValue(byId("url")), timeoutSeconds()); });
    byId("sendMany")->addEventListener("click", [](kui::Event&) {
        const std::string url = kui::examples::controlValue(byId("url"));
        const double timeout = timeoutSeconds();
        for (int i = 0; i < 3; ++i) startRequest(url, timeout);
    });
    byId("cancelAll")->addEventListener("click", [](kui::Event&) {
        for (auto& r : g.reqs) cancelRequest(r.id);
    });
    byId("requests")->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* button = target ? target->closest("button.cancel") : nullptr;
        if (!button || !button->hasAttribute("data-id")) return;
        cancelRequest(std::atoi(std::string(button->getAttribute("data-id")).c_str()));
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    // 等待中的请求每 100 ms 刷新一次耗时（只改文字，不重画列表）。
    kui::Platform::setInterval([]() {
        for (const auto& r : g.reqs) {
            if (r.phase == Phase::Pending) setText(("rt" + std::to_string(r.id)).c_str(), timeText(r));
        }
    }, kTickMs);
    return kui::Platform::run();
}
