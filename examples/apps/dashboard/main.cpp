// Analytics Dashboard：一个实时监控仪表盘——同一份数据绑到指标卡、两张图、服务表和告警列表上。
// 宿主每拍（Platform::setInterval，默认 1 秒）用固定种子的线性同余发生器给四个服务各产出一组延迟 / 每秒请求数 / 错误数，
// 记下最近 30 拍的总请求数与平均延迟；页面（同目录 page.html，各语言共用）只负责样子，没有脚本。
// - 概览：四张指标卡（与上一拍的差值）、两张行内 SVG 折线图（宿主改 <polyline> / <polygon> 的 points 属性，颜色用 currentColor 跟主题）。
// - 服务：表格按名字 / 延迟 / 请求数排序，可只看有问题的服务（延迟 ≥ 160 ms 为 Warning，≥ 200 ms 为 Critical）。
// - 告警：某个服务延迟 ≥ 200 ms 时追加一条（只留最近 8 条），可逐条或一次全部确认；侧栏上的数字是未确认的条数。
// - 工具栏：暂停 / 继续、暂停时单步、重置（重新播种并预跑 30 拍）、刷新间隔 0.5 / 1 / 2 秒。
// 与 native/showcase/01_dashboard（订单、搜索、时间范围、CSS 柱状图）的分工：这里是定时器驱动的数据流与 SVG 图表。
#include <kui/kui.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/dashboard";
constexpr std::uint32_t kSeed = 20261210u;
constexpr int kHistory = 30;     // 图上保留的拍数，也是重置后预跑的拍数
constexpr int kMaxAlerts = 8;
constexpr int kWarnMs = 160;
constexpr int kCriticalMs = 200;

struct Service {
    const char* name;
    int baseLatency;
    int baseRps;
    int latency = 0;
    int rps = 0;
    int errors = 0;
};

struct Alert {
    int id;
    int tick;
    std::string service;
    int latency;
    bool acked;
};

kui::Document* g_doc = nullptr;
std::vector<Service> g_services;
std::uint32_t g_state = kSeed;
int g_tick = 0;
std::vector<int> g_rpsHistory;
std::vector<int> g_latencyHistory;
std::vector<Alert> g_alerts;
int g_nextAlertId = 1;
bool g_running = true;
unsigned g_timer = 0;
unsigned g_intervalMs = 1000;
std::string g_sort = "name";

// 线性同余发生器（模 2^31），取高位再取模：各语言用同样的整数运算得到同样的序列。
int rnd(int n) {
    g_state = (g_state * 1103515245u + 12345u) & 0x7fffffffu;
    return static_cast<int>((g_state >> 16) % static_cast<std::uint32_t>(n));
}

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

void setAttr(const char* id, const char* name, const std::string& value) {
    if (auto* element = byId(id)) element->setAttribute(name, value);
}

void setDisabled(const char* id, bool disabled) {
    auto* element = byId(id);
    if (!element) return;
    if (disabled)
        element->setAttribute("disabled", "");
    else
        element->removeAttribute("disabled");
}

const char* statusOf(int latency) {
    return latency >= kCriticalMs ? "Critical" : latency >= kWarnMs ? "Warning" : "OK";
}

const char* tagOf(int latency) {
    return latency >= kCriticalMs ? "kx-tag kx-tag-danger" : latency >= kWarnMs ? "kx-tag kx-tag-warning" : "kx-tag kx-tag-success";
}

// 一拍：每个服务的延迟 = 基准 ± 30，7% 的机会突增 110 ms（同时多 6 个错误）；请求数 = 基准 ± 40；错误 0～3。
void tick() {
    ++g_tick;
    int totalRps = 0;
    int totalLatency = 0;
    for (auto& service : g_services) {
        service.latency = service.baseLatency + rnd(61) - 30;
        const bool spike = rnd(100) < 7;
        if (spike) service.latency += 110;
        service.rps = service.baseRps + rnd(81) - 40;
        service.errors = rnd(4) + (spike ? 6 : 0);
        totalRps += service.rps;
        totalLatency += service.latency;
        if (service.latency >= kCriticalMs) {
            g_alerts.push_back({g_nextAlertId++, g_tick, service.name, service.latency, false});
            if (static_cast<int>(g_alerts.size()) > kMaxAlerts) g_alerts.erase(g_alerts.begin());
        }
    }
    g_rpsHistory.push_back(totalRps);
    g_latencyHistory.push_back(totalLatency / static_cast<int>(g_services.size()));
    if (static_cast<int>(g_rpsHistory.size()) > kHistory) {
        g_rpsHistory.erase(g_rpsHistory.begin());
        g_latencyHistory.erase(g_latencyHistory.begin());
    }
}

