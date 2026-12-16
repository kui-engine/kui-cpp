// 父子窗口：一个协调窗口（Parent）运行时开出子窗口——工具窗口（不模态，最多 3 个）与改名对话框（模态）。
// KUI 的 Window API 没有「所有者」句柄，所以父子关系是应用自己维护的，示例把它们做实：
//   * 父窗口记着自己开出的子窗口，页面里的列表逐个显示（名字、位置、各自的 Close 按钮），开了几个、一共开过几个都是现数的；
//   * 「Follow this window when it moves」勾上时，父窗口的 move 事件带着工具窗口一起走（子窗口各自记着与父窗口的相对位置，自己被拖动后相对位置跟着更新）；
//   * 父窗口关闭时先把所有子窗口关掉（子窗口不会比父窗口活得久）；主题按钮把主题广播给所有子窗口；
//   * Rename… 打开模态对话框：对话框打开期间父窗口不接受输入——Windows 上用 EnableWindow 禁用父窗口（操作系统里 IsWindowEnabled 为假），页面里同时盖一层遮罩，
//     其它平台没有等价物，只有遮罩；OK 把新名字交回父窗口（父窗口显示它，所有工具窗口里也同步），Cancel / 对话框的关闭按钮什么也不改。恢复父窗口要在对话框销毁之前做，系统才把激活交还给父窗口。
// 子窗口的关闭都走 requestClose()（与系统的关闭请求同一条路）；父窗口的 close 事件里再用 close() 强制关掉还开着的子窗口（决定已经做了）。
// 一张 page.html 在三种窗口里载入，宿主给根元素设 data-role（parent / tool / dialog）；名字等文字一律 setTextContent，不当成标记解析。
// 多窗口的 DevTools 约定：第 N 个窗口（创建顺序）在 KUI_EXAMPLE_DEVTOOLS_PORT + N - 1 上，验证脚本的 in_window 步骤按这个端口连。
// 页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <memory>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/multiwindow/02_parent_child";
constexpr int kMaxTools = 3;

struct Child {
    kui::Unique<kui::Window> window;
    std::unique_ptr<kui::examples::TestHooks> hooks;
    kui::Document* doc = nullptr;
    bool dialog = false;
    int number = 0;      // 工具窗口的序号（1 起）
    bool open = true;
    int dx = 0;          // 与父窗口左上角的相对位置
    int dy = 0;
};

kui::Document* g_doc = nullptr;
kui::Window* g_parent = nullptr;
std::vector<std::unique_ptr<Child>> g_children;
Child* g_dialog = nullptr;
std::string g_docName = "Untitled";
bool g_follow = true;
int g_spawned = 0;       // 一共开过几个工具窗口
int g_windowCount = 1;   // 已创建的窗口个数（含父窗口）：第 N 个窗口的 DevTools 端口是 P + N - 1

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

void setChildText(Child& child, const char* id, const std::string& text) {
    if (auto* element = child.doc->getElementById(id)) element->setTextContent(text);
}

std::string pointText(int x, int y) { return std::to_string(x) + ", " + std::to_string(y); }

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

int openTools() {
    int count = 0;
    for (const auto& child : g_children) count += (child->open && !child->dialog) ? 1 : 0;
    return count;
}

void logLine(const std::string& text) { setText("parentLog", text); }

// 父窗口里「开了几个 / 一共开过几个」、「Open tool window」是否还能点、子窗口列表（每个工具窗口一行：名字、位置、Close）。
void renderChildren() {
    const int open = openTools();
    setText("openCount", std::to_string(open));
    setText("spawnCount", std::to_string(g_spawned));
    auto* openButton = byId("openTool");
    if (open >= kMaxTools) openButton->setAttribute("disabled", "");
    else openButton->removeAttribute("disabled");
    byId("emptyNote")->setClassName(open == 0 ? "empty" : "empty kx-hidden");

    auto* list = byId("childList");
    list->setInnerHTML("");   // 清空旧行（不带任何运行时的值）
    for (const auto& child : g_children) {
        if (!child->open || child->dialog) continue;
        const std::string number = std::to_string(child->number);
        auto row = g_doc->createElement("div");
        row->setClassName("child");
        row->setAttribute("id", "child-" + number);
        auto name = g_doc->createElement("span");
        name->setClassName("cname");
        name->setTextContent("Tool window " + number);
        auto where = g_doc->createElement("span");
        where->setClassName("cpos");
        where->setAttribute("id", "cpos-" + number);
        const auto position = child->window->position();
        where->setTextContent(pointText(static_cast<int>(position.x), static_cast<int>(position.y)));
        auto close = g_doc->createElement("button");
        close->setClassName("kx-btn kx-btn-sm");
        close->setAttribute("id", "close-" + number);
        close->setAttribute("type", "button");
        close->setTextContent("Close");
        Child* target = child.get();
        close->addEventListener("click", [target](kui::Event&) {
            if (target->open) target->window->requestClose();
        });
        row->appendChild(name);
        row->appendChild(where);
        row->appendChild(close);
        list->appendChild(row);
    }
}

