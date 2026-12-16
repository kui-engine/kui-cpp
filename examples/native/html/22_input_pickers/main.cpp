// 选择器类控件：日期（type=date）、时间（type=time）、日期时间（type=datetime-local）、颜色（type=color）、文件（type=file）。点输入框（或日历 / 时钟图标）弹出引擎自带的选择器，
// 选中之后控件派发真实的 input 与 change 事件；宿主在外层容器 #grid 上各听一个 input 与 change，读事件目标控件此刻真实的值，写进卡片里的读数（空值写 (empty)）、
// 「input N · change M」事件计数和右下角的事件日志（最新在上、留 6 行）；颜色卡片里的色块跟着控件的值变。没有任何写死的值。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/22_input_pickers";
constexpr int kLogLines = 6;

struct Field {
    const char* id;      // 控件
    const char* name;    // 日志里的名字
    const char* out;     // 读数
    const char* cnt;     // 事件计数
    int inputs = 0;
    int changes = 0;
};

Field g_fields[] = {
    {"dateIn", "date", "dateOut", "dateCnt"},
    {"timeIn", "time", "timeOut", "timeCnt"},
    {"dtIn", "datetime", "dtOut", "dtCnt"},
    {"colorIn", "color", "colorOut", "colorCnt"},
    {"fileIn", "file", "fileOut", "fileCnt"},
};

kui::Document* g_doc = nullptr;
std::string g_log;   // 最新在上，行与行之间用 \n

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string valueText(Field& field) {
    const std::string value = kui::examples::controlValue(byId(field.id));
    return value.empty() ? std::string("(empty)") : value;
}

// 把一个控件此刻真实的值写进读数（颜色再写色块）与计数。
void show(Field& field) {
    setText(field.out, valueText(field));
    setText(field.cnt, "input " + std::to_string(field.inputs) + " · change " + std::to_string(field.changes));
    if (std::string(field.id) == "colorIn") {
        const std::string value = kui::examples::controlValue(byId(field.id));
        if (!value.empty()) byId("swatch")->style()->setProperty("background-color", value);
    }
}

void pushLog(const std::string& line) {
    g_log = line + (g_log.empty() ? "" : "\n") + g_log;
    // 只留最新的 kLogLines 行。
    std::size_t position = 0;
    for (int i = 0; i < kLogLines; ++i) {
        position = g_log.find('\n', position);
        if (position == std::string::npos) {
            setText("log", g_log);
            return;
        }
        ++position;
    }
    g_log.resize(position - 1);
    setText("log", g_log);
}

void onPick(kui::Event& event, bool isChange) {
    auto* target = kui::examples::eventTarget(event);
    if (!target) return;
    const std::string id = target->getAttribute("id");
    for (Field& field : g_fields) {
        if (id != field.id) continue;
        (isChange ? field.changes : field.inputs) += 1;
        show(field);
        pushLog(std::string(field.name) + (isChange ? " change " : " input ") + valueText(field));
        return;
    }
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Input Pickers",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    for (Field& field : g_fields) show(field);
    setText("log", "");

    auto* grid = byId("grid");
    grid->addEventListener("input", [](kui::Event& event) { onPick(event, false); });
    grid->addEventListener("change", [](kui::Event& event) { onPick(event, true); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
