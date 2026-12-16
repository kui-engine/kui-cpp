// 系统信息：把平台能告诉应用的事实摆在页面上——操作系统（名字 + 版本）、KUI 版本、窗口（标题 / CSS 尺寸 / 屏幕位置 / 状态 / DPR）、
// 主显示器（名字、逻辑分辨率、物理分辨率、缩放、显示器个数；主显示器用 Platform::primaryMonitor()）与「All displays」表（每块显示器一行：名字、位置、尺寸、缩放、是否主显示器）。
// 页面里没有任何写死的硬件或版本值，全部由宿主在运行时问平台（Platform::osName / osVersion / primaryMonitor / monitors / primaryMonitorPhysicalSize、Window 的各个查询）。
// 值一律用 setTextContent 写进页面，显示器表格也是逐元素创建（createElement + appendChild），**不把运行时的值拼进标记**——
// 旧版把显示器名等值拼进 setInnerHTML，名字里带 < 或 & 就会破坏页面（用例把窗口标题改成带标记的文字再 Refresh，确认它原样显示成文字）。
// 点 Refresh 或窗口重新获得焦点（多半刚改过显示设置）时重新查询，页面写着已经查询了几次。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/platform/05_system_info";

kui::Document* g_doc = nullptr;
kui::Window* g_window = nullptr;
int g_queried = 0;

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

// 四舍五入到两位小数：double(value) * 100 + 0.5 取整（三种语言结果一致）。
std::string twoDecimals(float value) {
    const int hundredths = static_cast<int>(static_cast<double>(value) * 100.0 + 0.5);
    const int fraction = hundredths % 100;
    return std::to_string(hundredths / 100) + "." + (fraction < 10 ? "0" : "") + std::to_string(fraction);
}

// "<宽> × <高>"，小数部分截掉。
std::string sizeText(float width, float height) {
    return std::to_string(static_cast<int>(width)) + " × " + std::to_string(static_cast<int>(height));
}

// 往 #monitors 里追加一行：每个单元格一个 td，文字用 setTextContent。
void addMonitorRow(kui::Element* body, const kui::Platform::MonitorInfo& monitor) {
    auto row = g_doc->createElement("tr");
    row->setClassName(monitor.isPrimary ? "primary" : "");
    const std::string cells[5] = {
        monitor.name,
        std::to_string(static_cast<int>(monitor.bounds.x)) + ", " + std::to_string(static_cast<int>(monitor.bounds.y)),
        sizeText(monitor.bounds.width, monitor.bounds.height),
        twoDecimals(monitor.scale) + "×",
        monitor.isPrimary ? "Yes" : "-",
    };
    for (const std::string& text : cells) {
        auto cell = g_doc->createElement("td");
        cell->setTextContent(text);
        row->appendChild(cell);
    }
    body->appendChild(row);
}

// 重新问一遍平台，把所有值写回页面。
void query() {
    ++g_queried;
    setText("osName", kui::Platform::osName() + " " + kui::Platform::osVersion());
    setText("kuiVersion", kui::kVersionString);

    setText("winTitle", g_window->title());
    setText("winSize", std::to_string(g_window->width()) + " × " + std::to_string(g_window->height()));
    const auto position = g_window->position();
    setText("winPos", std::to_string(static_cast<int>(position.x)) + ", " + std::to_string(static_cast<int>(position.y)));
    setText("winState", g_window->isMinimized() ? "Minimized" : (g_window->isMaximized() ? "Maximized" : "Normal"));
    setText("winDpr", twoDecimals(g_window->devicePixelRatio()));

    const auto physical = kui::Platform::primaryMonitorPhysicalSize();
    const auto monitors = kui::Platform::monitors();
    // 主显示器：Platform::primaryMonitor()（名字、逻辑分辨率、缩放都在里面；§60.3 起 Wrapper / Go / Rust 的它也带名字）。没有任何显示器时写「-」。
    const bool haveDisplay = !monitors.empty();
    const auto primary = kui::Platform::primaryMonitor();
    setText("priName", haveDisplay ? primary.name : std::string("-"));
    setText("priLogical", haveDisplay ? sizeText(primary.bounds.width, primary.bounds.height) : std::string("-"));
    setText("priPhysical", sizeText(physical.width, physical.height));
    setText("priScale", haveDisplay ? twoDecimals(primary.scale) + "×" : std::string("-"));
    setText("monCount", std::to_string(monitors.size()));

    auto* body = g_doc->getElementById("monitors");
    body->setInnerHTML("");     // 清空旧行（不带任何运行时的值）
    for (const auto& monitor : monitors) addMonitorRow(body, monitor);

    setText("queried", std::to_string(g_queried));
}

} // namespace

int main() {
    if (!kui::Platform::init()) return 1;

    auto window = kui::Window::create({
        .title  = "KUI — System Info",
        .width  = 800,
        .height = 600,
    });
    if (!window) return 2;
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 3;
    hooks.start();

    g_doc = doc;
    g_window = window.get();
    query();

    doc->getElementById("refreshBtn")->addEventListener("click", [](kui::Event&) { query(); });
    window->addEventListener("focus", [](kui::Event&) { query(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
