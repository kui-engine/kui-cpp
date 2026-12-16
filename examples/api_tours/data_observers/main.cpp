// API 巡览：数据绑定、Mutation / Resize / Intersection 观察者、主题管理与文档路由（examples/api_tours/data_observers）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/data_observers/。
// 启动时宿主把每个方法调一遍、核对结果，每条检查在 #tour-log 写一行。尺寸与相交的条目要渲染过帧才到，所以那几条由一串定时器跑，
// 约 1 秒后 #tour-result 变成「PASS n/n」。面板按钮在看得见的元素上重复这些调用。
//
// 这份源码同时编成原生 C++（kui_api_data_observers）与 C++ Wrapper（kui_cpp_api_data_observers），两边差异在本文件写明：
//   * 观察者登记：原生 MutationObserver / ResizeObserver / IntersectionObserver 要登记到文档的观察者表里才会收到记录（watch*，与 C ABI
//     kui_*_observer_observe 的做法相同：登记、对目标请求一次排版）；Wrapper 在 observe 里经 C ABI 做了。
//   * 引用计数与句柄：Wrapper 的对象背后是 C 句柄，C 版手动做的 retain / release 用公开的 cHandle() 做；原生观察者多持一个 RefPtr 再放掉
//     是等价写法（mut.retain_release、frames.retain），原生 Observable 不是引用计数对象，ob.retain_release 原生 skip。
//   * 只有 C ABI / Wrapper 有的约定，原生侧 skip（用例不单独断言）：ob.bind_invalid（空属性名拒绝绑定）、ob.unbind_all（Observable::unbindAll）、
//     mut.observe_needs_kind（三种记录都不要时拒绝）、mut.generic_observe（通用 observe / unobserve 不收变动观察者）。
//     th.not_found 里按下标越界的两个状态码只在 Wrapper 侧核；rt.unregister_view 的「第二次返回 false」只在 Wrapper 侧核（原生返回 void）。
//   * 变动记录：Wrapper 的 target 对文字节点给它的父元素、addedNode 只给元素；原生给节点本身，recordTargetId / addedElementId 两边各写一份。
//   * 路由参数：Wrapper Router::param；原生读 currentParams()。<html> 行内的自定义属性经 kui::tour::inlineStyleValue 读。
//   * 输入框的当前值：kui::examples::controlValue（旧版经页面 Lua 读）。
#include <kui/kui.h>
#ifndef KUI_CPP_WRAPPER
#include <kui/component/theme.h>
#include <kui/data/binding_manager.h>
#include <kui/data/observable.h>
#include <kui/dom/intersection_observer.h>
#include <kui/dom/mutation_observer.h>
#include <kui/dom/resize_observer.h>
#include <kui/router/router.h>
#endif

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "../../native/common/tour_runtime.h"

