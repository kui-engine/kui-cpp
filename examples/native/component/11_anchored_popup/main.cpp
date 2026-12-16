// 锚定浮层定位：演示 Element::positionRelativeTo(锚点, placement, PositioningOptions) 这一个一次性的方法。浮层 #popup 是普通的 position: fixed 元素，初始 display: none；
// 点舞台里的锚点按钮（五个：四角加中间）时宿主先把浮层显示出来（display: none 时它没有排版盒，定位是空操作），再调 positionRelativeTo——引擎按 placement（"<边>" 或
// "<边>-<对齐>"，边 top / bottom / left / right，对齐 start / center / end，省略对齐就是 center）把 left / top 写进它的内联样式，放不下就翻到对面一侧（flip），再夹进视口（clamp，
// 离视口边缘至少 margin 像素），锚点与浮层之间留 offset 像素。右边可以换边与对齐、开关翻转与夹紧、拖 offset 与 margin 两个滑块；浮层打开着时每次改动都立刻重新定位。
// Result 读回的不是宿主自己算的而是引擎定位之后的真实几何：浮层与锚点的包围盒比出浮层「落在锚点的哪一侧」（top / bottom / left / right，都挨不上是 overlap）、
// 是否被翻转（落点与请求的边不同）、左上角坐标。再点同一个锚点、按 Esc、点舞台空白处都关闭；点锚点 / 浮层 / 右边控件区（带 keep 类）不关。
// 锚点按钮带 aria-haspopup / aria-expanded（打开的那个是 true）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/component/11_anchored_popup";
const char* const kAnchors[] = {"aTL", "aTR", "aC", "aBL", "aBR"};

struct State {
    kui::Document* doc = nullptr;
    std::string anchor;                 // 当前打开的锚点按钮 id，空 = 关着
    std::string side = "bottom";
    std::string align = "start";
    bool flip = true;
    bool clamp = true;
    int offset = 6;
    int margin = 8;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// 省略对齐就是 center（引擎的默认），所以 Center 对齐写成只有边。
std::string placement() { return g.align == "center" ? g.side : g.side + "-" + g.align; }

void showResult(kui::Element* anchor, kui::Element* popup) {
    const kui::Rect a = anchor->boundingClientRect();
    const kui::Rect p = popup->boundingClientRect();
    const float eps = 1.0f;
    const char* landed = "overlap";
    if (p.y + p.height <= a.y + eps) landed = "top";
    else if (p.y >= a.y + a.height - eps) landed = "bottom";
    else if (p.x + p.width <= a.x + eps) landed = "left";
    else if (p.x >= a.x + a.width - eps) landed = "right";
    const bool flipped = std::string(landed) != g.side && std::string(landed) != "overlap";
    setText("resAnchor", std::string(anchor->getAttribute("data-name")));
    setText("resPlace", placement());
    setText("resSide", std::string(landed) + (flipped ? " (flipped)" : ""));
    setText("resPos", std::to_string(std::lround(p.x)) + ", " + std::to_string(std::lround(p.y)));
}

// 打开 / 重新定位：先显示（display: none 时 positionRelativeTo 是空操作），再定位，再读回。
void reposition() {
    if (g.anchor.empty()) return;
    auto* anchor = byId(g.anchor.c_str());
    auto* popup = byId("popup");
    popup->style()->setProperty("display", "block");
    kui::Element::PositioningOptions options;
    options.flip = g.flip;
    options.clampToViewport = g.clamp;
    options.offset = static_cast<float>(g.offset);
    options.viewportMargin = static_cast<float>(g.margin);
    popup->positionRelativeTo(anchor, placement(), options);
    setText("ppPlace", placement());
    showResult(anchor, popup);
}

void closePopup() {
    g.anchor.clear();
    byId("popup")->style()->setProperty("display", "none");
    for (const char* id : kAnchors) byId(id)->setAttribute("aria-expanded", "false");
    for (const char* id : {"resAnchor", "resPlace", "resSide", "resPos"}) setText(id, "-");
}

void openAt(const std::string& id) {
    if (g.anchor == id) {   // 再点同一个锚点：关闭
        closePopup();
        return;
    }
    for (const char* other : kAnchors) byId(other)->setAttribute("aria-expanded", id == other ? "true" : "false");
    g.anchor = id;
    reposition();
}

void refreshControls() {
    for (const char* side : {"top", "bottom", "left", "right"}) {
        std::string id = std::string("side") + static_cast<char>(side[0] - 'a' + 'A') + (side + 1);
        byId(id.c_str())->setAttribute("aria-pressed", g.side == side ? "true" : "false");
    }
    for (const char* align : {"start", "center", "end"}) {
        std::string id = std::string("align") + static_cast<char>(align[0] - 'a' + 'A') + (align + 1);
        byId(id.c_str())->setAttribute("aria-pressed", g.align == align ? "true" : "false");
    }
}

int sliderValue(const char* id) {
    const std::string text = kui::examples::controlValue(byId(id));
    return text.empty() ? 0 : std::stoi(text);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Anchored Popup",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;

    for (const char* id : kAnchors) {
        const std::string anchorId = id;
        byId(id)->addEventListener("click", [anchorId](kui::Event&) { openAt(anchorId); });
    }

    for (const char* side : {"top", "bottom", "left", "right"}) {
        std::string id = std::string("side") + static_cast<char>(side[0] - 'a' + 'A') + (side + 1);
        const std::string value = side;
        byId(id.c_str())->addEventListener("click", [value](kui::Event&) {
            g.side = value;
            refreshControls();
            reposition();
        });
    }
    for (const char* align : {"start", "center", "end"}) {
        std::string id = std::string("align") + static_cast<char>(align[0] - 'a' + 'A') + (align + 1);
        const std::string value = align;
        byId(id.c_str())->addEventListener("click", [value](kui::Event&) {
            g.align = value;
            refreshControls();
            reposition();
        });
    }
    byId("flip")->addEventListener("change", [](kui::Event&) {
        g.flip = kui::examples::controlChecked(byId("flip"));
        reposition();
    });
    byId("clamp")->addEventListener("change", [](kui::Event&) {
        g.clamp = kui::examples::controlChecked(byId("clamp"));
        reposition();
    });
    byId("offset")->addEventListener("input", [](kui::Event&) {
        g.offset = sliderValue("offset");
        setText("offsetVal", std::to_string(g.offset));
        reposition();
    });
    byId("margin")->addEventListener("input", [](kui::Event&) {
        g.margin = sliderValue("margin");
        setText("marginVal", std::to_string(g.margin));
        reposition();
    });

    // 点锚点 / 浮层 / 右边控件区（都带 keep 类）以外的地方，或按 Esc：关闭。
    doc->documentElement()->addEventListener("click", [](kui::Event& e) {
        if (g.anchor.empty()) return;
        auto* target = kui::examples::eventTarget(e);
        if (target && target->closest(".keep")) return;
        closePopup();
    });
    doc->documentElement()->addEventListener("keydown", [](kui::Event& e) {
        if (!g.anchor.empty() && static_cast<kui::KeyboardEvent&>(e).key() == "Escape") closePopup();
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
