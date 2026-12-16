// 模态对话框组件：三种对话框（Confirm / Delete / Info）共用一个 #overlay 与一个 #dialog（role=dialog，Delete 时换成 alertdialog，
// aria-modal=true）。打开时宿主换标题与文字、显示 / 隐藏输入框与 Cancel 按钮、记下打开它的按钮，并把焦点移进对话框第一个可聚焦的
// 元素；根元素上的 keydown（对话框打开时才处理）做 Esc 关闭、焦点陷阱（Tab / Shift+Tab 在对话框当前可聚焦的元素里循环，Delete 的 OK 按钮在输入
// DELETE 之前是 disabled、不在循环里）与输入框里的回车确认；点遮罩本身（事件目标是 #overlay，点对话框里面不算）也关闭。关闭有四种
// 方式：Confirm 按钮、Cancel 按钮、Esc、点遮罩，Result 区写结果并给「已接受 / 已取消 / 已放弃（Esc 或遮罩）」计数，关闭后焦点回到
// 打开它的按钮。右边的 Dialog state 读回当前对话框、焦点所在的元素（focusin / focusout）、怎么关的、会把焦点还给谁。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/component/03_modal";

struct Variant {
    const char* kind;        // Result 里的名字
    const char* title;
    const char* message;
    const char* okLabel;
    const char* role;        // dialog / alertdialog
    bool field;              // 有没有输入框（Delete 要输入 DELETE）
    bool cancel;             // 有没有 Cancel 按钮
    bool danger;             // OK 按钮是不是危险样式
    const char* accepted;    // 点 OK 后 Result 里写的结果
};

constexpr Variant kVariants[] = {
    {"Confirm", "Confirm action", "Are you sure you want to proceed?", "Confirm", "dialog", false, true, false, "confirmed"},
    {"Delete", "Delete item", "This cannot be undone. Delete the item permanently?", "Delete", "alertdialog", true, true, true, "item deleted"},
    {"Info", "Heads up", "Your session will expire in 5 minutes.", "Got it", "dialog", false, false, false, "acknowledged"},
};

struct State {
    kui::Document* doc = nullptr;
    int open = -1;                 // 当前打开的对话框（-1 = 关着）
    std::string opener;            // 打开它的按钮 id，关闭后把焦点还给它
    std::string current;           // 当前焦点元素的 id（focusin 记、focusout 清）
    int accepted = 0, cancelled = 0, dismissed = 0;
};

State g;

