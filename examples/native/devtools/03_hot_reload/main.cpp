// 热重载：改了磁盘上的文件，窗口立刻跟着变，不重启、不重新载入页面。
//   * 宿主有两个被监视的文件：theme.css（CSS）与 card.html（HTML），放在一个工作文件夹里（默认是系统临时目录下的 kui_hot_reload_demo，
//     环境变量 KUI_EXAMPLE_START_DIR 指定时用它；第一次运行时写入样例内容，之后保留你改过的）；
//   * 每 250ms 看一眼两个文件的修改时间与大小（只比较，不读内容；大小为 0 的当作还在存盘、等下一次）：变了就重新读：CSS 换进预览里的 <style>，HTML 换进预览卡片，计数 +1、日志加一行；
//     文件被删掉写 missing（预览保持上一次的内容），回来之后按「变了」重新读；
//   * 「Watch for changes」关掉就不再看（状态标签写 Paused），「Reload now」不管文件变没变都重新读一遍；
//   * 「Act as your editor」里的按钮替你把文件改写一遍（三份样例轮着来），等于编辑器存盘；也可以在真正的编辑器里打开这两个文件改了存盘。
// 引擎自己的 kui::HotReload 类（include/kui/devtools/hot_reload.h）没有放进 C ABI，所以示例用各语言的文件 API 自己做了这一层（行为相同：修改时间 + 大小比较）。
// 三份样例内容都写在 page.html 的隐藏 textarea 里（各语言共用，不重复写）。页面是同目录的 page.html，页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

namespace fs = std::filesystem;

constexpr const char* kEntryId = "native/devtools/03_hot_reload";
constexpr kui::u32 kPollMs = 250;
constexpr std::size_t kLogMax = 8;
constexpr int kVariants = 3;

struct Watched {
    const char* name;           // theme.css / card.html
    bool isCss;
    const char* stateId;
    const char* loadsId;
    const char* variantPrefix;  // cssV / htmlV：page.html 里样例内容的 textarea id 前缀
    fs::path path;
    std::string signature;      // 修改时间 + 大小；missing = 文件不在
    int loads = 0;
    int variant = 0;
};

kui::Document* g_doc = nullptr;
Watched g_files[2] = {
    {"theme.css", true, "cssState", "cssLoads", "cssV", {}, {}, 0, 0},
    {"card.html", false, "htmlState", "htmlLoads", "htmlV", {}, {}, 0, 0},
};
bool g_watching = true;
int g_seq = 0;
std::vector<std::string> g_log;     // 最新在前

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }
void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

void logLine(const std::string& text) {
    g_log.insert(g_log.begin(), "[" + std::to_string(++g_seq) + "] " + text);
    if (g_log.size() > kLogMax) g_log.pop_back();
    std::string joined;
    for (const std::string& line : g_log) joined += (joined.empty() ? "" : "\n") + line;
    setText("log", joined);
}

// 文件的「指纹」：修改时间 + 大小，文件不在就是 missing。
std::string stampOf(const fs::path& path) {
    std::error_code error;
    const auto time = fs::last_write_time(path, error);
    if (error) return "missing";
    const auto size = fs::file_size(path, error);
    if (error) return "missing";
    // 修改时间按标准库自己的刻度取成 long long 再转字符串：file_time_type 的计数类型随标准库不同（MSVC、libstdc++ 是 64 位整数，
    // libc++ 是 __int128，std::to_string 没有它的重载）。刻度不变，数值也不变（libc++ 是 1970 年起的纳秒，64 位放得下）。
    using Ticks = std::chrono::duration<long long, fs::file_time_type::period>;
    const long long ticks = std::chrono::duration_cast<Ticks>(time.time_since_epoch()).count();
    return std::to_string(ticks) + "/" + std::to_string(size);
}

void renderFile(const Watched& file) {
    const bool missing = file.signature == "missing";
    auto* state = byId(file.stateId);
    state->setClassName(missing ? "fstate is-missing" : "fstate");
    state->setTextContent(missing ? "missing" : "loaded");
    setText(file.loadsId, std::to_string(file.loads));
}

// 重新读一个文件并换进预览：CSS 进 <style id="live">，HTML 进 #preview。
void reload(Watched& file, const std::string& reason) {
    file.signature = stampOf(file.path);
    if (file.signature == "missing") {
        renderFile(file);
        logLine(std::string(file.name) + " is missing");
        return;
    }
    const std::string text = kui::examples::readTextFile(file.path);
    if (file.isCss) byId("live")->setTextContent(text);
    else byId("preview")->setInnerHTML(text);
    ++file.loads;
    renderFile(file);
    logLine(std::string(file.name) + " " + reason);
}

// 看一眼：指纹变了的文件重新读（文件刚被删掉则只记 missing）。
void poll() {
    if (!g_watching) return;
    for (Watched& file : g_files) {
        const std::string now = stampOf(file.path);
        if (now == file.signature) continue;
        // 大小为 0：编辑器存盘时先截断再写，这一刻的文件是半成品——等写完（下一次看一眼）再读。
        if (now.size() >= 2 && now.compare(now.size() - 2, 2, "/0") == 0) continue;
        if (now == "missing") {
            file.signature = now;
            renderFile(file);
            logLine(std::string(file.name) + " is missing");
        } else {
            reload(file, "changed: reloaded");
        }
    }
}

// 样例内容（page.html 里的 textarea）写进文件，等于编辑器存盘。
bool writeVariant(Watched& file, int variant) {
    file.variant = variant;
    const std::string text = kui::examples::controlValue(byId((std::string(file.variantPrefix) + std::to_string(variant)).c_str()));
    std::ofstream out(file.path, std::ios::binary | std::ios::trunc);
    out << text;
    out.flush();
    if (!out) {
        logLine(std::string("Could not write ") + file.name);
        return false;
    }
    return true;
}

void renderWatchState() {
    auto* tag = byId("watchState");
    tag->setClassName(g_watching ? "kx-tag kx-tag-success" : "kx-tag kx-tag-warning");
    tag->setTextContent(g_watching ? "Watching" : "Paused");
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Hot Reload",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    g_doc = doc;
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    // 工作文件夹与样例文件（已有的保留，没有的写样例）。
    const std::string startDir = kui::examples::environmentValue("KUI_EXAMPLE_START_DIR");
    const fs::path folder = startDir.empty() ? fs::temp_directory_path() / "kui_hot_reload_demo" : fs::path(startDir);
    std::error_code error;
    fs::create_directories(folder, error);
    setText("folder", kui::examples::utf8PathText(folder));
    for (Watched& file : g_files) {
        file.path = folder / file.name;
        if (!fs::exists(file.path, error)) writeVariant(file, 0);
    }
    for (Watched& file : g_files) reload(file, "loaded");

    kui::Platform::setInterval([]() { poll(); }, kPollMs);

    byId("watchToggle")->addEventListener("change", [](kui::Event&) {
        g_watching = kui::examples::controlChecked(byId("watchToggle"));
        renderWatchState();
        poll();
    });
    byId("reloadBtn")->addEventListener("click", [](kui::Event&) {
        for (Watched& file : g_files) reload(file, "reloaded (forced)");
    });
    byId("editCss")->addEventListener("click", [](kui::Event&) { writeVariant(g_files[0], (g_files[0].variant + 1) % kVariants); });
    byId("editHtml")->addEventListener("click", [](kui::Event&) { writeVariant(g_files[1], (g_files[1].variant + 1) % kVariants); });
    byId("restoreBtn")->addEventListener("click", [](kui::Event&) {
        for (Watched& file : g_files) writeVariant(file, 0);
        logLine("Restored the sample files");
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
