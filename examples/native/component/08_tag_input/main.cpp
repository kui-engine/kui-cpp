// 标签输入组件：标签是宿主持有的一个字符串列表（初始 HTML / CSS / C++，最多 6 个、每个最多 20 个字符），每次变化后重画到 #tagList（标签 + 每个标签上的 × 按钮），
// 输入框 #tagInput 与标签在同一个会换行的盒子里，但不在被重画的范围内，所以焦点与草稿不丢。加标签的路径有三条，共用一个 tryAdd：输入框里回车、输入框里键入逗号
// （「Go,Rust」这样的一串：逗号前的每一段各加一个，最后一段留在输入框里）、点下面的建议按钮；失败的原因写在 #msg（空的忽略、超过 20 个字符、不分大小写重复、已达上限）。
// 删标签的路径也有三条：点标签上的 ×（事件委托：#tagList 上一个 click 监听，目标 closest(".tag-x") 读 data-index）、输入框为空时按退格删最后一个、Clear all。
// Esc 清掉输入框里的草稿。右边 State 读回个数、标签清单与草稿（每次 input 事件同步）。标签文字进 HTML 之前先转义，所以键入 <b>& 这样的内容也安全。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/component/08_tag_input";
constexpr int kMaxTags = 6;
constexpr int kMaxLength = 20;   // 按字符（UTF-8 码点）数
constexpr int kSuggestionCount = 6;

struct State {
    kui::Document* doc = nullptr;
    std::vector<std::string> tags = {"HTML", "CSS", "C++"};
    std::string message = "Ready.";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

std::string trim(const std::string& text) {
    const char* spaces = " \t\r\n";
    const auto first = text.find_first_not_of(spaces);
    if (first == std::string::npos) return "";
    const auto last = text.find_last_not_of(spaces);
    return text.substr(first, last - first + 1);
}

int utf8Length(const std::string& text) {
    int count = 0;
    for (unsigned char c : text) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

// 不分大小写（只折叠 ASCII 字母）比较。
bool sameTag(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x = static_cast<char>(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = static_cast<char>(y - 'A' + 'a');
        if (x != y) return false;
    }
    return true;
}

bool hasTag(const std::string& text) {
    for (const auto& tag : g.tags) {
        if (sameTag(tag, text)) return true;
    }
    return false;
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

std::string draft() { return kui::examples::controlValue(byId("tagInput")); }

void render() {
    std::string html;
    std::string joined;
    for (std::size_t i = 0; i < g.tags.size(); ++i) {
        const std::string text = escapeHtml(g.tags[i]);
        html += "<span class=\"tag c" + std::to_string(i % 3) + "\" role=\"listitem\"><span class=\"tag-text\">" + text +
                "</span><button class=\"tag-x\" type=\"button\" data-index=\"" + std::to_string(i) + "\" aria-label=\"Remove " + text +
                "\">\xC3\x97</button></span>";
        joined += (i ? ", " : "") + g.tags[i];
    }
    byId("tagList")->setInnerHTML(html);
    setText("msg", g.message);
    setText("count", std::to_string(g.tags.size()) + " of " + std::to_string(kMaxTags));
    setText("tagsInfo", g.tags.empty() ? std::string("none") : joined);
    const std::string text = draft();
    setText("draft", text.empty() ? std::string("-") : text);
    for (int i = 0; i < kSuggestionCount; ++i) {
        auto* button = byId(("s" + std::to_string(i)).c_str());
        if (hasTag(std::string(button->getAttribute("data-tag")))) button->setAttribute("disabled", "");
        else button->removeAttribute("disabled");
    }
    auto* clear = byId("clearBtn");
    if (g.tags.empty()) clear->setAttribute("disabled", "");
    else clear->removeAttribute("disabled");
}

// 三条加标签的路径共用：返回是否加上了；不管成败都把原因写进 g.message（调用方负责重画）。
bool tryAdd(const std::string& raw) {
    const std::string text = trim(raw);
    if (text.empty()) return false;
    if (utf8Length(text) > kMaxLength) {
        g.message = "Tags can have at most " + std::to_string(kMaxLength) + " characters";
        return false;
    }
    if (hasTag(text)) {
        g.message = "\"" + text + "\" is already added";
        return false;
    }
    if (static_cast<int>(g.tags.size()) >= kMaxTags) {
        g.message = "Tag limit (" + std::to_string(kMaxTags) + ") reached";
        return false;
    }
    g.tags.push_back(text);
    g.message = "Added \"" + text + "\"";
    return true;
}

void removeAt(std::size_t index) {
    if (index >= g.tags.size()) return;
    g.message = "Removed \"" + g.tags[index] + "\"";
    g.tags.erase(g.tags.begin() + static_cast<std::ptrdiff_t>(index));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Tag Input",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    render();

    auto* input = byId("tagInput");

    // 回车：把输入框里的内容当一个标签；加上了就清空，没加上（重复 / 过长 / 满了）草稿留着让人改。
    input->addEventListener("keydown", [input](kui::Event& e) {
        const std::string key = static_cast<kui::KeyboardEvent&>(e).key();
        if (key == "Enter") {
            if (tryAdd(draft())) kui::examples::setControlValue(input, "");
            render();
        } else if (key == "Backspace" && draft().empty() && !g.tags.empty()) {
            removeAt(g.tags.size() - 1);
            render();
        } else if (key == "Escape") {
            kui::examples::setControlValue(input, "");
            render();
        }
    });

    // 键入或粘贴出逗号：逗号前的每一段各加一个标签，最后一段留在输入框里。
    input->addEventListener("input", [input](kui::Event&) {
        const std::string text = draft();
        if (text.find(',') == std::string::npos) {
            render();
            return;
        }
        std::size_t start = 0;
        while (true) {
            const auto comma = text.find(',', start);
            if (comma == std::string::npos) break;
            tryAdd(text.substr(start, comma - start));
            start = comma + 1;
        }
        kui::examples::setControlValue(input, text.substr(start));
        render();
    });

    // 点标签上的 ×：事件委托，读 data-index；删完把焦点还给输入框（被点的按钮已经被重画掉了）。
    byId("tagList")->addEventListener("click", [input](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* button = target ? target->closest(".tag-x") : nullptr;
        if (!button || !button->hasAttribute("data-index")) return;
        removeAt(static_cast<std::size_t>(std::stoi(std::string(button->getAttribute("data-index")))));
        render();
        input->focus();
    });

    for (int i = 0; i < kSuggestionCount; ++i) {
        auto* button = byId(("s" + std::to_string(i)).c_str());
        button->addEventListener("click", [button, input](kui::Event&) {
            tryAdd(std::string(button->getAttribute("data-tag")));
            render();
            input->focus();
        });
    }

    byId("clearBtn")->addEventListener("click", [input](kui::Event&) {
        if (g.tags.empty()) return;
        const std::size_t count = g.tags.size();
        g.tags.clear();
        g.message = "Cleared " + std::to_string(count) + (count == 1 ? " tag" : " tags");
        render();
        input->focus();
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