// 恢复 / 禁用父窗口 + 页面里的遮罩：对话框打开期间父窗口不接受输入。
void setParentBlocked(bool blocked) {
    kui::examples::setWindowEnabled(*g_parent, !blocked);
    byId("scrim")->setClassName(blocked ? "scrim" : "scrim kx-hidden");
    setText("docState", blocked ? "Waiting for the dialog…" : "");
}

// 子窗口的名字文字（对话框提交后所有工具窗口里的「Document」跟着变）。
void showDocName() {
    setText("docName", g_docName);
    for (const auto& child : g_children) {
        if (child->open && !child->dialog) setChildText(*child, "toolDoc", g_docName);
    }
}

void showFollow(Child& child) { setChildText(child, "toolFollow", g_follow ? "Yes" : "No"); }

std::string currentTheme() { return g_doc->documentElement()->getAttribute("data-theme") == "light" ? "light" : "dark"; }

// 与父窗口的相对位置（子窗口自己被拖动、或开出来的时候记一次）。
void rememberOffset(Child& child) {
    const auto parent = g_parent->position();
    const auto here = child.window->position();
    child.dx = static_cast<int>(here.x) - static_cast<int>(parent.x);
    child.dy = static_cast<int>(here.y) - static_cast<int>(parent.y);
}

void finishDialog(Child& child) {
    child.open = false;
    if (g_dialog == &child) g_dialog = nullptr;
    setParentBlocked(false);      // 在对话框销毁之前恢复父窗口，系统才把激活交还给它
    g_parent->focus();
}

// 开一个子窗口：工具窗口放在父窗口右边（每开一个再往下错 32px），对话框居中在父窗口上。
Child* spawn(bool dialog) {
    auto child = std::make_unique<Child>();
    child->dialog = dialog;
    if (!dialog) child->number = ++g_spawned;
    kui::WindowConfig config;
    config.title = dialog ? "KUI — Rename Document" : "KUI — Tool Window " + std::to_string(child->number);
    config.width = dialog ? 380 : 340;
    config.height = dialog ? 260 : 280;
    config.resizable = !dialog;
    child->window = kui::Window::create(config);
    child->hooks = std::make_unique<kui::examples::TestHooks>(*child->window, ++g_windowCount);
    child->doc = child->window->document();

    const auto parent = g_parent->position();
    const int parentWidth = static_cast<int>(g_parent->width());
    const int parentHeight = static_cast<int>(g_parent->height());
    if (dialog) child->window->setPosition(static_cast<int>(parent.x) + (parentWidth - 380) / 2, static_cast<int>(parent.y) + (parentHeight - 260) / 2);
    else child->window->setPosition(static_cast<int>(parent.x) + parentWidth + 24, static_cast<int>(parent.y) + 40 + 32 * openTools());
    rememberOffset(*child);

    kui::examples::loadExamplePage(*child->doc, kEntryId);
    child->doc->documentElement()->setAttribute("data-role", dialog ? "dialog" : "tool");
    child->doc->documentElement()->setAttribute("data-theme", currentTheme());
    child->hooks->start();

    Child* raw = child.get();
    g_children.push_back(std::move(child));
    if (dialog) {
        setChildText(*raw, "dlgError", "");
    } else {
        setChildText(*raw, "toolTitle", "Tool window " + std::to_string(raw->number));
        setChildText(*raw, "toolDoc", g_docName);
        showFollow(*raw);
        const auto position = raw->window->position();
        setChildText(*raw, "toolPos", pointText(static_cast<int>(position.x), static_cast<int>(position.y)));
    }
    return raw;
}