void reset() {
    g_services = {{"API Gateway", 120, 420}, {"Auth Service", 80, 160}, {"Search", 150, 240}, {"Database", 60, 300}};
    g_state = kSeed;
    g_tick = 0;
    g_rpsHistory.clear();
    g_latencyHistory.clear();
    g_alerts.clear();
    g_nextAlertId = 1;
    for (int i = 0; i < kHistory; ++i) tick();
}

std::string deltaText(const std::vector<int>& history, const char* unit) {
    if (history.size() < 2) return "no change";
    const int delta = history.back() - history[history.size() - 2];
    if (delta == 0) return "no change";
    return (delta > 0 ? "+" : "") + std::to_string(delta) + unit + " vs last tick";
}

// 图：横轴每拍 10 个单位（30 拍 = 0～290），纵轴 0～100 自上而下；值先夹到 [lo, hi] 再按比例换算，全用整数。
void renderChart(const char* lineId, const char* areaId, const char* rangeId, const std::vector<int>& history,
                 int lo, int hi, const char* unit) {
    std::string points;
    for (std::size_t i = 0; i < history.size(); ++i) {
        const int value = std::clamp(history[i], lo, hi);
        const int y = 100 - (value - lo) * 100 / (hi - lo);
        if (i) points += ' ';
        points += std::to_string(i * 10) + "," + std::to_string(y);
    }
    setAttr(lineId, "points", points);
    const std::string last = std::to_string(history.empty() ? 0 : (history.size() - 1) * 10);
    setAttr(areaId, "points", "0,100 " + points + " " + last + ",100");
    if (history.empty()) {
        setText(rangeId, "no data");
        return;
    }
    const auto [low, high] = std::minmax_element(history.begin(), history.end());
    setText(rangeId, "min " + std::to_string(*low) + unit + " · max " + std::to_string(*high) + unit + " · last " +
                         std::to_string(history.size()) + " ticks");
}

int openAlerts() {
    return static_cast<int>(std::count_if(g_alerts.begin(), g_alerts.end(), [](const Alert& a) { return !a.acked; }));
}

void renderServices() {
    std::vector<const Service*> rows;
    for (const auto& service : g_services) rows.push_back(&service);
    std::stable_sort(rows.begin(), rows.end(), [](const Service* a, const Service* b) {
        if (g_sort == "latency") return a->latency > b->latency;
        if (g_sort == "rps") return a->rps > b->rps;
        return std::string(a->name) < std::string(b->name);
    });
    const bool onlyProblems = kui::examples::controlChecked(byId("onlyProblems"));
    int warnings = 0;
    int critical = 0;
    int shown = 0;
    std::string html;
    for (const Service* service : rows) {
        if (service->latency >= kCriticalMs)
            ++critical;
        else if (service->latency >= kWarnMs)
            ++warnings;
        if (onlyProblems && service->latency < kWarnMs) continue;
        ++shown;
        html += "<tr><td>" + std::string(service->name) + "</td><td><span class=\"" + tagOf(service->latency) + "\">" +
                statusOf(service->latency) + "</span></td><td class=\"num\">" + std::to_string(service->latency) +
                " ms</td><td class=\"num\">" + std::to_string(service->rps) + "</td><td class=\"num\">" +
                std::to_string(service->errors) + "</td></tr>";
    }
    if (shown == 0) html = "<tr><td class=\"empty\" colspan=\"5\">All services are OK</td></tr>";
    if (auto* body = byId("serviceRows")) body->setInnerHTML(html);
    const std::string counts = std::to_string(warnings) + " warning · " + std::to_string(critical) + " critical";
    setText("summary", onlyProblems ? "Showing " + std::to_string(shown) + " of " + std::to_string(g_services.size()) + " · " + counts
                                    : std::to_string(g_services.size()) + " services · " + counts);
    setAttr("sortName", "class", g_sort == "name" ? "kx-btn kx-btn-sm active" : "kx-btn kx-btn-sm");
    setAttr("sortLatency", "class", g_sort == "latency" ? "kx-btn kx-btn-sm active" : "kx-btn kx-btn-sm");
    setAttr("sortRps", "class", g_sort == "rps" ? "kx-btn kx-btn-sm active" : "kx-btn kx-btn-sm");
}

// 告警列表新的在上；未确认的带 Ack 按钮（data-alert = 编号，列表上统一接 click）。
void renderAlerts() {
    const int open = openAlerts();
    std::string html;
    for (auto it = g_alerts.rbegin(); it != g_alerts.rend(); ++it) {
        const std::string what = "<span class=\"what\">#" + std::to_string(it->id) + " · tick " + std::to_string(it->tick) + " · " +
                                 it->service + " latency " + std::to_string(it->latency) + " ms</span>";
        if (it->acked)
            html += "<li class=\"acked\">" + what + "<span class=\"kx-tag\">Acknowledged</span></li>";
        else
            html += "<li class=\"open\">" + what + "<button class=\"kx-btn kx-btn-sm\" type=\"button\" data-alert=\"" +
                    std::to_string(it->id) + "\">Ack</button></li>";
    }
    if (g_alerts.empty()) html = "<li class=\"empty\">No alerts yet</li>";
    if (auto* list = byId("alertList")) list->setInnerHTML(html);
    setText("alertSummary", g_alerts.empty() ? std::string("No alerts yet")
                                             : std::to_string(open) + " open · " + std::to_string(g_alerts.size()) + " shown");
    setDisabled("ackAll", open == 0);
    setText("alertBadge", std::to_string(open));
    setAttr("alertBadge", "class", open ? "badge" : "badge kx-hidden");
    setText("kpiAlerts", std::to_string(open));
}