kui::Element* byId(const std::string& id) { return g.doc->getElementById(id.c_str()); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

void setHidden(const char* id, bool hidden) {
    auto* element = byId(id);
    if (hidden) element->setAttribute("hidden", "");
    else element->removeAttribute("hidden");
}

bool hasAttr(const char* id, const char* name) { return byId(id)->hasAttribute(name); }

void showState() {
    setText("dialogState", g.open < 0 ? std::string("closed") : std::string("open: ") + kVariants[g.open].kind);
    setText("focused", g.current.empty() ? std::string("none") : g.current);
    setText("returnsTo", g.open < 0 ? std::string("-") : g.opener);
    setText("accepted", std::to_string(g.accepted));
    setText("cancelled", std::to_string(g.cancelled));
    setText("dismissed", std::to_string(g.dismissed));
}

// 对话框里现在能聚焦的元素，按 DOM 顺序：输入框（Delete 才有）、Cancel（Info 没有）、OK（没被 disabled 时）。
std::vector<std::string> focusables() {
    std::vector<std::string> order;
    if (!hasAttr("dlgField", "hidden")) order.push_back("dlgInput");
    if (!hasAttr("canBtn", "hidden")) order.push_back("canBtn");
    if (!hasAttr("okBtn", "disabled")) order.push_back("okBtn");
    return order;
}

// Delete：输入框里正好是 DELETE 时 OK 才可用。
void updateOk() {
    if (g.open < 0 || !kVariants[g.open].field) return;
    auto* ok = byId("okBtn");
    if (kui::examples::controlValue(byId("dlgInput")) == "DELETE") ok->removeAttribute("disabled");
    else ok->setAttribute("disabled", "");
}

void openDialog(int variant, const std::string& opener) {
    const Variant& v = kVariants[variant];
    g.open = variant;
    g.opener = opener;
    setText("dlgTitle", v.title);
    setText("dlgMsg", v.message);
    setText("okBtn", v.okLabel);
    byId("okBtn")->setClassName(v.danger ? "kx-btn kx-btn-danger kx-btn-sm" : "kx-btn kx-btn-primary kx-btn-sm");
    byId("dialog")->setAttribute("role", v.role);
    setHidden("dlgField", !v.field);
    setHidden("canBtn", !v.cancel);
    kui::examples::setControlValue(byId("dlgInput"), "");
    if (v.field) byId("okBtn")->setAttribute("disabled", "");
    else byId("okBtn")->removeAttribute("disabled");
    setHidden("overlay", false);
    showState();
    byId(focusables().front())->focus();   // 第一个可聚焦的元素
}

// reason：Confirm button / Cancel button / Esc key / Backdrop click。
void closeDialog(const std::string& reason) {
    if (g.open < 0) return;
    const Variant& v = kVariants[g.open];
    std::string outcome;
    if (reason == "Confirm button") {
        outcome = v.accepted;
        ++g.accepted;
    } else if (reason == "Cancel button") {
        outcome = "cancelled";
        ++g.cancelled;
    } else {
        outcome = "dismissed";
        ++g.dismissed;
    }
    setText("status", std::string(v.kind) + " dialog: " + outcome);
    setText("closedBy", reason);
    const std::string opener = g.opener;
    g.open = -1;
    setHidden("overlay", true);
    showState();
    if (auto* button = byId(opener)) button->focus();   // 焦点还给打开它的按钮
}

// 焦点陷阱：Tab 到了循环的两端就绕回另一端，不让焦点跑到背景里。
void onKeyDown(kui::Event& e) {
    if (g.open < 0) return;   // 对话框关着时什么都不管
    auto& key = static_cast<kui::KeyboardEvent&>(e);
    const std::string name = key.key();
    if (name == "Escape") {
        e.preventDefault();
        closeDialog("Esc key");
        return;
    }
    if (name == "Enter") {
        // 输入框里按回车：OK 可用时就是确认（普通表单的行为）。
        if (g.current == "dlgInput" && !hasAttr("okBtn", "disabled")) {
            e.preventDefault();
            closeDialog("Confirm button");
        }
        return;
    }
    if (name != "Tab") return;
    const auto order = focusables();
    if (order.empty()) return;
    int index = -1;
    for (std::size_t i = 0; i < order.size(); ++i) {
        if (g.current == order[i]) index = static_cast<int>(i);
    }
    const int last = static_cast<int>(order.size()) - 1;
    if (key.shiftKey() && index <= 0) {
        e.preventDefault();
        byId(order[last])->focus();
    } else if (!key.shiftKey() && (index < 0 || index == last)) {
        e.preventDefault();
        byId(order[0])->focus();
    }
}

void watchFocus(kui::Element* element) {
    element->addEventListener("focusin", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        g.current = target ? std::string(target->getAttribute("id")) : std::string();
        setText("focused", g.current.empty() ? std::string("none") : g.current);
    });
    element->addEventListener("focusout", [](kui::Event&) {
        g.current.clear();
        setText("focused", "none");
    });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Modal Dialog",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    showState();

    watchFocus(byId("app"));
    watchFocus(byId("overlay"));

    byId("openConfirm")->addEventListener("click", [](kui::Event&) { openDialog(0, "openConfirm"); });
    byId("openDelete")->addEventListener("click", [](kui::Event&) { openDialog(1, "openDelete"); });
    byId("openInfo")->addEventListener("click", [](kui::Event&) { openDialog(2, "openInfo"); });
    byId("canBtn")->addEventListener("click", [](kui::Event&) { closeDialog("Cancel button"); });
    byId("okBtn")->addEventListener("click", [](kui::Event&) { closeDialog("Confirm button"); });
    byId("dlgInput")->addEventListener("input", [](kui::Event&) { updateOk(); });

    // 键盘监听挂在根元素上：对话框里点了不可聚焦的地方、焦点掉到页面上时，Esc 与 Tab 也照样收得到。
    doc->documentElement()->addEventListener("keydown", onKeyDown);
    // 点遮罩关闭：只有事件目标就是 #overlay 本身才算（点对话框里面，目标是里面的元素）。
    byId("overlay")->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        if (target && std::string(target->getAttribute("id")) == "overlay") closeDialog("Backdrop click");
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