void openTool() {
    if (openTools() >= kMaxTools) return;
    Child* tool = spawn(false);
    Child* target = tool;
    tool->window->addEventListener("move", [target](kui::Event&) {
        if (!target->open) return;
        rememberOffset(*target);
        const auto position = target->window->position();
        const std::string text = pointText(static_cast<int>(position.x), static_cast<int>(position.y));
        setChildText(*target, "toolPos", text);
        if (auto* where = g_doc->getElementById(("cpos-" + std::to_string(target->number)).c_str())) where->setTextContent(text);
    });
    tool->window->addEventListener("close", [target](kui::Event&) {
        target->open = false;
        renderChildren();
        logLine("Closed tool window " + std::to_string(target->number));
    });
    tool->doc->getElementById("toolClose")->addEventListener("click", [target](kui::Event&) {
        if (target->open) target->window->requestClose();
    });
    renderChildren();
    logLine("Opened tool window " + std::to_string(tool->number));
}

// 对话框里的输入是否有效：名字去掉首尾空白后不能为空；无效时 OK 灰掉并写原因。
void validateDialog(Child& dialog) {
    const bool valid = !trim(kui::examples::controlValue(dialog.doc->getElementById("dlgInput"))).empty();
    setChildText(dialog, "dlgError", valid ? "" : "The name cannot be empty.");
    auto* ok = dialog.doc->getElementById("dlgOk");
    if (valid) ok->removeAttribute("disabled");
    else ok->setAttribute("disabled", "");
}

void openDialog() {
    if (g_dialog) {   // 已经开着一个：把焦点还给它，不开第二个
        g_dialog->window->focus();
        return;
    }
    Child* dialog = spawn(true);
    g_dialog = dialog;
    kui::examples::setControlValue(dialog->doc->getElementById("dlgInput"), g_docName);
    validateDialog(*dialog);
    setParentBlocked(true);
    Child* target = dialog;
    dialog->window->addEventListener("close", [target](kui::Event&) { finishDialog(*target); });
    dialog->doc->getElementById("dlgInput")->addEventListener("input", [target](kui::Event&) { validateDialog(*target); });
    dialog->doc->getElementById("dlgCancel")->addEventListener("click", [target](kui::Event&) {
        if (!target->open) return;
        logLine("Rename cancelled");
        target->window->requestClose();
    });
    dialog->doc->getElementById("dlgOk")->addEventListener("click", [target](kui::Event&) {
        if (!target->open) return;
        const std::string name = trim(kui::examples::controlValue(target->doc->getElementById("dlgInput")));
        if (name.empty()) return;
        g_docName = name;
        showDocName();
        logLine("Renamed the document to “" + name + "”");
        target->window->requestClose();
    });
    dialog->window->focus();
}

} // namespace

int main() {
    kui::Platform::init();

    kui::WindowConfig config;
    config.title  = "KUI — Parent Window";
    config.width  = 640;
    config.height = 480;
    auto parent = kui::Window::create(config);
    kui::examples::TestHooks hooks(*parent, 1);

    auto* doc = parent->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    doc->documentElement()->setAttribute("data-role", "parent");
    hooks.start();

    g_doc = doc;
    g_parent = parent.get();
    renderChildren();

    byId("openTool")->addEventListener("click", [](kui::Event&) { openTool(); });
    byId("renameBtn")->addEventListener("click", [](kui::Event&) { openDialog(); });
    byId("follow")->addEventListener("change", [](kui::Event&) {
        g_follow = kui::examples::controlChecked(byId("follow"));
        for (const auto& child : g_children) {
            if (!child->open || child->dialog) continue;
            if (g_follow) rememberOffset(*child);   // 重新勾上：从它现在的位置起跟着走
            showFollow(*child);
        }
    });

    // 父窗口移动：勾着 Follow 就带着工具窗口走（按各自记着的相对位置）。
    parent->addEventListener("move", [](kui::Event&) {
        if (!g_follow) return;
        const auto position = g_parent->position();
        for (const auto& child : g_children) {
            if (!child->open || child->dialog) continue;
            child->window->setPosition(static_cast<int>(position.x) + child->dx, static_cast<int>(position.y) + child->dy);
        }
    });
    // 父窗口关闭（没人否决）：先把还开着的子窗口强制关掉，子窗口不会比父窗口活得久。
    parent->addEventListener("close", [](kui::Event&) {
        for (const auto& child : g_children) {
            if (!child->open) continue;
            child->open = false;
            child->window->close();
        }
        g_dialog = nullptr;
    });

    // 主题广播：父窗口切换主题，所有还开着的子窗口跟着换。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        const std::string next = dark ? "light" : "dark";
        root->setAttribute("data-theme", next);
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
        for (const auto& child : g_children) {
            if (child->open) child->doc->documentElement()->setAttribute("data-theme", next);
        }
    });

    return kui::Platform::run();
}
