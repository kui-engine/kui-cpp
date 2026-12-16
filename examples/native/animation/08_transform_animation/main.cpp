// transform 组合动画：一个 @keyframes 同时平移（translateX）、旋转（rotate）、缩放（scale）。三个复选框选哪些变换参与，
// 宿主据此给舞台设 data-combo（r / s / t / rs / rt / st / rst，对应页面里的七套关键帧）；左边的 Live 方块一直来回播，
// 右边的 Frame 方块出生就是暂停的，Frame 滑块改它的负 animation-delay，把它停在指定进度（运行中的同名动画会同步 delay），
// 下面三行读数是这一帧各个变换的值。每次操作记一行日志。页面是同目录的 page.html（各语言共用），页面外壳用
// examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/animation/08_transform_animation";
constexpr int kPassMs = 2400;           // 一趟的时长（page.html 里 animation-duration）
constexpr std::size_t kLogLines = 6;

struct State {
    kui::Document* doc = nullptr;
    bool rotate = true;
    bool scale = true;
    bool translate = true;
    int frame = 25;                     // Frame 方块停在一趟的百分之几
    int seq = 1;                        // 日志行的序号（#1 start）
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

// 勾选的变换 -> 页面里 data-combo 的值（r / s / t 的组合，一个都没勾是 none）与标签文字。
void applyCombo() {
    std::string combo;
    std::string label;
    auto add = [&](bool on, const char* letter, const char* name) {
        if (!on) return;
        combo += letter;
        label += (label.empty() ? "" : " + ") + std::string(name);
    };
    add(g.rotate, "r", "rotate");
    add(g.scale, "s", "scale");
    add(g.translate, "t", "translate");
    if (combo.empty()) {
        combo = "none";
        label = "none";
    }
    if (auto* lab = g.doc->getElementById("lab")) lab->setAttribute("data-combo", combo);
    setText("combo", label);
}

// Frame 方块的进度：负的 animation-delay 让这个暂停的动画停在一趟的 frame%；读数是这一帧各个变换的值
// （translateX -40 → 40 px，rotate 0 → 360 deg，scale 0.8 → 1.2，线性插值，没勾选的写 off）。
void applyFrame() {
    if (auto* box = g.doc->getElementById("frameBox")) {
        box->style()->setProperty("animation-delay", "-" + std::to_string(g.frame * kPassMs / 100) + "ms");
    }
    setText("frameValue", std::to_string(g.frame) + "%");
    setText("frameLabel", "Frame at " + std::to_string(g.frame) + "%");
    setText("rowTranslate", g.translate ? std::to_string(-40 + g.frame * 4 / 5) + " px" : std::string("off"));
    setText("rowRotate", g.rotate ? std::to_string(g.frame * 18 / 5) + " deg" : std::string("off"));
    const int hundredths = 80 + g.frame * 2 / 5;
    setText("rowScale", g.scale ? std::to_string(hundredths / 100) + "." + (hundredths % 100 < 10 ? "0" : "") +
                                      std::to_string(hundredths % 100)
                                : std::string("off"));
}

// 复选框：读它现在的选中状态，改页面的组合并记一行日志。
void onToggle(const char* id, const char* name, bool State::*flag) {
    g.*flag = kui::examples::controlChecked(g.doc->getElementById(id));
    applyCombo();
    applyFrame();
    pushLog(std::string(name) + ": " + (g.*flag ? "on" : "off"));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Transform Animation",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.log.push_back("#1 start");

    doc->getElementById("chkRotate")->addEventListener("change", [](kui::Event&) {
        onToggle("chkRotate", "rotate", &State::rotate);
    });
    doc->getElementById("chkScale")->addEventListener("change", [](kui::Event&) {
        onToggle("chkScale", "scale", &State::scale);
    });
    doc->getElementById("chkTranslate")->addEventListener("change", [](kui::Event&) {
        onToggle("chkTranslate", "translate", &State::translate);
    });

    doc->getElementById("frame")->addEventListener("input", [](kui::Event&) {
        g.frame = std::atoi(kui::examples::controlValue(g.doc->getElementById("frame")).c_str());
        applyFrame();
        pushLog("frame: " + std::to_string(g.frame) + "%");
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
