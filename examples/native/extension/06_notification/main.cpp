// 扩展通知：扩展里有一个通知队列（先进先出、最多 16 条、满了挤掉最老的），宿主用 postNotice(level, text) 往里放、用 takeNotice() 往外取，取出来的画成 toast 栈。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑（调扩展都经页面里隐藏的 #handle，它是 <kui-hello mode="data">）：
//   发通知  Post：读 #level 与 #message 的实时值（#message 为空写「Type a message first.」不发），postNotice(level, text)，#hint 写「Posted #<id> (<level>)」；
//           Burst 20：连发 20 条「Burst <1..20>」，level 按序号轮流 info / success / warning / error，#hint 写「Posted 20 notices (#<第一个id>-#<最后一个id>).」（连字符是 ASCII -）。
//   取通知  每 150 ms：没勾 Pause polling 就循环 takeNotice（最多 32 条）直到没有，每条按最新在前插进 toast 栈（最多留 4 个，挤掉最老的），Received 累计取到的条数；
//           勾了 Pause polling 就不取（通知留在扩展的队列里）。每次轮询都用 noticeCount 刷新 Queued（扩展队列里现有几条，封顶 16）。
//           toast：<div class="toast t-<level>" data-id="<id>"><span class="lvl"><level></span><span class="msg"><文字，HTML 转义></span><span class="nid">#<id></span></div>。
//   关掉    点任何一个 toast 把它关掉（只是宿主的栈里少一个，不影响扩展）；Dismiss all 清空栈（Received 不变）。
//   Probe   #slot 里放一个带 notify="true" 的 <kui-hello id="probe">，它自己连接 / 属性变化 / 断开时扩展往队列里放通知：
//           Add probe（已有就写 hint「The probe is already there.」）：createElement，依次设 id=probe、notify=true、name=Probe、color=purple，再 append 到 #slot；
//           Rename probe（没有写「No probe to rename.」）：name 设成「Probe <n>」，n 从 2 起每次加 1；Remove probe（没有写「No probe to remove.」）：从 #slot 里 removeChild。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <deque>
#include <string>

#include "../../common/demo_runtime.h"
#include "../_find_extensions_dir.h"

namespace {

constexpr const char* kEntryId = "native/extension/06_notification";
constexpr size_t kMaxToasts = 4;
constexpr int kMaxPerPoll = 32;
constexpr const char* kLevels[4] = {"info", "success", "warning", "error"};

struct Toast {
    long long id = 0;
    std::string level, text;
};

struct State {
    kui::Document* doc = nullptr;
    kui::ExtensionManager* manager = nullptr;
    std::deque<Toast> toasts;   // 最新在前
    long long received = 0;
    int renames = 1;            // 下一次改名用 renames + 1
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

long long intAt(const kui::ExtensionInvokeResult& result, size_t index) {
    return result && index < result.values.size() ? static_cast<long long>(result.values[index].intValue) : 0;
}

long long post(const std::string& level, const std::string& text) {
    return intAt(g.manager->invoke(byId("handle"), "postNotice", {kui::ExtensionValue::string(level), kui::ExtensionValue::string(text)}), 0);
}

void renderToasts() {
    std::string html;
    for (const auto& toast : g.toasts) {
        html += "<div class=\"toast t-" + toast.level + "\" data-id=\"" + std::to_string(toast.id) + "\"><span class=\"lvl\">" + toast.level + "</span><span class=\"msg\">" +
                escapeHtml(toast.text) + "</span><span class=\"nid\">#" + std::to_string(toast.id) + "</span></div>";
    }
    byId("toasts")->setInnerHTML(html);
}

void poll() {
    bool changed = false;
    if (!kui::examples::controlChecked(byId("paused"))) {
        for (int i = 0; i < kMaxPerPoll; ++i) {
            const auto result = g.manager->invoke(byId("handle"), "takeNotice");
            if (!result || result.values.size() != 3) break;
            g.toasts.push_front({static_cast<long long>(result.values[0].intValue), result.values[1].stringValue, result.values[2].stringValue});
            while (g.toasts.size() > kMaxToasts) g.toasts.pop_back();
            ++g.received;
            changed = true;
        }
    }
    setText("queued", std::to_string(intAt(g.manager->invoke(byId("handle"), "noticeCount"), 0)));
    setText("received", std::to_string(g.received));
    if (changed) renderToasts();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Extension Notification",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    doc->initExtensions(kui_examples_internal::findExtensionsDir("kui_ext_hello"));
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.manager = doc->extensionManager();

    byId("post")->addEventListener("click", [](kui::Event&) {
        const std::string level = kui::examples::controlValue(byId("level"));
        const std::string text = kui::examples::controlValue(byId("message"));
        if (text.empty()) {
            setText("hint", "Type a message first.");
            return;
        }
        setText("hint", "Posted #" + std::to_string(post(level, text)) + " (" + level + ")");
    });
    byId("burst")->addEventListener("click", [](kui::Event&) {
        long long first = 0, last = 0;
        for (int i = 1; i <= 20; ++i) {
            last = post(kLevels[(i - 1) % 4], "Burst " + std::to_string(i));
            if (i == 1) first = last;
        }
        setText("hint", "Posted 20 notices (#" + std::to_string(first) + "-#" + std::to_string(last) + ").");
    });
    byId("probeAdd")->addEventListener("click", [](kui::Event&) {
        if (byId("probe")) {
            setText("hint", "The probe is already there.");
            return;
        }
        auto probe = g.doc->createElement("kui-hello");
        probe->setAttribute("id", "probe");
        probe->setAttribute("notify", "true");
        probe->setAttribute("name", "Probe");
        probe->setAttribute("color", "purple");
        byId("slot")->appendChild(probe);
        g.renames = 1;
    });
    byId("probeRename")->addEventListener("click", [](kui::Event&) {
        auto* probe = byId("probe");
        if (!probe) {
            setText("hint", "No probe to rename.");
            return;
        }
        probe->setAttribute("name", "Probe " + std::to_string(++g.renames));
    });
    byId("probeRemove")->addEventListener("click", [](kui::Event&) {
        auto* probe = byId("probe");
        if (!probe) {
            setText("hint", "No probe to remove.");
            return;
        }
        byId("slot")->removeChild(probe);
    });
    byId("dismissAll")->addEventListener("click", [](kui::Event&) {
        g.toasts.clear();
        renderToasts();
    });
    byId("toasts")->addEventListener("click", [](kui::Event& event) {
        auto* target = kui::examples::eventTarget(event);
        auto* toast = target ? target->closest(".toast") : nullptr;
        if (!toast) return;
        const std::string id = toast->getAttribute("data-id");
        for (auto it = g.toasts.begin(); it != g.toasts.end(); ++it) {
            if (std::to_string(it->id) == id) {
                g.toasts.erase(it);
                break;
            }
        }
        renderToasts();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    poll();
    kui::Platform::setInterval([]() { poll(); }, 150);
    return kui::Platform::run();
}
