// z-index 与层叠上下文：A、B 在外层 #wrap 里，C 在 #wrap 外面、文档顺序在后，三个定位的方块互相压着。三个下拉写各自的 z-index（auto / -1 / 0 / 1 / 2 / 3），
// 第四个下拉让 #wrap 形成层叠上下文（z-index: 0 或 opacity: 0.99）：A、B 的 z-index 就只在 #wrap 里面比，作为整体和 C 比。
// 宿主读引擎的命中测试（命中顺序就是绘制顺序）：A 与 B 重叠处、B 与 C 重叠处、三者重叠处，最上面的是哪一个；画面上谁压谁由用例的像素断言对 Chrome。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/styling/06_z_index";

struct State {
    kui::Document* doc = nullptr;
    std::string za = "auto";
    std::string zb = "auto";
    std::string zc = "auto";
    std::string ctx = "none";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 把 z-index 写成内联样式（auto 也是直接写 `z-index: auto`，会压回前面写过的数字）。
void setZ(kui::Element* element, const std::string& value) {
    element->style()->setProperty("z-index", value);
}

// 舞台里某个点（相对舞台左上角）最上面的元素：A / B / C 用字母，其它元素用 id。
std::string topAt(float x, float y) {
    const kui::Rect arena = byId("arena")->boundingClientRect();
    kui::Element* hit = g.doc->elementFromPoint(arena.x + x, arena.y + y);
    if (!hit) return "none";
    const std::string id = hit->getAttribute("id");
    if (id == "sA") return "A";
    if (id == "sB") return "B";
    if (id == "sC") return "C";
    return id.empty() ? std::string("none") : id;
}

// 读引擎的命中测试：三个重叠区里最上面的是谁（点的位置避开方块里的字母）。
void refresh() {
    setText("rAB", topAt(120.0f, 75.0f));
    setText("rBC", topAt(200.0f, 125.0f));
    setText("rABC", topAt(166.0f, 108.0f));
}

// 把状态写成内联样式，再读回来。
void update() {
    setZ(byId("sA"), g.za);
    setZ(byId("sB"), g.zb);
    setZ(byId("sC"), g.zc);
    auto* wrap = byId("wrap");
    setZ(wrap, g.ctx == "z0" ? "0" : "auto");
    wrap->style()->setProperty("opacity", g.ctx == "op" ? "0.99" : "1");
    refresh();
}

void bindSelect(const char* id, std::string State::*member) {
    byId(id)->addEventListener("change", [id, member](kui::Event&) {
        g.*member = kui::examples::controlValue(byId(id));
        update();
    });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — z-index",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    bindSelect("za", &State::za);
    bindSelect("zb", &State::zb);
    bindSelect("zc", &State::zc);
    bindSelect("ctx", &State::ctx);

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
