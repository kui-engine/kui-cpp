// 窗口间通信：两个窗口（Window A / Window B）各有自己的文档，互相看不到对方的 DOM，只能经应用（宿主）传消息——这里宿主是一条小小的消息总线：
//   * Send 把输入框里的文字发给对方（每条消息有全局序号），Ping 发一条 ping；消息不是立刻到的，总线用 Platform::setTimeout 隔 150ms 才投递，
//     所以发出的那一行先是「(sending…)」，对方收到之后变成「(delivered)」——这是发送方收到的送达回执；
//   * 对方收到 ping 之后自动回一条 pong（又是一条消息，同样 150ms 后送达），所以一次 Ping 能看到来回两个方向的消息；
//   * 「Share theme」勾着时，这个窗口切换主题会把对方窗口的主题设成同一个（共享状态）；
//   * 对方窗口关闭后（close 事件）这边的状态标签变成「Window X is closed」、Send / Ping 灰掉，发往已关闭窗口的消息记为失败。
// 消息内容一律 setTextContent，带标记的文字（<b>…</b>）原样显示，不当成标记解析（旧版宿主直接改对方窗口的 DOM，文字固定，只有 A → B 一个方向）。
// 两个窗口各载入一份同一张 page.html，宿主给根元素设 data-role（a / b）。多窗口的 DevTools 约定：第 N 个窗口（创建顺序）在 KUI_EXAMPLE_DEVTOOLS_PORT + N - 1 上。
// 页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/multiwindow/03_window_messaging";
constexpr int kPaneCount = 2;
constexpr int kListMax = 6;
constexpr kui::u32 kDeliveryMs = 150;

struct Entry {
    int seq = 0;
    std::string text;       // 消息正文（发出的列表里是「to X: 正文」，收到的列表里是「from X: 正文」）
    std::string state;      // 只有发出的列表用：sending… / delivered / not delivered: window closed
};

struct Pane {
    kui::Window* window = nullptr;
    kui::Document* doc = nullptr;
    const char* name = "";      // "A" / "B"
    int sent = 0;
    int received = 0;
    bool open = true;
    std::vector<Entry> outbox;  // 最新在前
    std::vector<Entry> inbox;   // 最新在前
};
Pane g_panes[kPaneCount];
int g_seq = 0;                  // 全局消息序号

void setText(Pane& pane, const char* id, const std::string& text) {
    if (auto* element = pane.doc->getElementById(id)) element->setTextContent(text);
}

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

// 把一个列表整份画回页面：最多 6 行、最新在前，没有消息时写占位文字。
void renderBox(Pane& pane, bool outbox) {
    const auto& entries = outbox ? pane.outbox : pane.inbox;
    std::string joined;
    for (const Entry& entry : entries) {
        if (!joined.empty()) joined += "\n";
        joined += "[" + std::to_string(entry.seq) + "] " + entry.text;
        if (outbox) joined += " (" + entry.state + ")";
    }
    if (joined.empty()) joined = outbox ? "Nothing sent yet." : "Nothing received yet.";
    setText(pane, outbox ? "outbox" : "inbox", joined);
}

void pushEntry(std::vector<Entry>& list, const Entry& entry) {
    list.insert(list.begin(), entry);
    if (static_cast<int>(list.size()) > kListMax) list.pop_back();
}

void renderCounts(Pane& pane) {
    setText(pane, "sentCount", std::to_string(pane.sent));
    setText(pane, "receivedCount", std::to_string(pane.received));
}

// 对方窗口还开着吗：决定状态标签与 Send / Ping 是否可点。
void renderPeer(Pane& pane, const Pane& peer) {
    auto* tag = pane.doc->getElementById("peerState");
    tag->setClassName(peer.open ? "kx-tag kx-tag-success" : "kx-tag kx-tag-danger");
    tag->setTextContent(std::string("Window ") + peer.name + (peer.open ? " is open" : " is closed"));
    for (const char* id : {"sendBtn", "pingBtn"}) {
        auto* button = pane.doc->getElementById(id);
        if (peer.open) button->removeAttribute("disabled");
        else button->setAttribute("disabled", "");
    }
}

// 在 from 的「发出」列表里改一条的状态。
void setOutState(Pane& from, int seq, const std::string& state) {
    for (Entry& entry : from.outbox) {
        if (entry.seq == seq) entry.state = state;
    }
    renderBox(from, true);
}

void post(int from, const std::string& text, bool isPing);

