// 图片：页面里的 #frame 是定尺寸的框，里面三张图（两张 SVG：横 300×200、竖 200×300；一张 96×64 的位图 PNG）同一时刻只显示一张，右边的控件改 object-fit（fill / contain / cover /
// none / scale-down）、object-position（center / left top / right bottom）、框的尺寸（wide / tall / square）和 border-radius: 50%（圆框）。每张图都是四个象限四种颜色加中间的白圆（白块），
// 所以缩放 / 裁剪 / 留白成什么样，看哪个角是什么颜色。「natural size」是页面里三张不可见、不设尺寸的同款图（#probe…）排版后的大小——图片解码完成后才有，宿主在它们的 load 事件里
// 也重读一遍——「frame size」是 #frame 的包围盒，都是读出来的，不是写死的数字。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/06_images";

struct State {
    kui::Document* doc = nullptr;
    std::string source = "landscape";
    std::string fit = "fill";
    std::string position = "50% 50%";
    std::string shape = "wide";
    bool round = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

void setStyle(const char* id, const char* property, const std::string& value) {
    if (auto* element = byId(id)) element->style()->setProperty(property, value);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string sizeText(float w, float h) { return std::to_string(rounded(w)) + " \xC3\x97 " + std::to_string(rounded(h)); }

const char* fitNote(const std::string& fit) {
    if (fit == "contain") return "scaled to fit inside the frame, aspect ratio kept (empty bars)";
    if (fit == "cover") return "scaled to cover the frame, aspect ratio kept (edges cropped)";
    if (fit == "none") return "shown at its natural size, cropped by the frame";
    if (fit == "scale-down") return "the smaller of none and contain";
    return "stretched to fill the frame, aspect ratio ignored";
}

// 当前显示的图：它的 <img>（#pic…）与它的不可见同款（#probe…）。
const char* pictureId() { return g.source == "portrait" ? "picP" : g.source == "bitmap" ? "picB" : "picL"; }
const char* probeId() { return g.source == "portrait" ? "probeP" : g.source == "bitmap" ? "probeB" : "probeL"; }

// 引擎排好版之后的读数：当前图的自然大小（不可见同款图的大小）与框的大小。
void measure() {
    const kui::Rect natural = byId(probeId())->boundingClientRect();
    const kui::Rect frame = byId("frame")->boundingClientRect();
    setText("naturalSize", natural.width > 0 ? sizeText(natural.width, natural.height) : std::string("-"));
    setText("frameSize", sizeText(frame.width, frame.height));
}

// 把当前状态写成框与图的内联样式。
void applyAll() {
    const char* const pictures[3] = {"picL", "picP", "picB"};
    for (const char* id : pictures) {
        byId(id)->setClassName(std::string(id) == pictureId() ? "on" : "");
        setStyle(id, "object-fit", g.fit);
        setStyle(id, "object-position", g.position);
    }
    const bool wide = g.shape == "wide", tall = g.shape == "tall";
    setStyle("frame", "width", wide ? "220px" : tall ? "140px" : "180px");
    setStyle("frame", "height", wide ? "140px" : tall ? "220px" : "180px");
    setStyle("frame", "border-radius", g.round ? "50%" : "0px");
    setText("fitTag", "object-fit: " + g.fit);
    setText("fitNote", fitNote(g.fit));
    measure();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Images",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    measure();

    // 图片解码完成之后自然大小才有：三张不可见的同款图各自的 load 事件里再读一遍。
    for (const char* id : {"probeL", "probeP", "probeB"}) {
        doc->getElementById(id)->addEventListener("load", [](kui::Event&) { measure(); });
    }

    const struct { const char* id; std::string State::*field; } selects[] = {
        {"source", &State::source}, {"fit", &State::fit}, {"position", &State::position}, {"shape", &State::shape},
    };
    for (const auto& select : selects) {
        doc->getElementById(select.id)->addEventListener("change", [select](kui::Event&) {
            g.*(select.field) = kui::examples::controlValue(byId(select.id));
            applyAll();
        });
    }
    doc->getElementById("round")->addEventListener("change", [](kui::Event&) {
        g.round = kui::examples::controlChecked(byId("round"));
        applyAll();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 与页面里的 --im-bg 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