void render() {
    const int rps = g_rpsHistory.empty() ? 0 : g_rpsHistory.back();
    const int latency = g_latencyHistory.empty() ? 0 : g_latencyHistory.back();
    int errors = 0;
    for (const auto& service : g_services) errors += service.errors;
    const int tenths = rps ? errors * 1000 / rps : 0;
    setText("kpiRps", std::to_string(rps));
    setText("kpiRpsDelta", deltaText(g_rpsHistory, ""));
    setText("kpiLatency", std::to_string(latency) + " ms");
    setText("kpiLatencyDelta", deltaText(g_latencyHistory, " ms"));
    setText("kpiErrors", std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + "%");
    renderChart("reqLine", "reqArea", "reqRange", g_rpsHistory, 950, 1300, "");
    renderChart("latLine", "latArea", "latRange", g_latencyHistory, 0, 250, " ms");
    renderServices();
    renderAlerts();
    setText("tick", "Tick " + std::to_string(g_tick));
}

void renderRunState() {
    setText("pauseBtn", g_running ? "Pause" : "Resume");
    setText("state", g_running ? "Live" : "Paused");
    setAttr("state", "class", g_running ? "kx-tag kx-tag-success" : "kx-tag kx-tag-warning");
    setDisabled("stepBtn", g_running);
}

void stopTimer() {
    if (g_timer) kui::Platform::clearTimer(g_timer);
    g_timer = 0;
}

void startTimer() {
    stopTimer();
    g_timer = kui::Platform::setInterval([] {
        tick();
        render();
    }, g_intervalMs);
}

void showPanel(const std::string& name) {
    for (const char* panel : {"Overview", "Services", "Alerts"}) {
        const bool active = name == panel;
        setAttr(("nav" + std::string(panel)).c_str(), "class", active ? "nav-item active" : "nav-item");
        setAttr(("panel" + std::string(panel)).c_str(), "class", active ? "panel" : "panel kx-hidden");
    }
}

template <typename Fn>
void on(const char* id, const char* event, Fn fn) {
    if (auto* element = byId(id)) element->addEventListener(event, [fn](kui::Event& e) { fn(e); });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Analytics Dashboard",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    reset();
    render();
    renderRunState();
    startTimer();

    on("pauseBtn", "click", [](kui::Event&) {
        g_running = !g_running;
        if (g_running)
            startTimer();
        else
            stopTimer();
        renderRunState();
    });
    on("stepBtn", "click", [](kui::Event&) {
        if (g_running) return;
        tick();
        render();
    });
    on("resetBtn", "click", [](kui::Event&) {
        reset();
        render();
        if (g_running) startTimer();   // 重新从整拍开始计时
    });
    on("rate", "change", [](kui::Event&) {
        const std::string value = kui::examples::controlValue(byId("rate"));
        g_intervalMs = value == "500" ? 500u : value == "2000" ? 2000u : 1000u;
        if (g_running) startTimer();
    });

    for (const char* panel : {"Overview", "Services", "Alerts"}) {
        const std::string name = panel;
        on(("nav" + name).c_str(), "click", [name](kui::Event&) { showPanel(name); });
    }

    on("sortName", "click", [](kui::Event&) { g_sort = "name"; renderServices(); });
    on("sortLatency", "click", [](kui::Event&) { g_sort = "latency"; renderServices(); });
    on("sortRps", "click", [](kui::Event&) { g_sort = "rps"; renderServices(); });
    on("onlyProblems", "change", [](kui::Event&) { renderServices(); });

    // 逐条确认：点的是列表里某个 Ack 按钮（data-alert 是告警编号）。
    on("alertList", "click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        if (!target) return;
        const std::string id = target->getAttribute("data-alert");
        if (id.empty()) return;
        for (auto& alert : g_alerts)
            if (std::to_string(alert.id) == id) alert.acked = true;
        renderAlerts();
    });
    on("ackAll", "click", [](kui::Event&) {
        for (auto& alert : g_alerts) alert.acked = true;
        renderAlerts();
    });

    // 明暗两套主题只差根元素上的 data-theme；图表颜色经 svg 的 color（currentColor）取主题色。
    on("themeBtn", "click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    const int code = kui::Platform::run();
    stopTimer();
    return code;
}
