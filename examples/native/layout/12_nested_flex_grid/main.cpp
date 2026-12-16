// flex 与 grid 互相嵌套——一个应用外壳：#app 是 grid（侧栏 + 1fr 的主区、32px 的页头 + 1fr），页头 #hdr 跨两列、里面是 flex 行（头像 #av 靠 margin-left: auto 推到右边），
// 侧栏 #sb 是 flex 列，主区 #mn 里是 repeat(auto-fill, minmax(最小宽, 1fr)) 的卡片网格 #cg，每张卡片 #c1～#c6 自己又是 flex 列（数值 / 标签 / 进度条，填充是轨道宽的百分比）。
// 下拉与滑块改侧栏宽度、卡片最小宽度、卡片间距和卡片个数，宿主把它们写成内联样式（只写长写），再读引擎排好版之后的真实结果：侧栏宽、主区宽 × 高、卡片排成几列几行、
// 一张卡片的宽 × 高、头像离页头右边的距离、第一根进度条的填充宽 / 轨道宽。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/layout/12_nested_flex_grid";

constexpr int kCards = 6;
const char* const kCardIds[kCards] = {"c1", "c2", "c3", "c4", "c5", "c6"};

struct State {
    kui::Document* doc = nullptr;
    std::string sb = "160px";
    int minw = 100;
    int gap = 8;
    int n = 6;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string num(int value) { return std::to_string(value); }

std::string px(int value) { return std::to_string(value) + "px"; }

// "<宽> × <高> px"，× 是 U+00D7。
std::string size(float width, float height) { return num(rounded(width)) + " \xC3\x97 " + num(rounded(height)) + " px"; }

// 读引擎排好版之后的真实结果。
void refresh() {
    setText("rSb", num(rounded(byId("sb")->boundingClientRect().width)) + " px");
    const kui::Rect main = byId("mn")->boundingClientRect();
    setText("rMain", size(main.width, main.height));

    // 卡片排成几列几行：第一张卡片同一行的个数是列数，往下每出现更低的一行就加一行。
    const kui::Rect first = byId("c1")->boundingClientRect();
    int columns = 0;
    int rows = 0;
    float lastY = first.y - 1.0f;
    for (int i = 0; i < g.n; ++i) {
        const kui::Rect card = byId(kCardIds[i])->boundingClientRect();
        if (std::fabs(card.y - first.y) < 0.5f) ++columns;
        if (card.y > lastY + 0.5f) {
            ++rows;
            lastY = card.y;
        }
    }
    setText("rGrid", num(columns) + " \xC3\x97 " + num(rows));
    setText("rCard", size(first.width, first.height));

    const kui::Rect header = byId("hdr")->boundingClientRect();
    const kui::Rect avatar = byId("av")->boundingClientRect();
    setText("rAvatar", num(rounded((header.x + header.width) - (avatar.x + avatar.width))) + " px");

    const kui::Rect track = byId("t1")->boundingClientRect();
    const kui::Rect fill = byId("f1")->boundingClientRect();
    setText("rBar", num(rounded(fill.width)) + " of " + num(rounded(track.width)) + " px");
}

// 把状态写成内联样式（只写长写），再读回来。
void update() {
    byId("app")->style()->setProperty("grid-template-columns", g.sb + " 1fr");
    auto* grid = byId("cg")->style();
    grid->setProperty("grid-template-columns", "repeat(auto-fill, minmax(" + px(g.minw) + ", 1fr))");
    grid->setProperty("column-gap", px(g.gap));
    grid->setProperty("row-gap", px(g.gap));
    for (int i = 0; i < kCards; ++i) byId(kCardIds[i])->style()->setProperty("display", i < g.n ? "flex" : "none");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Nested Flex+Grid",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("sbw")->addEventListener("change", [](kui::Event&) {
        g.sb = kui::examples::controlValue(byId("sbw"));
        update();
    });
    byId("minw")->addEventListener("input", [](kui::Event&) {
        g.minw = std::atoi(kui::examples::controlValue(byId("minw")).c_str());
        setText("minwValue", px(g.minw));
        update();
    });
    byId("gap")->addEventListener("input", [](kui::Event&) {
        g.gap = std::atoi(kui::examples::controlValue(byId("gap")).c_str());
        setText("gapValue", px(g.gap));
        update();
    });
    byId("n")->addEventListener("input", [](kui::Event&) {
        g.n = std::atoi(kui::examples::controlValue(byId("n")).c_str());
        setText("nValue", num(g.n));
        update();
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
