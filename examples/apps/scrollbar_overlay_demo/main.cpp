// Scrollbar Overlay Demo：滚动条占不占版面，以及程序里怎么滚动。
// 左边五个盒子：-kui-scrollbar-overlay: overlay（8px 滚动条浮在内容上，内容保持全宽）、auto（预留 8px，内容变窄，普通元素的默认）、
// 运行时切换（宿主用 style.setProperty 在两者之间切）、flex 列的 overflow:auto（同样预留）、scrollbar-gutter: stable（内容不溢出也预留）。
// 每个盒子下面的读数是宿主读回的 clientWidth / offsetWidth，滚动条占掉的宽度 = offsetWidth - clientWidth - 左右边框（clientLeft * 2）；
// 切换后读回的宽度变了，标签按读数写「浮在内容上」或「预留 N px」。
// 右边的滚动区：Top / Bottom / 滚到第 N 行用 scrollTo（scroll-behavior: smooth 打开时动画滚过去，复选框切掉后立即到位），
// Fling 用 startMomentumScroll 按滑块给的速度做惯性滚动；读数（scrollTop、最大滚动量、首个可见行）在每次 scroll 事件里刷新。
#include <kui/kui.h>

#include <functional>
#include <string>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/scrollbar_overlay_demo";
constexpr int kRowHeight = 26;
constexpr int kRowCount = 30;

kui::Document* g_doc = nullptr;
bool g_overlay = true;
// 甩动期间的读数定时器（见 startFlingWatch）。
kui::u32 g_flingTimer = 0;
int g_flingLastTop = -1;
int g_flingIdleTicks = 0;
int g_flingTicks = 0;
std::string g_flingLabel;

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int roundPx(float value) { return static_cast<int>(value < 0 ? value - 0.5f : value + 0.5f); }

// 滚动条占掉的宽度（整数 px）。
int barWidth(kui::Element* box) {
    return roundPx(box->offsetWidth() - box->clientWidth() - 2.0f * box->clientLeft());
}

void readBox(const char* boxId, const char* readId) {
    auto* box = byId(boxId);
    if (!box) return;
    setText(readId, "clientWidth " + std::to_string(roundPx(box->clientWidth())) + "\nscrollbar " +
                        std::to_string(barWidth(box)) + " px");
}

void refreshBoxes() {
    readBox("boxOverlay", "readOverlay");
    readBox("boxAuto", "readAuto");
    readBox("boxToggle", "readToggle");
    readBox("boxFlex", "readFlex");
    readBox("boxGutter", "readGutter");
    // 运行时切换的那个盒子：标签按读回的宽度写，不按开关状态写。
    if (auto* box = byId("boxToggle")) {
        const int bar = barWidth(box);
        auto* tag = byId("toggleState");
        if (bar == 0) {
            setText("toggleState", "Scrollbar overlays content");
            if (tag) tag->setAttribute("class", "kx-tag kx-tag-accent");
        } else {
            setText("toggleState", "Scrollbar reserves " + std::to_string(bar) + " px");
            if (tag) tag->setAttribute("class", "kx-tag kx-tag-warning");
        }
    }
}

void refreshZone() {
    auto* zone = byId("zone");
    if (!zone) return;
    const int top = roundPx(zone->scrollTop());
    const int max = roundPx(zone->scrollHeight() - zone->clientHeight());
    setText("readZone", "top " + std::to_string(top) + " of " + std::to_string(max) + " · row " + std::to_string(top / kRowHeight + 1));
}

// 甩动期间每 16ms 刷新一次读数与「第几拍」，scrollTop 连续 15 拍（约 0.25 秒）不变就停，消息改成 stopped。
// 绕法：引擎的动量滚动本身不会让窗口持续出帧（只在别的东西唤醒窗口时才走一步，见工作日志），所以每一拍都改一次消息文字，
// 让窗口一直出帧、动量滚动按时间走完。
void startFlingWatch(const std::string& label) {
    g_flingLabel = label;
    g_flingLastTop = -1;
    g_flingIdleTicks = 0;
    g_flingTicks = 0;
    if (g_flingTimer != 0) return;
    g_flingTimer = kui::Platform::setInterval([] {
        refreshZone();
        ++g_flingTicks;
        const int top = roundPx(byId("zone")->scrollTop());
        g_flingIdleTicks = top == g_flingLastTop ? g_flingIdleTicks + 1 : 0;
        g_flingLastTop = top;
        if (g_flingIdleTicks >= 15) {
            kui::Platform::clearTimer(g_flingTimer);
            g_flingTimer = 0;
            setText("zoneMsg", g_flingLabel + " · stopped");
        } else {
            setText("zoneMsg", g_flingLabel + " · tick " + std::to_string(g_flingTicks));
        }
    }, 16);
}

