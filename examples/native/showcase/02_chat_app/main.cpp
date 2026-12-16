// 聊天应用：宿主持有四个联系人各自的会话（每条消息是 {自己发的 / 对方发的, 文字, HH:MM 时间}）、未读数、没发出去的草稿和还没到的回复数。
// 发送：回车（不带 Shift）或点 Send，文字去掉首尾空格后为空就什么也不做；发出去的消息带本机当前的本地时间 HH:MM，输入框清空，消息列表滚到底；
// Send 按钮在输入框为空（去空格后）时是 disabled。对方 900 毫秒后回一句（每个联系人有一组固定的回复轮着用），回复到来之前顶部状态写 typing...；
// 回复来的时候如果你已经切到别的联系人，那个联系人的预览更新、未读角标加一，侧栏标题旁的总未读数也变。
// 点联系人切换会话：先把输入框里没发的字存成当前会话的草稿，再换会话、恢复目标会话的草稿、清掉它的未读；联系人是写好的按钮，宿主只改里面的预览 / 时间 / 角标。
// 消息文字按纯文本显示（<b> 之类原样出现，不会当成标记）。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/showcase/02_chat_app";
constexpr int kContacts = 4;
constexpr unsigned kReplyDelayMs = 900;

const char* const kNames[kContacts] = {"Alice Liu", "Bob Kim", "Carol Wang", "Dave Miller"};
const char* const kInitials[kContacts] = {"AL", "BK", "CW", "DM"};
const char* const kStatus[kContacts] = {"online", "online", "away", "online"};
const char* const kReplies[kContacts][3] = {
    {"Sounds good!", "Let me take a look.", "Great, thanks for the update."},
    {"On it.", "The build is green again.", "I'll review it after lunch."},
    {"Nice idea!", "Can you send the mockups?", "Let's discuss it tomorrow."},
    {"Deployed.", "Rolling back now.", "Everything looks fine in staging."},
};

struct Message {
    bool mine;
    std::string text;
    std::string time;
};

struct State {
    kui::Document* doc = nullptr;
    std::vector<Message> threads[kContacts];
    int unread[kContacts] = {};
    std::string drafts[kContacts];
    int pending[kContacts] = {};      // 已经发出、回复还没到的条数
    int repliesSent[kContacts] = {};  // 每个联系人已经回过几句（决定下一句回什么）
    int active = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
kui::Element* byId(const std::string& id) { return g.doc->getElementById(id); }

void setText(const std::string& id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

std::string trim(const std::string& text) {
    std::size_t a = 0;
    std::size_t b = text.size();
    while (a < b && text[a] == ' ') ++a;
    while (b > a && text[b - 1] == ' ') --b;
    return text.substr(a, b - a);
}

std::string escapeHtml(const std::string& text) {
    std::string out;
    for (char c : text) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c;
        }
    }
    return out;
}

// 本机本地时间的 HH:MM。
std::string nowStamp() {
    const std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    char buf[16];
    std::snprintf(buf, sizeof buf, "%02d:%02d", local.tm_hour, local.tm_min);
    return buf;
}

void seed() {
    g.threads[0] = {{false, "Hey! Have you seen the new KUI dashboard?", "10:30"},
                    {true, "Yes! The layout looks great. Using flex + grid?", "10:31"},
                    {false, "Exactly! And the Skia renderer makes it super smooth.", "10:32"},
                    {true, "Nice. Let me check the component examples too.", "10:33"},
                    {false, "Sure, the tabs and accordion are interactive now!", "10:34"}};
    g.threads[1] = {{false, "The build is passing now", "09:12"},
                    {true, "Great, thanks for fixing it.", "09:14"},
                    {false, "No problem. Tests are green on all three platforms.", "09:15"}};
    g.threads[2] = {{false, "Design review tomorrow at 10.", "08:05"},
                    {true, "I'll bring the new mockups.", "08:20"},
                    {false, "Perfect, see you then.", "08:21"}};
    g.threads[3] = {{false, "Deployed to staging.", "07:40"}, {false, "Can you smoke-test the login page?", "07:41"}};
    g.unread[2] = 1;
    g.unread[3] = 2;
}

