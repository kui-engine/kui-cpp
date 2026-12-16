// 扩展数据表：表里每一格都是宿主向扩展要来的——getRowCount() 说有几行，getRow(i) 返回一行的六个值（id 整数、名字、组、分数整数、趋势浮点、是否活跃布尔）。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑（调扩展都经页面里隐藏的 #handle，它是 <kui-hello mode="data">）：
//   载入    启动与每次 Refresh data 时：getRowCount 之后逐行 getRow(0..n-1)；#revision 写「revision <getRevision>」。Refresh data = refreshData()（扩展换一版数据，行数 10～13 与每行的值都变）再重新载入，并清掉选中行。
//   表格    #rows 里一行一个 <tr class="row" data-id="<id>">（选中的再加 sel），单元格依次 c-id、c-name、c-team、c-score、c-trend（%+.1f，如 +2.5、-1.0、+0.0）、c-active（yes / no，no 的单元格再加 no）。
//   过滤    #filter（input 事件）：名字或组包含这段文字（按 ASCII 不分大小写）；#activeOnly（change 事件）：只留活跃的。
//   排序    点 Name / Team / Score / Trend 表头：换列 = 升序，再点同一列 = 升降翻转；表头加 class asc / desc（页面里用 ::after 画 ▲ ▼，Name 与 Team 不分大小写）；没点过时按 id 升序。分数 / 趋势相同或名字相同时按 id 升序。
//   汇总    #summary：「<可见行数> of <总行数> rows · <可见里活跃的> active · avg score <可见行平均分，一位小数，四舍五入；没有可见行写 —>」。
//   详情    点一行选中它：#detail 写「#<id> <名字> · <组> · score <分数> · trend <趋势> · active / inactive」；没选中写「Select a row.」。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"
#include "../_find_extensions_dir.h"

namespace {

constexpr const char* kEntryId = "native/extension/07_data_table";

struct Row {
    long long id = 0;
    std::string name, team;
    long long score = 0;
    double trend = 0;
    bool active = false;
};

enum class Column { None, Name, Team, Score, Trend };

struct State {
    kui::Document* doc = nullptr;
    kui::ExtensionManager* manager = nullptr;
    std::vector<Row> rows;
    Column sortColumn = Column::None;
    bool sortDesc = false;
    long long selectedId = 0;   // 0 = 没有选中
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

std::string lower(std::string text) {
    for (auto& ch : text) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    }
    return text;
}

std::string escapeHtml(const std::string& text) {
    std::string out;
    for (char ch : text) {
        if (ch == '&') out += "&amp;";
        else if (ch == '<') out += "&lt;";
        else if (ch == '>') out += "&gt;";
        else out += ch;
    }
    return out;
}

std::string format(const char* pattern, double value) {
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, pattern, value);
    return buffer;
}

void loadRows() {
    g.rows.clear();
    auto* handle = byId("handle");
    const auto count = g.manager->invoke(handle, "getRowCount");
    const long long n = count && !count.values.empty() ? static_cast<long long>(count.values[0].intValue) : 0;
    for (long long i = 0; i < n; ++i) {
        const auto result = g.manager->invoke(handle, "getRow", {kui::ExtensionValue::integer(i)});
        if (!result || result.values.size() != 6) continue;
        Row row;
        row.id = static_cast<long long>(result.values[0].intValue);
        row.name = result.values[1].stringValue;
        row.team = result.values[2].stringValue;
        row.score = static_cast<long long>(result.values[3].intValue);
        row.trend = result.values[4].floatValue;
        row.active = result.values[5].boolValue;
        g.rows.push_back(row);
    }
    const auto revision = g.manager->invoke(handle, "getRevision");
    setText("revision", "revision " + std::to_string(revision && !revision.values.empty() ? static_cast<long long>(revision.values[0].intValue) : 0));
}

const char* headerId(Column column) {
    switch (column) {
    case Column::Name: return "hName";
    case Column::Team: return "hTeam";
    case Column::Score: return "hScore";
    case Column::Trend: return "hTrend";
    default: return "";
    }
}