// 滑块值 1..6，速度 = 值 / 2 px/ms，文字按整数拼出一位小数。
int speedHalves() {
    const std::string text = kui::examples::controlValue(byId("speed"));
    int value = 3;
    try { value = std::stoi(text); } catch (...) {}
    return value < 1 ? 1 : value > 6 ? 6 : value;
}

std::string speedText(int halves) {
    return std::to_string(halves / 2) + (halves % 2 ? ".5" : ".0") + " px/ms";
}

// 「第几行」输入框：只收 1..30 的整数（前后空格忽略），否则返回 0。
int parseRow(const std::string& text) {
    std::size_t a = text.find_first_not_of(' ');
    std::size_t b = text.find_last_not_of(' ');
    if (a == std::string::npos) return 0;
    int row = 0;
    for (std::size_t i = a; i <= b; ++i) {
        const char c = text[i];
        if (c < '0' || c > '9') return 0;
        row = row * 10 + (c - '0');
        if (row > 1000) return 0;
    }
    return row >= 1 && row <= kRowCount ? row : 0;
}

void on(const char* id, const char* event, std::function<void()> fn) {
    if (auto* element = byId(id)) element->addEventListener(event, [fn](kui::Event&) { fn(); });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Scrollbar Overlay Demo",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    // 运行时切换的盒子从 overlay 开始（内联样式，切换时改同一个内联属性）。
    byId("boxToggle")->style()->setProperty("-kui-scrollbar-overlay", "overlay");
    refreshBoxes();
    refreshZone();

    on("toggleBtn", "click", [] {
        g_overlay = !g_overlay;
        const char* mode = g_overlay ? "overlay" : "auto";
        byId("boxToggle")->style()->setProperty("-kui-scrollbar-overlay", mode);
        setText("toggleCap", std::string("runtime: ") + mode);
        setText("toggleBtn", g_overlay ? "Switch to auto" : "Switch to overlay");
        refreshBoxes();
    });

    on("zone", "scroll", [] { refreshZone(); });
    on("topBtn", "click", [] {
        auto* zone = byId("zone");
        zone->scrollTo(0.0f, 0.0f);
        setText("zoneMsg", "Scrolled to the top");
        refreshZone();
    });
    on("bottomBtn", "click", [] {
        auto* zone = byId("zone");
        zone->scrollTo(0.0f, zone->scrollHeight());
        setText("zoneMsg", "Scrolled to the bottom");
        refreshZone();
    });
    on("goBtn", "click", [] {
        const int row = parseRow(kui::examples::controlValue(byId("rowInput")));
        if (row == 0) {
            setText("zoneMsg", "Enter a row from 1 to 30");
            return;
        }
        byId("zone")->scrollTo(0.0f, static_cast<float>((row - 1) * kRowHeight));
        setText("zoneMsg", "Scrolled to row " + std::to_string(row));
        refreshZone();
    });
    on("smoothBox", "change", [] {
        const bool smooth = kui::examples::controlChecked(byId("smoothBox"));
        byId("zone")->setAttribute("class", smooth ? "zone smooth" : "zone");
        setText("zoneMsg", smooth ? "Smooth scrolling is on" : "Smooth scrolling is off");
    });
    on("speed", "input", [] { setText("speedRead", speedText(speedHalves())); });
    on("flingBtn", "click", [] {
        const int halves = speedHalves();
        byId("zone")->startMomentumScroll(0.0f, static_cast<float>(halves) * 0.5f);
        setText("zoneMsg", "Fling at " + speedText(halves));
        startFlingWatch("Fling at " + speedText(halves));
    });

    // 窗口改尺寸时盒子变宽 / 变窄，读数跟着刷新。
    window->onResize([](kui::u32, kui::u32) { refreshBoxes(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    on("themeBtn", "click", [] {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
