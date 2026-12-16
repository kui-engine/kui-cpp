// data-* 属性：三张任务卡的状态（data-status）、优先级（data-priority）、负责人（data-owner）都写在元素的 data-* 属性里，页面的
// 样式用属性选择器跟着它们变（边色随状态、优先级 3 的徽章变红、没有 data-owner 的徽章变虚线、带 data-selected 的卡片有强调色外框）。
// 点一张卡选中它（宿主把 data-selected 挪过去），右边的 Inspector 用 getAttribute / hasAttribute 把它的 data-* 读出来；四个按钮用
// setAttribute / removeAttribute 改：下一个状态（todo -> doing -> done -> todo）、提高优先级（1 -> 2 -> 3 -> 1）、指派给你、清空负责人。
// 每次改动后任务卡上的徽章文字也从属性里重新读出来，并记一行日志。页面是同目录的 page.html（各语言共用），页面外壳用
// examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/advanced/10_data_attributes";
constexpr int kTaskCount = 3;
constexpr std::size_t kLogLines = 6;

struct State {
    kui::Document* doc = nullptr;
    int selected = 2;              // 当前选中的任务序号（1～3）；页面一加载 task2 带着 data-selected
    int seq = 1;                   // 日志行的序号（#1 start）
    std::vector<std::string> log;
};

State g;

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// 日志最新的在最上面，只留最近 kLogLines 行。
void pushLog(const std::string& reason) {
    g.log.insert(g.log.begin(), "#" + std::to_string(++g.seq) + " " + reason);
    if (g.log.size() > kLogLines) g.log.pop_back();
    std::string joined;
    for (std::size_t i = 0; i < g.log.size(); ++i) joined += (i ? "\n" : "") + g.log[i];
    setText("log", joined);
}

std::string taskId(int index) { return "task" + std::to_string(index); }

kui::Element* task(int index) { return g.doc->getElementById(taskId(index).c_str()); }

// 任务卡上的徽章：状态、优先级、负责人，都是从 data-* 属性里读出来的（没有 data-owner 就写 unassigned）。
void renderTask(int index) {
    auto* element = task(index);
    if (!element) return;
    const std::string n = std::to_string(index);
    setText(("st" + n).c_str(), element->getAttribute("data-status"));
    setText(("pr" + n).c_str(), "P" + element->getAttribute("data-priority"));
    setText(("ow" + n).c_str(),
            element->hasAttribute("data-owner") ? "@" + element->getAttribute("data-owner") : std::string("unassigned"));
}

// Inspector：选中任务的三个 data-* 属性（hasAttribute 为假的写 (not set)）。
void inspect() {
    auto* element = task(g.selected);
    if (!element) return;
    setText("selName", taskId(g.selected));
    auto show = [&](const char* id, const char* name) {
        setText(id, element->hasAttribute(name) ? std::string(element->getAttribute(name)) : std::string("(not set)"));
    };
    show("inStatus", "data-status");
    show("inPriority", "data-priority");
    show("inOwner", "data-owner");
}

// 改完属性之后：重画选中任务的徽章、更新 Inspector，并记一行日志。
void changed(const std::string& reason) {
    renderTask(g.selected);
    inspect();
    pushLog(taskId(g.selected) + ": " + reason);
}

void select(int index) {
    if (index == g.selected) return;
    if (auto* previous = task(g.selected)) previous->removeAttribute("data-selected");
    g.selected = index;
    task(index)->setAttribute("data-selected", "true");
    inspect();
    pushLog("select " + taskId(index));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Data Attributes",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.log.push_back("#1 start");
    inspect();

    for (int i = 1; i <= kTaskCount; ++i) {
        task(i)->addEventListener("click", [i](kui::Event&) { select(i); });
    }

    // 下一个状态：todo -> doing -> done -> todo。
    doc->getElementById("nextBtn")->addEventListener("click", [](kui::Event&) {
        auto* element = task(g.selected);
        const std::string status = element->getAttribute("data-status");
        const std::string next = status == "todo" ? "doing" : status == "doing" ? "done" : "todo";
        element->setAttribute("data-status", next);
        changed("data-status = " + next);
    });
    // 提高优先级：1 -> 2 -> 3 -> 1。
    doc->getElementById("raiseBtn")->addEventListener("click", [](kui::Event&) {
        auto* element = task(g.selected);
        const std::string priority = element->getAttribute("data-priority");
        const std::string next = priority == "1" ? "2" : priority == "2" ? "3" : "1";
        element->setAttribute("data-priority", next);
        changed("data-priority = " + next);
    });
    doc->getElementById("assignBtn")->addEventListener("click", [](kui::Event&) {
        task(g.selected)->setAttribute("data-owner", "you");
        changed("data-owner = you");
    });
    doc->getElementById("clearBtn")->addEventListener("click", [](kui::Event&) {
        task(g.selected)->removeAttribute("data-owner");
        changed("removed data-owner");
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