void render() {
    const std::string filter = lower(kui::examples::controlValue(byId("filter")));
    const bool activeOnly = kui::examples::controlChecked(byId("activeOnly"));
    std::vector<Row> shown;
    for (const auto& row : g.rows) {
        if (activeOnly && !row.active) continue;
        if (!filter.empty() && lower(row.name).find(filter) == std::string::npos && lower(row.team).find(filter) == std::string::npos) continue;
        shown.push_back(row);
    }
    if (g.sortColumn != Column::None) {
        std::stable_sort(shown.begin(), shown.end(), [](const Row& a, const Row& b) {
            int order = 0;   // < 0：a 在前
            switch (g.sortColumn) {
            case Column::Name: order = lower(a.name).compare(lower(b.name)); break;
            case Column::Team: order = lower(a.team).compare(lower(b.team)); break;
            case Column::Score: order = a.score < b.score ? -1 : (a.score > b.score ? 1 : 0); break;
            case Column::Trend: order = a.trend < b.trend ? -1 : (a.trend > b.trend ? 1 : 0); break;
            default: break;
            }
            if (order != 0) return g.sortDesc ? order > 0 : order < 0;
            return a.id < b.id;   // 相同时按 id 升序（不随升降翻转）
        });
    } else {
        std::stable_sort(shown.begin(), shown.end(), [](const Row& a, const Row& b) { return a.id < b.id; });
    }

    std::string html;
    long long active = 0, scoreSum = 0;
    for (const auto& row : shown) {
        if (row.active) ++active;
        scoreSum += row.score;
        html += std::string("<tr class=\"row") + (row.id == g.selectedId ? " sel" : "") + "\" data-id=\"" + std::to_string(row.id) + "\"><td class=\"c-id\">" + std::to_string(row.id) +
                "</td><td class=\"c-name\">" + escapeHtml(row.name) + "</td><td class=\"c-team\">" + escapeHtml(row.team) + "</td><td class=\"c-score\">" + std::to_string(row.score) +
                "</td><td class=\"c-trend\">" + format("%+.1f", row.trend) + "</td><td class=\"c-active" + (row.active ? "" : " no") + "\">" + (row.active ? "yes" : "no") + "</td></tr>";
    }
    byId("rows")->setInnerHTML(html);

    const std::string average = shown.empty() ? std::string("—") : format("%.1f", std::round(static_cast<double>(scoreSum) / static_cast<double>(shown.size()) * 10.0) / 10.0);
    setText("summary", std::to_string(shown.size()) + " of " + std::to_string(g.rows.size()) + " rows · " + std::to_string(active) + " active · avg score " + average);

    for (Column column : {Column::Name, Column::Team, Column::Score, Column::Trend}) {
        const bool right = column == Column::Score || column == Column::Trend;
        std::string cls = std::string("sortable") + (right ? " r" : "");
        if (column == g.sortColumn) cls += g.sortDesc ? " desc" : " asc";
        byId(headerId(column))->setClassName(cls);
    }

    std::string detail = "Select a row.";
    for (const auto& row : g.rows) {
        if (row.id == g.selectedId) {
            detail = "#" + std::to_string(row.id) + " " + row.name + " · " + row.team + " · score " + std::to_string(row.score) + " · trend " + format("%+.1f", row.trend) + " · " +
                     (row.active ? "active" : "inactive");
        }
    }
    setText("detail", detail);
}

void sortBy(Column column) {
    if (g.sortColumn == column) {
        g.sortDesc = !g.sortDesc;
    } else {
        g.sortColumn = column;
        g.sortDesc = false;
    }
    render();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Extension Data Table",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    doc->initExtensions(kui_examples_internal::findExtensionsDir("kui_ext_hello"));
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.manager = doc->extensionManager();

    loadRows();
    render();

    byId("refresh")->addEventListener("click", [](kui::Event&) {
        g.manager->invoke(byId("handle"), "refreshData");
        g.selectedId = 0;
        loadRows();
        render();
    });
    byId("filter")->addEventListener("input", [](kui::Event&) { render(); });
    byId("activeOnly")->addEventListener("change", [](kui::Event&) { render(); });
    byId("hName")->addEventListener("click", [](kui::Event&) { sortBy(Column::Name); });
    byId("hTeam")->addEventListener("click", [](kui::Event&) { sortBy(Column::Team); });
    byId("hScore")->addEventListener("click", [](kui::Event&) { sortBy(Column::Score); });
    byId("hTrend")->addEventListener("click", [](kui::Event&) { sortBy(Column::Trend); });
    byId("rows")->addEventListener("click", [](kui::Event& event) {
        auto* target = kui::examples::eventTarget(event);
        auto* row = target ? target->closest("tr.row") : nullptr;
        if (!row) return;
        g.selectedId = std::atoll(row->getAttribute("data-id").c_str());
        render();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
