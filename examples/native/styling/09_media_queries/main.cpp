// 媒体查询：窗口（视口）的尺寸变了，@media 里的条件重新求值，条件成立时里面的规则才生效。
// 「试一个条件」：下拉或输入框给出一个条件，宿主把它写成 <style id="mqRule"> 里的一条规则 `@media <条件> { #mqProbe { opacity: 1 } }`（#mqProbe 平时是 0.35），
// 再读引擎算出来的 #mqProbe 计算值——1 就是条件成立，所以结果是引擎真实求值的，不是宿主猜的。下面四个按钮真的改原生窗口的宽度（高度保持 600），拖边框也一样，
// 窗口每次改尺寸平台层调 onResize，宿主重新读一遍。「六张卡片」是页面自己样式表里的两条 @media（视口宽 700px 以内两列、500px 以内一列），宿主数卡片实际排成几列。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <set>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/styling/09_media_queries";

struct State {
    kui::Document* doc = nullptr;
    std::string condition = "(max-width: 700px)";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

// 读引擎求值之后的真实结果：#mqProbe 的 opacity 是 1 就是条件成立；窗口（视口）大小；六张卡片排成几列（不同的 x 有几个）。
void refresh() {
    const std::string opacity = byId("mqProbe")->computedStylePropertyValue("opacity");
    setText("rResult", opacity == "1" ? "matches" : "does not match");
    auto* root = g.doc->documentElement();
    setText("rWindow", std::to_string(rounded(root->clientWidth())) + " \xC3\x97 " + std::to_string(rounded(root->clientHeight())) + " px");
    std::set<int> columns;
    for (int i = 1; i <= 6; ++i) columns.insert(rounded(byId(("mc" + std::to_string(i)).c_str())->boundingClientRect().x));
    setText("rCols", std::to_string(columns.size()) + (columns.size() == 1 ? " column" : " columns"));
}

// 把条件写成 <style id="mqRule"> 里的 @media 规则，再读回来。
void apply() {
    byId("mqRule")->setTextContent("@media " + g.condition + " { #mqProbe { opacity: 1 } }");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Media Queries",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    apply();

    // 下拉选一个例子：把它写进输入框（不触发 input），再应用。
    byId("preset")->addEventListener("change", [](kui::Event&) {
        g.condition = kui::examples::controlValue(byId("preset"));
        kui::examples::setControlValue(byId("mq"), g.condition);
        apply();
    });
    // 输入框每键入一个字符就应用一次。
    byId("mq")->addEventListener("input", [](kui::Event&) {
        g.condition = kui::examples::controlValue(byId("mq"));
        apply();
    });

    // 四个按钮真的改原生窗口的客户区宽度（高度保持 600）；改完平台层调 onResize，宿主重新读一遍。
    window->onResize([](kui::u32, kui::u32) { refresh(); });
    const struct { const char* id; kui::u32 width; } sizes[] = {{"w480", 480}, {"w640", 640}, {"w800", 800}, {"w1000", 1000}};
    for (const auto& size : sizes) {
        byId(size.id)->addEventListener("click", [&window, width = size.width](kui::Event&) { window->resize(width, 600); });
    }

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
