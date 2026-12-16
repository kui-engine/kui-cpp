// 同步 HTTP：点 Send GET，宿主读地址框的实时值（用户键入的，不是 value 属性）与超时（秒，解析不出或不大于 0 按 10，超过 60 按 60），新建一个 HttpClient（User-Agent
// "KUI native network example/1.0"）调 fetchSync(url, 超时)——它一直阻塞到响应回来或超时，这段时间窗口是冻住的（所以没有「等待中」的画面，要在等的时候保持界面可用见异步示例）。
// 结果：有响应（不论状态码）→ 标签 "HTTP <码>"（2xx 绿、1xx / 3xx 蓝、4xx 黄、5xx 红）、状态行 "<分类> · <字节数> bytes · <内容类型>"（分类 Informational / Success / Redirect /
// Client error / Server error）、正文前 1800 个字节（整体字节数在状态行；正文为空写 "(empty body)"）；出错（连不上、超时…）→ 红标签 Failed、状态行 "Request failed"、正文位置写错误文字。
// 耗时是宿主用 Platform::now() 量的（毫秒，取整）。下面的请求历史最新在前、留 5 条：#序号 · 地址 · 状态码（或 failed）· 耗时。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/net/http_client.h>

#include <cmath>
#include <cstdlib>
#include <deque>
#include <memory>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/network/01_http_fetch";
constexpr size_t kShownBodyBytes = 1800;
constexpr size_t kMaxHistory = 5;

struct Entry {
    int seq = 0;
    std::string url;
    std::string result;   // "200"、"failed"…
    const char* cls = "";   // h-ok / h-warn / h-bad
    long ms = 0;
};

struct State {
    kui::Document* doc = nullptr;
    std::deque<Entry> history;   // 最新在前
    int seq = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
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

void renderHistory() {
    std::string html;
    for (const auto& e : g.history) {
        html += "<div class=\"h-row\"><span class=\"h-n\">#" + std::to_string(e.seq) + "</span><span class=\"h-url\">" + escapeHtml(e.url) +
                "</span><span class=\"h-res " + e.cls + "\">" + e.result + "</span><span class=\"h-ms\">" + std::to_string(e.ms) + " ms</span></div>";
    }
    byId("history")->setInnerHTML(html);
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — HTTP Fetch",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;

    byId("send")->addEventListener("click", [](kui::Event&) {
        const std::string url = kui::examples::controlValue(byId("url"));
        double timeout = std::atof(kui::examples::controlValue(byId("timeout")).c_str());
        if (!(timeout > 0)) timeout = 10.0;
        if (timeout > 60.0) timeout = 60.0;

        kui::HttpClient client;
        client.setUserAgent("KUI native network example/1.0");
        const double started = kui::Platform::now();
        const kui::HttpClient::Response response = client.fetchSync(url, timeout);   // 阻塞：窗口在这里冻住
        const long ms = std::lround(kui::Platform::now() - started);

        Entry entry;
        entry.seq = ++g.seq;
        entry.url = url;
        entry.ms = ms;
        if (!response.error.empty()) {
            byId("badge")->setClassName("kx-tag kx-tag-danger");
            setText("badge", "Failed");
            setText("line", "Request failed");
            setText("response", response.error);
            entry.result = "failed";
            entry.cls = "h-bad";
        } else {
            const int code = response.statusCode;
            const char* kind = "Unknown";
            const char* tag = "kx-tag";
            entry.cls = "h-warn";
            if (code >= 100 && code < 200) { kind = "Informational"; tag = "kx-tag kx-tag-info"; }
            else if (code >= 200 && code < 300) { kind = "Success"; tag = "kx-tag kx-tag-success"; entry.cls = "h-ok"; }
            else if (code >= 300 && code < 400) { kind = "Redirect"; tag = "kx-tag kx-tag-info"; }
            else if (code >= 400 && code < 500) { kind = "Client error"; tag = "kx-tag kx-tag-warning"; }
            else if (code >= 500 && code < 600) { kind = "Server error"; tag = "kx-tag kx-tag-danger"; entry.cls = "h-bad"; }
            byId("badge")->setClassName(tag);
            setText("badge", "HTTP " + std::to_string(code));
            setText("line", std::string(kind) + " · " + std::to_string(response.body.size()) + " bytes · " + response.contentType);
            const size_t count = response.body.size() < kShownBodyBytes ? response.body.size() : kShownBodyBytes;
            setText("response", count == 0 ? std::string("(empty body)") : std::string(response.body.begin(), response.body.begin() + count));
            entry.result = std::to_string(code);
        }
        setText("elapsed", std::to_string(ms) + " ms");
        g.history.push_front(entry);
        while (g.history.size() > kMaxHistory) g.history.pop_back();
        renderHistory();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
