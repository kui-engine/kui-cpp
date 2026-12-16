// 事件处理：#target（tabindex=0 的小方块）上挂 mouseenter / mouseleave / click / dblclick / focus / blur / keydown 七种监听，全部用
// 同一个处理函数 onPadEvent：先看 Event::typeTag()（Mouse / Keyboard / 其余）再取鼠标坐标或按键字段，不盲目强转。每个事件记一行日志
// 并刷新计数（click / dblclick / enter / leave / key）。下面的 Propagation 卡片是三层嵌套的盒子 outer > middle > inner：每层各挂一个
// click 监听记日志，演示冒泡（inner -> middle -> outer）；勾 "Capture on outer" 后 outer 多一个捕获阶段监听、先于目标触发；勾
// "Stop at middle" 后 middle 的监听调 stopPropagation，outer 的冒泡监听就收不到了。日志最新在最上面、留 8 行。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/advanced/02_event_handling";
constexpr std::size_t kLogLines = 8;

struct State {
    kui::Document* doc = nullptr;
    int seq = 1;                   // 日志行的序号（#1 start）
    std::vector<std::string> log;
    int click = 0, dblclick = 0, enter = 0, leave = 0, key = 0;
};

State g;

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

void showCounts() {
    setText("counts", "click " + std::to_string(g.click) + " | dblclick " + std::to_string(g.dblclick) + " | enter " +
                          std::to_string(g.enter) + " | leave " + std::to_string(g.leave) + " | key " +
                          std::to_string(g.key));
}

// 日志最新的在最上面，只留最近 kLogLines 行；"last:" 一行永远是最新那条事件的类型。
void pushLog(const std::string& type, const std::string& detail) {
    const std::string line = detail.empty() ? type : type + " " + detail;
    g.log.insert(g.log.begin(), "#" + std::to_string(++g.seq) + " " + line);
    if (g.log.size() > kLogLines) g.log.pop_back();
    std::string joined;
    for (std::size_t i = 0; i < g.log.size(); ++i) joined += (i ? "\n" : "") + g.log[i];
    setText("log", joined);
    setText("last", "last: " + type);
}

// 修饰键写成 " +ctrl +shift ..."（没按任何修饰键就是空串）。
std::string modifiers(bool ctrl, bool shift, bool alt, bool meta) {
    std::string result;
    if (ctrl) result += " +ctrl";
    if (shift) result += " +shift";
    if (alt) result += " +alt";
    if (meta) result += " +meta";
    return result;
}

// #target 上所有事件共用的处理函数：按类型标签决定怎么读事件。
void onPadEvent(kui::Event& e) {
    const std::string type = e.type();
    if (e.typeTag() == kui::EventTypeTag::Mouse) {
        auto& mouse = static_cast<kui::MouseEvent&>(e);
        std::string detail;
        if (type == "click" || type == "dblclick") {
            detail = "x=" + std::to_string(static_cast<int>(mouse.clientX())) +
                     " y=" + std::to_string(static_cast<int>(mouse.clientY()));
            ++(type == "click" ? g.click : g.dblclick);
        } else if (type == "mouseenter") {
            ++g.enter;
        } else if (type == "mouseleave") {
            ++g.leave;
        }
        pushLog(type, detail);
    } else if (e.typeTag() == kui::EventTypeTag::Keyboard) {
        auto& keyboard = static_cast<kui::KeyboardEvent&>(e);
        ++g.key;
        pushLog(type, "key=" + std::string(keyboard.key()) + " code=" + std::string(keyboard.code()) +
                          modifiers(keyboard.ctrlKey(), keyboard.shiftKey(), keyboard.altKey(), keyboard.metaKey()));
    } else {
        pushLog(type, "");   // focus / blur 没有额外字段
    }
    showCounts();
}

bool checked(const char* id) { return kui::examples::controlChecked(g.doc->getElementById(id)); }

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Event Handling",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.log.push_back("#1 start");

    auto* target = doc->getElementById("target");
    for (const char* type : {"mouseenter", "mouseleave", "click", "dblclick", "focus", "blur", "keydown"}) {
        target->addEventListener(type, onPadEvent);
    }

    // 传播：每层一个 click 监听（冒泡阶段）；outer 再加一个捕获阶段监听，只在勾了 Capture 时才记。
    auto* outer = doc->getElementById("outer");
    auto* middle = doc->getElementById("middle");
    auto* inner = doc->getElementById("inner");
    outer->addEventListener("click", [](kui::Event&) {
        if (checked("chkCapture")) pushLog("click", "outer (capture)");
    }, true);
    inner->addEventListener("click", [](kui::Event&) { pushLog("click", "inner"); });
    middle->addEventListener("click", [](kui::Event& e) {
        pushLog("click", "middle");
        if (checked("chkStop")) e.stopPropagation();
    });
    outer->addEventListener("click", [](kui::Event&) { pushLog("click", "outer"); });

    doc->getElementById("clearBtn")->addEventListener("click", [](kui::Event&) {
        g.seq = 1;
        g.log.assign(1, "#1 cleared");
        g.click = g.dblclick = g.enter = g.leave = g.key = 0;
        setText("log", g.log[0]);
        setText("last", "last: none");
        showCounts();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
