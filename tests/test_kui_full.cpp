#include <kui/kui.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>
#include <chrono>
#include <iostream>
#include <thread>
#include <type_traits>
#include <vector>

namespace {
int passed = 0;
int failed = 0;
#ifdef _WIN32
#define KUI_TEST_GLCALL __stdcall
#else
#define KUI_TEST_GLCALL
#endif
#define CHECK(condition, message)                                              \
    do {                                                                       \
        if (condition) ++passed;                                               \
        else { ++failed; std::cerr << "FAIL: " << message << '\n'; }          \
    } while (false)
}

int main() {
    static_assert(std::is_same_v<decltype(kui::Window::create()),
                                 kui::Unique<kui::Window>>);
    static_assert(std::is_same_v<kui::HTMLMediaElement, kui::Element>);
    static_assert(std::is_same_v<kui::HTMLLottieElement, kui::Element>);

    auto document = kui::Document::create();
    int connected = 0;
    int changed = 0;
    kui::CustomElementDefinition definition;
    definition.tagName = "x-wrapper-full";
    definition.factory = [](kui::Document* owner) {
        return kui::Element::create(owner, "x-wrapper-full");
    };
    definition.connectedCallback = [&](kui::Element*) { ++connected; };
    definition.attributeChangedCallback =
        [&](kui::Element*, const kui::String&, const kui::String&, const kui::String&) {
            ++changed;
        };
    definition.observedAttributes = {"watched"};
    CHECK(document->customElements()->define("x-wrapper-full", std::move(definition)),
          "custom element definition");
    CHECK(document->customElements()->isDefined("x-wrapper-full"),
          "custom element lookup");

    document->loadHTML(
        "<html><body><x-wrapper-full id='custom'></x-wrapper-full>"
        "<audio id='media'></audio><lottie-player id='lottie'></lottie-player>"
        "<div id='list'></div></body></html>");
    CHECK(connected > 0, "custom connected callback");
    auto* custom = document->getElementById("custom");
    custom->setAttribute("ignored", "x");
    CHECK(changed == 0, "observed attribute filtering");
    custom->setAttribute("watched", "yes");
    CHECK(changed == 1, "custom attribute callback");

    auto engine = kui::ScriptEngine::create();
    CHECK(engine != nullptr, "Lua engine create");
    if (engine) {
        engine->bindDocument(document.get());
        CHECK(engine->eval("wrapper_full_value = 6 * 7", "wrapper-full").success,
              "Lua eval");
        const auto invalid = engine->eval("this is not valid lua !!!", "wrapper-full-invalid");
        CHECK(!invalid.success && !invalid.error.empty(), "Lua diagnostic");
        engine->unbindDocument();
    }

    auto* media = dynamic_cast<kui::HTMLMediaElement*>(document->getElementById("media"));
    CHECK(media != nullptr, "media alias cast");
    if (media) {
        CHECK(media->readyState() >= 0 && media->readyState() <= 4, "media readyState");
        CHECK(media->networkState() >= 0 && media->networkState() <= 3,
              "media networkState");
    }
    auto* lottie = dynamic_cast<kui::HTMLLottieElement*>(document->getElementById("lottie"));
    CHECK(lottie != nullptr, "Lottie alias cast");
    if (lottie) (void)lottie->complete();

    kui::VirtualList list;
    kui::VirtualListConfig listConfig;
    listConfig.totalItems = 10;
    listConfig.itemHeight = 24;
    listConfig.renderItem = [](kui::Document* owner, kui::u32 index) {
        auto item = owner->createElement("div");
        item->setTextContent(std::to_string(index));
        return item;
    };
    list.setup(document->getElementById("list"), listConfig);
    CHECK(list.renderedCount() > 0, "VirtualList renders a visible range");

    document->initExtensions("__kui_missing_extensions_for_test__");
    CHECK(document->extensionManager() != nullptr, "extension manager bridge");
    CHECK(!document->extensionManager()->isExtensionLoaded("x-missing"),
          "missing extension query");

    kui::HttpClient http;
    http.setUserAgent("kui-wrapper-full-test");
    http.cancelAll();

    // Main-thread hand-off: posts from other threads run on this thread, inside
    // the event loop; fetchAsyncOnMainThread delivers here as well.
    CHECK(kui::Platform::init(), "platform init for main-thread hand-off");
    const auto mainThread = std::this_thread::get_id();
    std::atomic<int> posted{0};
    std::atomic<bool> offThread{false};
    std::vector<std::thread> posters;
    for (int t = 0; t < 4; ++t) {
        posters.emplace_back([&] {
            for (int i = 0; i < 16; ++i) {
                kui::Platform::postToMainThread([&] {
                    if (std::this_thread::get_id() != mainThread) offThread = true;
                    ++posted;
                });
            }
        });
    }
    for (auto& poster : posters) poster.join();
    for (int i = 0; i < 500 && posted < 64; ++i) kui::Platform::waitEvents(0.01);
    CHECK(posted == 64, "postToMainThread runs every cross-thread post");
    const kui::f64 before = kui::Platform::now();
    kui::Platform::waitEvents(0.01);
    CHECK(kui::Platform::now() >= before && before > 0, "Platform::now is monotonic");
    const auto primary = kui::Platform::primaryMonitor();
    CHECK(kui::Platform::monitorFromPoint(primary.bounds.x + 1, primary.bounds.y + 1).isPrimary,
          "monitorFromPoint finds the primary monitor");
    CHECK(!offThread, "postToMainThread runs on the main thread");

    std::thread::id httpThread;
    bool httpCalled = false;
    http.fetchAsyncOnMainThread("not-a-url", [&](kui::HttpClient::Response response) {
        httpCalled = !response.error.empty();
        httpThread = std::this_thread::get_id();
    }, 1);
    for (int i = 0; i < 500 && !httpCalled; ++i) kui::Platform::waitEvents(0.01);
    CHECK(httpCalled && httpThread == mainThread,
          "fetchAsyncOnMainThread calls back on the main thread");

    // A request cancelled by the client's destructor still completes afterwards;
    // its callback state must outlive the client (it used to live inside it).
    std::atomic<bool> lateCallback{false};
    {
        kui::HttpClient shortLived;
        shortLived.fetchAsync("not-a-url", [&](kui::HttpClient::Response) { lateCallback = true; }, 1);
    }
    for (int i = 0; i < 500 && !lateCallback; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    CHECK(lateCallback, "fetchAsync completes after its client is destroyed");

    // Desktop integration (C ABI section 10): menu bar, tray, shortcuts, toasts, screenshot.
    {
        kui::WindowConfig desktopConfig;
        desktopConfig.title = "wrapper-desktop";
        desktopConfig.width = 320;
        desktopConfig.height = 240;
        auto window = kui::Window::create(desktopConfig);
        CHECK(window != nullptr, "desktop window");
        kui::MenuBarDef menu;
        int opened = 0;
        kui::MenuItemDef openItem("&Open", [&] { ++opened; }, "Ctrl+O");
        openItem.id = 7;
        openItem.checkable = true;
        menu.addMenu("&File", {openItem,
                               kui::MenuItemDef::separator(),
                               kui::MenuItemDef("Quit", [] {})});
        window->setMenuBar(menu);
        window->setMenuItemChecked(7, true);
        window->setMenuItemEnabled(7, false);
        KuiStatus unknownItem = KUI_OK;
        try { window->setMenuItemChecked(4242, true); } catch (const kui::Error& thrown) { unknownItem = thrown.status(); }
        CHECK(unknownItem == KUI_ERR_NOT_FOUND, "an unknown menu item id is NOT_FOUND");
        window->clearMenuBar();

        auto& tray = window->trayIcon();
        kui::TrayIconConfig trayConfig;
        trayConfig.tooltip = "wrapper tray";
        if (tray.create(window.get(), trayConfig)) {
            int clicks = 0, balloons = 0;
            tray.onClick([&] { ++clicks; });
            tray.onBalloonClick([&] { ++balloons; });
            tray.simulateClick();
            tray.simulateBalloonClick();
            CHECK(clicks == 1 && balloons == 1, "tray callbacks");
            tray.setTooltip("updated");
            CHECK(tray.tooltip() == "updated", "tray tooltip");
            tray.setContextMenu(menu);
            CHECK(tray.hasContextMenu(), "tray context menu");
            tray.destroy();
            CHECK(!tray.isActive(), "tray destroyed");
        }

        auto& shortcuts = window->shortcutManager();
        const auto save = shortcuts.bind("Ctrl+S", [] {});
        CHECK(save != 0, "bind shortcut");
        CHECK(shortcuts.bind(kui::Shortcut{"S", kui::KeyModifier::Ctrl}, [] {}) == save,
              "rebinding the same combination keeps its id");
        CHECK(shortcuts.bind("", [] {}) == 0, "empty shortcut rejected");
        shortcuts.unbindAll();

        auto* desktopDoc = window->document();
        desktopDoc->loadHTML("<html><body><p>desktop</p></body></html>");
        for (int i = 0; i < 10; ++i) kui::Platform::pollEvents();
        const auto toast = desktopDoc->toastManager().success("Saved", 0);
        CHECK(toast != 0 && desktopDoc->toastManager().count() == 1, "toast shown");
        desktopDoc->toastManager().dismiss(toast);

        const std::string shot = "kui_wrapper_desktop_shot.png";
        std::remove(shot.c_str());
        CHECK(window->renderer()->saveScreenshot(shot), "saveScreenshot");
        std::remove(shot.c_str());
    }

    // Document style profile (C ABI section 19).
    {
        auto plain = kui::Document::create();
        CHECK(plain->styleProfile() == kui::Document::StyleProfile::NativeGui, "NativeGui by default");
        plain->setStyleProfile(kui::Document::StyleProfile::BrowserCompat);
        CHECK(plain->styleProfile() == kui::Document::StyleProfile::BrowserCompat, "setStyleProfile");
        auto browser = kui::Document::create(kui::Document::StyleProfile::BrowserCompat);
        CHECK(browser->styleProfile() == kui::Document::StyleProfile::BrowserCompat,
              "Document::create(StyleProfile)");
    }

    // T-BUG-LOAD-HTML-FILE-MISSING-FILE-REPORTS-SUCCESS: loadFile throws kui::Error(KUI_ERR_IO) for a file that
    // cannot be opened and leaves the document (content and base path) untouched; an empty file is a valid load.
    {
        auto page = kui::Document::create();
        page->loadHTML("<html><body><p id='before'>kept</p></body></html>");
        page->setBasePath("keep/");
        const auto loadStatus = [&](const std::string& path) {
            try { page->loadFile(path); } catch (const kui::Error& thrown) { return thrown.status(); }
            return KUI_OK;
        };
        CHECK(loadStatus("kui_wrapper_no_such_file.html") == KUI_ERR_IO, "loadFile on a missing file throws KUI_ERR_IO");
        CHECK(loadStatus(".") == KUI_ERR_IO, "loadFile on a directory throws KUI_ERR_IO");
        CHECK(page->getElementById("before") != nullptr && page->basePath() == "keep/",
              "a failed loadFile leaves the document and base path alone");
        const std::string file = "kui_wrapper_load_file_probe.html";
        { std::ofstream out(file, std::ios::binary | std::ios::trunc); out << "<html><body><p id='from-file'>hi</p></body></html>"; }
        CHECK(loadStatus(file) == KUI_OK && page->getElementById("from-file") != nullptr &&
              page->getElementById("before") == nullptr, "loadFile loads an existing file (relative to the current directory)");
        { std::ofstream out(file, std::ios::binary | std::ios::trunc); }
        CHECK(loadStatus(file) == KUI_OK && page->getElementById("from-file") == nullptr, "an empty file is a valid load");
        std::remove(file.c_str());
    }

    // Components (C ABI section 18): built-in elements, themes, VirtualList, ListView, TreeView.
    {
        kui::WindowConfig componentConfig;
        componentConfig.title = "wrapper-components";
        componentConfig.width = 640;
        componentConfig.height = 480;
        auto window = kui::Window::create(componentConfig);
        auto* doc = window->document();
        kui::registerBuiltinComponents(doc);
        CHECK(doc->customElements()->isDefined("kui-tabs"), "registerBuiltinComponents");

        kui::ThemeManager themes;
        const auto names = themes.themeNames();
        CHECK(names.size() == 2, "light and dark themes are built in");
        CHECK(!kui::ThemeManager::darkTheme().variables.empty(), "ThemeManager::darkTheme");
        kui::Theme brand;
        brand.variables["--brand-bg"] = "#123456";
        themes.registerTheme("brand", brand);
        doc->loadHTML("<html><body style='margin:0'>"
                      "<div id='vl' style='width:200px;height:100px'></div>"
                      "<div style='position:absolute;left:300px;top:0'><div id='lv' style='width:200px;height:120px'></div></div>"
                      "<div style='position:absolute;left:0;top:200px'><div id='tv' style='width:200px;height:120px'></div></div>"
                      "<div style='position:absolute;left:300px;top:200px'><div id='vl2' style='width:200px;height:100px'></div></div>"
                      "<div style='position:absolute;left:300px;top:400px'><div id='vl3' style='width:200px;height:100px'></div></div>"
                      "</body></html>");
        themes.apply("brand", doc);
        themes.apply("missing", doc);  // ignored, as in native
        CHECK(themes.activeTheme() == "brand", "ThemeManager::activeTheme");
        const auto* found = themes.getTheme("brand");
        CHECK(found && found->variables.at("--brand-bg") == "#123456" && !themes.getTheme("nope"),
              "ThemeManager::getTheme");
        for (int i = 0; i < 5; ++i) kui::Platform::waitEvents(0.01);

        int focusChanges = 0;
        kui::VirtualList vlist;
        kui::VirtualListConfig vconfig;
        vconfig.totalItems = 1000;
        vconfig.itemHeight = 20;
        vconfig.renderItem = [](kui::Document* owner, kui::u32 index) {
            auto row = owner->createElement("div");
            row->setTextContent("row " + std::to_string(index));
            return row;
        };
        vconfig.onFocusChange = [&](kui::i32, kui::i32) { ++focusChanges; };
        vlist.setup(doc->getElementById("vl"), vconfig);
        CHECK(vlist.renderedCount() > 0 && vlist.renderedCount() < 50 && vlist.totalHeight() == 20000,
              "VirtualList renders only the rows in view");
        vlist.scrollToIndex(500);
        CHECK(vlist.visibleStart() <= 500 && 500 < vlist.visibleEnd(), "VirtualList::scrollToIndex");
        vlist.focusFirst();
        vlist.moveFocus(3);
        CHECK(vlist.focusedIndex() == 3 && focusChanges == 2, "VirtualList focus");
        vlist.insertItems(0, 10);
        CHECK(vlist.totalItems() == 1010, "VirtualList::insertItems");
        vlist.setScrollUnit(kui::ScrollUnit::Line);
        CHECK(vlist.scrollUnit() == kui::ScrollUnit::Line, "VirtualList::setScrollUnit");

        // A callback may call back into its own list: refresh() inside onFocusChange re-enters renderItem and must
        // leave the list populated (the C ABI always allowed it; the Rust binding used to drop the nested call).
        {
            int reRendered = 0, refreshes = 0, nestedRenders = 0;
            kui::VirtualList relist;
            kui::VirtualListConfig rconfig;
            rconfig.totalItems = 50;
            rconfig.itemHeight = 20;
            rconfig.renderItem = [&](kui::Document* owner, kui::u32 index) {
                auto row = owner->createElement("div");
                row->setAttribute("class", "reentrant-row");
                row->setTextContent("row " + std::to_string(index));
                ++reRendered;
                return row;
            };
            rconfig.onFocusChange = [&](kui::i32, kui::i32) {
                const int renderedBefore = reRendered;
                relist.refresh();
                nestedRenders += reRendered - renderedBefore;
                ++refreshes;
            };
            auto* holder = doc->getElementById("vl2");
            relist.setup(holder, rconfig);
            const std::size_t rows = holder->querySelectorAll(".reentrant-row").size();
            const int renderedBefore = reRendered;
            // 焦点从 -1 落到第 0 行不需要滚动，回调返回后不会再有重画：列表有没有被清空只取决于回调里的 refresh()。
            relist.setFocusedIndex(0);
            CHECK(rows > 0 && refreshes == 1 && nestedRenders >= static_cast<int>(rows) &&
                      reRendered >= renderedBefore + static_cast<int>(rows) &&
                      holder->querySelectorAll(".reentrant-row").size() >= rows,
                  "VirtualList: refresh() inside onFocusChange re-renders and leaves the list populated");
        }

        // Pool mode (3.62.0): a fixed set of rows created once, re-bound in place while scrolling.
        {
            int created = 0, unbound = 0;
            std::vector<kui::u32> shown;
            kui::VirtualList plist;
            kui::VirtualListConfig pconfig;
            pconfig.totalItems = 1000;
            pconfig.itemHeight = 20;
            pconfig.overscan = 2;
            pconfig.createRow = [&](kui::Document* owner, kui::u32 slot) {
                auto row = owner->createElement("div");
                row->setAttribute("class", "wprow");
                if (shown.size() <= slot) shown.resize(slot + 1, 0xFFFFFFFFu);
                ++created;
                return row;
            };
            pconfig.bindRow = [&](kui::Element* row, kui::u32 slot, kui::u32 index) {
                row->setTextContent("row " + std::to_string(index));
                if (shown.size() <= slot) shown.resize(slot + 1, 0xFFFFFFFFu);
                shown[slot] = index;
            };
            pconfig.unbindRow = [&](kui::Element*, kui::u32 slot) {
                if (slot < shown.size()) shown[slot] = 0xFFFFFFFFu;
                ++unbound;
            };
            auto* pholder = doc->getElementById("vl3");
            plist.setup(pholder, pconfig);
            const kui::u32 poolSize = plist.poolSize();
            CHECK(plist.poolMode() && poolSize >= 5 && poolSize < 30 && created == static_cast<int>(poolSize) &&
                      plist.stats().rowsCreated == poolSize && plist.totalHeight() == 20000 &&
                      plist.recyclePoolSize() == 0,
                  "VirtualList pool mode builds a small fixed pool once");
            const auto before = plist.stats();
            plist.scrollToIndex(500);
            const auto after = plist.stats();
            CHECK(after.rowsCreated == before.rowsCreated && after.rowBinds > before.rowBinds &&
                      after.windowUpdates > before.windowUpdates && plist.poolSize() == poolSize &&
                      pholder->querySelectorAll(".wprow").size() == poolSize,
                  "VirtualList pool mode: scrolling re-binds rows and creates none");
            CHECK(plist.visibleStart() <= 500 && 500 < plist.visibleEnd() && shown[500 % poolSize] == 500,
                  "VirtualList pool mode: index i lives in slot i % poolSize");
            // The row passed to bindRow is the very element in the DOM: every pooled row maps back to its index.
            bool mapped = true;
            for (const auto& row : pholder->querySelectorAll(".wprow")) {
                const kui::i64 index = plist.indexOfElement(row.get());
                mapped = mapped && index >= static_cast<kui::i64>(plist.visibleStart()) &&
                         index < static_cast<kui::i64>(plist.visibleEnd()) &&
                         row->textContent() == "row " + std::to_string(index);
            }
            CHECK(mapped && plist.indexOfElement(pholder) == -1 && plist.indexOfElement(nullptr) == -1,
                  "VirtualList::indexOfElement maps pooled rows back to data indexes");
            const auto beforeRefresh = plist.stats();
            plist.refreshIndex(500);
            CHECK(plist.stats().rowBinds == beforeRefresh.rowBinds + 1 &&
                      plist.stats().rowsCreated == beforeRefresh.rowsCreated,
                  "VirtualList::refreshIndex re-binds exactly one row");
            plist.setTotalItems(3);
            CHECK(unbound > 0 && plist.stats().rowsCreated == before.rowsCreated,
                  "VirtualList pool mode: rows that stop showing data are unbound, the pool is kept");
        }

        int listSelected = -1;
        kui::ListView list;
        kui::ListViewConfig lconfig;
        lconfig.itemCount = 100;
        lconfig.itemHeight = 30;
        lconfig.selectionMode = kui::ListViewConfig::Multi;
        lconfig.itemProvider = [](kui::u32 index) {
            kui::ListViewItem item;
            item.text = "Item " + std::to_string(index);
            return item;
        };
        lconfig.onSelect = [&](kui::u32 index) { listSelected = static_cast<int>(index); };
        list.setup(doc->getElementById("lv"), lconfig);
        list.select(5);
        list.selectRange(10, 13);
        CHECK(list.selectedIndices() == (std::vector<kui::u32>{5, 10, 11, 12}), "ListView selection");
        list.clearSelection();
        for (int i = 0; i < 5; ++i) kui::Platform::waitEvents(0.01);
        kui_devtools_dispatch_mouse_event(doc->cHandle(), KUI_C_MOUSE_PRESSED, 350, 70, KUI_C_MOUSE_BUTTON_LEFT, 0, 1, 0, 0);
        kui_devtools_dispatch_mouse_event(doc->cHandle(), KUI_C_MOUSE_RELEASED, 350, 70, KUI_C_MOUSE_BUTTON_LEFT, 0, 1, 0, 0);
        CHECK(listSelected == 2 && list.isSelected(2), "ListView click selects through onSelect");
        CHECK(list.totalItems() == 100 && list.itemHeight() == 30.0f && list.totalHeight() == 3000.0f &&
                  list.visibleEnd() > list.visibleStart() && list.visibleEnd() <= 100,
              "ListView visible range, total and row height");

        int toggles = 0;
        std::size_t selectionSize = 0;
        kui::TreeView tree;
        const auto a = tree.addNode("A", "+");
        const auto a1 = tree.addChild(a, "A1");
        tree.addChild(a, "A2");
        const auto b = tree.addNode("B");
        CHECK(tree.node(a).children.size() == 2 && tree.node(a1).parentIndex == static_cast<kui::i32>(a),
              "TreeView::node");
        auto data = tree.node(b);
        data.text = "B2";
        data.userData = &toggles;
        tree.setNode(b, data);
        CHECK(tree.node(b).text == "B2" && tree.node(b).userData == &toggles, "TreeView::setNode");
        tree.setNode(b, [&] { auto copy = tree.node(b); copy.disabled = true; return copy; }());
        kui::TreeView::TreeNodeUpdate update;
        update.text = "B3";
        tree.updateNode(b, update);
        CHECK(tree.node(b).text == "B3" && tree.node(b).disabled, "TreeView::updateNode keeps the fields left unset");
        kui::TreeView::TreeNodeUpdate enable;
        enable.disabled = false;
        tree.updateNode(a, enable);
        CHECK(tree.node(a).text == "A" && tree.node(a).icon == "+" && !tree.node(a).disabled,
              "TreeView::updateNode keeps text and icon");
        update.text = "B2";
        update.disabled = false;
        tree.updateNode(b, update);
        kui::TreeViewConfig tconfig;
        tconfig.multiSelect = true;
        tconfig.onToggle = [&](kui::u32, bool) { ++toggles; };
        tconfig.onSelectionChanged = [&](const std::set<kui::u32>& selected) { selectionSize = selected.size(); };
        tree.setup(doc->getElementById("tv"), tconfig);
        CHECK(tree.visibleRowCount() == 2, "TreeView collapsed rows");
        tree.expand(a);
        CHECK(tree.visibleRowCount() == 4 && toggles == 1, "TreeView::expand");
        tree.select(a1);
        tree.toggleSelect(b);
        CHECK(tree.selectedIndices() == (std::set<kui::u32>{a1, b}) && selectionSize == 2,
              "TreeView multi-select");
        tree.selectAll();
        CHECK(tree.selectionCount() == 4, "TreeView::selectAll");
    }

    // Custom element paint, tick and input (C ABI section 17).
    {
        kui::WindowConfig canvasConfig;
        canvasConfig.title = "wrapper-custom-paint";
        canvasConfig.width = 640;
        canvasConfig.height = 480;
        auto window = kui::Window::create(canvasConfig);
        auto* doc = window->document();
        int paints = 0;
        int ticks = 0;
        bool animating = true;
        bool drew = false;
        bool unsupportedThrows = false;
        kui::f32 paintWidth = 0;
        kui::f32 paintHeight = 0;
        int mouseDowns = 0;
        kui::f32 mouseX = -1;
        kui::f32 mouseY = -1;
        kui::String key;
        kui::String committed;
        kui::f32 wheelDy = 0;
        kui::CustomElementDefinition canvas;
        canvas.tagName = "x-wrapper-canvas";
        canvas.factory = [](kui::Document* owner) { return kui::Element::create(owner, "x-wrapper-canvas"); };
        canvas.paintCallback = [&](kui::CustomElementDefinition::PaintContext& ctx) {
            ++paints;
            paintWidth = ctx.contentWidth;
            paintHeight = ctx.contentHeight;
            auto* dl = ctx.displayList;
            dl->fillRect({0, 0, ctx.contentWidth, ctx.contentHeight}, kui::Color(255, 0, 0));
            dl->save();
            dl->clipRoundedRect({0, 0, 50, 50}, kui::CornerRadii(6));
            dl->translate(2, 2);
            dl->setOpacity(0.5f);
            dl->fillRoundedRect({0, 0, 20, 20}, kui::CornerRadii(4), kui::Color(0, 0, 255));
            dl->strokeRoundedRect({0, 0, 20, 20}, kui::CornerRadii(4), kui::Color(0, 0, 0), 1);
            dl->drawText("hi", {4, 40}, "sans-serif", 12, 700, 0, kui::Color(0, 0, 0));
            dl->drawDecorationLine(0, 45, 40, 1, 4, kui::Color(0, 255, 0));
            dl->restore();
            drew = ctx.element && ctx.element->getAttribute("id") == "wc";
            try {
                dl->drawText("x", {0, 10}, "sans-serif", 12, 400, 0, kui::Color(0, 0, 0), 100);
            } catch (const kui::Error& error) {
                unsupportedThrows = error.status() == KUI_ERR_NOT_SUPPORTED;
            }
        };
        canvas.tickCallback = [&](kui::Element* element, kui::f64) {
            ++ticks;
            if (animating) element->markNeedsPaint();
        };
        canvas.needsTickCallback = [&](kui::Element*) { return animating; };
        canvas.mouseEventCallback = [&](kui::Element*, const kui::CustomElementDefinition::MouseEventData& e) {
            if (e.eventType == 0) {
                ++mouseDowns;
                mouseX = e.x;
                mouseY = e.y;
            }
            return false;
        };
        canvas.wheelEventCallback = [&](kui::Element*, const kui::CustomElementDefinition::WheelEventData& e) {
            wheelDy = e.deltaY;
            return true;
        };
        canvas.keyEventCallback = [&](kui::Element*, const kui::CustomElementDefinition::KeyEventData& e) {
            if (e.eventType == 0) key = e.key;
            return true;
        };
        canvas.imeEventCallback = [&](kui::Element*, const kui::CustomElementDefinition::ImeEventData& e) {
            if (e.eventType == 2) committed = e.committedText;
            return true;
        };
        CHECK(doc->customElements()->define("x-wrapper-canvas", std::move(canvas)),
              "define a custom element with paint / tick / input");
        doc->loadHTML("<html><body style='margin:0'><x-wrapper-canvas id='wc' tabindex='0' "
                      "style='display:block;position:absolute;left:10px;top:10px;width:120px;height:60px'>"
                      "</x-wrapper-canvas></body></html>");
        for (int i = 0; i < 30 && (paints == 0 || ticks < 3); ++i) kui::Platform::waitEvents(0.02);
        CHECK(paints > 0 && paintWidth == 120 && paintHeight == 60, "paintCallback with the content size");
        CHECK(drew, "paint context carries the element");
        CHECK(unsupportedThrows, "drawText layout options are reported as not supported");
        CHECK(ticks >= 3, "tickCallback");
        animating = false;
        for (int i = 0; i < 3; ++i) kui::Platform::waitEvents(0.02);
        const int ticksAfterStop = ticks;
        for (int i = 0; i < 5; ++i) kui::Platform::waitEvents(0.02);
        CHECK(ticks == ticksAfterStop, "needsTickCallback false stops the ticks");

        auto* element = doc->getElementById("wc");
        const auto metrics = element->measureText("Hello");
        CHECK(metrics.width > 0 && metrics.ascent > 0, "Element::measureText");
        const int paintsBefore = paints;
        element->invalidateRect({0, 0, 10, 10});
        for (int i = 0; i < 10 && paints == paintsBefore; ++i) kui::Platform::waitEvents(0.02);
        CHECK(paints > paintsBefore, "Element::invalidateRect repaints");

        KuiDocument* raw = doc->cHandle();
        kui_devtools_dispatch_mouse_event(raw, KUI_C_MOUSE_PRESSED, 40, 30, KUI_C_MOUSE_BUTTON_LEFT, 0, 1, 0, 0);
        kui_devtools_dispatch_mouse_event(raw, KUI_C_MOUSE_RELEASED, 40, 30, KUI_C_MOUSE_BUTTON_LEFT, 0, 1, 0, 0);
        CHECK(mouseDowns == 1 && mouseX == 30 && mouseY == 20, "mouseEventCallback in content-box coordinates");
        kui_devtools_dispatch_mouse_event(raw, KUI_C_MOUSE_WHEEL, 40, 30, KUI_C_MOUSE_BUTTON_NONE, 0, 0, 0, 25);
        CHECK(wheelDy == 25, "wheelEventCallback");
        element->focus();
        kui_devtools_dispatch_key_event(raw, KUI_C_KEY_DOWN, "b", 0, "KeyB", 0, 0, "b", 0, 0);
        CHECK(key == "b", "keyEventCallback on the focused element");
        kui_devtools_dispatch_ime_event(raw, KUI_C_IME_START, nullptr, 0);
        kui_devtools_dispatch_ime_event(raw, KUI_C_IME_COMMIT, "ok", 0);
        CHECK(committed == "ok", "imeEventCallback");
    }

    // Script engine control (C ABI section 16): values, functions both ways, globals, print, limits.
    {
        auto lua = kui::ScriptEngine::create();
        CHECK(lua != nullptr, "engine for section 16");
        if (lua) {
            const auto npos = kui::String::npos;
            auto r = lua->eval("return 40 + 2");
            CHECK(r.success && r.value.type == kui::ScriptValue::Int && r.value.asInt() == 42,
                  "eval returns its value");
            r = lua->eval("error('boom')");
            CHECK(!r.success && r.error.find("boom") != npos, "eval error text");
            lua->registerFunction("cxx_add", [](const std::vector<kui::ScriptValue>& args) {
                return kui::ScriptValue::from(args.at(0).asInt() + args.at(1).asInt());
            });
            r = lua->eval("return cxx_add(2, 3)");
            CHECK(r.success && r.value.asInt() == 5, "registerFunction");
            lua->registerFunction("cxx_throw", [](const std::vector<kui::ScriptValue>&) -> kui::ScriptValue {
                throw std::runtime_error("cxx says no");
            });
            r = lua->eval("cxx_throw()");
            CHECK(!r.success && r.error.find("cxx says no") != npos,
                  "a throwing C++ function raises a Lua error");
            lua->registerFunction("cxx_apply", [](const std::vector<kui::ScriptValue>& args) {
                return args.at(0).asFunction()({args.at(1)});
            });
            r = lua->eval("return cxx_apply(function(x) return x .. '!' end, 'hi')");
            CHECK(r.success && r.value.asString() == "hi!", "Lua function called from C++");
            lua->setGlobal("cxx_twice", kui::ScriptValue::fromFunction(
                [](const std::vector<kui::ScriptValue>& args) {
                    return kui::ScriptValue::from(args.at(0).asInt() * 2);
                }));
            r = lua->eval("return cxx_twice(21)");
            CHECK(r.success && r.value.asInt() == 42, "C++ function value as a global");
            lua->registerFunction("cxx_make", [](const std::vector<kui::ScriptValue>&) {
                return kui::ScriptValue::fromFunction([](const std::vector<kui::ScriptValue>&) {
                    return kui::ScriptValue::from("made");
                });
            });
            r = lua->eval("return cxx_make()()");
            CHECK(r.success && r.value.asString() == "made", "C++ function returned from a callback");
            lua->setGlobal("g_text", kui::ScriptValue::from("text"));
            lua->setGlobal("g_ud", kui::ScriptValue::fromUserData(&passed));
            CHECK(lua->getGlobal("g_text").asString() == "text" &&
                  lua->getGlobal("g_ud").asUserData() == &passed, "setGlobal / getGlobal");
            lua->eval("function mul(a, b) return a * b end");
            r = lua->callFunction("mul", {kui::ScriptValue::from(6), kui::ScriptValue::from(7)});
            CHECK(r.success && r.value.asInt() == 42, "callFunction");
            r = lua->callFunction("no_such_fn");
            CHECK(!r.success && r.error.find("no_such_fn") != npos, "callFunction on a missing function");
            const auto mul = lua->getGlobal("mul");
            CHECK(mul.type == kui::ScriptValue::Function &&
                  mul.asFunction()({kui::ScriptValue::from(3), kui::ScriptValue::from(4)}).asInt() == 12,
                  "Lua function value from getGlobal");
            {
                std::ofstream("wrapper_eval_file.lua", std::ios::binary) << "return 'from file'";
                r = lua->evalFile("wrapper_eval_file.lua");
                CHECK(r.success && r.value.asString() == "from file", "evalFile");
                std::remove("wrapper_eval_file.lua");
            }
            kui::String printed;
            lua->setPrintHandler([&](const kui::String& message) { printed = message; });
            lua->eval("print('hi', 1)");
            CHECK(printed == "hi\t1", "setPrintHandler");
            lua->setPrintHandler(nullptr);
            lua->eval("print('quiet')");
            CHECK(printed == "hi\t1", "setPrintHandler(nullptr)");
            CHECK(lua->memoryUsageBytes() > 0 && lua->memoryLimitBytes() == 256u * 1024 * 1024 &&
                  lua->instructionLimit() == 100000000u, "default limits");
            lua->setInstructionLimit(100000);
            r = lua->eval("while true do end");
            CHECK(!r.success && r.error.find("instruction limit") != npos, "setInstructionLimit");
            lua->setMemoryLimit(0);
            CHECK(lua->memoryLimitBytes() == SIZE_MAX && lua->instructionLimit() == 100000,
                  "limits read back (no memory limit reads as SIZE_MAX)");
        }
    }

    // Drag-and-drop data (C ABI section 15): an in-page drag driven by injected mouse input.
    {
        kui::WindowConfig dragConfig;
        dragConfig.title = "wrapper-drag";
        dragConfig.width = 640;
        dragConfig.height = 480;
        auto window = kui::Window::create(dragConfig);
        auto* doc = window->document();
        doc->loadHTML(
            "<html><body style='margin:0'>"
            "<div id='src' draggable='true' style='position:absolute;left:10px;top:10px;width:80px;height:80px'>s</div>"
            "<div id='dst' style='position:absolute;left:200px;top:10px;width:80px;height:80px'>d</div>"
            "</body></html>");
        for (int i = 0; i < 5; ++i) kui::Platform::waitEvents(0.01);
        auto* source = doc->getElementById("src");
        auto* target = doc->getElementById("dst");
        int started = 0;
        int drops = 0;
        source->addEventListener("dragstart", [&](kui::Event& e) {
            ++started;
            auto* dt = static_cast<kui::DragEvent&>(e).dataTransfer();
            dt->setData("text/plain", "hello drag");
            dt->setData("application/x-kui", "42");
            dt->setEffectAllowed(kui::EffectAllowed::Copy);
        });
        target->addEventListener("dragover", [](kui::Event& e) {
            e.preventDefault();
            e.dataTransfer()->setDropEffect(kui::DropEffect::Copy);
        });
        kui::String data;
        kui::String missing = "x";
        bool hasMissing = true;
        std::vector<kui::String> types;
        std::vector<kui::String> afterOne;
        std::vector<kui::String> afterAll = {"x"};
        kui::EffectAllowed allowed = kui::EffectAllowed::None;
        kui::DropEffect effect = kui::DropEffect::None;
        target->addEventListener("drop", [&](kui::Event& e) {
            ++drops;
            auto* dt = e.dataTransfer();
            data = dt->getData("text/plain");
            missing = dt->getData("missing/type");
            hasMissing = dt->hasData("missing/type");
            types = dt->types();
            allowed = dt->effectAllowed();
            effect = dt->dropEffect();
            dt->clearData("application/x-kui");
            afterOne = dt->types();
            dt->clearData();
            afterAll = dt->types();
        });
        bool plainHasTransfer = true;
        target->addEventListener("mousedown", [&](kui::Event& e) {
            plainHasTransfer = e.dataTransfer() != nullptr;
        });
        KuiDocument* raw = doc->cHandle();
        auto mouse = [raw](KuiCMouseEventType kind, float x, int clicks) {
            return kui_devtools_dispatch_mouse_event(raw, kind, x, 50, KUI_C_MOUSE_BUTTON_LEFT, 0,
                                                     clicks, 0, 0);
        };
        mouse(KUI_C_MOUSE_PRESSED, 50, 1);
        for (int x = 60; x <= 240; x += 30) mouse(KUI_C_MOUSE_MOVED, static_cast<float>(x), 0);
        mouse(KUI_C_MOUSE_RELEASED, 240, 1);
        CHECK(started == 1 && drops == 1, "in-page drag: dragstart and drop fired");
        CHECK(data == "hello drag" && missing.empty() && !hasMissing, "DataTransfer::getData / hasData");
        CHECK(types == (std::vector<kui::String>{"text/plain", "application/x-kui"}), "DataTransfer::types");
        CHECK(allowed == kui::EffectAllowed::Copy && effect == kui::DropEffect::Copy,
              "effectAllowed / dropEffect read back in drop");
        CHECK(afterOne == std::vector<kui::String>{"text/plain"} && afterAll.empty(),
              "DataTransfer::clearData(format) / clearData()");
        mouse(KUI_C_MOUSE_PRESSED, 240, 1);
        mouse(KUI_C_MOUSE_RELEASED, 240, 1);
        CHECK(!plainHasTransfer, "a plain mouse event has no DataTransfer");
    }

    // Application framework (C ABI section 11): router, data binding, animation, observers.
    {
        kui::WindowConfig frameworkConfig;
        frameworkConfig.title = "wrapper-framework";
        frameworkConfig.width = 640;
        frameworkConfig.height = 480;
        auto window = kui::Window::create(frameworkConfig);
        auto* doc = window->document();
        doc->loadHTML("<html><body><main id='view'></main><p id='label'>old</p></body></html>");
        for (int i = 0; i < 5; ++i) kui::Platform::waitEvents(0.01);

        auto& router = doc->router();
        router.registerView(doc->getElementById("view"));
        kui::RouteDefinition user;
        user.path = "/users/:id";
        user.factory = [](kui::Document* owner, const kui::RouteParams& params) -> kui::RefPtr<kui::Node> {
            auto p = owner->createElement("p");
            p->setAttribute("id", "routed");
            p->setTextContent("user " + params.at("id"));
            return p;
        };
        user.beforeLeave = [](const kui::RouteContext&, const kui::RouteContext& to) {
            return to.path != "/locked";
        };
        user.meta["title"] = "User";
        CHECK(router.addRoute(user), "addRoute(RouteDefinition)");
        CHECK(router.addRoute("/locked", [](kui::Document*, const kui::RouteParams&) { return kui::RefPtr<kui::Node>(); }),
              "addRoute(path, factory)");
        CHECK(!router.addRoute("/locked", [](kui::Document*, const kui::RouteParams&) { return kui::RefPtr<kui::Node>(); }),
              "duplicate route rejected");
        int navigations = 0;
        const auto after = router.onAfterNavigate([&](const kui::RouteContext&) { ++navigations; });
        CHECK(router.push("/users/7?tab=a") && navigations == 1, "push");
        CHECK(router.currentRoute().pattern == "/users/:id" && router.currentParams().at("id") == "7", "currentRoute");
        CHECK(router.currentRoute().queryParams.at("tab") == "a", "query params");
        CHECK(router.currentPath() == "/users/7?tab=a", "Router::currentPath");
        CHECK(router.param("id") == std::optional<kui::String>("7") && !router.param("missing"), "Router::param");
        auto* routed = doc->getElementById("routed");
        CHECK(routed && routed->textContent() == "user 7", "view built by the factory");
        CHECK(!router.push("/locked"), "the route's own beforeLeave blocks");
        CHECK(router.findRoute("/users/:id") && router.findRoute("/users/:id")->meta.at("title") == "User", "findRoute meta");
        CHECK(router.removeRoute("/users/:id"), "removeRoute drops its guards too");
        CHECK(router.push("/locked") && router.historySize() == 2, "guard gone with the route");
        CHECK(router.back() && router.historyIndex() == 0, "back");
        router.removeAfterNavigate(after);
        router.clearRoutes();
        CHECK(router.routeCount() == 0, "clearRoutes");

        auto* label = doc->getElementById("label");
        kui::Observable<int> count(3);
        int changes = 0;
        const auto sub = count.subscribe([&] { ++changes; });
        auto& bindings = doc->bindingManager();
        const auto binding = bindings.bind(label, "textContent", &count);
        CHECK(binding != 0 && label->textContent() == "3", "bind writes right away");
        count = 4;
        count.modify([](int& value) { value += 1; });
        CHECK(count.get() == 5 && changes == 2, "Observable<int> set / modify / get");
        bindings.flush();
        CHECK(label->textContent() == "5", "binding follows");
        CHECK(bindings.bindingCount() == 1, "bindingCount");
        bindings.unbindElement(label);
        CHECK(bindings.bindingCount() == 0, "unbindElement");
        CHECK(count.unsubscribe(sub), "unsubscribe of a live id");
        CHECK(!count.unsubscribe(sub), "unsubscribe of an id that is not live returns false");
        count = 6;
        CHECK(changes == 2, "unsubscribed");
        const auto rebound = bindings.bind(label, "textContent", &count);
        CHECK(rebound != 0 && label->textContent() == "6", "rebind");
        count.unbindAll();
        count = 7;
        bindings.flush();
        CHECK(label->textContent() == "6", "Observable::unbindAll removed the binding");
        bindings.unbind(rebound);
        kui::Observable<kui::String> name("x");
        CHECK(bindings.bind(label, "title", &name) != 0, "bind attribute");
        bindings.unbindAll();

        // Capture-phase listeners and the in-process DevTools calls.
        doc->loadHTML("<html><body><div id='o' style='width:100px;height:50px'><button id='i'>x</button></div></body></html>");
        for (int i = 0; i < 3; ++i) kui::Platform::waitEvents(0.01);
        auto* outer = doc->getElementById("o");
        auto* inner = doc->getElementById("i");
        std::string order;
        outer->addEventListener("probe", [&](kui::Event&) { order += "op "; });
        inner->addEventListener("probe", [&](kui::Event&) { order += "ip "; });
        inner->addEventListener("probe", [&](kui::Event&) { order += "ic "; }, true);
        const auto captureId = outer->addEventListener("probe", [&](kui::Event&) { order += "oc "; }, true);
        inner->dispatchEvent("probe");
        CHECK(order == "oc ic ip op ", "capture listeners run first on the way down");
        outer->removeEventListener("probe", captureId);
        order.clear();
        inner->dispatchEvent("probe");
        CHECK(order == "ic ip op ", "a removed capture listener no longer runs");
        bool handleOk = false;
        outer->addEventListener("handle-probe", [&](kui::Event& event) {
            std::size_t length = 0;
            handleOk = event.cHandle() != nullptr && kui_event_get_type(event.cHandle(), nullptr, 0, &length) == KUI_OK &&
                       length == std::string("handle-probe").size();
        });
        outer->dispatchEvent("handle-probe");
        CHECK(handleOk, "Event::cHandle reaches the kui_event_* functions");

        // T-BUG-C-ABI-DISPATCH-EVENT-DETACHED-ELEMENT: dispatching at an element that is not in
        // the document throws kui::Error(KUI_ERR_INVALID_ARG) and runs no listener.
        {
            auto loose = doc->createElement("div");
            int looseCalls = 0;
            loose->addEventListener("ping", [&](kui::Event&) { ++looseCalls; });
            const auto dispatchStatus = [&] {
                try { loose->dispatchEvent("ping"); } catch (const kui::Error& thrown) { return thrown.status(); }
                return KUI_OK;
            };
            CHECK(dispatchStatus() == KUI_ERR_INVALID_ARG, "dispatchEvent on a never-attached element throws INVALID_ARG");
            CHECK(looseCalls == 0, "the rejected dispatch ran no listener");
            outer->appendChild(loose);
            CHECK(dispatchStatus() == KUI_OK && looseCalls == 1, "dispatchEvent works once the element is attached");
            outer->removeChild(loose.get());
            CHECK(dispatchStatus() == KUI_ERR_INVALID_ARG && looseCalls == 1, "dispatchEvent on a removed element throws INVALID_ARG");
        }

        // T-BUG-CPP-WRAPPER-ADD-EVENT-LISTENER-REJECTS-A-NAMED-LVALUE-CALLABLE: a callable that lives in a
        // variable (lambda, function object, std::function, function pointer) is accepted - an lvalue is copied
        // into the listener, an rvalue is moved - with and without the capture flag, on elements and on the window.
        {
            int named = 0, constNamed = 0, functor = 0, stdFunction = 0, moved = 0, moveOnly = 0;
            struct Counter {
                int* count;
                void operator()(kui::Event&) const { ++*count; }
            };
            auto lambda = [&named](kui::Event&) { ++named; };
            const auto constLambda = [&constNamed](kui::Event&) { ++constNamed; };
            Counter counter{&functor};
            std::function<void(kui::Event&)> wrapped = [&stdFunction](kui::Event&) { ++stdFunction; };
            static int pointerCalls = 0;
            pointerCalls = 0;
            void (*function)(kui::Event&) = [](kui::Event&) { ++pointerCalls; };
            auto captureLambda = [&named](kui::Event&) { ++named; };

            outer->addEventListener("lvalue-probe", lambda);               // lvalue, copied
            outer->addEventListener("lvalue-probe", constLambda);          // const lvalue
            outer->addEventListener("lvalue-probe", counter);              // function object
            outer->addEventListener("lvalue-probe", wrapped);              // std::function
            outer->addEventListener("lvalue-probe", function);             // function pointer
            outer->addEventListener("lvalue-probe", std::move(lambda));    // rvalue, moved
            outer->addEventListener("lvalue-probe", captureLambda, true);  // the capture overload takes lvalues too
            outer->addEventListener("lvalue-probe", [&moved](kui::Event&) { ++moved; });   // temporary
            auto owner = std::make_unique<int>(7);
            outer->addEventListener("lvalue-probe", [&moveOnly, owner = std::move(owner)](kui::Event&) {
                moveOnly += *owner;   // a move-only closure still works as an rvalue
            });
            outer->dispatchEvent("lvalue-probe");
            CHECK(named == 3 && constNamed == 1 && functor == 1 && stdFunction == 1 && pointerCalls == 1 &&
                  moved == 1 && moveOnly == 7,
                  "element listeners from named callables, rvalues and a move-only closure all run");

            // Each registration copies the callable: two listeners made from one stateful lambda keep separate state.
            int lastSeen = 0;
            auto counting = [calls = 0, &lastSeen](kui::Event&) mutable { lastSeen = ++calls; };
            outer->addEventListener("copy-probe", counting);
            outer->addEventListener("copy-probe", counting);
            outer->dispatchEvent("copy-probe");
            outer->dispatchEvent("copy-probe");
            CHECK(lastSeen == 2, "a listener copy has its own state, independent of the variable and of other copies");

            kui::WindowConfig lvalueConfig;
            lvalueConfig.title = "wrapper-lvalue-listener";
            lvalueConfig.width = 200;
            lvalueConfig.height = 120;
            lvalueConfig.visible = false;
            auto lvalueWindow = kui::Window::create(lvalueConfig);
            CHECK(lvalueWindow != nullptr, "window for the lvalue listener test");
            if (lvalueWindow) {
                int windowCalls = 0;
                auto windowHandler = [&windowCalls](kui::Event&) { ++windowCalls; };
                lvalueWindow->addEventListener("close", windowHandler);         // lvalue
                lvalueWindow->addEventListener("close", windowHandler, true);   // lvalue, once
                lvalueWindow->addEventListener("close", [&windowCalls](kui::Event&) { ++windowCalls; });
                CHECK(lvalueWindow->requestClose() && windowCalls == 3,
                      "Window::addEventListener accepts a named lvalue callable");
            }

            // The other callback entry points take std::function / forwarding templates: lvalues work there too.
            int timerCalls = 0, posted = 0;
            auto timerHandler = [&timerCalls] { ++timerCalls; };
            auto postHandler = [&posted] { ++posted; };
            kui::Platform::setTimeout(timerHandler, 1);
            kui::Platform::postToMainThread(postHandler);
            for (int i = 0; i < 100 && (timerCalls == 0 || posted == 0); ++i) kui::Platform::waitEvents(0.01);
            CHECK(timerCalls == 1 && posted == 1,
                  "Platform::setTimeout / postToMainThread accept named lvalue callables");
        }

        const auto model = doc->boxModel("#o");
        CHECK(model && model->size.width >= 0, "Document::boxModel");
        CHECK(!doc->boxModel("#missing"), "boxModel of a missing selector is empty");
        const auto reply = doc->dispatchDevToolsCommand("{\"id\":1,\"method\":\"DOM.getDocument\"}");
        CHECK(reply.find("\"id\":1") != std::string::npos, "Document::dispatchDevToolsCommand");
        doc->dispatchKey(KUI_C_KEY_DOWN, "a", "KeyA");
        doc->dispatchKey(KUI_C_KEY_UP, "a");
        doc->dispatchIme(KUI_C_IME_START);
        doc->dispatchIme(KUI_C_IME_CANCEL);

        // T-BUG-TEXT-CONTROL-INPUT-EVENT-IS-PLAIN-EVENT: a text box's `input` event is an InputEvent
        // (data / inputType / isComposing, as in a browser); a synthetic `input` is a plain event and the three
        // accessors throw KUI_ERR_NOT_SUPPORTED.
        {
            auto field = doc->createElement("input");
            outer->appendChild(field);
            struct Seen {
                int calls = 0;
                kui::EventTypeTag tag = kui::EventTypeTag::Base;
                std::string data, inputType;
                bool composing = false;
                KuiStatus dataStatus = KUI_OK, typeStatus = KUI_OK, composingStatus = KUI_OK;
            } seen;
            const auto statusOf = [](auto&& read) {
                try { read(); } catch (const kui::Error& thrown) { return thrown.status(); }
                return KUI_OK;
            };
            field->addEventListener("input", [&](kui::InputEvent& event) {
                ++seen.calls;
                seen.tag = event.typeTag();
                seen.dataStatus = statusOf([&] { seen.data = event.data(); });
                seen.typeStatus = statusOf([&] { seen.inputType = event.inputType(); });
                seen.composingStatus = statusOf([&] { seen.composing = event.isComposing(); });
            });
            field->focus();
            doc->dispatchKey(KUI_C_KEY_CHAR, "a", "KeyA", 0, "a");
            CHECK(seen.calls == 1 && seen.tag == kui::EventTypeTag::Input && seen.data == "a" &&
                  seen.inputType == "insertText" && !seen.composing,
                  "InputEvent: typing is insertText with the typed character");
            doc->dispatchKey(KUI_C_KEY_DOWN, "Backspace", "Backspace");
            doc->dispatchKey(KUI_C_KEY_UP, "Backspace", "Backspace");
            CHECK(seen.calls == 2 && seen.inputType == "deleteContentBackward" && seen.data.empty(),
                  "InputEvent: Backspace is deleteContentBackward and carries no data");
            doc->dispatchIme(KUI_C_IME_START);
            doc->dispatchIme(KUI_C_IME_UPDATE, "ni");
            CHECK(seen.calls == 3 && seen.inputType == "insertCompositionText" && seen.data == "ni" && seen.composing,
                  "InputEvent: an IME preview is insertCompositionText with isComposing");
            doc->dispatchIme(KUI_C_IME_COMMIT, "ni");
            field->dispatchEvent("input", true, false);
            CHECK(seen.tag == kui::EventTypeTag::Base && seen.dataStatus == KUI_ERR_NOT_SUPPORTED &&
                  seen.typeStatus == KUI_ERR_NOT_SUPPORTED && seen.composingStatus == KUI_ERR_NOT_SUPPORTED,
                  "a synthetic input is a plain event: the InputEvent accessors throw NOT_SUPPORTED");
            outer->removeChild(field.get());
        }
        // T-BUG-C-ABI-KEYBOARD-EVENT-HAS-NO-KEY-CODE-OR-CHAR-CODE: KeyboardEvent::keyCode / charCode / which (values as in a
        // browser); a plain (synthetic) event never reaches a KeyboardEvent listener, the NOT_SUPPORTED case is covered by the C test.
        {
            auto field = doc->createElement("input");
            outer->appendChild(field);
            struct Fields {
                std::string type;
                std::uint32_t keyCode = 0xFFFFFFFFu, charCode = 0xFFFFFFFFu, which = 0xFFFFFFFFu;
            };
            std::vector<Fields> seen;
            for (const char* type : {"keydown", "keypress", "keyup"}) {
                field->addEventListener(type, [&seen, type](kui::KeyboardEvent& event) {
                    seen.push_back({type, event.keyCode(), event.charCode(), event.which()});
                });
            }
            field->focus();
            doc->dispatchKey(KUI_C_KEY_DOWN, "a", "KeyA");
            doc->dispatchKey(KUI_C_KEY_CHAR, "a", "KeyA", 0, "a");
            doc->dispatchKey(KUI_C_KEY_UP, "a", "KeyA");
            doc->dispatchKey(KUI_C_KEY_DOWN, "Enter", "Enter");
            CHECK(seen.size() == 5, "KeyboardEvent: a keydown / keypress / keyup and Enter keydown / keypress");
            if (seen.size() == 5) {
                CHECK(seen[0].type == "keydown" && seen[0].keyCode == 65 && seen[0].charCode == 0 && seen[0].which == 65,
                      "KeyboardEvent: keydown 'a' is key code 65, char code 0, which 65");
                CHECK(seen[1].type == "keypress" && seen[1].keyCode == 97 && seen[1].charCode == 97 && seen[1].which == 97,
                      "KeyboardEvent: keypress 'a' has key code and char code 97");
                CHECK(seen[2].keyCode == 65 && seen[2].charCode == 0, "KeyboardEvent: keyup 'a'");
                CHECK(seen[3].keyCode == 13 && seen[3].charCode == 0 && seen[4].keyCode == 13 && seen[4].charCode == 13,
                      "KeyboardEvent: Enter is 13 on keydown and keypress, char code only on keypress");
            }
            outer->removeChild(field.get());
        }
        int downs = 0;
        inner->addEventListener("mousedown", [&](kui::Event&) { ++downs; });
        const auto innerBox = doc->boxModel("#i");
        if (innerBox) {
            const float x = innerBox->content[0].x + 1, y = innerBox->content[0].y + 1;
            doc->dispatchMouse(KUI_C_MOUSE_PRESSED, x, y, KUI_C_MOUSE_BUTTON_LEFT, 0, 1);
            doc->dispatchMouse(KUI_C_MOUSE_RELEASED, x, y, KUI_C_MOUSE_BUTTON_LEFT, 0, 1);
            CHECK(downs == 1, "Document::dispatchMouse reaches the element");
        }

        doc->loadHTML("<html><head><style>@keyframes p{from{opacity:0}to{opacity:1}}"
                      "#box{animation:p 1s infinite}</style></head><body style='margin:0'>"
                      "<div id='box' title='a' style='width:120px;height:40px'></div></body></html>");
        auto* boxEl = doc->getElementById("box");
        bool animating = false;
        for (int i = 0; i < 100 && !animating; ++i) {
            kui::Platform::waitEvents(0.01);
            animating = doc->animationManager()->hasActiveAnimations(boxEl);
        }
        CHECK(animating && doc->animationManager()->activeAnimationCount() >= 1, "animation state");
        CHECK(!doc->transitionManager()->hasActiveTransitions(boxEl), "no transition");

        std::string oldTitle;
        auto mutation = kui::MutationObserver::create(
            [&](const std::vector<kui::MutationRecord>& records, kui::MutationObserver*) {
                for (const auto& record : records) {
                    if (record.type == kui::MutationRecord::Type::Attributes && record.target.get() == boxEl)
                        oldTitle = record.oldValue;
                }
            });
        kui::MutationObserverInit init;
        init.attributes = true;
        init.attributeOldValue = true;
        mutation->observe(boxEl, init);
        doc->mutationObserverRegistry().registerObserver(mutation.get());
        boxEl->setAttribute("title", "b");
        CHECK(oldTitle == "a", "MutationObserver record");
        doc->mutationObserverRegistry().unregisterObserver(mutation.get());
        int addedType = -1;
        auto childObserver = kui::MutationObserver::create(
            [&](const std::vector<kui::MutationRecord>& records, kui::MutationObserver*) {
                for (const auto& record : records)
                    if (record.type == kui::MutationRecord::Type::ChildList && record.addedNodeType != 0)
                        addedType = record.addedNodeType;
            });
        kui::MutationObserverInit childInit;
        childInit.childList = true;
        childObserver->observe(boxEl, childInit);
        doc->mutationObserverRegistry().registerObserver(childObserver.get());
        boxEl->setTextContent("hello");
        CHECK(addedType == 3, "MutationRecord::addedNodeType reports a text node");
        doc->mutationObserverRegistry().unregisterObserver(childObserver.get());

        float width = 0;
        auto resize = kui::ResizeObserver::create(
            [&](const std::vector<kui::ResizeObserverEntry>& entries, kui::ResizeObserver*) {
                width = entries.back().contentBoxSize.inlineSize;
            });
        resize->observe(boxEl);
        for (int i = 0; i < 100 && width == 0; ++i) kui::Platform::waitEvents(0.01);
        CHECK(width == 120.0f, "ResizeObserver first report");

        // T-BUG-OBSERVER-SPEC-DEVIATIONS: contentRectX / Y follow the native entry (W3C contentRect:
        // the offset inside the padding box, border not included) although the C ABI reports the
        // offset inside the border box. Padding 8/6/4/10 (top/right/bottom/left), border 2/3/5/4.
        {
            auto bordered = doc->createElement("div");
            bordered->setAttribute("style",
                                   "width:160px;height:40px;padding:8px 6px 4px 10px;border-style:solid;"
                                   "border-width:2px 3px 5px 4px;box-sizing:content-box");
            doc->body()->appendChild(bordered);
            kui::ResizeObserverEntry seen;
            bool reported = false;
            auto borderedObserver = kui::ResizeObserver::create(
                [&](const std::vector<kui::ResizeObserverEntry>& entries, kui::ResizeObserver*) {
                    seen = entries.back();
                    reported = true;
                });
            borderedObserver->observe(bordered.get());
            for (int i = 0; i < 100 && !reported; ++i) kui::Platform::waitEvents(0.01);
            CHECK(reported && seen.borderBoxSize.inlineSize == 183.0f && seen.borderBoxSize.blockSize == 59.0f,
                  "ResizeObserver border box size");
            CHECK(reported && seen.contentRectX == 10.0f && seen.contentRectY == 8.0f,
                  "ResizeObserverEntry::contentRectX / Y is the padding offset, border excluded");
            CHECK(reported && seen.contentRectWidth == 160.0f && seen.contentRectHeight == 40.0f,
                  "ResizeObserverEntry::contentRect size");
            bordered->remove();
        }

        int intersecting = -1;
        auto intersection = kui::IntersectionObserver::create(
            [&](const std::vector<kui::IntersectionObserverEntry>& entries, kui::IntersectionObserver*) {
                intersecting = entries.back().isIntersecting ? 1 : 0;
            });
        intersection->observe(boxEl);
        for (int i = 0; i < 100 && intersecting == -1; ++i) kui::Platform::waitEvents(0.01);
        CHECK(intersecting == 1, "IntersectionObserver");

        // Dropping the last reference from inside its own callback is safe.
        auto self = kui::MutationObserver::create(
            [&](const std::vector<kui::MutationRecord>&, kui::MutationObserver*) { mutation.reset(); });
        mutation = self;
        self.reset();
        mutation->observe(boxEl, init);
        boxEl->setAttribute("title", "c");
        CHECK(!mutation, "observer released inside its callback");
        for (int i = 0; i < 5; ++i) kui::Platform::waitEvents(0.01);
    }

    // RefPtr<Document>(window->document()) keeps the document after the window is gone.
    {
        kui::RefPtr<kui::Document> kept;
        {
            kui::WindowConfig keepConfig;
            keepConfig.title = "wrapper-keep-document";
            auto window = kui::Window::create(keepConfig);
            window->document()->loadHTML("<html><body><p id='k'>kept</p></body></html>");
            kept = kui::RefPtr<kui::Document>(window->document());
            CHECK(kept.get() == window->document(), "RefPtr<Document>(raw) shares the window's document");
        }
        CHECK(kept && kept->getElementById("k") && kept->getElementById("k")->textContent() == "kept",
              "document outlives its window");
    }

    // Popups, input picker and game audio (C ABI section 12).
    {
        kui::WindowConfig widgetConfig;
        widgetConfig.title = "wrapper-widgets";
        widgetConfig.width = 640;
        widgetConfig.height = 480;
        auto window = kui::Window::create(widgetConfig);
        auto* doc = window->document();
        doc->loadHTML("<html><body><input id='d' type='date' value='2026-11-16'><input id='c' type='color'>"
                      "<audio id='a'></audio><lottie-player id='l'></lottie-player></body></html>");
        for (int i = 0; i < 5; ++i) kui::Platform::waitEvents(0.01);

        auto& popups = doc->popupManager();
        const auto tip = popups.showTooltip("hello", kui::Rect{10, 10, 50, 20}, kui::PopupPosition::Bottom);
        CHECK(tip != 0 && popups.hasPopupOfType(kui::PopupType::Tooltip), "showTooltip");
        int picked = 0;
        const auto menu = popups.showContextMenu(20, 30, {kui::MenuItem{"Copy", [&] { ++picked; }},
                                                          kui::MenuItem{"", nullptr, false, true}});
        CHECK(menu != 0 && popups.hasPopupOfType(kui::PopupType::ContextMenu), "showContextMenu");
        popups.dismissAll();
        CHECK(!popups.hasActivePopups(), "dismissAll");
        kui::TooltipTheme theme;
        theme.bg = kui::Color(1, 2, 3, 4);
        theme.radius = 5;
        popups.setTooltipTheme(theme);
        CHECK(popups.tooltipTheme().bg == kui::Color(1, 2, 3, 4) && popups.tooltipTheme().radius == 5,
              "tooltip theme");
        popups.setTooltipDelay(200);
        CHECK(popups.tooltipDelay() == 200, "tooltip delay");
        auto* events = doc->eventDispatcher();
        CHECK(events && events == window->eventDispatcher(), "window and document share the event dispatcher");
        CHECK(!events->isDefaultContextMenuEnabled(), "the built-in context menu is off by default");
        events->setDefaultContextMenuEnabled(true);
        CHECK(events->isDefaultContextMenuEnabled(), "default context menu enabled");
        events->setDefaultContextMenuEnabled(false);

        // <kui-context-menu>: right-click opens it; menu-open's relatedTarget is the right-clicked element.
        // Appended to the current page (the picker checks below still use its inputs).
        doc->body()->insertAdjacentHTML("beforeend",
            "<div id='ctx-row' style='position:fixed;left:400px;top:300px;width:120px;height:40px'>row</div>"
            "<kui-context-menu id='ctx-menu' for='ctx-row'><kui-menu-item text='Open'></kui-menu-item></kui-context-menu>");
        for (int i = 0; i < 5; ++i) kui::Platform::waitEvents(0.01);
        auto* ctxMenu = doc->getElementById("ctx-menu");
        std::string related;
        ctxMenu->addEventListener("menu-open", [&](kui::MouseEvent& e) {
            if (auto* element = e.relatedTarget()) related = element->id();
        });
        kui_devtools_dispatch_mouse_event(doc->cHandle(), KUI_C_MOUSE_PRESSED, 420, 310, KUI_C_MOUSE_BUTTON_RIGHT, 0, 1, 0, 0);
        kui_devtools_dispatch_mouse_event(doc->cHandle(), KUI_C_MOUSE_RELEASED, 420, 310, KUI_C_MOUSE_BUTTON_RIGHT, 0, 1, 0, 0);
        CHECK(ctxMenu->hasAttribute("open") && related == "ctx-row", "declarative context menu + relatedTarget");
        ctxMenu->removeAttribute("open");

        // DevTools inspector mode: right-click shows "Inspect Element" (alone: the built-in menu is off); choosing it
        // (the first item, below the 4 px menu padding) calls the callback with the right-clicked element.
        CHECK(!events->isInspectorEnabled(), "the inspector is off by default");
        int inspected = 0;
        std::string inspectedId;
        kui::f32 inspectX = -1, inspectY = -1;
        events->setInspectCallback([&](kui::Element* element, kui::f32 x, kui::f32 y) {
            ++inspected;
            inspectedId = element ? element->id() : "null";
            inspectX = x;
            inspectY = y;
        });
        events->setInspectorEnabled(true);
        CHECK(events->isInspectorEnabled(), "inspector on");
        doc->body()->insertAdjacentHTML("beforeend",
            "<div id='insp-row' style='position:fixed;left:2px;top:2px;width:120px;height:40px;z-index:9999'>insp</div>");
        for (int i = 0; i < 5; ++i) kui::Platform::waitEvents(0.01);
        kui_devtools_dispatch_mouse_event(doc->cHandle(), KUI_C_MOUSE_PRESSED, 10, 10, KUI_C_MOUSE_BUTTON_RIGHT, 0, 1, 0, 0);
        kui_devtools_dispatch_mouse_event(doc->cHandle(), KUI_C_MOUSE_RELEASED, 10, 10, KUI_C_MOUSE_BUTTON_RIGHT, 0, 1, 0, 0);
        CHECK(inspected == 0 && doc->popupManager().hasPopupOfType(kui::PopupType::ContextMenu),
              "inspector on: right-click shows the menu, the callback waits for the item");
        kui_devtools_dispatch_mouse_event(doc->cHandle(), KUI_C_MOUSE_PRESSED, 30, 26, KUI_C_MOUSE_BUTTON_LEFT, 0, 1, 0, 0);
        kui_devtools_dispatch_mouse_event(doc->cHandle(), KUI_C_MOUSE_RELEASED, 30, 26, KUI_C_MOUSE_BUTTON_LEFT, 0, 1, 0, 0);
        CHECK(inspected == 1 && inspectedId == "insp-row" && inspectX == 10 && inspectY == 10,
              "Inspect Element calls the callback with the element and the right-click position");
        events->setInspectCallback(nullptr);
        events->setInspectorEnabled(false);
        CHECK(!events->isInspectorEnabled(), "inspector off");
        doc->popupManager().dismissAll();

        auto& picker = doc->inputPicker();
        auto* date = doc->getElementById("d");
        CHECK(picker.open(date), "InputPicker::open returns true");
        CHECK(picker.isOpen() && picker.mode() == kui::PickerMode::Date && picker.targetInput() == date,
              "InputPicker::open by type");
        CHECK(!picker.open(nullptr), "InputPicker::open(nullptr) returns false");
        CHECK(picker.visibleYear() == 2026 && picker.visibleMonth() == 11, "calendar page");
        picker.setVisibleYearMonth(2027, 3);
        CHECK(picker.visibleMonth() == 3, "setVisibleYearMonth");
        picker.close();
        picker.openColor(doc->getElementById("c"));
        picker.setColorHsv(0, 1, 1);
        CHECK(picker.colorHex() == "#ff0000", "colorHex from HSV");
        picker.commit();
        CHECK(!picker.isOpen(), "commit closes");

        auto& audio = doc->audioManager();
        if (!audio.isAvailable()) {
            CHECK(audio.play("missing.wav") == kui::kInvalidSoundHandle, "no device: play returns 0");
        }
        audio.setGroupVolume(kui::AudioGroup::Music, 0.5f);
        audio.setGroupMuted(kui::AudioGroup::Music, true);
        CHECK(audio.groupVolume(kui::AudioGroup::Music) == 0.5f && audio.isGroupMuted(kui::AudioGroup::Music),
              "audio group state");
        CHECK(audio.activeCount() == 0 && !audio.isPlaying(12345), "audio counts");
        audio.stopAll();

        // Section 13: media / Lottie playback control with the native member names.
        auto* media = doc->getElementById("a");
        media->setLoop(true);
        media->setAutoplay(true);
        CHECK(media->loop() && media->autoplay() && !media->ended(), "media loop / autoplay / ended");
        media->load();
        // HTMLMediaElement.error (MediaError): none until a load fails; a missing file is code 4 (SRC_NOT_SUPPORTED); load() clears it.
        CHECK(media->errorCode() == 0 && media->errorMessage().empty(), "media error is null before any failure");
        if (media->isMediaAvailable()) {
            media->setSrc("kui_wrapper_no_such_clip.wav");
            media->play();  // no metadata yet: play() fetches the resource itself, and the file does not exist
            CHECK(media->errorCode() == 4, "missing media file is MEDIA_ERR_SRC_NOT_SUPPORTED");
            CHECK(media->errorMessage().rfind("MEDIA_ELEMENT_ERROR: Format error", 0) == 0, "MediaError message");
            CHECK(media->networkState() == 3, "failed load leaves NETWORK_NO_SOURCE");
            media->load();
            CHECK(media->errorCode() == 0 && media->errorMessage().empty(), "load() clears the media error");
        }
        auto* lottie = doc->getElementById("l");
        lottie->lottieSetSpeed(2.0f);
        lottie->setLoop(true);
        lottie->seek(0.25);
        CHECK(lottie->speed() == 2.0f && lottie->loop() && lottie->currentPosition() == 0.25 && !lottie->isPlaying(),
              "Lottie speed / loop / seek");
        lottie->stop();
        CHECK(lottie->currentPosition() == 0.0, "Lottie stop rewinds");

        // Section 14: extension and DevTools lifecycle.
        doc->initExtensions("no-such-extension-dir");
        auto* extensions = doc->extensionManager();
        CHECK(extensions && !extensions->loadExtension("./no-such-extension.dll"), "loadExtension of a missing DLL");
        CHECK(extensions && !extensions->unloadExtension("kui-no-such"), "unloadExtension of an unknown tag");
        if (extensions) {
            extensions->startWatching(".");
#if defined(_WIN32)
            CHECK(extensions->isWatching(), "startWatching");
#else
            // Tripwire for T-DEBT-POSIX-EXTENSION-HOT-RELOAD-NOT-IMPLEMENTED: the Linux / macOS core has no
            // directory watcher yet and reports "not watching". When it does, this fails; switch back to the
            // Windows assertion in the same change.
            CHECK(!extensions->isWatching(), "startWatching: POSIX core has no directory watcher yet");
#endif
            extensions->stopWatching();
            CHECK(!extensions->isWatching() && extensions->count() == 0, "stopWatching");
        }
        if (auto* devtools = window->startDevTools(0)) {
            CHECK(devtools->isRunning() && devtools->url().find("token=") != kui::String::npos, "DevTools running");
            // Inspect Element helpers: no client is connected, so the push is accepted and goes nowhere
            // (launchBrowser would open the system browser: only its not-running error path is checked).
            devtools->pushInspectElement(doc->body());
            devtools->pushInspectElement(nullptr);
            devtools->stop();
            CHECK(!devtools->isRunning() && window->devToolsServer() == devtools, "DevTools stopped");
            bool pushThrew = false, launchThrew = false;
            try { devtools->pushInspectElement(doc->body()); } catch (const std::exception&) { pushThrew = true; }
            try { devtools->launchBrowser(); } catch (const std::exception&) { launchThrew = true; }
            CHECK(pushThrew && launchThrew, "a stopped server refuses pushInspectElement / launchBrowser");
        }
    }
    {
        // Before shutdown(): once the platform is down, Linux's waitEvents has no X connection and returns at
        // once without running timers (requestIdle is a zero-delay timer there).
        bool idleRan = false;
        kui::Platform::requestIdle([&] { idleRan = true; });
        for (int i = 0; i < 20 && !idleRan; ++i) kui::Platform::waitEvents(0.01);
        CHECK(idleRan, "Platform::requestIdle runs once the loop is idle");
    }
    // The platform stays up through the windowed sections below; it is shut down just before the listener-cycle
    // section (which brings it up again itself).

    kui::PDFOptions pdf;
    pdf.title = "compile-time PDF surface";
    CHECK(pdf.pageWidth_pt > 0 && pdf.pageHeight_pt > 0, "PDF defaults");

    // Section 9 (3.61.8): tree editing, selectors, serialization, pointer capture.
    auto tree = kui::Document::create();
    tree->loadHTML("<html><body><div id='list' class='box'><p id='a'>A</p><p id='b'>B</p></div>"
                   "<span id='free'>f</span></body></html>");
    auto* box = tree->getElementById("list");
    {
        // Native-style RefPtr(raw) adds a reference: it must share the document's
        // ownership, not start a second owner (T-DEBT-SDK-WRAPPER-REFPTR-RAW-POINTER-DOUBLE-OWNERSHIP).
        kui::RefPtr<kui::Element> held(box);
        kui::RefPtr<kui::Node> asNode(tree->getElementById("a"));
        CHECK(held.get() == box && held.use_count() >= 2, "RefPtr(raw) shares ownership");
        CHECK(asNode && asNode->id() == "a", "RefPtr<Node>(raw)");
    }
    auto* b = tree->getElementById("b");
    auto freebie = tree->querySelectorAll("#free").front();  // shared_ptr held by the document state
    CHECK(box->insertBefore(freebie, b) == freebie.get(), "insertBefore returns the child");
    CHECK(b->previousElementSibling() == freebie.get(), "insertBefore order");
    auto replacement = tree->createElement("em");
    CHECK(box->replaceChild(replacement, b) == replacement.get(), "replaceChild");
    CHECK(box->childElementCount() == 3, "replaceChild keeps the count");
    auto copy = box->cloneNode(true);
    CHECK(copy && copy->childElementCount() == 3 && copy->parentElement() == nullptr,
          "deep cloneNode is detached with children");
    CHECK(box->matches("div.box") && !box->matches("span"), "matches");
    CHECK(tree->getElementById("a")->closest(".box") == box, "closest");
    CHECK(tree->getElementById("a")->outerHTML().find("id=\"a\"") != kui::String::npos, "outerHTML");
    CHECK(box->computedStylePropertyValue("display") == "block", "computedStylePropertyValue");
    CHECK(box->computedStylePropertyValue("no-such-property").empty(), "unknown property is empty");
    box->insertAdjacentHTML("beforeend", "<i id='tail'>t</i>");
    CHECK(box->lastElementChild()->id() == "tail", "insertAdjacentHTML");
    tree->getElementById("a")->appendText(" more");
    CHECK(tree->getElementById("a")->textContent() == "A more", "appendText");
    auto* a = tree->getElementById("a");
    a->setPointerCapture(1);
    CHECK(a->hasPointerCapture(1), "setPointerCapture");
    a->releasePointerCapture(1);
    CHECK(!a->hasPointerCapture(1), "releasePointerCapture");
    CHECK(!a->hasFocus(), "element hasFocus");
    CHECK(tree->getElementsByTagName("p").size() == 1, "getElementsByTagName");
    CHECK(tree->getElementsByClassName("box").size() == 1, "getElementsByClassName");

    // 表单控件的当前状态（与内容属性 value="…" 的初值区分开）
    tree->loadHTML(
        "<html><body><input id='name' type='text' value='initial'>"
        "<select id='size'><option value='s'>S</option><option value='m' selected>M</option>"
        "<option value='l'>L</option></select><input id='agree' type='checkbox'>"
        "<progress id='prog' value='3' max='10'></progress><div id='plain' value='attr'></div></body></html>");
    auto* name = tree->getElementById("name");
    CHECK(name->value() == "initial", "form value starts at the initial value");
    name->setValue("Ada");
    CHECK(name->value() == "Ada", "form value is the current value");
    CHECK(name->getAttribute("value") == "initial", "content attribute keeps the initial value");
    auto* size = tree->getElementById("size");
    CHECK(size->selectedIndex() == 1, "select starts at the selected option");
    size->setSelectedIndex(2);
    CHECK(size->value() == "l", "select value follows the selected index");
    auto* agree = tree->getElementById("agree");
    CHECK(!agree->checked(), "checkbox starts unchecked");
    agree->setChecked(true);
    CHECK(agree->checked(), "checkbox checked");
    auto* prog = tree->getElementById("prog");
    prog->setValue("7.5");
    CHECK(prog->value() == "7.5", "progress value");
    bool rejected = false;
    try { prog->setValue("abc"); } catch (const kui::Error&) { rejected = true; }
    CHECK(rejected, "non-numeric progress value rejected");
    auto* plain = tree->getElementById("plain");
    CHECK(plain->value() == "attr", "elements without a value state fall back to the attribute");
    plain->setValue("x");
    CHECK(plain->getAttribute("value") == "x", "setValue on such elements writes the attribute");
    bool notSupported = false;
    try { (void)name->selectedIndex(); } catch (const kui::Error&) { notSupported = true; }
    CHECK(notSupported, "a text input has no selected index");

    // 宿主集成：基准路径、脚本定时器、控制台与诊断（没有窗口的文档：渲染 DPR 没有渲染器）
    tree->setBasePath("assets/pages/");
    CHECK(tree->basePath() == "assets/pages/", "base path read back");
    KuiStatus dpr_status = KUI_OK;
    try { tree->setRenderDevicePixelRatio(1.0f); } catch (const kui::Error& thrown) { dpr_status = thrown.status(); }
    CHECK(dpr_status == KUI_ERR_NOT_SUPPORTED, "no renderer without a window");
    if (auto timers = kui::ScriptEngine::create()) {
        timers->bindDocument(tree.get());
        CHECK(timers->eval("host_timer_fired = false; setTimeout(function() host_timer_fired = true end, 50)", "timers").success,
              "schedule a timer");
        timers->tickTimers(0.0);
        CHECK(!timers->getGlobal("host_timer_fired").asBool(), "the timer has not fired yet");
        timers->tickTimers(100.0);
        CHECK(timers->getGlobal("host_timer_fired").asBool(), "the timer fires on the later tick");
        CHECK(timers->lastError().empty(), "lastError is empty after a successful run");
        CHECK(!timers->eval("error('boom')", "failing").success, "a failing script");
        CHECK(timers->lastError().find("boom") != std::string::npos, "ScriptEngine::lastError");
        timers->unbindDocument();
    }
    {
        const KuiVersion version = kui::Platform::runtimeVersion();
        CHECK(version.major == KUI_C_API_VERSION_MAJOR && version.minor >= KUI_C_API_VERSION_MINOR, "Platform::runtimeVersion");
    }
    {
        auto& console = kui::Console::instance();
        console.setEnabled(true);
        console.setStderrOutput(false);
        console.setMinLevel(kui::LogLevel::Debug);
        kui::StackTrace::Config stack;
        stack.outputMode = kui::StackTrace::WriteToStderr;
        (void)kui::StackTrace::install(stack);
        kui::StackTrace::uninstall();
        (void)kui::CrashReporter::install();  // false when crashpad_handler is missing
        kui::CrashReporter::uninstall();
        KuiStatus ime = KUI_OK;
        try { kui::Platform::disableIme(); } catch (const kui::Error& thrown) { ime = thrown.status(); }
        CHECK(ime == KUI_OK || ime == KUI_ERR_NOT_SUPPORTED, "disableIme");
    }

    // T-BUG-WIN32-FILE-DIALOGS-...: the multi-selection Open dialog is part of the surface (the dialogs are modal, so
    // they are driven by tests/platform/test_file_dialogs_win32.cpp and the platform tour's verifier case).
    {
        std::vector<kui::String> (*openFiles)(const kui::Platform::FileDialogOptions&) = &kui::Platform::openFilesDialog;
        CHECK(openFiles != nullptr, "Platform::openFilesDialog exists");
    }

    // T-BUG-CPP-WRAPPER-PLATFORM-PRIMARY-MONITOR-RETURNS-AN-EMPTY-NAME: primaryMonitor() reports the monitor's name, the
    // same one the monitor list has for the primary entry (it used to be an empty string).
    {
        const auto primary = kui::Platform::primaryMonitor();
        CHECK(!primary.name.empty(), "Platform::primaryMonitor has a name");
        bool matched = true;
        for (const auto& listed : kui::Platform::monitors()) {
            if (listed.isPrimary && listed.name != primary.name) matched = false;
        }
        CHECK(primary.isPrimary && matched, "primaryMonitor's name matches the primary entry of monitors()");
    }

    // Window::requestClose (T-BUG-WINDOW-CLOSE-API-DOES-NOT-DISPATCH-THE-CANCELABLE-CLOSE-EVENT-OR-ONCLOSE-VETO):
    // the same decision as the system's close request - the cancelable "close" event, preventDefault vetoes -
    // while close() stays the forced close.
    {
        kui::WindowConfig closeConfig;
        closeConfig.title = "wrapper-request-close";
        closeConfig.width = 240;
        closeConfig.height = 160;
        closeConfig.visible = false;
        auto window = kui::Window::create(closeConfig);
        CHECK(window != nullptr, "request-close window");
        if (window) {
            kui::Window* self = window.get();
            int closeEvents = 0;
            bool veto = true;
            bool nestedClosed = true;
            bool reenter = false;
            window->addEventListener("close", [&](kui::Event& event) {
                ++closeEvents;
                if (reenter) nestedClosed = self->requestClose();
                if (veto) event.preventDefault();
            });
            CHECK(!window->requestClose(), "a preventDefault in the close listener vetoes requestClose");
            CHECK(closeEvents == 1 && !window->shouldClose(), "a vetoed request leaves the window open");
            veto = false;
            reenter = true;
            CHECK(window->requestClose(), "an unvetoed requestClose closes the window");
            CHECK(closeEvents == 2 && window->shouldClose(), "the close listener ran once more, the window is closing");
            CHECK(!nestedClosed, "requestClose from inside the close listener does not recurse");
        }
        auto forced = kui::Window::create(closeConfig);
        if (forced) {
            int closeEvents = 0;
            forced->addEventListener("close", [&](kui::Event& event) { ++closeEvents; event.preventDefault(); });
            forced->close();
            CHECK(closeEvents == 0 && forced->shouldClose(), "close() is forced: no close event, cannot be vetoed");
        }
    }

    // Canvas 2D (C ABI section 20): the Wrapper's CanvasRenderingContext2D with the native names.
    {
        kui::WindowConfig canvasConfig;
        canvasConfig.title = "wrapper-canvas2d";
        canvasConfig.width = 320;
        canvasConfig.height = 240;
        canvasConfig.visible = false;
        auto window = kui::Window::create(canvasConfig);
        CHECK(window != nullptr, "canvas window");
        if (window) {
            auto* doc = window->document();
            doc->loadHTML("<html><body><canvas id='c' width='16' height='8'></canvas><div id='d'></div></body></html>");
            auto* canvas = doc->getElementById("c");
            CHECK(canvas && canvas->canvasWidth() == 16 && canvas->canvasHeight() == 8, "canvas backing size");
            bool notCanvas = false;
            try { doc->getElementById("d")->context2D(); } catch (const kui::Error& e) { notCanvas = e.status() == KUI_ERR_INVALID_ARG; }
            CHECK(notCanvas, "context2D on a <div> throws INVALID_ARG");
            kui::CanvasRenderingContext2D* ctx = canvas ? canvas->context2D() : nullptr;
            CHECK(ctx != nullptr && ctx == canvas->context2D(), "one context per canvas, the same pointer each time");
            if (ctx) {
                CHECK(ctx->width() == 16 && ctx->height() == 8, "context size");
                // rectangles and the two ways to set a color
                CHECK(ctx->setFillStyle("#ff0000"), "setFillStyle accepts a CSS color");
                CHECK(!ctx->setFillStyle("not a color"), "setFillStyle reports a color that does not parse");
                ctx->fillRect(0, 0, 4, 4);
                ctx->setFillColor(kui::Color(0, 0, 255, 255));
                ctx->fillRect(4, 0, 4, 4);
                auto pixels = ctx->getImageData(0, 0, 8, 4);
                CHECK(pixels.width == 8 && pixels.height == 4 && pixels.data.size() == 8 * 4 * 4, "getImageData size");
                CHECK(pixels.data[0] == 255 && pixels.data[1] == 0 && pixels.data[2] == 0 && pixels.data[3] == 255, "red pixel");
                CHECK(pixels.data[16] == 0 && pixels.data[18] == 255 && pixels.data[19] == 255, "blue pixel");
                // errors the C ABI reports throw; values the HTML spec ignores are not silently ignored here
                bool nan = false;
                try { ctx->fillRect(std::nanf(""), 0, 1, 1); } catch (const kui::Error& e) { nan = e.status() == KUI_ERR_INVALID_ARG; }
                CHECK(nan, "NaN throws kui::Error(INVALID_ARG)");
                // gradient (the context keeps its own reference)
                auto gradient = kui::CanvasGradient::createLinear(0, 0, 16, 0);
                gradient->addColorStop(0, kui::Color(255, 0, 0));
                gradient->addColorStop(1, kui::Color(0, 0, 255));
                ctx->setFillGradient(gradient);
                gradient.reset();
                ctx->clearRect(0, 0, 16, 8);
                ctx->fillRect(0, 0, 16, 8);
                auto row = ctx->getImageData(0, 4, 16, 1);
                CHECK(row.data[0] > 230 && row.data[2] < 25 && row.data[15 * 4] < 25 && row.data[15 * 4 + 2] > 230,
                      "linear gradient runs red to blue");
                // Path2D collects verbs locally and hands them over in one call
                ctx->setFillColor(kui::Color(0, 255, 0));
                auto path = kui::CanvasPath2D::create();
                path->rect(1, 1, 3, 3);
                path->moveTo(10, 1);
                path->lineTo(14, 1);
                path->lineTo(12, 5);
                path->closePath();
                ctx->clearRect(0, 0, 16, 8);
                ctx->fill(*path);
                auto filled = ctx->getImageData(0, 0, 16, 8);
                CHECK(filled.data[(2 * 16 + 2) * 4 + 1] == 255 && filled.data[(6 * 16 + 6) * 4 + 3] == 0, "Path2D fill");
                auto bad = kui::CanvasPath2D::create();
                bad->arc(5, 5, -1, 0, 1);
                bool negativeRadius = false;
                try { ctx->fill(*bad); } catch (const kui::Error& e) { negativeRadius = e.status() == KUI_ERR_INVALID_ARG; }
                CHECK(negativeRadius, "a bad verb shows up when the path is used");
                CHECK(kui::CanvasPath2D::fromSVG("M 0 0 L 4 0 L 4 4 Z") != nullptr, "fromSVG");
                CHECK(kui::CanvasPath2D::fromSVG("M 0 0 L 4") != nullptr, "fromSVG never returns null, like the native one");
                CHECK(!kui::CanvasPath2D::create()->addSVG("M 0 0 L 4"), "addSVG reports data that does not parse");
                // roundRect with four corner radii
                ctx->clearRect(0, 0, 16, 8);
                ctx->setFillColor(kui::Color(255, 0, 0));
                ctx->beginPath();
                ctx->roundRect(0, 0, 16, 8, kui::CanvasCornerRadii{4, 0, 0, 0});
                ctx->fill();
                auto corners = ctx->getImageData(0, 0, 16, 8);
                CHECK(corners.data[3] == 0 && corners.data[15 * 4 + 3] == 255, "roundRect rounds only the top-left corner");
                // transform
                ctx->resetTransform();
                ctx->translate(2, 3);
                auto matrix = ctx->getTransform();
                CHECK(matrix && matrix->e == 2 && matrix->f == 3, "getTransform");
                ctx->resetTransform();
                // text
                CHECK(ctx->setFont("bold 16px sans-serif"), "setFont");
                CHECK(!ctx->setFont("nonsense"), "setFont reports a font that does not parse");
                auto metrics = ctx->measureText("MMMM");
                CHECK(metrics.width > 10 && metrics.fontBoundingBoxAscent > 0, "measureText");
                // images: from pixels (copied) and onto the canvas
                kui::CanvasImageData tiny(2, 1);
                tiny.data = {255, 255, 0, 255, 0, 255, 255, 255};
                auto bitmap = kui::CanvasImageBitmap::fromImageData(tiny);
                CHECK(bitmap && bitmap->width() == 2 && bitmap->height() == 1, "bitmap from image data");
                ctx->clearRect(0, 0, 16, 8);
                ctx->setImageSmoothingEnabled(false);
                ctx->drawImage(*bitmap, 3, 2);
                auto drawn = ctx->getImageData(3, 2, 2, 1);
                CHECK(drawn.data[0] == 255 && drawn.data[1] == 255 && drawn.data[2] == 0 && drawn.data[5] == 255, "drawImage");
                CHECK(kui::CanvasImageBitmap::fromFile(*ctx, "no/such/file.png") == nullptr,
                      "fromFile returns null for a missing file");
                // put / get a block back unchanged; a shadow set and cleared
                ctx->putImageData(tiny, 8.0f, 4.0f);
                auto back = ctx->getImageData(8, 4, 2, 1);
                CHECK(back.data == tiny.data, "putImageData / getImageData round trip");
                ctx->setShadow(0, 4, 0, kui::Color(0, 0, 0));
                ctx->setShadow(0, 0, 0, kui::Color(0, 0, 0, 0));
                // resizing the canvas clears it
                canvas->setCanvasSize(8, 8);
                CHECK(ctx->width() == 8 && ctx->height() == 8, "setCanvasSize");
                CHECK(ctx->getImageData(0, 0, 1, 1).data[3] == 0, "resizing clears the bitmap");
                // second part (patterns, filters, hit tests, path copies, element / encoded images, offscreen, getters)
                ctx->reset();
                CHECK(ctx->lineWidth() == 1 && ctx->lineCap() == kui::CanvasLineCap::Butt && ctx->globalAlpha() == 1 &&
                          ctx->font() == "10px sans-serif" && ctx->fillStyle() == "#000000" && ctx->filter() == "none" &&
                          ctx->imageSmoothingEnabled() && ctx->textAlign() == kui::CanvasTextAlign::Start,
                      "state getters: defaults");
                ctx->setLineDash({1, 2, 3});
                ctx->setShadowBlur(3);
                ctx->setShadowOffsetX(2);
                ctx->setShadowColor(kui::Color(1, 2, 3, 4));
                ctx->setShadowOffsetY(-1);
                CHECK(ctx->lineDash().size() == 6 && ctx->lineDash()[3] == 1, "lineDash reads back doubled");
                CHECK(ctx->shadowBlur() == 3 && ctx->shadowOffsetX() == 2 && ctx->shadowOffsetY() == -1 &&
                          ctx->shadowColor() == kui::Color(1, 2, 3, 4),
                      "the four shadow setters keep each other's values");
                ctx->reset();
                kui::CanvasImageData redTile(2, 2);
                for (int i = 0; i < 4; ++i) { redTile.data[i * 4] = 255; redTile.data[i * 4 + 3] = 255; }
                auto pattern = kui::CanvasPattern::fromBitmap(kui::CanvasImageBitmap::fromImageData(redTile), kui::CanvasRepetition::Repeat);
                CHECK(pattern != nullptr, "CanvasPattern::fromBitmap");
                ctx->setFillPattern(pattern);
                pattern.reset();
                CHECK(ctx->fillStyle() == "[CanvasPattern]", "fillStyle reads [CanvasPattern]");
                ctx->fillRect(0, 0, 8, 8);
                auto tiled = ctx->getImageData(7, 7, 1, 1);
                CHECK(tiled.data[0] == 255 && tiled.data[3] == 255, "pattern fill");
                ctx->reset();
                ctx->setFilter("grayscale(1)");
                CHECK(ctx->filter() == "grayscale(1)", "filter reads back");
                ctx->setFillColor(kui::Color(255, 0, 0));
                ctx->fillRect(0, 0, 4, 4);
                auto gray = ctx->getImageData(1, 1, 1, 1);
                CHECK(gray.data[0] >= 52 && gray.data[0] <= 56 && gray.data[1] == gray.data[0], "grayscale filter");
                ctx->reset();
                ctx->beginPath();
                ctx->rect(0, 0, 4, 4);
                CHECK(ctx->isPointInPath(2, 2) && !ctx->isPointInPath(6, 6), "isPointInPath");
                ctx->setLineWidth(2);
                CHECK(ctx->isPointInStroke(4, 2) && !ctx->isPointInStroke(2, 2), "isPointInStroke");
                auto square = kui::CanvasPath2D::create();
                square->rect(0, 0, 4, 4);
                auto twice = kui::CanvasPath2D::clone(*square);
                twice->addPath(*square, kui::CanvasMatrix{1, 0, 0, 1, 6, 0});
                CHECK(ctx->isPointInPath(*twice, 7, 1) && !ctx->isPointInPath(*square, 7, 1), "clone / addPath with a transform");
                twice->rect(0, 5, 1, 1);  // added after clone: only in the copy
                CHECK(ctx->isPointInPath(*twice, 0.5f, 5.5f, kui::CanvasFillRule::EvenOdd), "a path with pending verbs is flushed for the test");
                CHECK(ctx->isPointInStroke(*square, 4, 2), "isPointInStroke(path)");
                // encoded bytes: a 1 x 1 24-bit BMP, blue
                const kui::u8 bmp[58] = {'B', 'M', 58, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0,
                                         1, 0, 24, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                         255, 0, 0, 0};
                auto encoded = kui::CanvasImageBitmap::fromEncoded(bmp, sizeof bmp);
                CHECK(encoded && encoded->width() == 1 && encoded->height() == 1, "fromEncoded");
                const kui::u8 junk[4] = {1, 2, 3, 4};
                CHECK(kui::CanvasImageBitmap::fromEncoded(junk, sizeof junk) == nullptr, "fromEncoded: junk is null");
                ctx->reset();
                if (encoded) ctx->drawImage(*encoded, 0, 0);
                auto blue = ctx->getImageData(0, 0, 1, 1);
                CHECK(blue.data[2] == 255 && blue.data[0] == 0 && blue.data[3] == 255, "drawImage of the decoded BMP");
                // element sources: a snapshot of the canvas, drawn onto itself
                auto snapshot = kui::CanvasImageBitmap::fromElement(*canvas);
                CHECK(snapshot && snapshot->width() == 8, "fromElement(<canvas>)");
                CHECK(kui::CanvasImageBitmap::fromElement(*doc->getElementById("d")) == nullptr, "fromElement(<div>) is null");
                CHECK(kui::CanvasPattern::fromElement(doc->getElementById("d"), kui::CanvasRepetition::Repeat) == nullptr,
                      "CanvasPattern::fromElement(<div>) is null");
                ctx->drawElement(*canvas, 4, 4);
                auto copied = ctx->getImageData(4, 4, 1, 1);
                CHECK(copied.data[2] == 255 && copied.data[3] == 255, "drawElement at (4, 4), natural size");
                ctx->drawElement(*canvas, 0, 0, 1, 1, 6, 0, 2, 2);
                CHECK(ctx->getImageData(7, 1, 1, 1).data[2] == 255, "drawElement with a source rectangle");
                bool divThrows = false;
                try { ctx->drawElement(*doc->getElementById("d"), 0, 0); } catch (const kui::Error& e) { divThrows = e.status() == KUI_ERR_INVALID_ARG; }
                CHECK(divThrows, "drawElement(<div>) throws INVALID_ARG");
                // offscreen canvas
                {
                    kui::OffscreenCanvas offscreen(4, 2);
                    auto* octx = offscreen.context2D();
                    CHECK(octx && offscreen.width() == 4 && offscreen.height() == 2 && octx->width() == 4, "OffscreenCanvas size");
                    octx->setFillColor(kui::Color(0, 255, 0));
                    octx->fillRect(0, 0, 4, 2);
                    octx->setLineWidth(5);
                    auto snap = kui::CanvasImageBitmap::fromOffscreen(offscreen);
                    CHECK(snap && snap->width() == 4 && octx->getImageData(1, 1, 1, 1).data[1] == 255, "fromOffscreen keeps the canvas");
                    auto moved = offscreen.transferToImageBitmap();
                    CHECK(moved && octx->getImageData(1, 1, 1, 1).data[3] == 0 && octx->lineWidth() == 1,
                          "transferToImageBitmap clears the canvas and resets the state");
                    offscreen.setSize(6, 3);
                    CHECK(offscreen.width() == 6 && offscreen.context2D() == octx && octx->height() == 3, "setSize keeps the context object");
                    ctx->reset();
                    ctx->drawImage(*snap, 0, 0);
                    CHECK(ctx->getImageData(3, 1, 1, 1).data[1] == 255, "an offscreen snapshot drawn on the canvas");
                }
                bool emptyThrows = false;
                try { kui::OffscreenCanvas none(0, 1); } catch (const kui::Error& e) { emptyThrows = e.status() == KUI_ERR_INVALID_ARG; }
                CHECK(emptyThrows, "OffscreenCanvas(0, 1) throws INVALID_ARG");
            }
        }
    }

    // Native GL canvas (C ABI section 21): Windows with a GPU renderer can have one; everywhere else
    // createNativeGL is null and the canvas stays free for 2D. GL calls come from getProcAddress.
    {
        kui::WindowConfig glConfig;
        glConfig.title = "wrapper-native-gl";
        glConfig.width = 320;
        glConfig.height = 240;
        glConfig.visible = false;
        auto window = kui::Window::create(glConfig);
        CHECK(window != nullptr, "native GL window");
        if (window) {
            auto* doc = window->document();
            doc->loadHTML("<html><body><canvas id='gl' width='32' height='16'></canvas>"
                          "<canvas id='other' width='8' height='8'></canvas></body></html>");
            auto* canvas = doc->getElementById("gl");
            CHECK(!kui::NativeGLCanvas::isSupported(nullptr), "isSupported(nullptr) is false");
            const bool supported = kui::NativeGLCanvas::isSupported(window.get());
            bool notCanvas = false;
            try { doc->body()->createNativeGL(kui::NativeGLCanvasOptions()); } catch (const kui::Error& e) { notCanvas = e.status() == KUI_ERR_INVALID_ARG; }
            CHECK(notCanvas, "createNativeGL on a <body> throws INVALID_ARG");
            kui::NativeGLCanvasOptions options;
            options.depthStencil = true;
            kui::NativeGLCanvas* gl = canvas ? canvas->createNativeGL(options) : nullptr;
            if (!supported) {
                CHECK(gl == nullptr && canvas->nativeGL() == nullptr, "no native GL here: null, not an exception");
                CHECK(canvas->context2D() != nullptr, "the canvas is still free for 2D");
            } else {
                CHECK(gl != nullptr && gl == canvas->nativeGL() && gl == canvas->createNativeGL(options),
                      "one native GL context per canvas, the same pointer each time");
                CHECK(gl && gl->canvasElement() == canvas && gl->options().depthStencil, "canvasElement / options");
                CHECK(canvas->context2D() == nullptr, "a native GL canvas takes no 2D context");
                if (gl) {
                    using ClearColor = void(KUI_TEST_GLCALL*)(float, float, float, float);
                    using Clear = void(KUI_TEST_GLCALL*)(unsigned);
                    using ReadPixels = void(KUI_TEST_GLCALL*)(int, int, int, int, unsigned, unsigned, void*);
                    auto clearColor = reinterpret_cast<ClearColor>(gl->getProcAddress("glClearColor"));
                    auto clear = reinterpret_cast<Clear>(gl->getProcAddress("glClear"));
                    auto readPixels = reinterpret_cast<ReadPixels>(gl->getProcAddress("glReadPixels"));
                    CHECK(clearColor && clear && readPixels, "GL functions through getProcAddress");
#if defined(_WIN32)
                    CHECK(gl->getProcAddress("glThisDoesNotExist") == nullptr, "an unknown GL function is null");
#else
                    // GLX: glXGetProcAddress may hand back a dispatch stub for any name (glvnd / Mesa do; kui_c.h
                    // section 21), so null and non-null are both right there -- only an exception would be wrong.
                    bool unknownThrew = false;
                    try { (void)gl->getProcAddress("glThisDoesNotExist"); } catch (const kui::Error&) { unknownThrew = true; }
                    CHECK(!unknownThrew, "an unknown GL function: null or a GLX stub, never an exception");
#endif

                    kui::NativeGLInfo info;
                    CHECK(gl->info(&info) && !info.glVersion.empty() && info.maxTextureSize >= 1024, "info");
                    CHECK(gl->hasContext() && gl->width() == 32 && gl->height() == 16 && gl->contextGeneration() == 1,
                          "size and generation of a fresh context");

                    int draws = 0;
                    bool nested = true, inFrameInside = false;
                    kui::NativeGLFrame lastFrame;
                    unsigned char pixel[4] = {9, 9, 9, 9};
                    float color[4] = {0, 1, 0, 1};
                    gl->setDrawCallback([&](kui::NativeGLCanvas& self, const kui::NativeGLFrame& frame) {
                        ++draws;
                        lastFrame = frame;
                        inFrameInside = self.inFrame();
                        nested = self.beginFrame();
                        clearColor(color[0], color[1], color[2], color[3]);
                        clear(0x4000u);
                        readPixels(1, 1, 1, 1, 0x1908u, 0x1401u, pixel);  // GL_RGBA, GL_UNSIGNED_BYTE
                    });
                    auto pump = [&](int frames) {
                        for (int i = 0; i < frames; ++i) {
                            window->processFrame();
                            kui::Platform::waitEvents(0.004);
                        }
                    };
                    pump(4);
                    CHECK(draws == 0, "no request, no callback");
                    gl->requestFrame();
                    pump(6);
                    CHECK(draws == 1, "requestFrame: one callback");
                    CHECK(lastFrame.width == 32 && lastFrame.height == 16 && lastFrame.framebuffer != 0 &&
                          lastFrame.originBottomLeft && lastFrame.contextGeneration == 1, "frame description");
                    CHECK(inFrameInside && !nested, "inFrame inside the callback; beginFrame there is refused");
                    CHECK(pixel[0] == 0 && pixel[1] == 255 && pixel[2] == 0 && pixel[3] == 255, "the callback drew green");
                    pump(4);
                    CHECK(draws == 1, "a one-shot request does not repeat");

                    gl->setContinuous(true);
                    pump(8);
                    CHECK(gl->continuous() && draws >= 4, "continuous mode: a callback every frame");
                    gl->setContinuous(false);
                    pump(2);
                    const int afterOff = draws;
                    pump(5);
                    CHECK(draws == afterOff, "continuous off: callbacks stop");

                    // explicit mode
                    kui::NativeGLFrame f;
                    CHECK(!gl->endFrame(), "endFrame without beginFrame is false");
                    CHECK(gl->beginFrame(&f) && gl->inFrame() && f.width == 32, "beginFrame");
                    CHECK(!gl->beginFrame(), "no nesting");
                    clearColor(0, 0, 1, 1);
                    clear(0x4000u);
                    CHECK(gl->endFrame() && !gl->inFrame(), "endFrame");
                    {
                        std::vector<kui::u8> rgba(32 * 16 * 4);
                        CHECK(gl->readPixels(rgba.data()), "readPixels");
                        CHECK(!gl->readPixels(nullptr), "readPixels(nullptr) is false");
                        const std::size_t at = (3 * 32 + 5) * 4;  // GL row order, but the fill is uniform
                        CHECK(rgba[at] == 0 && rgba[at + 1] == 0 && rgba[at + 2] == 255 && rgba[at + 3] == 255,
                              "readPixels returns what beginFrame / endFrame drew (blue, RGBA)");
                    }

                    // size and events
                    std::vector<kui::NativeGLEvent> events;
                    kui::u32 eventW = 0, eventH = 0;
                    gl->setEventCallback([&](kui::NativeGLCanvas&, kui::NativeGLEvent e, kui::u32 w, kui::u32 h) {
                        events.push_back(e);
                        eventW = w;
                        eventH = h;
                    });
                    canvas->setCanvasSize(64, 32);
                    CHECK(gl->width() == 64 && gl->height() == 32 && canvas->canvasWidth() == 64, "the bitmap follows setCanvasSize");
                    CHECK(events.size() == 1 && events[0] == kui::NativeGLEvent::Resized && eventW == 64 && eventH == 32,
                          "Resized with the new size");
                    gl->resize(48, 24);
                    CHECK(gl->width() == 48 && events.size() == 2, "resize");

                    // exceptions in callbacks never unwind into KUI
                    gl->setDrawCallback([](kui::NativeGLCanvas&, const kui::NativeGLFrame&) { throw std::runtime_error("boom"); });
                    gl->requestFrame();
                    pump(4);
                    CHECK(true, "a throwing draw callback is swallowed");
                    gl->setDrawCallback({});
                    gl->setEventCallback({});
                }
                // another canvas gets its own context; auto_size and MSAA options are accepted
                kui::NativeGLCanvasOptions autoOptions;
                autoOptions.autoSize = true;
                autoOptions.msaaSamples = 4;
                auto* other = doc->getElementById("other");
                kui::NativeGLCanvas* otherGl = other ? other->createNativeGL(autoOptions) : nullptr;
                CHECK(otherGl != nullptr && otherGl != gl, "another canvas, another context");
            }
        }
    }

    // Every section that creates a window goes above this line. Linux cannot create a window once the platform is
    // shut down (no X display: Window::create throws); Windows happens to allow it, so a windowed section placed
    // below would pass on Windows and abort the test on Linux (macOS is not relied on either way).
    kui::Platform::shutdown();

    // Element listeners must not keep the document alive (T-BUG-WRAPPER-ELEMENT-LISTENER-KEEPS-DOCUMENT-STATE-ALIVE-
    // REFERENCE-CYCLE): once the window and every document wrapper are gone, the core document is destroyed, also when
    // a listener captures its own element. The probe is a C-level custom element definition with a release_fn: KUI
    // calls it exactly when the core document is destroyed (its custom element registry goes with it), never before.
    {
        struct DocumentProbe {
            bool attached = false;
            int released = 0;
            static void noop(KuiElement*, void*) {}
            static void release(void* data) { ++static_cast<DocumentProbe*>(data)->released; }
            void attach(kui::Document* target) {
                KuiCCustomElementDefinition definition{};
                definition.callbacks.connected = &DocumentProbe::noop;  // a callback keeps user_data in the registry
                definition.callbacks.user_data = this;
                definition.release_fn = &DocumentProbe::release;
                static const char tag[] = "x-release-probe";
                attached = kui_document_define_custom_element_ex(target->cHandle(), tag, sizeof tag - 1,
                                                                 &definition) == KUI_OK;
            }
        };
        // The platform was shut down above; the deferred release further down needs its event loop.
        CHECK(kui::Platform::init(), "listener-cycle: platform init");
        const char* page = "<html><body><button id='b'>b</button><div id='d'><span id='s'>s</span></div></body></html>";
        kui::WindowConfig cycleConfig;
        cycleConfig.title = "wrapper-listener-cycle";
        cycleConfig.width = 240;
        cycleConfig.height = 160;
        cycleConfig.visible = false;

        // Control: without element listeners the probe fires when the window goes.
        DocumentProbe control;
        {
            auto window = kui::Window::create(cycleConfig);
            window->document()->loadHTML(page);
            control.attach(window->document());
            CHECK(window->document()->getElementById("b") != nullptr && control.attached && control.released == 0,
                  "listener-cycle: control probe attached");
        }
        CHECK(control.released == 1, "listener-cycle: control - a document without listeners is destroyed with its window");

        // Plain listeners (bubble and capture, Event& / MouseEvent& / no-argument callbacks).
        DocumentProbe plainProbe;
        int plainCalls = 0;
        {
            auto window = kui::Window::create(cycleConfig);
            auto* doc = window->document();
            doc->loadHTML(page);
            plainProbe.attach(doc);
            doc->getElementById("b")->addEventListener("click", [&plainCalls](kui::Event&) { ++plainCalls; });
            doc->getElementById("d")->addEventListener("click", [&plainCalls](kui::MouseEvent&) { ++plainCalls; }, true);
            doc->getElementById("s")->addEventListener("click", [&plainCalls] { ++plainCalls; });
            doc->getElementById("b")->dispatchEvent("click");
            doc->getElementById("s")->dispatchEvent("click");
            CHECK(plainCalls == 3, "listener-cycle: the listeners run while the window lives");
            CHECK(plainProbe.attached && plainProbe.released == 0, "listener-cycle: probe attached, document alive with its window");
        }
        CHECK(plainProbe.released == 1, "listener-cycle: a document whose elements have listeners is destroyed with its window");

        // A listener capturing a RefPtr to its own element (element -> listener -> element).
        DocumentProbe self;
        std::weak_ptr<kui::Element> selfWatch;
        {
            auto window = kui::Window::create(cycleConfig);
            auto* doc = window->document();
            doc->loadHTML(page);
            self.attach(doc);
            kui::RefPtr<kui::Element> button(doc->getElementById("b"));
            selfWatch = button;
            button->addEventListener("click", [button](kui::Event&) { button->setAttribute("data-clicked", "1"); });
            button->dispatchEvent("click");
            CHECK(button->getAttribute("data-clicked") == "1", "listener-cycle: the self-capturing listener runs");
        }
        CHECK(self.released == 1, "listener-cycle: the document is destroyed although a listener captures its own element");
        CHECK(selfWatch.expired(), "listener-cycle: the self-captured element wrapper is freed too");

        // A document without a window: dropping the last Document wrapper destroys it.
        DocumentProbe headless;
        {
            auto headlessDoc = kui::Document::create();
            headlessDoc->loadHTML(page);
            headless.attach(headlessDoc.get());
            headlessDoc->getElementById("b")->addEventListener("click", [](kui::Event&) {});
            CHECK(headless.attached && headless.released == 0, "listener-cycle: headless probe attached");
        }
        CHECK(headless.released == 1, "listener-cycle: a headless document with listeners is destroyed with its wrapper");

        // Native GL callbacks capturing their own canvas element (element -> GL context -> callback -> element): the
        // document goes with its window anyway; the element wrapper must go too.
        DocumentProbe glProbe;
        std::weak_ptr<kui::Element> canvasWatch;
        bool glCaptured = false;
        {
            auto window = kui::Window::create(cycleConfig);
            auto* doc = window->document();
            doc->loadHTML("<html><body><canvas id='gl' width='16' height='16'></canvas></body></html>");
            glProbe.attach(doc);
            kui::RefPtr<kui::Element> canvas(doc->getElementById("gl"));
            canvasWatch = canvas;
            kui::NativeGLCanvas* gl = kui::NativeGLCanvas::isSupported(window.get())
                                          ? canvas->createNativeGL(kui::NativeGLCanvasOptions())
                                          : nullptr;
            if (gl) {
                gl->setDrawCallback([canvas](kui::NativeGLCanvas&, const kui::NativeGLFrame&) { (void)canvas->tagName(); });
                gl->setEventCallback([canvas](kui::NativeGLCanvas&, kui::NativeGLEvent, kui::u32, kui::u32) {});
                glCaptured = true;
            }
        }
        CHECK(glProbe.released == 1, "listener-cycle: a document with self-capturing native GL callbacks is destroyed");
        if (glCaptured)
            CHECK(canvasWatch.expired(), "listener-cycle: the canvas captured by its own GL callbacks is freed too");
        else
            std::cout << "note: no native GL here; the GL self-capture case only checks the document\n";

        // The window destroyed from inside one of its own element listeners: KUI is still dispatching in the document
        // when the listener returns, so the document goes after the dispatch (from the event loop), not during it.
        DocumentProbe inside;
        {
            kui::Unique<kui::Window> window = kui::Window::create(cycleConfig);
            auto* doc = window->document();
            doc->loadHTML(page);
            inside.attach(doc);
            kui::Element* button = doc->getElementById("b");
            int closes = 0;
            button->addEventListener("click", [&window, &closes](kui::Event& event) {
                ++closes;
                window.reset();
                (void)event.target();  // the event (and its document) stays usable until the listener returns
            });
            button->dispatchEvent("click");  // `doc` is gone after this; `button` lives until the deferred release
            CHECK(closes == 1 && !window, "listener-cycle: a listener destroys its own window");
            CHECK(inside.released == 0, "listener-cycle: ...its document is not destroyed inside the dispatch");
        }
        for (int i = 0; i < 200 && inside.released == 0; ++i) kui::Platform::waitEvents(0.01);
        CHECK(inside.released == 1, "listener-cycle: ...but by the event loop right after it");

        // An element wrapper the user keeps past the document wrappers, while the core document is kept alive by a
        // plain C reference (so the element is still in a live tree and events can still reach it): the wrappers'
        // teardown revokes its listeners in KUI and frees their closures together, so KUI never calls a freed closure;
        // the element keeps working and takes new listeners.
        DocumentProbe kept;
        {
            KuiDocument* extra = nullptr;
            kui::RefPtr<kui::Element> survivor;
            std::weak_ptr<int> closureWatch;
            int oldCalls = 0;
            {
                auto window = kui::Window::create(cycleConfig);
                auto* doc = window->document();
                doc->loadHTML(page);
                kept.attach(doc);
                extra = doc->cHandle();
                CHECK(kui_document_retain(extra) == KUI_OK, "listener-cycle: extra C reference");
                survivor = kui::RefPtr<kui::Element>(doc->getElementById("b"));
                auto owned = std::make_shared<int>(0);
                closureWatch = owned;
                survivor->addEventListener("click", [owned, &oldCalls](kui::Event&) { ++oldCalls; });
                survivor->dispatchEvent("click");
                CHECK(oldCalls == 1, "listener-cycle: the kept element's listener runs while the window lives");
            }
            CHECK(closureWatch.expired(), "listener-cycle: the closures of a kept element are freed with the document wrappers");
            CHECK(kept.released == 0, "listener-cycle: the extra C reference keeps the core document");
            bool notCanceled = false;
            try {
                notCanceled = survivor->dispatchEvent("click");
            } catch (const kui::Error&) {
            }
            CHECK(notCanceled && oldCalls == 1, "listener-cycle: KUI no longer calls the revoked listener");
            int newCalls = 0;
            bool noTarget = false;
            survivor->addEventListener("click", [&newCalls, &noTarget](kui::Event& event) {
                ++newCalls;
                noTarget = event.target() == nullptr;  // no wrapper document to wrap the target in any more
            });
            try {
                survivor->dispatchEvent("click");
            } catch (const kui::Error&) {
            }
            CHECK(newCalls == 1 && noTarget && oldCalls == 1,
                  "listener-cycle: an element outliving its wrapper document takes new listeners");
            survivor.reset();
            CHECK(kui_document_release(extra) == KUI_OK, "listener-cycle: drop the extra C reference");
        }
        CHECK(kept.released == 1, "listener-cycle: the core document goes with its last C reference");
        kui::Platform::shutdown();
    }

    std::cout << passed << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