// 总线投递：对方还开着 → 进对方的「收到」列表、回执给发送方；ping 还要让对方自动回一条 pong。
void deliver(int from, int seq, const std::string& text, bool isPing) {
    Pane& sender = g_panes[from];
    Pane& receiver = g_panes[1 - from];
    if (!receiver.open) {
        setOutState(sender, seq, "not delivered: window closed");
        return;
    }
    ++receiver.received;
    pushEntry(receiver.inbox, {seq, std::string("from ") + sender.name + ": " + text, ""});
    renderBox(receiver, false);
    renderCounts(receiver);
    setOutState(sender, seq, "delivered");
    if (isPing) post(1 - from, "pong", false);
}

// 发一条消息：先记进发送方的「发出」列表（sending…），150ms 后投递。
void post(int from, const std::string& text, bool isPing) {
    Pane& sender = g_panes[from];
    const int seq = ++g_seq;
    ++sender.sent;
    pushEntry(sender.outbox, {seq, std::string("to ") + g_panes[1 - from].name + ": " + text, "sending…"});
    renderBox(sender, true);
    renderCounts(sender);
    kui::Platform::setTimeout([from, seq, text, isPing]() { deliver(from, seq, text, isPing); }, kDeliveryMs);
}

} // namespace

int main() {
    kui::Platform::init();

    const auto monitor = kui::Platform::primaryMonitor();
    const int top = static_cast<int>(monitor.workArea.y) + 60;
    const int left = static_cast<int>(monitor.workArea.x) + 60;

    kui::WindowConfig first;
    first.title  = "KUI — Window A";
    first.width  = 520;
    first.height = 640;
    auto w1 = kui::Window::create(first);
    kui::WindowConfig second;
    second.title  = "KUI — Window B";
    second.width  = 520;
    second.height = 640;
    auto w2 = kui::Window::create(second);
    w1->setPosition(left, top);
    w2->setPosition(left + 520 + 24, top);
    kui::examples::TestHooks hooks1(*w1, 1);
    kui::examples::TestHooks hooks2(*w2, 2);

    kui::Window* windows[kPaneCount] = {w1.get(), w2.get()};
    const char* names[kPaneCount] = {"A", "B"};
    for (int i = 0; i < kPaneCount; ++i) {
        Pane& pane = g_panes[i];
        pane.window = windows[i];
        pane.doc = windows[i]->document();
        pane.name = names[i];
        if (!kui::examples::loadExamplePage(*pane.doc, kEntryId)) return 2;
        pane.doc->documentElement()->setAttribute("data-role", i == 0 ? "a" : "b");
        setText(pane, "who", std::string("Window ") + pane.name);
    }
    hooks1.start();
    hooks2.start();

    for (int i = 0; i < kPaneCount; ++i) {
        Pane& pane = g_panes[i];
        renderPeer(pane, g_panes[1 - i]);
        renderCounts(pane);

        // 对方窗口关闭（close 事件，没人否决）：这边的状态标签与按钮跟着变。
        pane.window->addEventListener("close", [i](kui::Event&) {
            g_panes[i].open = false;
            renderPeer(g_panes[1 - i], g_panes[i]);
        });

        auto sendMessage = [i]() {
            Pane& p = g_panes[i];
            auto* input = p.doc->getElementById("msgInput");
            const std::string text = trim(kui::examples::controlValue(input));
            if (text.empty()) {
                setText(p, "hint", "Type a message first.");
                return;
            }
            setText(p, "hint", "");
            kui::examples::setControlValue(input, "");
            post(i, text, false);
        };
        pane.doc->getElementById("sendBtn")->addEventListener("click", [sendMessage](kui::Event&) { sendMessage(); });
        pane.doc->getElementById("pingBtn")->addEventListener("click", [i](kui::Event&) {
            setText(g_panes[i], "hint", "");
            post(i, "ping", true);
        });
        pane.doc->getElementById("closeBtn")->addEventListener("click", [i](kui::Event&) { g_panes[i].window->requestClose(); });

        // 主题：切换这个窗口；「Share theme」勾着时把对方窗口也设成同一个主题。
        pane.doc->getElementById("themeBtn")->addEventListener("click", [i](kui::Event&) {
            Pane& p = g_panes[i];
            auto* root = p.doc->documentElement();
            const bool dark = root->getAttribute("data-theme") != "light";
            const std::string next = dark ? "light" : "dark";
            const std::string label = dark ? "Dark theme" : "Light theme";
            root->setAttribute("data-theme", next);
            setText(p, "themeBtn", label);
            Pane& peer = g_panes[1 - i];
            if (peer.open && kui::examples::controlChecked(p.doc->getElementById("syncTheme"))) {
                peer.doc->documentElement()->setAttribute("data-theme", next);
                setText(peer, "themeBtn", label);
            }
        });
    }

    return kui::Platform::run();
}