// 侧栏：每个联系人的预览（最后一条，自己发的前面加 "You: "）、时间、未读角标；标题旁的总未读数；当前联系人的 aria-current。
void renderContacts() {
    int total = 0;
    for (int c = 0; c < kContacts; ++c) {
        const std::string n = std::to_string(c);
        const auto& thread = g.threads[c];
        if (thread.empty()) {
            setText("prev" + n, "");
            setText("time" + n, "");
        } else {
            setText("prev" + n, (thread.back().mine ? "You: " : "") + thread.back().text);
            setText("time" + n, thread.back().time);
        }
        setText("badge" + n, std::to_string(g.unread[c]));
        byId("badge" + n)->setClassName(g.unread[c] > 0 ? "kx-tag kx-tag-accent" : "kx-tag kx-tag-accent kx-hidden");
        byId("c" + n)->setAttribute("aria-current", c == g.active ? "true" : "false");
        total += g.unread[c];
    }
    setText("unreadTotal", std::to_string(total));
    byId("unreadTotal")->setClassName(total > 0 ? "kx-tag kx-tag-accent" : "kx-tag kx-tag-accent kx-hidden");
}

// 顶部：当前联系人的名字、头像、状态（有回复没到时是 typing...）、消息条数。
void renderHeader() {
    const int c = g.active;
    const bool typing = g.pending[c] > 0;
    setText("chatName", kNames[c]);
    setText("chatAv", kInitials[c]);
    byId("chatAv")->setClassName("av c" + std::to_string(c));
    setText("chatStatus", typing ? std::string("typing...") : std::string(kStatus[c]));
    byId("chatDot")->setClassName(std::string("dot ") + (typing ? "online" : kStatus[c]));
    const std::size_t count = g.threads[c].size();
    setText("chatCount", std::to_string(count) + (count == 1 ? " message" : " messages"));
}

// 消息列表整块重画，并滚到底。
void renderMessages() {
    std::string html;
    for (const Message& m : g.threads[g.active]) {
        html += std::string("<div class=\"msg ") + (m.mine ? "sent" : "recv") + "\"><div class=\"text\">" + escapeHtml(m.text) + "</div><div class=\"time\">" + m.time + "</div></div>";
    }
    if (html.empty()) html = "<div class=\"empty-thread\">No messages yet</div>";
    auto* list = byId("msgs");
    list->setInnerHTML(html);
    list->setScrollTop(list->scrollHeight());  // 滚到底（scrollIntoView 对已经完整可见的最后一条不动，会剩下内边距那一截）
}

void syncSend() {
    auto* button = byId("sendBtn");
    if (trim(kui::examples::controlValue(byId("msgInput"))).empty()) button->setAttribute("disabled", "");
    else button->removeAttribute("disabled");
}

void renderAll() {
    renderContacts();
    renderHeader();
    renderMessages();
    syncSend();
}

void selectContact(int c) {
    if (c == g.active) return;
    g.drafts[g.active] = kui::examples::controlValue(byId("msgInput"));
    g.active = c;
    g.unread[c] = 0;
    kui::examples::setControlValue(byId("msgInput"), g.drafts[c]);
    renderAll();
}

void deliverReply(int c) {
    --g.pending[c];
    const std::string text = kReplies[c][g.repliesSent[c] % 3];
    ++g.repliesSent[c];
    g.threads[c].push_back({false, text, nowStamp()});
    if (c != g.active) ++g.unread[c];
    renderContacts();
    renderHeader();
    if (c == g.active) renderMessages();
}

void send() {
    const std::string text = trim(kui::examples::controlValue(byId("msgInput")));
    if (text.empty()) return;
    const int c = g.active;
    g.threads[c].push_back({true, text, nowStamp()});
    kui::examples::setControlValue(byId("msgInput"), "");
    g.drafts[c] = "";
    ++g.pending[c];
    kui::Platform::setTimeout([c]() { deliverReply(c); }, kReplyDelayMs);
    renderAll();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Chat App",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    seed();
    renderAll();

    byId("contacts")->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* item = target ? target->closest(".contact") : nullptr;
        if (!item || !item->hasAttribute("data-id")) return;
        selectContact(std::stoi(std::string(item->getAttribute("data-id"))));
    });
    byId("msgInput")->addEventListener("input", [](kui::Event&) { syncSend(); });
    byId("msgInput")->addEventListener("keydown", [](kui::Event& e) {
        auto& key = static_cast<kui::KeyboardEvent&>(e);
        if (key.key() != "Enter" || key.shiftKey()) return;
        e.preventDefault();
        send();
    });
    byId("sendBtn")->addEventListener("click", [](kui::Event&) { send(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