namespace {

using kui::tour::cat;
using kui::tour::check;
using kui::tour::skip;

constexpr const char* kEntryId = "api_tours/data_observers";

kui::Document* g_doc = nullptr;

void finish() { kui::tour::finish(); }
void run_group(const char* group, const std::function<void()>& body) { kui::tour::runGroup(group, body); }

// ---- Small readers ---------------------------------------------------------------------------

kui::Element* by_id(const char* id) { return g_doc->getElementById(id); }

bool nearF(float a, float b, float tolerance) { return std::fabs(a - b) <= tolerance; }

std::string id_of(const kui::Element* element) { return element ? std::string(element->id()) : std::string(); }

// 节点的 id：元素才有，别的节点为空串。
std::string node_id(const kui::Node* node) {
    return node && node->isElement() ? id_of(static_cast<const kui::Element*>(node)) : std::string();
}

std::string text_of(const char* id) {
    kui::Element* element = by_id(id);
    return element ? std::string(element->textContent()) : std::string();
}

std::string attr_of(const char* id, const char* name) {
    kui::Element* element = by_id(id);
    return element ? std::string(element->getAttribute(name)) : std::string();
}

std::string computed(const char* id, const char* property) {
    kui::Element* element = by_id(id);
    return element ? std::string(element->computedStylePropertyValue(property)) : std::string();
}

void set_text(const char* id, const std::string& text) {
    if (kui::Element* element = by_id(id)) element->setTextContent(text);
}

void set_attr(const char* id, const char* name, const char* value) {
    if (kui::Element* element = by_id(id)) element->setAttribute(name, value);
}

void set_style(const char* id, const char* property, const std::string& value) {
    if (kui::Element* element = by_id(id)) element->style()->setProperty(property, value);
}

void set_class(const char* id, const char* name, bool on) {
    kui::Element* element = by_id(id);
    if (element && on) element->addClass(name);
    if (element && !on) element->removeClass(name);
}

void scroll_to(const char* id, float top) {
    if (kui::Element* element = by_id(id)) element->scrollTo(0, top);
}

kui::Rect rect_of(const char* id) {
    kui::Element* element = by_id(id);
    return element ? element->boundingClientRect() : kui::Rect{};
}

// A CSS colour as "#rrggbb" or "rgb(r, g, b)" / "rgba(r, g, b, a)".
bool colour_is(const std::string& value, int r, int g, int b) {
    long got[3] = {-1, -1, -1};
    char* end = nullptr;
    if (value.size() == 7 && value[0] == '#') {
        const long hex = std::strtol(value.c_str() + 1, &end, 16);
        if (*end) return false;
        got[0] = (hex >> 16) & 255;
        got[1] = (hex >> 8) & 255;
        got[2] = hex & 255;
    } else {
        const char* p = std::strchr(value.c_str(), '(');
        if (value.compare(0, 3, "rgb") != 0 || !p) return false;
        for (int index = 0; index < 3; index++) {
            got[index] = std::strtol(p + 1, &end, 10);
            if (end == p + 1) return false;
            p = end;
            while (*p == ' ') p++;
            if (index < 2 && *p != ',') return false;
        }
    }
    return got[0] == r && got[1] == g && got[2] == b;
}

// 输入框的当前值。
std::string input_value(const char* id) { return kui::examples::controlValue(by_id(id)); }

// ---- 两边差异：观察者登记、句柄、变动记录、路由参数 ------------------------------------------------------------

// 对象背后有没有 C 句柄（Wrapper）；原生对象本身就是实现，有对象即可。
template <typename T>
bool has_handle(const T& object) {
#ifdef KUI_CPP_WRAPPER
    return object.cHandle() != nullptr;
#else
    (void)object;
    return true;
#endif
}

// 原生观察者要登记到文档的观察者表里才收得到记录，并对目标请求一次排版（与 C ABI 的 observe 同一做法）；Wrapper 经 C ABI 在 observe 里做了。
void watch_mutations(kui::MutationObserver& observer, kui::Element* target, const kui::MutationObserverInit& options) {
    observer.observe(target, options);
#ifndef KUI_CPP_WRAPPER
    g_doc->mutationObserverRegistry().registerObserver(&observer);
#endif
}

void watch_resize(kui::ResizeObserver& observer, kui::Element* target) {
    if (!target) return;
    observer.observe(target);
#ifndef KUI_CPP_WRAPPER
    g_doc->resizeObserverRegistry().registerObserver(&observer);
    target->markNeedsLayout();
    g_doc->scheduleRepaint();
#endif
}

void watch_intersection(kui::IntersectionObserver& observer, kui::Element* target) {
    if (!target) return;
    observer.observe(target);
#ifndef KUI_CPP_WRAPPER
    g_doc->intersectionObserverRegistry().registerObserver(&observer);
    target->markNeedsLayout();
    g_doc->scheduleRepaint();
#endif
}

// 变动记录的目标：Wrapper 对文字节点给的就是它的父元素；原生给文字节点本身，这里取它的父元素（同一个意思）。
std::string record_target_id(const kui::MutationRecord& record) {
#ifdef KUI_CPP_WRAPPER
    return node_id(record.target.get());
#else
    const kui::Node* target = record.target.get();
    if (target && !target->isElement()) target = target->parentNode();
    return node_id(target);
#endif
}

// 加进来的是不是元素（Wrapper 的 addedNode 只给元素，原生给任何节点）。
bool added_is_element(const kui::MutationRecord& record) { return record.addedNode && record.addedNode->isElement(); }

// 当前路由的 ":name" 参数。
bool current_param(const char* name, std::string* out) {
#ifdef KUI_CPP_WRAPPER
    const auto value = g_doc->router().param(name);
    if (out) *out = value ? *value : std::string();
    return static_cast<bool>(value);
#else
    const auto& params = g_doc->router().currentParams();
    const auto it = params.find(name);
    if (out) *out = it == params.end() ? std::string() : it->second;
    return it != params.end();
#endif
}

// Stands in for a C release_fn: counts once when the last copy of the callback that holds it
// is destroyed (the Wrapper frees callbacks from the C release_fn or its destructor).
struct ReleaseCounter {
    explicit ReleaseCounter(int* counter) : counter_(counter) {}
    ReleaseCounter(const ReleaseCounter&) = delete;
    ReleaseCounter& operator=(const ReleaseCounter&) = delete;
    ~ReleaseCounter() { ++*counter_; }
    int* counter_;
};

// ---- Observable: values, subscriptions, one- and two-way bindings, flush, refcount ----------

using TextObservable = kui::Observable<std::string>;

int g_sub_calls = 0;
int g_sub_released = 0;

void check_observable() {
    kui::BindingManager& bindings = g_doc->bindingManager();
    std::unique_ptr<TextObservable> obs(new TextObservable("0"));
    std::string value = obs->get();
    check("ob.create_get", has_handle(*obs) && value == "0", cat("value '", value, "'"));

    {
        // 没有初值的可观察值：Wrapper 是 ObservableBase（C kui_observable_create 不给初值）；原生 ObservableBase 是抽象类，用默认构造的字符串值。
#ifdef KUI_CPP_WRAPPER
        std::unique_ptr<kui::ObservableBase> empty(new kui::ObservableBase());
#else
        std::unique_ptr<kui::ObservableBase> empty(new TextObservable());
#endif
        const std::string text = empty->toString();
        check("ob.create_empty", has_handle(*empty) && text.empty(), cat("length ", text.size()));
    }

    obs->set("1");
    value = obs->get();
    check("ob.set_get", value == "1", cat("value '", value, "'"));

    // Subscribers run synchronously, and only when the value actually changed.
    const kui::SubscriptionId sub = obs->subscribe([] { g_sub_calls++; });
    obs->set("2");
    check("ob.subscribe", g_sub_calls == 1, cat("calls after one change ", g_sub_calls));
    obs->set("2");
    check("ob.set_unchanged", g_sub_calls == 1, cat("calls after setting the same value ", g_sub_calls));
    obs->unsubscribe(sub);
    obs->set("3");
    // 再退订一次：C ABI 报 NOT_FOUND（Wrapper 的 unsubscribe 不报，经 C 句柄核）；原生没有状态码，核订阅数为 0。
#ifdef KUI_CPP_WRAPPER
    const bool gone = kui_observable_unsubscribe(obs->cHandle(), sub) == KUI_ERR_NOT_FOUND;
#else
    const bool gone = obs->subscriberCount() == 0;
#endif
    check("ob.unsubscribe", sub != 0 && g_sub_calls == 1 && gone, cat("id ", sub, ", calls ", g_sub_calls));

    // Binding writes the current value right away.
    const kui::BindingId text_binding = bindings.bind(by_id("s-text"), "textContent", obs.get());
    std::string text = text_of("s-text");
    check("ob.bind_text", text_binding != 0 && text == "3", cat("id ", text_binding, ", text '", text, "'"));

    // Later changes are batched until the next frame or an explicit flush.
    obs->set("4");
    text = text_of("s-text");
    check("ob.batched", text == "3", cat("text right after set '", text, "' (want the old '3')"));
    bindings.flush();
    text = text_of("s-text");
    check("ob.flush_bindings", text == "4", cat("text '", text, "'"));

    // Any other property name is an attribute.
    const kui::BindingId attr_binding = bindings.bind(by_id("s-attr"), "data-level", obs.get());
    std::string attr = attr_of("s-attr", "data-level");
    check("ob.bind_attr", attr_binding != 0 && attr == "4", cat("id ", attr_binding, ", data-level '", attr, "'"));

    // "style" is an attribute too: the value is the element's inline declaration.
    std::unique_ptr<TextObservable> style(new TextObservable("background-color: #ff0000"));
    const kui::BindingId style_binding = bindings.bind(by_id("s-style"), "style", style.get());
    const std::string red_css = computed("s-style", "background-color");
    style->set("background-color: #00ff00");
    bindings.flush();
    const std::string green_css = computed("s-style", "background-color");
    check("ob.bind_style", style_binding != 0 && colour_is(red_css, 255, 0, 0) && colour_is(green_css, 0, 255, 0),
          cat("id ", style_binding, ", computed '", red_css, "' then '", green_css, "'"));

    // Two-way: "value" on an <input> (user input writes back; typed by the test case).
    std::unique_ptr<TextObservable> input(new TextObservable("seed"));
    const kui::BindingId input_binding = bindings.bindTwoWay(by_id("s-input"), "value", input.get());
    const std::string seeded = input_value("s-input");
    input->set("next");
    bindings.flush();
    const std::string after = input_value("s-input");
    check("ob.bind_two_way", input_binding != 0 && seeded == "seed" && after == "next",
          cat("id ", input_binding, ", input value '", seeded, "' then '", after, "'"));

    // 空属性名：C ABI 答 INVALID_ARG，Wrapper 返回绑定 id 0；原生 BindingManager 不拒绝（会建一个写空属性名的绑定），原生侧不调。
#ifdef KUI_CPP_WRAPPER
    const kui::BindingId invalid = bindings.bind(by_id("s-text"), "", obs.get());
    check("ob.bind_invalid", invalid == 0, cat("empty property -> id ", invalid));
#else
    skip("ob.bind_invalid", "refusing an empty property name is a C ABI contract");
#endif

    // Unbinding one binding leaves the others; unbinding it again changes nothing.
    const unsigned count_before = bindings.bindingCount();
    bindings.unbind(text_binding);
    const unsigned count_after = bindings.bindingCount();
    obs->set("5");
    bindings.flush();
    text = text_of("s-text");
    attr = attr_of("s-attr", "data-level");
    bindings.unbind(text_binding);
    check("ob.unbind", count_after + 1 == count_before && bindings.bindingCount() == count_after && text == "4" &&
                           attr == "5",
          cat("bindings ", count_before, " -> ", count_after, ", text '", text, "' (want 4), data-level '", attr,
              "' (want 5)"));

    // Observable::unbindAll removes every binding of this one observable (BindingManager::unbindAll
    // removes every binding it made, of every observable).
#ifdef KUI_CPP_WRAPPER
    const int status = kui::tour::statusOf([&] { obs->unbindAll(); });
    obs->set("6");
    bindings.flush();
    attr = attr_of("s-attr", "data-level");
    bindings.unbind(attr_binding);   // drops the Wrapper's record and its reference (the binding is gone)
    check("ob.unbind_all", status == kui::tour::kStatusOk && attr == "5",
          cat("status ", status, ", data-level '", attr, "' (want 5)"));
#else
    // 原生 Observable 没有「解开自己的全部绑定」（那是 C ABI kui_observable_unbind_all 的约定），按 id 解开剩下的那个。
    bindings.unbind(attr_binding);
    skip("ob.unbind_all", "Observable::unbindAll is a C ABI / Wrapper call");
#endif

    // Reference counting: one extra retain and its release (C handle, gap), then ~Observable drops
    // the last reference, which releases the subscriptions.
    g_sub_released = 0;
    auto token = std::make_shared<ReleaseCounter>(&g_sub_released);
    obs->subscribe([token] { g_sub_calls++; });
    token.reset();
#ifdef KUI_CPP_WRAPPER
    const KuiStatus retained = kui_observable_retain(obs->cHandle());
    kui_observable_release(obs->cHandle());
    obs->set("7");
    value = obs->get();
    check("ob.retain_release", retained == KUI_OK && value == "7" && g_sub_released == 0,
          cat("status ", retained, ", value after one release '", value, "', released ", g_sub_released));
#else
    obs->set("7");
    skip("ob.retain_release", "a native Observable is not reference counted (unique ownership)");
#endif
    obs.reset();
    check("ob.release_fn", g_sub_released == 1, cat("subscription release ran ", g_sub_released, " times (want 1)"));

    bindings.unbind(style_binding);
    bindings.unbind(input_binding);
}

// ---- MutationObserver: child list, attributes, character data, filter, disconnect --------

struct MutationLog {
    int batches = 0;
    int records = 0;
    kui::MutationRecord::Type type = kui::MutationRecord::Type::ChildList;
    std::string target;
    bool added_element = false;
    std::string added;
    std::string removed;
    std::string attribute;
    std::string old_value;
};

MutationLog g_mlog;
int g_mut_released = 0;

void remember_mutations(const std::vector<kui::MutationRecord>& records) {
    if (records.empty()) return;
    const kui::MutationRecord& last = records.back();
    g_mlog.batches++;
    g_mlog.records += static_cast<int>(records.size());
    g_mlog.type = last.type;
    g_mlog.target = record_target_id(last);
    g_mlog.added_element = added_is_element(last);
    g_mlog.added = node_id(last.addedNode.get());
    g_mlog.removed = node_id(last.removedNode.get());
    g_mlog.attribute = last.attributeName;
    g_mlog.old_value = last.oldValue;
}

int type_of(kui::MutationRecord::Type type) { return static_cast<int>(type); }

void check_mutation() {
    using Type = kui::MutationRecord::Type;
    kui::Element* root = by_id("s-mut");
    kui::Element* list = by_id("s-list");
    if (!root || !list) {
        check("mut.page", false, "missing #s-mut / #s-list");
        return;
    }
    g_mut_released = 0;
    auto token = std::make_shared<ReleaseCounter>(&g_mut_released);
    kui::RefPtr<kui::MutationObserver> obs = kui::MutationObserver::create(
        [token](const std::vector<kui::MutationRecord>& records, kui::MutationObserver*) {
            remember_mutations(records);
        });
    token.reset();
    check("mut.create", obs && has_handle(*obs), "no observer");

#ifdef KUI_CPP_WRAPPER
    const int status = kui::tour::statusOf([&] { obs->observe(root, kui::MutationObserverInit{}); });
    check("mut.observe_needs_kind", status == kui::tour::kStatusInvalidArg,
          cat("no childList / attributes / characterData -> status ", status));
#else
    skip("mut.observe_needs_kind", "refusing options without childList / attributes / characterData is a C ABI contract");
#endif

    kui::MutationObserverInit options;
    options.childList = true;
    options.attributes = true;
    options.characterData = true;
    options.subtree = true;
    options.attributeOldValue = true;
    options.characterDataOldValue = true;
    watch_mutations(*obs, root, options);
    check("mut.observe", g_mlog.batches == 0, cat("batches ", g_mlog.batches));

    // A new child in the subtree: one childList record, delivered synchronously.
    auto item = g_doc->createElement("li");
    item->setTextContent("one");
    item->setId("s-li-1");
    list->appendChild(item);
    check("mut.child_list_add", g_mlog.records == 1 && g_mlog.type == Type::ChildList && g_mlog.target == "s-list" &&
                                    g_mlog.added == "s-li-1" && g_mlog.added_element,
          cat("records ", g_mlog.records, ", type ", type_of(g_mlog.type), ", target '", g_mlog.target, "', added '",
              g_mlog.added, "'"));

    item->remove();
    check("mut.child_list_remove", g_mlog.records == 2 && g_mlog.type == Type::ChildList &&
                                       g_mlog.removed == "s-li-1" && g_mlog.target == "s-list",
          cat("records ", g_mlog.records, ", type ", type_of(g_mlog.type), ", removed '", g_mlog.removed,
              "', target '", g_mlog.target, "'"));

    set_attr("s-mitem", "data-state", "on");
    check("mut.attributes", g_mlog.records == 3 && g_mlog.type == Type::Attributes && g_mlog.target == "s-mitem" &&
                                g_mlog.attribute == "data-state" && g_mlog.old_value == "off",
          cat("type ", type_of(g_mlog.type), ", target '", g_mlog.target, "', name '", g_mlog.attribute, "', old '",
              g_mlog.old_value, "'"));

    // Rewriting the lone text child changes its data in place: a characterData record whose
    // target is the parent element (the Wrapper record has no node type to compare).
    set_text("s-mtext", "world");
    check("mut.character_data", g_mlog.type == Type::CharacterData && g_mlog.target == "s-mtext" &&
                                    g_mlog.old_value == "hello",
          cat("type ", type_of(g_mlog.type), ", target '", g_mlog.target, "', old '", g_mlog.old_value, "'"));

    // Observing again replaces the options: attributes only, filtered to data-state.
    kui::MutationObserverInit filtered_options;
    filtered_options.attributes = true;
    filtered_options.subtree = true;
    filtered_options.attributeFilter = {"data-state"};
    watch_mutations(*obs, root, filtered_options);
    int before = g_mlog.records;
    set_attr("s-mitem", "title", "ignored");
    set_text("s-mtext", "again");
    const bool filtered = g_mlog.records == before;
    set_attr("s-mitem", "data-state", "off");
    check("mut.attribute_filter", filtered && g_mlog.records == before + 1 && g_mlog.attribute == "data-state" &&
                                      g_mlog.old_value.empty(),
          cat("filtered ", filtered, ", records ", before, " -> ", g_mlog.records, ", name '", g_mlog.attribute,
              "', old '", g_mlog.old_value, "' (not requested)"));

#ifdef KUI_CPP_WRAPPER
    // The generic observe / unobserve are not for mutation observers (no Wrapper method: C handle).
    const KuiStatus generic = kui_observer_observe(obs->cHandle(), root->cHandle());
    const KuiStatus unobserve = kui_observer_unobserve(obs->cHandle(), root->cHandle());
    check("mut.generic_observe", generic == KUI_ERR_INVALID_ARG && unobserve == KUI_ERR_NOT_SUPPORTED,
          cat("observer_observe ", generic, " (want INVALID_ARG), observer_unobserve ", unobserve,
              " (want NOT_SUPPORTED)"));

    // One retain, one release (gap: C handle): still observing.
    const int retained = static_cast<int>(kui_observer_retain(obs->cHandle()));
    kui_observer_release(obs->cHandle());
#else
    skip("mut.generic_observe", "the generic observer_observe / _unobserve are C ABI calls");
    // 多持一个引用再放掉：仍在观察。
    int retained = kui::tour::kStatusOk;
    {
        kui::RefPtr<kui::MutationObserver> extra = obs;
        extra = nullptr;
    }
#endif
    before = g_mlog.records;
    set_attr("s-mitem", "data-state", "on");
    check("mut.retain_release", retained == kui::tour::kStatusOk && g_mlog.records == before + 1 && g_mut_released == 0,
          cat("status ", retained, ", records ", before, " -> ", g_mlog.records, ", released ", g_mut_released));

    obs->disconnect();
    before = g_mlog.records;
    set_attr("s-mitem", "data-state", "off");
    check("mut.disconnect", g_mlog.records == before, cat("records ", before, " -> ", g_mlog.records));

    obs = nullptr;   // 最后一个引用：观察者连同回调一起销毁（Wrapper：~ObserverBase -> kui_observer_release）
    check("mut.release_fn", g_mut_released == 1, cat("callback release ran ", g_mut_released, " times (want 1)"));
}

// ---- Theme manager: built-ins, register / replace, apply, enumerate ----------------------

kui::ThemeManager* g_themes = nullptr;   // process lifetime

bool has_theme(const char* name) {
    for (const std::string& theme : g_themes->themeNames()) {
        if (theme == name) return true;
    }
    return false;
}

// The value of one variable of a theme ("" when the theme or the variable is missing).
std::string theme_variable(const char* theme, const char* name) {
    const kui::Theme* found = g_themes->getTheme(theme);
    if (!found) return {};
    const auto it = found->variables.find(name);
    return it == found->variables.end() ? std::string() : it->second;
}

std::string html_custom_property(const char* name) {
    kui::Element* html = g_doc->documentElement();
    return kui::tour::inlineStyleValue(html, name);
}

kui::Theme make_theme(const char* name, const char* bg, const char* fg, const char* accent) {
    kui::Theme theme;
    theme.name = name;
    theme.variables = {{"--tour-bg", bg}, {"--tour-fg", fg}, {"--tour-accent", accent}};
    return theme;
}

void check_theme() {
    g_themes = new kui::ThemeManager();
    std::size_t count = g_themes->themeNames().size();
    check("th.builtin", count == 2 && has_theme("light") && has_theme("dark"),
          cat("count ", count, ", light ", has_theme("light"), ", dark ", has_theme("dark")));

    const kui::Theme* dark = g_themes->getTheme("dark");
    std::size_t vars = dark ? dark->variables.size() : 0;
    bool all_custom = true;
    if (dark) {
        for (const auto& entry : dark->variables) {
            if (entry.first.compare(0, 2, "--") != 0 || entry.first.find('\0') != std::string::npos) all_custom = false;
        }
    }
    check("th.builtin_variables", vars > 0 && all_custom,
          cat("dark has ", vars, " variables, all custom properties ", all_custom));

    std::string active = g_themes->activeTheme();
    check("th.active_empty", active.empty(), cat("active before any apply '", active, "'"));

    g_themes->registerTheme("tour-light", make_theme("tour-light", "#f0fdf4", "#14532d", "#22c55e"));
    g_themes->registerTheme("tour-dark", make_theme("tour-dark", "#0f172a", "#e2e8f0", "#38bdf8"));
    count = g_themes->themeNames().size();
    const kui::Theme* light = g_themes->getTheme("tour-light");
    vars = light ? light->variables.size() : 0;
    check("th.register", count == 4 && has_theme("tour-dark") && vars == 3,
          cat("count ", count, ", tour-light variables ", vars));

    std::string value = theme_variable("tour-light", "--tour-fg");
    check("th.get_variable", value == "#14532d", cat("tour-light --tour-fg '", value, "'"));

    // Registering an existing name replaces it.
    g_themes->registerTheme("tour-dark", make_theme("tour-dark", "#0f172a", "#e2e8f0", "#f59e0b"));
    count = g_themes->themeNames().size();
    value = theme_variable("tour-dark", "--tour-accent");
    check("th.register_replace", count == 4 && value == "#f59e0b", cat("count ", count, ", --tour-accent '", value, "'"));

    // getTheme() answers nullptr for an unknown theme; the out-of-range statuses have no Wrapper
    // method (C handle).
    const bool unknown = g_themes->getTheme("nope") == nullptr;
#ifdef KUI_CPP_WRAPPER
    char key[64];
    char text[64];
    std::size_t name_len = 0;
    std::size_t value_len = 0;
    const KuiStatus range = kui_theme_manager_get_variable(g_themes->cHandle(), "tour-dark", 0, 3, key, sizeof key,
                                                           &name_len, text, sizeof text, &value_len);
    const KuiStatus name = kui_theme_manager_get_theme_name(g_themes->cHandle(), 4, key, sizeof key, &name_len);
    check("th.not_found", unknown && range == KUI_ERR_NOT_FOUND && name == KUI_ERR_NOT_FOUND,
          cat("unknown theme found ", !unknown, ", variable index 3 -> ", range, ", theme index 4 -> ", name));
#else
    // 原生按名字取变量表，没有「按下标越界」的读法（那是 C ABI 的约定）：只核未知主题。
    check("th.not_found", unknown, cat("unknown theme found ", !unknown));
#endif

    // Applying sets the variables inline on <html>; the card picks them up through var().
    g_themes->apply("tour-dark", g_doc);
    active = g_themes->activeTheme();
    value = html_custom_property("--tour-bg");
    std::string css = computed("theme-card", "background-color");
    check("th.apply", active == "tour-dark" && value == "#0f172a",
          cat("active '", active, "', <html> --tour-bg '", value, "'"));
    check("th.apply_computed", colour_is(css, 0x0f, 0x17, 0x2a), cat("card background-color '", css, "'"));

    // An unknown theme is ignored (C ABI: NOT_FOUND; the Wrapper does not throw).
    g_themes->apply("nope", g_doc);
    active = g_themes->activeTheme();
    check("th.apply_unknown", active == "tour-dark", cat("active '", active, "'"));

    g_themes->apply("tour-light", g_doc);
    css = computed("theme-card", "background-color");
    check("th.switch", colour_is(css, 0xf0, 0xfd, 0xf4), cat("card background-color after tour-light '", css, "'"));

    // A second manager: created, used and destroyed (~ThemeManager -> kui_theme_manager_release).
    bool created = false;
    {
        kui::ThemeManager other;
        created = has_handle(other) && other.themeNames().size() == 2;
    }
    check("th.release", created, "a second manager did not come up with the two built-ins");
}

// ---- Router: routes, views, navigation, history, params, guards, callbacks ---------------

enum { VIEW_HOME, VIEW_USER, VIEW_ABOUT, VIEW_ADMIN };
int g_nav_calls = 0;
int g_route_released = 0;
std::string g_nav_path;
std::string g_guard_seen;
bool g_block_leave_about = false;
bool g_admin_locked = true;
kui::u32 g_admin_guard = 0;
kui::u32 g_nav_callback = 0;

// Builds the view for the current route. `token` (the "/" route only) counts when KUI lets go
// of the route's factory.
kui::RouteDefinition::ViewFactory view_factory(int kind, std::shared_ptr<ReleaseCounter> token = nullptr) {
    return [kind, token](kui::Document* doc, const kui::RouteParams& params) -> kui::RefPtr<kui::Node> {
        static const char* const ids[4] = {"view-home", "view-user", "view-about", "view-admin"};
        static const char* const titles[4] = {"Home", "User", "About", "Admin area"};
        (void)token;
        auto view = doc->createElement("div");
        view->setId(ids[kind]);
        view->setAttribute("class", "view");
        if (kind == VIEW_USER) {
            const auto id = params.find("id");
            view->setTextContent(cat("User ", id == params.end() ? std::string() : id->second));
        } else {
            view->setTextContent(titles[kind]);
        }
        return view;
    };
}

void on_navigated(const kui::RouteContext& route) {
    g_nav_calls++;
    g_nav_path = route.path;
    set_text("route-nav", cat("navigated: ", route.path, " (pattern ", route.pattern, ")"));
}

std::string current_path() { return g_doc->router().currentPath(); }

// A ":name" parameter of the current route: OK with its value, NOT_FOUND when the route has none.
int route_param(const char* name, std::string* out) {
    return current_param(name, out) ? kui::tour::kStatusOk : kui::tour::kStatusNotFound;
}

// The id of the view element the router put into #route-view ("" when empty).
std::string view_id() {
    kui::Element* view = by_id("route-view");
    return view ? id_of(view->firstElementChild()) : std::string();
}

unsigned view_children() {
    kui::Element* view = by_id("route-view");
    return view ? view->childElementCount() : 99u;
}

bool add_routes(kui::Router& router) {
    bool ok = router.addRoute("/", view_factory(VIEW_HOME, std::make_shared<ReleaseCounter>(&g_route_released)), "home");
    ok = router.addRoute("/user/:id", view_factory(VIEW_USER), "user") && ok;
    ok = router.addRoute("/about", view_factory(VIEW_ABOUT), "about") && ok;
    ok = router.addRoute("/admin", view_factory(VIEW_ADMIN), "admin") && ok;
    return ok;
}

void check_router() {
    kui::Router& router = g_doc->router();
    kui::Element* view = by_id("route-view");
    if (!view) {
        check("rt.page", false, "missing #route-view");
        return;
    }
    int index = router.historyIndex();
    int size = router.historySize();
    check("rt.history_initial", index == -1 && size == 0, cat("index ", index, ", size ", size, " (want -1, 0)"));

    const bool added = add_routes(router);
    unsigned count = router.routeCount();
    bool has = router.hasRoute("/user/:id");
    check("rt.add_route", added && count == 4 && has, cat("added ", added, ", count ", count, ", has /user/:id ", has));
    const bool duplicate = router.addRoute("/about", view_factory(VIEW_ABOUT), "again");
    has = router.hasRoute("/nope");
    check("rt.add_route_duplicate", !duplicate && !has, cat("duplicate added ", duplicate, ", has /nope ", has));

    router.addRoute("/tmp", view_factory(VIEW_HOME), "tmp");
    const bool removed = router.removeRoute("/tmp");
    count = router.routeCount();
    check("rt.remove_route", removed && count == 4 && !router.removeRoute("/tmp"),
          cat("removed ", removed, ", count ", count));

    router.registerView(view);
    g_nav_callback = router.onAfterNavigate(on_navigated);
    check("rt.register_view", g_nav_callback != 0 && view_children() == 0, cat("children ", view_children()));

    bool navigated = router.push("/");
    std::string path = current_path();
    std::string id = view_id();
    check("rt.push", navigated && path == "/" && router.currentPath() == "/" && id == "view-home",
          cat("navigated ", navigated, ", path '", path, "', view '", id, "'"));
    check("rt.navigated_callback", g_nav_calls == 1 && g_nav_path == "/",
          cat("calls ", g_nav_calls, ", last path '", g_nav_path, "'"));

    navigated = router.push("/user/42?tab=2");
    std::string param;
    route_param("id", &param);
    id = view_id();
    const std::string user_text = text_of("view-user");
    check("rt.push_param", navigated && param == "42" && id == "view-user" && user_text == "User 42",
          cat("navigated ", navigated, ", param id '", param, "', view '", id, "' '", user_text, "'"));
    kui::RouteContext route = router.currentRoute();
    const auto tab = route.queryParams.find("tab");
    const std::string tab_value = tab == route.queryParams.end() ? std::string() : tab->second;
    check("rt.get_current", route.path == "/user/42?tab=2" && route.pattern == "/user/:id" && route.query == "tab=2" &&
                                tab_value == "2" && route.params.size() == 1,
          cat("path '", route.path, "', pattern '", route.pattern, "', query '", route.query, "', tab '", tab_value,
              "', params ", route.params.size()));
    check("rt.get_param_missing", route_param("nope", nullptr) == kui::tour::kStatusNotFound,
          "get_param(nope) should be NOT_FOUND");
    index = router.historyIndex();
    size = router.historySize();
    check("rt.history", index == 1 && size == 2, cat("index ", index, ", size ", size, " (want 1, 2)"));

    navigated = router.back();
    path = current_path();
    index = router.historyIndex();
    size = router.historySize();
    check("rt.go_back", navigated && path == "/" && index == 0 && size == 2,
          cat("navigated ", navigated, ", path '", path, "', index ", index, ", size ", size));
    navigated = router.forward();
    path = current_path();
    check("rt.go_forward", navigated && path == "/user/42?tab=2", cat("navigated ", navigated, ", path '", path, "'"));
    navigated = router.go(5);
    check("rt.go_out_of_range", !navigated, cat("go(5) navigated ", navigated));

    navigated = router.replace("/about");
    path = current_path();
    index = router.historyIndex();
    size = router.historySize();
    id = view_id();
    check("rt.replace", navigated && path == "/about" && index == 1 && size == 2 && id == "view-about",
          cat("navigated ", navigated, ", path '", path, "', index ", index, ", size ", size, ", view '", id, "'"));

    // Guards: before-enter refuses /admin; before-leave refuses /about -> /.
    const kui::u32 enter = router.addBeforeEnter([](const kui::RouteContext& from, const kui::RouteContext& to) {
        g_guard_seen = cat(from.path, " -> ", to.path);
        return to.path != "/admin";
    });
    int calls = g_nav_calls;
    navigated = router.push("/admin");
    path = current_path();
    check("rt.guard_enter_blocks", !navigated && path == "/about" && g_nav_calls == calls &&
                                       g_guard_seen == "/about -> /admin",
          cat("navigated ", navigated, ", path '", path, "', callbacks ", calls, " -> ", g_nav_calls, ", guard saw '",
              g_guard_seen, "'"));

    const kui::u32 leave = router.addBeforeLeave([](const kui::RouteContext& from, const kui::RouteContext& to) {
        return !(g_block_leave_about && from.path == "/about" && to.path == "/");
    });
    g_block_leave_about = true;
    navigated = router.push("/");
    path = current_path();
    check("rt.guard_leave_blocks", !navigated && path == "/about", cat("navigated ", navigated, ", path '", path, "'"));
    router.removeGuard(leave);
    navigated = router.push("/");
    path = current_path();
    check("rt.remove_guard", navigated && path == "/", cat("navigated ", navigated, ", path '", path, "'"));
    router.removeGuard(enter);
    navigated = router.push("/admin");
    id = view_id();
    check("rt.guard_removed_allows", navigated && id == "view-admin", cat("navigated ", navigated, ", view '", id, "'"));

    // A path no route matches still navigates and empties the view.
    navigated = router.push("/missing");
    route = router.currentRoute();
    check("rt.unmatched", navigated && route.pattern.empty() && view_children() == 0,
          cat("navigated ", navigated, ", pattern '", route.pattern, "', children ", view_children()));

    calls = g_nav_calls;
    router.removeAfterNavigate(g_nav_callback);
    router.push("/about");
    check("rt.remove_navigated_callback", g_nav_calls == calls, cat("callbacks ", calls, " -> ", g_nav_calls));

    // Wrapper 的 unregisterView 回「这个视图登记过没有」：第一次 true、第二次 false；原生返回 void，只核导航后视图不再被换。
#ifdef KUI_CPP_WRAPPER
    const bool first = router.unregisterView(view);
#else
    router.unregisterView(view);
    const bool first = true;
#endif
    router.push("/");
    const unsigned children = view_children();
#ifdef KUI_CPP_WRAPPER
    const bool again = router.unregisterView(view);
#else
    const bool again = false;
#endif
    check("rt.unregister_view", first && children == 1 && !again,
          cat("children after navigating unregistered ", children, " (want the old 1)"));
    // Registering fills the view right away with the current route.
    router.registerView(view);
    id = view_id();
    check("rt.register_fills", id == "view-home", cat("view after register '", id, "'"));

    router.clearRoutes();
    count = router.routeCount();
    has = router.hasRoute("/");
    check("rt.clear_routes", count == 0 && !has, cat("count ", count, ", has / ", has));

    // Set up again for the panel: routes, the /admin lock and the navigated callback.
    add_routes(router);
    g_admin_guard = router.addBeforeEnter([](const kui::RouteContext&, const kui::RouteContext& to) {
        return !(g_admin_locked && to.path == "/admin");
    });
    g_nav_callback = router.onAfterNavigate(on_navigated);
    // The cleared "/" route stays referenced while it is the current route's view factory; the
    // next navigation lets go of it and its release runs (once).
    const int released = g_route_released;
    router.push("/");
    check("rt.route_release_fn", released == 0 && g_route_released == 1,
          cat("release ran ", released, " times before / ", g_route_released, " after the next navigation (want 0 / 1)"));
}

// ---- Resize & intersection observers: entries after rendered frames (timer chain) --------

struct SizeLog {
    int reports = 0;
    float content_w = 0, content_h = 0, border_w = 0, border_h = 0, content_x = 0, content_y = 0;
};

struct SeenLog {
    int reports = 0;
    bool intersecting = false;
    float ratio = 0;
    kui::Rect root;
};

// Process-lifetime observers (never destroyed, like the C port's handles).
kui::RefPtr<kui::ResizeObserver>* g_resize = nullptr;
kui::RefPtr<kui::IntersectionObserver>* g_inter = nullptr;
kui::RefPtr<kui::IntersectionObserver> g_viewport;   // released in phase 3
SizeLog g_rs_box, g_rs_fluid;
SeenLog g_io_a, g_io_b, g_io_panel;
int g_rs_width = 160;

std::string fixed(float value, int digits) {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.*f", digits, value);
    return buffer;
}

void show_resize() {
    set_text("rs-out", cat("box ", fixed(g_rs_box.content_w, 0), "x", fixed(g_rs_box.content_h, 0), " (border ",
                           fixed(g_rs_box.border_w, 0), "x", fixed(g_rs_box.border_h, 0), ") | fluid ",
                           fixed(g_rs_fluid.content_w, 0)));
}

void on_resize(const std::vector<kui::ResizeObserverEntry>& entries) {
    for (const kui::ResizeObserverEntry& entry : entries) {
        const std::string id = id_of(entry.target);
        SizeLog* log = id == "rs-box" ? &g_rs_box : id == "rs-fluid" ? &g_rs_fluid : nullptr;
        if (!log) continue;
        log->reports++;
        log->content_w = entry.contentBoxSize.inlineSize;
        log->content_h = entry.contentBoxSize.blockSize;
        log->border_w = entry.borderBoxSize.inlineSize;
        log->border_h = entry.borderBoxSize.blockSize;
        log->content_x = entry.contentRectX;
        log->content_y = entry.contentRectY;
    }
    show_resize();
}

void show_intersection() {
    set_text("io-out", cat("A ", g_io_a.intersecting ? "in" : "out", " ", fixed(g_io_a.ratio, 2), " | B ",
                           g_io_b.intersecting ? "in" : "out", " ", fixed(g_io_b.ratio, 2)));
}

void remember_seen(SeenLog* log, const kui::IntersectionObserverEntry& entry) {
    log->reports++;
    log->intersecting = entry.isIntersecting;
    log->ratio = entry.intersectionRatio;
    log->root = entry.rootBounds;
}

void on_intersection(const std::vector<kui::IntersectionObserverEntry>& entries) {
    for (const kui::IntersectionObserverEntry& entry : entries) {
        const std::string id = id_of(entry.target);
        if (id == "io-a") remember_seen(&g_io_a, entry);
        if (id == "io-b") remember_seen(&g_io_b, entry);
    }
    show_intersection();
}

void on_viewport_intersection(const std::vector<kui::IntersectionObserverEntry>& entries) {
    for (const kui::IntersectionObserverEntry& entry : entries) remember_seen(&g_io_panel, entry);
}

int g_fluid_reports_frozen = 0;
float g_fluid_before = 0;

// The next step of the chain in `ms`; a timer that cannot be set ends the tour.
void after(void (*step)(), unsigned ms) {
    try {
        kui::Platform::setTimeout([step] { run_group("frames", step); }, ms);
    } catch (const std::exception& error) {
        check("frames.timer", false, cat("Platform::setTimeout failed: ", error.what()));
        finish();
    }
}

void frames_phase3() {
    check("rs.unobserve", g_rs_fluid.reports == g_fluid_reports_frozen,
          cat("unobserved fluid reports ", g_fluid_reports_frozen, " -> ", g_rs_fluid.reports));
    // The resize observer was retained once and released once in phase 1: still delivering.
    check("rs.retain_release", nearF(g_rs_box.content_w, 160, 0.5f),
          cat("box content width after the reset ", g_rs_box.content_w, " (want 160)"));
    check("io.scroll_back", g_io_a.intersecting && nearF(g_io_a.ratio, 1, 0.01f) && !g_io_b.intersecting,
          cat("A ", g_io_a.intersecting, " ", g_io_a.ratio, ", B ", g_io_b.intersecting));
    g_viewport = nullptr;
    watch_resize(**g_resize, by_id("rs-fluid"));   // back on for the panel buttons
    finish();
}

void frames_phase2() {
    const kui::Rect fluid = rect_of("rs-fluid");
    check("rs.resize_box", g_rs_box.reports >= 2 && nearF(g_rs_box.content_w, 200, 0.5f) &&
                               nearF(g_rs_box.border_w, 220, 0.5f),
          cat("reports ", g_rs_box.reports, ", content ", g_rs_box.content_w, ", border ", g_rs_box.border_w,
              " (want 200, 220)"));
    check("rs.resize_layout", g_rs_fluid.reports >= 2 && nearF(g_rs_fluid.content_w, fluid.width, 0.6f) &&
                                  g_rs_fluid.content_w < g_fluid_before - 10,
          cat("reports ", g_rs_fluid.reports, ", content ", g_rs_fluid.content_w, " (laid out ", fluid.width,
              ", before ", g_fluid_before, ")"));
    check("io.scroll_in", g_io_b.intersecting && nearF(g_io_b.ratio, 1, 0.01f),
          cat("B intersecting ", g_io_b.intersecting, ", ratio ", g_io_b.ratio));
    check("io.scroll_out", !g_io_a.intersecting && nearF(g_io_a.ratio, 0, 0.01f),
          cat("A intersecting ", g_io_a.intersecting, ", ratio ", g_io_a.ratio));

    // Stop watching the fluid box, then change everything back.
    (*g_resize)->unobserve(by_id("rs-fluid"));
    g_fluid_reports_frozen = g_rs_fluid.reports;
    set_class("rs-stage", "narrow", false);
    set_style("rs-box", "width", "160px");
    scroll_to("io-scroller", 0);
    after(frames_phase3, 350);
}

// start_frame_checks() 多拿的一次引用：Wrapper 经 C 句柄 kui_observer_retain / release；原生多持一个 RefPtr。
#ifndef KUI_CPP_WRAPPER
kui::RefPtr<kui::ResizeObserver> g_resize_extra;
#endif

int take_extra_resize_reference() {
#ifdef KUI_CPP_WRAPPER
    return static_cast<int>(kui_observer_retain((*g_resize)->cHandle()));
#else
    g_resize_extra = *g_resize;
    return kui::tour::kStatusOk;
#endif
}

void drop_extra_resize_reference() {
#ifdef KUI_CPP_WRAPPER
    kui_observer_release((*g_resize)->cHandle());
#else
    g_resize_extra = nullptr;
#endif
}

void frames_phase1() {
    const kui::Rect stage = rect_of("rs-stage");
    kui::Element* scroller = by_id("io-scroller");
    const float client_w = scroller ? scroller->clientWidth() : 0.0f;
    const float client_h = scroller ? scroller->clientHeight() : 0.0f;

    // content-box 160x40, padding 8, border 2: border box 180x60, content at 10,10.
    check("rs.first_report", g_rs_box.reports >= 1 && nearF(g_rs_box.content_w, 160, 0.5f) &&
                                 nearF(g_rs_box.content_h, 40, 0.5f) && nearF(g_rs_box.border_w, 180, 0.5f) &&
                                 nearF(g_rs_box.border_h, 60, 0.5f),
          cat("reports ", g_rs_box.reports, ", content ", g_rs_box.content_w, "x", g_rs_box.content_h, ", border ",
              g_rs_box.border_w, "x", g_rs_box.border_h));
    // The Wrapper's ResizeObserverEntry keeps the native meaning (W3C contentRect): contentRectX / Y are the
    // offset inside the padding box, i.e. padding 8 here. (The C ABI reports border + padding = 10,10 and
    // the Wrapper takes the border off again.)
    check("rs.content_offset", nearF(g_rs_box.content_x, 8, 0.5f) && nearF(g_rs_box.content_y, 8, 0.5f),
          cat("offset ", fixed(g_rs_box.content_x, 1), ",", fixed(g_rs_box.content_y, 1), " (want 8,8)"));
    // 50% of the stage's content box (border 1 + padding 4 on each side).
    check("rs.percentage", g_rs_fluid.reports >= 1 && nearF(g_rs_fluid.content_w, (stage.width - 10) / 2, 0.6f),
          cat("reports ", g_rs_fluid.reports, ", content ", g_rs_fluid.content_w, ", stage ", stage.width));
    check("io.first_report", g_io_a.reports >= 1 && g_io_b.reports >= 1,
          cat("reports A ", g_io_a.reports, ", B ", g_io_b.reports));
    check("io.visible", g_io_a.intersecting && nearF(g_io_a.ratio, 1, 0.01f),
          cat("A intersecting ", g_io_a.intersecting, ", ratio ", g_io_a.ratio));
    check("io.hidden", !g_io_b.intersecting && nearF(g_io_b.ratio, 0, 0.01f),
          cat("B intersecting ", g_io_b.intersecting, ", ratio ", g_io_b.ratio));
    // W3C IntersectionObserver (which the native observer follows): an element root that clips
    // its content intersects through its padding area, i.e. the client rect.
    check("io.root_bounds", nearF(g_io_a.root.height, client_h, 1.0f) && nearF(g_io_a.root.width, client_w, 1.0f),
          cat("root ", fixed(g_io_a.root.width, 1), "x", fixed(g_io_a.root.height, 1), ", scroller client ",
              fixed(client_w, 1), "x", fixed(client_h, 1)));
    check("io.viewport_root", g_io_panel.reports >= 1 && g_io_panel.intersecting,
          cat("panel against the viewport: reports ", g_io_panel.reports, ", intersecting ", g_io_panel.intersecting));

    drop_extra_resize_reference();   // drops the extra reference taken in start_frame_checks()
    g_fluid_before = g_rs_fluid.content_w;
    set_style("rs-box", "width", "200px");
    set_class("rs-stage", "narrow", true);
    scroll_to("io-scroller", 10000);
    after(frames_phase2, 350);
}

void start_frame_checks() {
    kui::IntersectionObserverInit options;
    options.root = by_id("io-scroller");
    options.thresholds = {0.0f, 0.5f, 1.0f};
    std::string failure;
    try {
        g_resize = new kui::RefPtr<kui::ResizeObserver>(
            kui::ResizeObserver::create([](const std::vector<kui::ResizeObserverEntry>& entries, kui::ResizeObserver*) {
                on_resize(entries);
            }));
        g_inter = new kui::RefPtr<kui::IntersectionObserver>(kui::IntersectionObserver::create(
            [](const std::vector<kui::IntersectionObserverEntry>& entries, kui::IntersectionObserver*) {
                on_intersection(entries);
            },
            options));
        // No root: against the viewport.
        g_viewport = kui::IntersectionObserver::create(
            [](const std::vector<kui::IntersectionObserverEntry>& entries, kui::IntersectionObserver*) {
                on_viewport_intersection(entries);
            });
    } catch (const std::exception& error) {
        failure = error.what();
    }
    check("frames.create", failure.empty(), failure);
    if (!failure.empty()) {
        finish();
        return;
    }
    const int retain = take_extra_resize_reference();
    check("frames.retain", retain == kui::tour::kStatusOk, cat("observer_retain ", retain));
    watch_resize(**g_resize, by_id("rs-box"));
    watch_resize(**g_resize, by_id("rs-fluid"));
    watch_intersection(**g_inter, by_id("io-a"));
    watch_intersection(**g_inter, by_id("io-b"));
    watch_intersection(*g_viewport, by_id("p-io"));
    after(frames_phase1, 350);
}

// ---- Panel: observable & bindings ----------------------------------------------------------

// Process-lifetime observables (the document's BindingManager drops its references at exit).
kui::Observable<int>* g_count = nullptr;
TextObservable* g_level = nullptr;
TextObservable* g_badge_style = nullptr;
TextObservable* g_name = nullptr;
kui::BindingId g_text_binding = 0;

void show_observable() {
    set_text("ob-out", cat("count=", g_count->toString(), " text=", text_of("ob-text"), " level=", g_level->get(),
                           " bound=", g_text_binding ? "yes" : "no"));
}

void on_name_changed() { set_text("ob-echo", cat("echo: ", g_name->get())); }

void setup_observable_panel() {
    kui::BindingManager& bindings = g_doc->bindingManager();
    g_count = new kui::Observable<int>(0);
    g_level = new TextObservable("cool");
    g_badge_style = new TextObservable("background-color: #dbeafe");
    g_name = new TextObservable("KUI");
    g_text_binding = bindings.bind(by_id("ob-text"), "textContent", g_count);
    bindings.bind(by_id("ob-badge"), "data-level", g_level);
    bindings.bind(by_id("ob-badge"), "style", g_badge_style);
    bindings.bindTwoWay(by_id("ob-input"), "value", g_name);
    g_name->subscribe(on_name_changed);
    on_name_changed();
    show_observable();
}

void on_ob_inc() {
    g_count->modify([](int& value) { value++; });
    g_doc->bindingManager().flush();
    show_observable();
}

void on_ob_color() {
    const bool hot = g_level->get() != "hot";
    g_level->set(hot ? "hot" : "cool");
    g_badge_style->set(hot ? "background-color: #fee2e2" : "background-color: #dbeafe");
    g_doc->bindingManager().flush();
    show_observable();
}

void on_ob_unbind() {
    if (g_text_binding) g_doc->bindingManager().unbind(g_text_binding);
    g_text_binding = 0;
    show_observable();
}

void on_ob_rebind() {
    if (!g_text_binding) g_text_binding = g_doc->bindingManager().bind(by_id("ob-text"), "textContent", g_count);
    show_observable();
}

// ---- Panel: MutationObserver ----------------------------------------------------------------

kui::RefPtr<kui::MutationObserver>* g_mut_panel = nullptr;   // process lifetime
int g_mut_total = 0;
int g_mut_next = 1;

void on_panel_mutations(const std::vector<kui::MutationRecord>& records) {
    static const char* const types[3] = {"childList", "attributes", "characterData"};
    if (records.empty()) return;
    const kui::MutationRecord& last = records.back();
    g_mut_total += static_cast<int>(records.size());
    std::string out = cat("records=", g_mut_total, " | ", types[type_of(last.type)], " #", record_target_id(last));
    const std::string added = node_id(last.addedNode.get());
    const std::string removed = node_id(last.removedNode.get());
    if (!added.empty()) out += " +#" + added;
    if (!removed.empty()) out += " -#" + removed;
    if (last.type == kui::MutationRecord::Type::Attributes) out += " " + last.attributeName;
    if (last.type != kui::MutationRecord::Type::ChildList) out += " old=" + last.oldValue;
    set_text("mut-out", out);
}

void observe_mut_panel() {
    kui::MutationObserverInit options;
    options.childList = true;
    options.attributes = true;
    options.characterData = true;
    options.subtree = true;
    options.attributeOldValue = true;
    options.characterDataOldValue = true;
    if (kui::Element* box = by_id("mut-box")) watch_mutations(**g_mut_panel, box, options);
}

void on_mut_add() {
    kui::Element* list = by_id("mut-list");
    if (!list) return;
    auto item = g_doc->createElement("li");
    item->setTextContent(cat("item ", g_mut_next));
    item->setId(cat("mut-li-", g_mut_next));
    g_mut_next++;
    list->appendChild(item);
}

void on_mut_remove() {
    kui::Element* list = by_id("mut-list");
    kui::Element* last = list ? list->lastElementChild() : nullptr;
    if (last) list->removeChild(last);
}

void on_mut_attr() { set_attr("mut-item", "data-state", attr_of("mut-item", "data-state") == "on" ? "off" : "on"); }
void on_mut_text() { set_text("mut-text", text_of("mut-text") == "hello" ? "world" : "hello"); }

void on_mut_stop() {
    (*g_mut_panel)->disconnect();
    set_text("mut-out", cat("disconnected (records=", g_mut_total, ")"));
}

void on_mut_start() {
    observe_mut_panel();
    set_text("mut-out", cat("observing (records=", g_mut_total, ")"));
}

// ---- Panel: resize & intersection buttons --------------------------------------------------

void apply_rs_width() { set_style("rs-box", "width", cat(g_rs_width, "px")); }

void on_rs_grow() {
    g_rs_width += 40;
    apply_rs_width();
}

void on_rs_reset() {
    g_rs_width = 160;
    apply_rs_width();
    set_class("rs-stage", "narrow", false);
}

void on_rs_stage() {
    kui::Element* stage = by_id("rs-stage");
    if (stage) set_class("rs-stage", "narrow", !stage->hasClass("narrow"));
}

void on_io_bottom() { scroll_to("io-scroller", 10000); }
void on_io_top() { scroll_to("io-scroller", 0); }

// ---- Panel: themes -------------------------------------------------------------------------

void show_theme() {
    set_text("theme-out", cat("active=", g_themes->activeTheme(), " | --tour-bg=", html_custom_property("--tour-bg")));
}

void on_th_light() { g_themes->apply("tour-light", g_doc); show_theme(); }
void on_th_dark() { g_themes->apply("tour-dark", g_doc); show_theme(); }

void on_th_list() {
    const std::vector<std::string> names = g_themes->themeNames();
    std::string out = cat(names.size(), " themes:");
    for (const std::string& name : names) {
        const kui::Theme* theme = g_themes->getTheme(name);
        out += cat(" ", name, "(", theme ? theme->variables.size() : 0, ")");
    }
    set_text("theme-out", out);
}

// ---- Panel: router -------------------------------------------------------------------------

void show_route(const std::string& note) {
    kui::Router& router = g_doc->router();
    const kui::RouteContext route = router.currentRoute();
    const auto id = route.params.find("id");
    set_text("route-out", cat(note, "path=", route.path, " pattern=", route.pattern, " | ", router.historyIndex(), "/",
                              router.historySize(), " | id=", id == route.params.end() ? std::string("-") : id->second,
                              " | locked=", g_admin_locked ? "yes" : "no"));
}

void navigate(const char* path, bool replace) {
    kui::Router& router = g_doc->router();
    const bool navigated = replace ? router.replace(path) : router.push(path);
    show_route(navigated ? std::string() : cat("blocked ", path, " | "));
}

void on_rt_home() { navigate("/", false); }
void on_rt_user() { navigate("/user/7", false); }
void on_rt_about() { navigate("/about", true); }
void on_rt_admin() { navigate("/admin", false); }

void on_rt_lock() {
    g_admin_locked = !g_admin_locked;
    show_route("");
}

void on_rt_back() { show_route(g_doc->router().back() ? "" : "no back | "); }
void on_rt_fwd() { show_route(g_doc->router().forward() ? "" : "no forward | "); }

// Clicks on #id run `handler` (a missing button is reported as a failed check).
void on_click(const char* id, void (*handler)()) {
    kui::Element* button = by_id(id);
    if (!button) {
        check(cat("ui.", id), false, "button missing");
        return;
    }
    button->addEventListener("click", [handler, id](kui::Event&) {
        try {
            handler();
        } catch (const std::exception& error) {
            std::fprintf(stderr, "%s: %s\n", id, error.what());
        }
    });
}

}  // namespace

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = "KUI API — data binding, observers, themes & router",
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    if (!host.load(kEntryId)) return 2;
    host.start();
    g_doc = window->document();
    kui::tour::begin(*g_doc);
    kui::tour::bindThemeButton(*g_doc);

    run_group("ob", check_observable);
    run_group("mut", check_mutation);
    run_group("th", check_theme);
    run_group("rt", check_router);
    run_group("frames", start_frame_checks);   // finishes the verdict from its timers

    run_group("ob", setup_observable_panel);
    run_group("mut", [] {
        g_mut_panel = new kui::RefPtr<kui::MutationObserver>(kui::MutationObserver::create(
            [](const std::vector<kui::MutationRecord>& records, kui::MutationObserver*) { on_panel_mutations(records); }));
        observe_mut_panel();
    });
    if (g_themes) show_theme();
    show_route("");

    on_click("btn-ob-inc", on_ob_inc);
    on_click("btn-ob-color", on_ob_color);
    on_click("btn-ob-unbind", on_ob_unbind);
    on_click("btn-ob-rebind", on_ob_rebind);
    on_click("btn-mut-add", on_mut_add);
    on_click("btn-mut-remove", on_mut_remove);
    on_click("btn-mut-attr", on_mut_attr);
    on_click("btn-mut-text", on_mut_text);
    on_click("btn-mut-stop", on_mut_stop);
    on_click("btn-mut-start", on_mut_start);
    on_click("btn-rs-grow", on_rs_grow);
    on_click("btn-rs-reset", on_rs_reset);
    on_click("btn-rs-stage", on_rs_stage);
    on_click("btn-io-bottom", on_io_bottom);
    on_click("btn-io-top", on_io_top);
    on_click("btn-th-light", on_th_light);
    on_click("btn-th-dark", on_th_dark);
    on_click("btn-th-list", on_th_list);
    on_click("btn-rt-home", on_rt_home);
    on_click("btn-rt-user", on_rt_user);
    on_click("btn-rt-about", on_rt_about);
    on_click("btn-rt-admin", on_rt_admin);
    on_click("btn-rt-lock", on_rt_lock);
    on_click("btn-rt-back", on_rt_back);
    on_click("btn-rt-fwd", on_rt_fwd);
    return kui::Platform::run();
}
