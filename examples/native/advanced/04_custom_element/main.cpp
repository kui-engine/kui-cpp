// 自定义元素：页面加载前宿主 define 了 kui-card 与 kui-badge（kui-badge 的 observedAttributes 只有 type），页面里直接写这两个标签。
// 三个生命周期回调（connectedCallback / disconnectedCallback / attributeChangedCallback）只往宿主的计数与日志里记账——不在回调里改 DOM，
// 每次操作之后宿主再把计数、注册表状态（isDefined）和日志读回页面。页面加载时解析到的 3 张卡片与 3 个徽章各 connected 一次（6），
// 三个徽章的 type 属性各触发一次 attributeChanged（3）；加载之后的事件才进「Events since load」日志。
// 四个按钮：Add service（createElement + innerHTML + appendChild：卡片与里面的徽章各 connected 一次）、Remove last（removeChild：
// 各 disconnected 一次）、Cycle first status（第一个徽章的 type 在 success / warning / error 之间轮换：attributeChanged，
// 颜色靠 kui-badge[type="..."] 属性选择器跟着变）、Set data-note（改一个没被观察的属性：不触发 attributeChanged）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/component/custom_element.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/advanced/04_custom_element";
constexpr std::size_t kLogLines = 6;

struct State {
    kui::Document* doc = nullptr;
    bool loaded = false;           // 页面加载完之前的事件只计数、不进日志
    int connected = 0, disconnected = 0, attributes = 0;
    int seq = 1;                   // 日志行的序号（#1 page loaded）
    std::vector<std::string> log;
    int nextService = 4;           // 下一张新卡片的编号
    int noteSeq = 0;               // data-note 的序号
};

State g;

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// 回调里只记账：日志最新的在最上面，只留最近 kLogLines 行。
void record(const std::string& line) {
    if (!g.loaded) return;
    g.log.insert(g.log.begin(), "#" + std::to_string(++g.seq) + " " + line);
    if (g.log.size() > kLogLines) g.log.pop_back();
}

// 操作之后把计数、注册表状态与日志读回页面。
void render() {
    setText("connected", std::to_string(g.connected));
    setText("disconnected", std::to_string(g.disconnected));
    setText("attributes", std::to_string(g.attributes));
    std::string registry;
    for (const char* tag : {"kui-card", "kui-badge", "kui-pill"}) {
        registry += std::string(registry.empty() ? "" : "\n") + tag + ": " +
                    (g.doc->customElements()->isDefined(tag) ? "defined" : "not defined");
    }
    setText("registry", registry);
    std::string joined;
    for (std::size_t i = 0; i < g.log.size(); ++i) joined += (i ? "\n" : "") + g.log[i];
    setText("log", joined);
}

// 注册一个自定义标签：工厂造元素，三个回调记账；observed 为空表示观察全部属性。
void defineTag(const char* tag, std::vector<kui::String> observed) {
    const std::string name = tag;
    kui::CustomElementDefinition def;
    def.tagName = tag;
    def.factory = [name](kui::Document* owner) { return kui::Element::create(owner, name); };
    def.connectedCallback = [name](kui::Element*) {
        ++g.connected;
        record("+ " + name);
    };
    def.disconnectedCallback = [name](kui::Element*) {
        ++g.disconnected;
        record("- " + name);
    };
    def.attributeChangedCallback = [name](kui::Element*, const kui::String& attribute, const kui::String&,
                                          const kui::String& value) {
        ++g.attributes;
        record("~ " + name + " " + std::string(attribute) + "=" + std::string(value));
    };
    def.observedAttributes = std::move(observed);
    g.doc->customElements()->define(tag, std::move(def));
}

kui::Element* services() { return g.doc->getElementById("services"); }

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Custom Element",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    g.doc = doc;
    defineTag("kui-card", {});
    defineTag("kui-badge", {"type"});

    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.loaded = true;
    g.log.push_back("#1 page loaded");
    render();

    doc->getElementById("addBtn")->addEventListener("click", [](kui::Event&) {
        auto card = g.doc->createElement("kui-card");
        card->setInnerHTML("<h3>Service #" + std::to_string(g.nextService++) +
                           "</h3><p>Just registered <kui-badge type=\"success\">Online</kui-badge></p>");
        services()->appendChild(card);
        services()->setScrollTop(services()->scrollHeight());
        render();
    });

    doc->getElementById("removeBtn")->addEventListener("click", [](kui::Event&) {
        if (auto* last = services()->lastElementChild()) services()->removeChild(last);
        render();
    });

    // 第一个徽章的 type 在 success / warning / error 之间轮换。
    doc->getElementById("statusBtn")->addEventListener("click", [](kui::Event&) {
        if (auto* badge = services()->querySelector("kui-badge")) {
            const std::string type = badge->getAttribute("type");
            badge->setAttribute("type", type == "success" ? "warning" : type == "warning" ? "error" : "success");
        }
        render();
    });

    // data-note 没在 observedAttributes 里：改它不会触发 attributeChanged。
    doc->getElementById("noteBtn")->addEventListener("click", [](kui::Event&) {
        if (auto* badge = services()->querySelector("kui-badge")) {
            badge->setAttribute("data-note", "note-" + std::to_string(++g.noteSeq));
        }
        render();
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
