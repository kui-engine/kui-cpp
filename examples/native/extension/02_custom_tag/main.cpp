// 自定义标签：扩展 kui_ext_hello 向文档注册了 <kui-hello>。宿主先 initExtensions 再加载页面（页面里已经写了两个 <kui-hello>：舞台里的 #h1 与登记区的 #owner）。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   创建    四个按钮各用一种方式造一个实例并放进 #stage（id 依次是 h2、h3…，data-via 记下是怎么造的）：
//            createElement + appendChild、insertAdjacentHTML("beforeend", 标记)（名字做 HTML 转义）、对舞台里最后一个 <kui-hello> cloneNode(true)（换新 id 再挂上）、
//            未注册的 <kui-unknown>（普通未知元素：虚线框里一句话，扩展看不见它）。name / color 取 #name 与 #color 的实时值。
//   移除    点舞台里的实例就把它摘掉（扩展收到 disconnected）；Clear all 清空舞台；Size 选 small / medium / large 把舞台的 class 换成 s-sm / s-md / s-lg，
//            实例的宽高随之是 120 x 28 / 180 x 36 / 240 x 48（扩展往内容盒里画；medium 没有任何 CSS 规则，是扩展自己报告的固有尺寸 onIntrinsicSize，small / large 是页面的 CSS）。
//   Registry 文档里 <kui-hello> 的个数（querySelectorAll）与扩展自己数的在场个数（getStats 的第 3 个结果，经 #owner 调）并排显示，应当永远相等；
//            Unregistered = 舞台里的 <kui-unknown> 个数；Created by host = 宿主造出的实例数（不含页面里写的两个与未注册的）。
//            下面的列表一行一个舞台里的元素：<id> · <怎么造的> · <name> · <color> · <宽> x <高>（未注册的写 <id> · unregistered · no extension）。
//   刷新    每次操作之后与每 250 ms 重画一次计数与列表（布局之后才读得到尺寸）。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"
#include "../_find_extensions_dir.h"

namespace {

constexpr const char* kEntryId = "native/extension/02_custom_tag";
constexpr const char* kTag = "kui-hello";

struct State {
    kui::Document* doc = nullptr;
    kui::ExtensionManager* manager = nullptr;
    int seq = 1;       // 已经用过的 id 序号（页面里的 #h1 是 1）
    int created = 0;   // 宿主造出的 <kui-hello> 实例数
    std::string lastList;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

std::string escapeAttr(const std::string& text) {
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

std::string nextId() { return "h" + std::to_string(++g.seq); }

// querySelectorAll 的返回值在原生 API 里是 RefPtr<NodeList>（元素是 Node*），在 Wrapper 里是 vector<RefPtr<Element>>：这里统一成元素指针（只在元素还在文档里时有效）。
std::vector<kui::Element*> matches(const kui::Element* scope, const std::string& selector) {
    std::vector<kui::Element*> out;
    auto list = scope->querySelectorAll(selector);
#ifdef KUI_CPP_WRAPPER
    for (const auto& element : list) out.push_back(element.get());
#else
    for (const auto& node : *list) {
        if (node->isElement()) out.push_back(static_cast<kui::Element*>(node.get()));
    }
#endif
    return out;
}

// 舞台里按文档顺序排的全部元素：<kui-hello> 与未注册的 .plain。
std::vector<kui::Element*> stageItems() { return matches(byId("stage"), "kui-hello, .plain"); }

void refresh() {
    const auto inDom = matches(g.doc->documentElement(), kTag).size();
    long long live = -1;
    if (auto* owner = byId("owner")) {
        const auto stats = g.manager->invoke(owner, "getStats");
        if (stats && stats.values.size() > 2) live = static_cast<long long>(stats.values[2].intValue);
    }
    size_t unregistered = 0;
    std::string list;
    for (auto* item : stageItems()) {
        if (!list.empty()) list += "\n";
        if (item->getAttribute("class") != "plain") {   // 未注册的元素带 class plain；其余都是 <kui-hello>
            list += item->id() + " · " + item->getAttribute("data-via") + " · " + item->getAttribute("name") + " · " + item->getAttribute("color") +
                    " · " + std::to_string(std::lround(item->offsetWidth())) + " x " + std::to_string(std::lround(item->offsetHeight()));
        } else {
            ++unregistered;
            list += item->id() + " · unregistered · no extension";
        }
    }
    setText("inDom", std::to_string(inDom));
    setText("seen", std::to_string(live));
    setText("unregistered", std::to_string(unregistered));
    setText("created", std::to_string(g.created));
    if (list != g.lastList) {
        g.lastList = list;
        setText("list", list);
    }
}

void addViaDom() {
    auto element = g.doc->createElement(kTag);
    element->setAttribute("id", nextId());
    element->setAttribute("name", kui::examples::controlValue(byId("name")));
    element->setAttribute("color", kui::examples::controlValue(byId("color")));
    element->setAttribute("data-via", "createElement");
    byId("stage")->appendChild(element);
    ++g.created;
}

void addViaMarkup() {
    byId("stage")->insertAdjacentHTML("beforeend",
                                      "<kui-hello id=\"" + nextId() + "\" name=\"" + escapeAttr(kui::examples::controlValue(byId("name"))) + "\" color=\"" +
                                          escapeAttr(kui::examples::controlValue(byId("color"))) + "\" data-via=\"insertAdjacentHTML\"></kui-hello>");
    ++g.created;
}

void addViaClone() {
    const auto hellos = matches(byId("stage"), kTag);
    if (hellos.empty()) return;   // 没有可复制的
    auto copy = hellos.back()->cloneNode(true);   // 原生返回 RefPtr<Node>，Wrapper 返回 RefPtr<Element>
    auto* element = dynamic_cast<kui::Element*>(copy.get());
    if (!element) return;
    element->setAttribute("id", nextId());   // 复制来的 id 与原件重名，先换掉再挂上
    element->setAttribute("data-via", "cloneNode");
    byId("stage")->appendChild(copy);
    ++g.created;
}

void addUnregistered() {
    auto element = g.doc->createElement("kui-unknown");
    element->setAttribute("id", nextId());
    element->setAttribute("class", "plain");
    element->setTextContent("<kui-unknown> is not registered");
    byId("stage")->appendChild(element);
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Custom Tag",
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

    byId("addDom")->addEventListener("click", [](kui::Event&) { addViaDom(); refresh(); });
    byId("addMarkup")->addEventListener("click", [](kui::Event&) { addViaMarkup(); refresh(); });
    byId("addClone")->addEventListener("click", [](kui::Event&) { addViaClone(); refresh(); });
    byId("addUnknown")->addEventListener("click", [](kui::Event&) { addUnregistered(); refresh(); });
    byId("clear")->addEventListener("click", [](kui::Event&) {
        byId("stage")->setInnerHTML("");
        refresh();
    });
    byId("size")->addEventListener("change", [](kui::Event&) {
        byId("stage")->setClassName("s-" + kui::examples::controlValue(byId("size")));
        refresh();
    });
    // 点舞台里的元素把它摘掉（事件委托：目标可能是实例本身，也可能是未注册元素里的文字）。
    byId("stage")->addEventListener("click", [](kui::Event& event) {
        auto* target = kui::examples::eventTarget(event);
        auto* item = target ? target->closest("kui-hello, .plain") : nullptr;
        if (!item) return;
        byId("stage")->removeChild(item);
        refresh();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    refresh();
    kui::Platform::setInterval([]() { refresh(); }, 250);
    return kui::Platform::run();
}
