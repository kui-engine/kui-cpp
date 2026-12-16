// 网络面板：DevTools 的 Network.getResources 列出页面此刻有哪些资源——内联的样式表（<style>，附带字节数）、脚本源、图片（附带加载状态 loading / loaded / error 与自然尺寸）。
//   * 左边往页面里加东西：图片（内嵌的 SVG：加载成功；一个不存在的文件：失败；一个连不上的本机网址：失败）、样式表；Remove last / Remove all 摘掉；
//   * 宿主每 300ms 把清单读回来画成右边的表（图片是异步加载的，状态会从 loading 变成 loaded / error）；表头上方一行汇总：资源数、成功数、失败数；
//   * 命令是进程内派发的 CDP（Network.getResources），与外部的 DevTools 前端发的是同一条；DevTools 服务器在窗口创建后启动，角上显示端口与客户端数（不展示令牌）。
// 引擎的清单只含内联 <style>、脚本源与 <img>：页面外链的样式表（<link>）与其它请求不在里面（页面上写明）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../devtools_runtime.h"

namespace {

constexpr const char* kEntryId = "native/devtools/06_network_panel";
constexpr kui::u32 kRefreshMs = 300;
constexpr const char* kLocalImage =
    "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' width='24' height='16'><rect width='24' height='16' fill='%2338bdf8'/></svg>";

namespace dt = kui::examples::devtools;

kui::Window* g_window = nullptr;
kui::Document* g_doc = nullptr;
int g_added = 0;            // 加过多少个东西（给丢失的文件 / 样式表起不重名的名字）
std::string g_signature;

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }
void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string escapeHtml(const std::string& text) {
    std::string out;
    for (const char c : text) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c; break;
        }
    }
    return out;
}

// 表里的名字：data: 地址只留开头；路径只留最后一段；<style> 原样。
std::string shortName(const std::string& name) {
    if (name.rfind("data:", 0) == 0) return name.substr(0, 28) + "…";
    const auto slash = name.find_last_of("/\\");
    return slash == std::string::npos ? name : name.substr(slash + 1);
}

struct Resource {
    std::string name, type, status, size;
};

std::vector<Resource> readResources() {
    std::vector<Resource> resources;
    const std::string response = dt::devToolsCommand(*g_window, "Network.getResources");
    for (const std::string& object : dt::arrayObjects(response, "result")) {
        Resource resource;
        resource.name = dt::jsonString(object, "name");
        resource.type = dt::jsonString(object, "type");
        resource.status = dt::jsonString(object, "status");
        if (resource.type == "image") {
            resource.size = std::to_string(static_cast<int>(dt::jsonNumber(object, "naturalWidth"))) + " × " +
                            std::to_string(static_cast<int>(dt::jsonNumber(object, "naturalHeight")));
        } else if (object.find("\"size\":") != std::string::npos) {
            resource.size = std::to_string(static_cast<long long>(dt::jsonNumber(object, "size"))) + " B";
        } else {
            resource.size = "—";
        }
        resources.push_back(resource);
    }
    return resources;
}

void render(bool force) {
    const std::vector<Resource> resources = readResources();
    std::string html;
    int loaded = 0, failed = 0;
    for (const Resource& resource : resources) {
        if (resource.status == "loaded") ++loaded;
        if (resource.status == "error") ++failed;
        html += "<div class=\"res s-" + escapeHtml(resource.status) + "\"><span class=\"c-name\">" + escapeHtml(shortName(resource.name)) +
                "</span><span class=\"c-type\">" + escapeHtml(resource.type) + "</span><span class=\"c-status\">" + escapeHtml(resource.status) +
                "</span><span class=\"c-size\">" + escapeHtml(resource.size) + "</span></div>";
    }
    if (!force && html == g_signature) return;
    g_signature = html;
    byId("rows")->setInnerHTML(html);
    setText("summary", std::to_string(resources.size()) + (resources.size() == 1 ? " resource" : " resources") + " · " + std::to_string(loaded) + " loaded · " +
                       std::to_string(failed) + " failed");
}

void addImage() {
    const std::string kind = kui::examples::controlValue(byId("srcKind"));
    ++g_added;
    std::string src = kLocalImage;
    if (kind == "missing") src = "missing-picture-" + std::to_string(g_added) + ".png";
    else if (kind == "remote") src = "http://127.0.0.1:9/unreachable-" + std::to_string(g_added) + ".png";
    auto image = g_doc->createElement("img");
    image->setAttribute("src", src);
    byId("sandbox")->appendChild(image);
    render(false);
}

void addSheet() {
    ++g_added;
    auto sheet = g_doc->createElement("style");
    sheet->setTextContent(".sheet-" + std::to_string(g_added) + "{opacity:1}");
    byId("sandbox")->appendChild(sheet);
    render(false);
}

void removeLast() {
    auto* sandbox = byId("sandbox");
    if (auto* last = sandbox->lastElementChild()) sandbox->removeChild(last);
    render(false);
}

} // namespace

int main() {
    kui::Platform::init();
    kui::Platform::setF12DevToolsEnabled(true);   // F12 起 DevTools 服务器并在系统浏览器里打开它

    auto window = kui::Window::create({
        .title  = "KUI — Network Panel",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    g_window = window.get();
    g_doc = doc;
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();                                  // 验证脚本设了环境变量时按它指定的端口起 DevTools
    dt::ensureDevTools(*window);
    dt::renderDevToolsTag(*window);
    render(true);

    kui::Platform::setInterval([]() {
        dt::renderDevToolsTag(*g_window);
        render(false);
    }, kRefreshMs);

    byId("addImage")->addEventListener("click", [](kui::Event&) { addImage(); });
    byId("addSheet")->addEventListener("click", [](kui::Event&) { addSheet(); });
    byId("removeLast")->addEventListener("click", [](kui::Event&) { removeLast(); });
    byId("removeAll")->addEventListener("click", [](kui::Event&) {
        byId("sandbox")->setInnerHTML("");
        render(false);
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
