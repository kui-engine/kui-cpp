// 表单控件：文本框 / email / 密码（可切明文）/ 下拉 / 滑块 / 复选框 / 单选框 / 多行文本框。
// 所有控件都在页面里的 #form 里，宿主只在 #form 上听 input 与 change（事件从控件冒泡上来），然后把每个控件**此刻真实的值**
// （用户刚刚键入、点选之后控件自己的 value / checked，不是内容属性）写进右边的「Live values」，并数一数各收到了几个 input / change 事件。
// 「Submit」检查名字与 email 的形状后在输出框里给出结果，「Reset」把所有控件放回初始状态。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/09_forms";

struct State {
    kui::Document* doc = nullptr;
    int inputs = 0;
    int changes = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string value(const char* id) { return kui::examples::controlValue(byId(id)); }
bool checked(const char* id) { return kui::examples::controlChecked(byId(id)); }

// 一个地址的「形状」：@ 前面有字、@ 后面有一个中间和后面都有字的点。
bool looksLikeEmail(const std::string& text) {
    const auto at = text.find('@');
    if (at == std::string::npos || at == 0) return false;
    const auto dot = text.find('.', at + 1);
    return dot != std::string::npos && dot > at + 1 && dot + 1 < text.size() && text.find('@', at + 1) == std::string::npos;
}

// 字符个数（按 UTF-8 起始字节数，不数后续字节）。
int charCount(const std::string& text) {
    int count = 0;
    for (unsigned char c : text) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

std::string interests() {
    std::string text;
    const struct { const char* id; const char* name; } boxes[] = {{"news", "news"}, {"tips", "tips"}, {"beta", "beta"}};
    for (const auto& box : boxes) {
        if (!checked(box.id)) continue;
        text += (text.empty() ? "" : ", ") + std::string(box.name);
    }
    return text.empty() ? "none" : text;
}

std::string contact() {
    if (checked("contactPhone")) return "phone";
    if (checked("contactNone")) return "none";
    return "email";
}

// 把每个控件此刻的值读出来，写进「Live values」。
void refresh() {
    const std::string name = value("name");
    setText("vName", name.empty() ? "(empty)" : name);
    const std::string email = value("email");
    setText("vEmail", email.empty() ? "(empty)" : email + (looksLikeEmail(email) ? " (ok)" : " (bad)"));
    setText("vPassword", std::to_string(charCount(value("password"))) + " chars");
    setText("vPlan", value("plan"));
    const std::string age = value("age");
    setText("vAge", age);
    setText("ageValue", age);
    setText("vInterests", interests());
    setText("vContact", contact());
    const std::string message = value("msg");
    int lines = message.empty() ? 0 : 1;
    for (char c : message) {
        if (c == '\n') ++lines;
    }
    setText("vMsg", std::to_string(charCount(message)) + " chars" + (lines > 1 ? " · " + std::to_string(lines) + " lines" : ""));
    setText("vEvents", "input " + std::to_string(g.inputs) + " · change " + std::to_string(g.changes));
    // 「Show password」勾上就把密码框换成明文框（值保留）。
    byId("password")->setAttribute("type", checked("showPw") ? "text" : "password");
}

void showOutput(const std::string& text, const char* kind) {
    setText("output", text);
    byId("output")->setClassName(std::string("out") + (kind[0] ? " " : "") + kind);
}

void submit() {
    const std::string name = value("name");
    const std::string email = value("email");
    if (name.empty()) {
        showOutput("Please enter your name.", "bad");
    } else if (!email.empty() && !looksLikeEmail(email)) {
        showOutput("That email does not look like an address.", "bad");
    } else {
        showOutput("Hello, " + name + "! Form submitted.\nPlan " + value("plan") + " · contact " + contact() + " · interests " + interests(),
                   "ok");
    }
}

void reset() {
    using kui::examples::setControlChecked;
    using kui::examples::setControlValue;
    setControlValue(byId("name"), "");
    setControlValue(byId("email"), "");
    setControlValue(byId("password"), "");
    setControlChecked(byId("showPw"), false);
    setControlValue(byId("plan"), "free");
    setControlValue(byId("age"), "50");
    setControlChecked(byId("news"), false);
    setControlChecked(byId("tips"), false);
    setControlChecked(byId("beta"), false);
    setControlChecked(byId("contactEmail"), true);
    setControlValue(byId("msg"), "");
    g.inputs = 0;
    g.changes = 0;
    showOutput("Fill in the form and click Submit.", "");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Forms",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    refresh();

    auto* form = byId("form");
    form->addEventListener("input", [](kui::Event&) {
        ++g.inputs;
        refresh();
    });
    form->addEventListener("change", [](kui::Event&) {
        ++g.changes;
        refresh();
    });
    byId("submitBtn")->addEventListener("click", [](kui::Event&) { submit(); });
    byId("resetBtn")->addEventListener("click", [](kui::Event&) { reset(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
