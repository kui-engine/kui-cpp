// 焦点管理：左边是表单（Name / Email 输入框、Open dialog / Focus Email 按钮）和三个 Tab 停靠点（tabindex 0 / -1 / 0）；右边的 Focus tracker
// 由 focusin 事件（冒泡）更新：当前焦点（元素 id）、最近 6 个焦点停靠点连成的路径、对话框状态、背景 #app 有没有 aria-hidden。
// Focus Email 用 focus() 从代码里设焦点；tabindex=-1 的停靠点点一下或用脚本能聚焦、Tab 会跳过它。Open dialog 打开模态对话框（#overlay 去掉 hidden、
// 背景 #app 加 aria-hidden="true"、焦点移到对话框里的第一个输入框，并记下打开前的焦点作为「还给谁」）；对话框里 #overlay 上的 keydown 实现焦点陷阱：
// 在最后一个可聚焦元素上按 Tab 回到第一个、在第一个上按 Shift+Tab 去最后一个（都 preventDefault）；Esc / Cancel / Save 关闭对话框、去掉 aria-hidden、
// 把焦点还给打开它的元素（Save 先把对话框里的名字写进 Name 输入框）。键盘移动焦点时页面用 :focus-visible 画焦点环，鼠标点进去不画。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/a11y/03_focus_management";
constexpr std::size_t kPathLength = 6;
const char* const kDialogOrder[] = {"dlgName", "dlgCancel", "dlgSave"};   // 对话框里的 Tab 顺序

struct State {
    kui::Document* doc = nullptr;
    std::string current;               // 当前焦点元素的 id（focusin 记的，没有就是空）
    std::vector<std::string> path;     // 最近的焦点停靠点
    std::string restore;               // 对话框关闭后把焦点还给谁
    bool open = false;
};

State g;

kui::Element* byId(const std::string& id) { return g.doc->getElementById(id.c_str()); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

void showState() {
    setText("dialogState", g.open ? "open (Tab is trapped)" : "closed");
    setText("bgState", std::string("aria-hidden: ") + (byId("app")->hasAttribute("aria-hidden") ? "yes" : "no"));
    setText("restore", g.restore.empty() ? std::string("-") : g.restore);
}

// focusin：记当前焦点、把它接到路径末尾（同一个元素连续聚焦只记一次，只留最近 kPathLength 个）。
void onFocusIn(kui::Event& e) {
    auto* target = kui::examples::eventTarget(e);
    if (!target) return;
    const std::string id = target->getAttribute("id");
    if (id.empty()) return;
    g.current = id;
    setText("focusNow", id);
    if (g.path.empty() || g.path.back() != id) g.path.push_back(id);
    if (g.path.size() > kPathLength) g.path.erase(g.path.begin());
    std::string joined;
    for (std::size_t i = 0; i < g.path.size(); ++i) joined += (i ? " > " : "") + g.path[i];
    setText("path", joined);
}

void openDialog() {
    g.restore = g.current.empty() ? std::string("openBtn") : g.current;
    g.open = true;
    byId("overlay")->removeAttribute("hidden");
    byId("app")->setAttribute("aria-hidden", "true");
    byId("dlgName")->focus();
    showState();
}

void closeDialog() {
    g.open = false;
    byId("overlay")->setAttribute("hidden", "");
    byId("app")->removeAttribute("aria-hidden");
    if (auto* opener = byId(g.restore)) opener->focus();
    showState();
}

// 焦点陷阱：Tab 到了对话框顺序的两端就绕回另一端，不让焦点跑到背景里。
void onDialogKeyDown(kui::Event& e) {
    auto& key = static_cast<kui::KeyboardEvent&>(e);
    const std::string name = key.key();
    if (name == "Escape") {
        e.preventDefault();
        closeDialog();
        return;
    }
    if (name != "Tab") return;
    constexpr int last = static_cast<int>(sizeof(kDialogOrder) / sizeof(kDialogOrder[0])) - 1;
    int index = -1;
    for (int i = 0; i <= last; ++i) {
        if (g.current == kDialogOrder[i]) index = i;
    }
    if (key.shiftKey() && index <= 0) {
        e.preventDefault();
        byId(kDialogOrder[last])->focus();
    } else if (!key.shiftKey() && index == last) {
        e.preventDefault();
        byId(kDialogOrder[0])->focus();
    }
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Focus Management",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    showState();

    // focusin 冒泡：#app 与 #overlay 各挂一个监听就收得到里面所有元素的焦点变化。
    byId("app")->addEventListener("focusin", onFocusIn);
    byId("overlay")->addEventListener("focusin", onFocusIn);
    byId("overlay")->addEventListener("keydown", onDialogKeyDown);

    byId("focusEmailBtn")->addEventListener("click", [](kui::Event&) { byId("email")->focus(); });
    byId("openBtn")->addEventListener("click", [](kui::Event&) { openDialog(); });
    byId("dlgCancel")->addEventListener("click", [](kui::Event&) { closeDialog(); });
    byId("dlgSave")->addEventListener("click", [](kui::Event&) {
        kui::examples::setControlValue(byId("name"), kui::examples::controlValue(byId("dlgName")));
        closeDialog();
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
