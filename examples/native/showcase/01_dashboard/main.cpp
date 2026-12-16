// 销售仪表盘：宿主持有一份订单数据（36 笔，按公式生成：月份 = i / 3，客户 = (5i + 1) % 6，商品 = (3i + i / 4) % 5，数量 = 1 + i % 3 + i / 12，
// i % 9 == 5 的是 Cancelled、最后两笔是 Pending，其余 Completed），页面上的每个数字都是从「搜索词 × 时间范围」筛出来的订单现算的：
// 四张指标卡（营收 = Completed 的金额合计、订单数、客户数、完成率，营收旁边是与前一个等长时间段的比较，整数运算保留一位小数）、月度营收柱状图（柱高 = 当月营收 / 最高月营收，
// 最高那根换成绿色并在标题旁写出月份与金额）、最近 4 笔订单；侧栏切换 Overview / Orders / Customers / Products 四个视图（Orders 旁边的角标是待处理订单数；
// 订单视图多一个状态下拉，Pending 的订单有 Complete 按钮，点了就变成 Completed、营收立刻跟着涨；Customers / Products 按客户 / 商品汇总）。
// 顶部：搜索框（订单号 / 客户 / 商品，不分大小写，Esc 清空）、时间范围下拉（近 3 / 6 / 12 个月）、New order 按钮（按公式新增一笔 12 月的 Pending 订单）。
// #view 每次由宿主整块重画；页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <utility>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/showcase/01_dashboard";

const char* const kCustomers[] = {"Alice Liu", "Bob Kim", "Carol Wang", "Dave Miller", "Eve Johnson", "Frank Zhou"};
constexpr int kCustomerCount = 6;
struct Product {
    const char* name;
    int price;
};
constexpr Product kProducts[] = {{"Starter", 49}, {"Team", 149}, {"Business", 299}, {"Support", 79}, {"Training", 199}};
constexpr int kProductCount = 5;
const char* const kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
const char* const kStatusNames[] = {"Completed", "Pending", "Cancelled"};
const char* const kStatusClasses[] = {"kx-tag kx-tag-success", "kx-tag kx-tag-warning", "kx-tag kx-tag-danger"};

struct Order {
    int id;
    int customer;
    int product;
    int qty;
    int month;   // 0..11
    int status;  // 0 Completed、1 Pending、2 Cancelled
};

int amountOf(const Order& o) { return kProducts[o.product].price * o.qty; }

struct State {
    kui::Document* doc = nullptr;
    std::vector<Order> orders;
    int newCount = 0;
    std::string view = "overview";
    int range = 6;
    std::string statusFilter = "all";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

std::string lower(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

std::string trim(const std::string& text) {
    std::size_t a = 0;
    std::size_t b = text.size();
    while (a < b && text[a] == ' ') ++a;
    while (b > a && text[b - 1] == ' ') --b;
    return text.substr(a, b - a);
}

// 12345 -> "$12,345"
std::string money(int value) {
    std::string digits = std::to_string(value);
    std::string out;
    int count = 0;
    for (int i = static_cast<int>(digits.size()) - 1; i >= 0; --i) {
        out.insert(out.begin(), digits[static_cast<std::size_t>(i)]);
        if (++count % 3 == 0 && i > 0) out.insert(out.begin(), ',');
    }
    return "$" + out;
}

void seedOrders() {
    g.orders.clear();
    for (int i = 0; i < 36; ++i) {
        const int status = i % 9 == 5 ? 2 : (i >= 34 ? 1 : 0);
        g.orders.push_back({1001 + i, (i * 5 + 1) % kCustomerCount, (i * 3 + i / 4) % kProductCount, 1 + i % 3 + i / 12, i / 3, status});
    }
}

// 新订单：编号接着最大的往后，客户 / 商品 / 数量按已新建的个数 n 取，总是 12 月的 Pending。
Order newOrder() {
    const int n = g.newCount;
    int nextId = 0;
    for (const Order& o : g.orders) nextId = o.id > nextId ? o.id : nextId;
    return {nextId + 1, (n * 5 + 3) % kCustomerCount, (n * 2 + 1) % kProductCount, 1 + n % 3, 11, 1};
}

std::string needle() { return lower(trim(kui::examples::controlValue(byId("search")))); }

bool matches(const Order& o, const std::string& text) {
    if (text.empty()) return true;
    return std::to_string(o.id).find(text) != std::string::npos || lower(kCustomers[o.customer]).find(text) != std::string::npos ||
           lower(kProducts[o.product].name).find(text) != std::string::npos;
}

// 时间范围内（最近 range 个月，再往前推 shift 个月）并且匹配搜索词的订单。
std::vector<Order> visible(int shift) {
    const std::string text = needle();
    const int lo = 12 - g.range - shift;
    const int hi = 12 - shift;
    std::vector<Order> out;
    for (const Order& o : g.orders) {
        if (o.month >= lo && o.month < hi && matches(o, text)) out.push_back(o);
    }
    return out;
}

int revenueOf(const std::vector<Order>& orders) {
    int sum = 0;
    for (const Order& o : orders) {
        if (o.status == 0) sum += amountOf(o);
    }
    return sum;
}

// 与前一个等长时间段的营收变化，千分比整数（向零取整）出一位小数；没有可比的时间段或前一段营收为 0 时是 "n/a"。
std::string deltaText(int current, int previous, bool hasPrevious) {
    if (!hasPrevious || previous == 0) return "n/a";
    const int d = (current - previous) * 1000 / previous;
    const int a = d < 0 ? -d : d;
    return std::string(d >= 0 ? "+" : "-") + std::to_string(a / 10) + "." + std::to_string(a % 10) + "%";
}

std::string tag(const char* cls, const std::string& text) { return std::string("<span class=\"") + cls + "\">" + text + "</span>"; }

std::string overviewHtml(const std::vector<Order>& vis) {
    int completed = 0, pending = 0, cancelled = 0;
    bool seenCustomer[kCustomerCount] = {};
    int customers = 0;
    for (const Order& o : vis) {
        if (o.status == 0) ++completed;
        else if (o.status == 1) ++pending;
        else ++cancelled;
        if (!seenCustomer[o.customer]) {
            seenCustomer[o.customer] = true;
            ++customers;
        }
    }
    const int revenue = revenueOf(vis);
    const bool hasPrevious = g.range * 2 <= 12;
    const std::string delta = deltaText(revenue, hasPrevious ? revenueOf(visible(g.range)) : 0, hasPrevious);
    const int rate = vis.empty() ? 0 : completed * 100 / static_cast<int>(vis.size());

    std::string deltaClass = "kpi-note";
    if (delta != "n/a") deltaClass += delta[0] == '+' ? " up" : " down";
    std::string html = "<div class=\"kpis\">";
    html += "<div class=\"kpi kx-stat\"><span class=\"kx-stat-label\">Revenue</span><span id=\"kRevenue\" class=\"kx-stat-value\">" + money(revenue) +
            "</span><span id=\"dRevenue\" class=\"" + deltaClass + "\">" + (delta == "n/a" ? std::string("no prior period") : delta + " vs prev") + "</span></div>";
    html += "<div class=\"kpi kx-stat\"><span class=\"kx-stat-label\">Orders</span><span id=\"kOrders\" class=\"kx-stat-value\">" + std::to_string(vis.size()) +
            "</span><span id=\"dOrders\" class=\"kpi-note\">" + std::to_string(pending) + " pending</span></div>";
    html += "<div class=\"kpi kx-stat\"><span class=\"kx-stat-label\">Customers</span><span id=\"kCustomers\" class=\"kx-stat-value\">" + std::to_string(customers) +
            "</span><span id=\"dCustomers\" class=\"kpi-note\">of " + std::to_string(kCustomerCount) + " total</span></div>";
    html += "<div class=\"kpi kx-stat\"><span class=\"kx-stat-label\">Completion</span><span id=\"kRate\" class=\"kx-stat-value\">" + std::to_string(rate) +
            "%</span><span id=\"dRate\" class=\"kpi-note\">" + std::to_string(cancelled) + " cancelled</span></div>";
    html += "</div>";

    // 月度营收：最近 range 个月，每月 Completed 订单的金额合计。
    int values[12] = {};
    int maxValue = 0;
    int peak = -1;
    for (const Order& o : vis) {
        if (o.status == 0) values[o.month] += amountOf(o);
    }
    for (int m = 12 - g.range; m < 12; ++m) {
        if (values[m] > maxValue) {
            maxValue = values[m];
            peak = m;
        }
    }
    std::string bars;
    std::string labels;
    for (int m = 12 - g.range; m < 12; ++m) {
        const int height = maxValue > 0 ? values[m] * 100 / maxValue : 0;
        bars += std::string("<div class=\"bar") + (m == peak ? " peak" : "") + "\" style=\"height:" + std::to_string(height) + "%\" title=\"" + kMonths[m] + ": " +
                money(values[m]) + "\" data-month=\"" + std::to_string(m) + "\" data-value=\"" + std::to_string(values[m]) + "\"></div>";
        labels += std::string("<span class=\"mlabel\">") + kMonths[m] + "</span>";
    }
    const std::string peakText = peak < 0 ? std::string("No completed sales") : std::string("Peak ") + kMonths[peak] + " \xC2\xB7 " + money(maxValue);
    html += "<div class=\"panel\"><div class=\"panel-head\"><span>Monthly revenue</span><span id=\"peakTag\" class=\"" +
            std::string(peak < 0 ? "kx-tag" : "kx-tag kx-tag-success") + "\">" + peakText + "</span></div><div id=\"bars\" class=\"bars\">" + bars +
            "</div><div class=\"labels\">" + labels + "</div></div>";

    // 最近 4 笔订单（编号大的在前）。
    html += "<div class=\"panel\"><div class=\"panel-head\"><span>Recent orders</span><span class=\"kx-muted\">latest 4</span></div>";
    if (vis.empty()) {
        html += "<div class=\"empty\">No orders match</div>";
    } else {
        html += "<table id=\"recent\" class=\"grid\"><tr><th>ID</th><th>Customer</th><th>Product</th><th class=\"num\">Amount</th><th>Status</th></tr>";
        int shown = 0;
        for (auto it = vis.rbegin(); it != vis.rend() && shown < 4; ++it, ++shown) {
            html += "<tr><td>#" + std::to_string(it->id) + "</td><td class=\"who\">" + kCustomers[it->customer] + "</td><td>" + kProducts[it->product].name +
                    "</td><td class=\"num\">" + money(amountOf(*it)) + "</td><td>" + tag(kStatusClasses[it->status], kStatusNames[it->status]) + "</td></tr>";
        }
        html += "</table>";
    }
    return html + "</div>";
}

std::string ordersHtml(const std::vector<Order>& vis, int* shownOut) {
    std::string html;
    int shown = 0;
    for (auto it = vis.rbegin(); it != vis.rend(); ++it) {
        if (g.statusFilter != "all" && g.statusFilter != kStatusNames[it->status]) continue;
        ++shown;
        html += "<tr><td>#" + std::to_string(it->id) + "</td><td class=\"who\">" + kCustomers[it->customer] + "</td><td>" + kProducts[it->product].name + "</td><td>" +
                kMonths[it->month] + "</td><td class=\"num\">" + money(amountOf(*it)) + "</td><td>" + tag(kStatusClasses[it->status], kStatusNames[it->status]) + "</td><td>";
        if (it->status == 1) html += "<button class=\"kx-btn kx-btn-sm\" type=\"button\" data-complete=\"" + std::to_string(it->id) + "\">Complete</button>";
        html += "</td></tr>";
    }
    *shownOut = shown;
    if (shown == 0) return "<div class=\"empty\">No orders match</div>";
    return "<table id=\"ordersTable\" class=\"grid\"><tr><th>ID</th><th>Customer</th><th>Product</th><th>Month</th><th class=\"num\">Amount</th><th>Status</th><th></th></tr>" + html +
           "</table>";
}

// 汇总表（Customers / Products 共用）：每行 {名字, 单价文字（只有商品有）, 订单或件数, 营收}，按营收降序、同营收按名字，份额条按最高营收归一。
struct Row {
    std::string name;
    int count = 0;
    int revenue = 0;
};

std::string summaryTable(const char* id, const char* firstHead, const char* countHead, std::vector<Row> rows) {
    for (std::size_t i = 0; i < rows.size(); ++i) {
        for (std::size_t j = i + 1; j < rows.size(); ++j) {
            if (rows[j].revenue > rows[i].revenue || (rows[j].revenue == rows[i].revenue && rows[j].name < rows[i].name)) std::swap(rows[i], rows[j]);
        }
    }
    if (rows.empty()) return "<div class=\"empty\">No orders match</div>";
    const int top = rows[0].revenue;
    std::string html = std::string("<table id=\"") + id + "\" class=\"grid\"><tr><th>" + firstHead + "</th><th class=\"num\">" + countHead + "</th><th class=\"num\">Revenue</th><th>Share</th></tr>";
    for (const Row& row : rows) {
        const int share = top > 0 ? row.revenue * 100 / top : 0;
        html += "<tr><td class=\"who\">" + row.name + "</td><td class=\"num\">" + std::to_string(row.count) + "</td><td class=\"num\">" + money(row.revenue) +
                "</td><td><div class=\"share\"><div class=\"share-fill\" style=\"width:" + std::to_string(share) + "%\"></div></div></td></tr>";
    }
    return html + "</table>";
}

std::string customersHtml(const std::vector<Order>& vis) {
    std::vector<Row> rows;
    for (int c = 0; c < kCustomerCount; ++c) {
        Row row;
        row.name = kCustomers[c];
        bool any = false;
        for (const Order& o : vis) {
            if (o.customer != c) continue;
            any = true;
            ++row.count;
            if (o.status == 0) row.revenue += amountOf(o);
        }
        if (any) rows.push_back(row);
    }
    return summaryTable("customersTable", "Customer", "Orders", rows);
}

std::string productsHtml(const std::vector<Order>& vis) {
    std::vector<Row> rows;
    for (int p = 0; p < kProductCount; ++p) {
        Row row;
        row.name = kProducts[p].name;
        bool any = false;
        for (const Order& o : vis) {
            if (o.product != p) continue;
            any = true;
            if (o.status == 0) {
                row.count += o.qty;
                row.revenue += amountOf(o);
            }
        }
        if (any) rows.push_back(row);
    }
    return summaryTable("productsTable", "Product", "Units", rows);
}

std::string plural(std::size_t n, const char* word) { return std::to_string(n) + " " + word + (n == 1 ? "" : "s"); }

// 重画：note 是刚发生的动作的一句话（添加 / 完成了哪一笔），只在这一次重画里显示在汇总行末尾。
void render(const std::string& note) {
    const std::vector<Order> vis = visible(0);
    int shown = static_cast<int>(vis.size());
    std::string html;
    if (g.view == "overview") html = overviewHtml(vis);
    else if (g.view == "orders") html = ordersHtml(vis, &shown);
    else if (g.view == "customers") html = customersHtml(vis);
    else html = productsHtml(vis);
    byId("view")->setInnerHTML(html);

    const std::string typed = trim(kui::examples::controlValue(byId("search")));
    std::string summary = std::string("Last ") + std::to_string(g.range) + " months \xC2\xB7 " + plural(vis.size(), "order");
    if (!typed.empty()) summary += " matching \"" + typed + "\"";
    if (g.view == "orders" && g.statusFilter != "all") summary += " \xC2\xB7 " + std::to_string(shown) + " " + g.statusFilter;
    if (!note.empty()) summary += " \xC2\xB7 " + note;
    setText("summary", summary);

    int pending = 0;
    for (const Order& o : vis) pending += o.status == 1 ? 1 : 0;
    setText("navOrdersCount", std::to_string(pending));
    byId("navOrdersCount")->setClassName(pending > 0 ? "kx-tag kx-tag-warning" : "kx-tag");
    for (const char* view : {"overview", "orders", "customers", "products"}) {
        std::string id = std::string("nav") + static_cast<char>(view[0] - 'a' + 'A') + (view + 1);
        byId(id.c_str())->setAttribute("aria-current", g.view == view ? "page" : "false");
    }
    byId("statusFilter")->setClassName(g.view == "orders" ? "kx-select" : "kx-select kx-hidden");
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Dashboard",
        .width  = 1024,
        .height = 700,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    seedOrders();
    render("");

    byId("nav")->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* item = target ? target->closest(".nav-item") : nullptr;
        if (!item || !item->hasAttribute("data-view")) return;
        g.view = std::string(item->getAttribute("data-view"));
        render("");
    });
    byId("search")->addEventListener("input", [](kui::Event&) { render(""); });
    byId("search")->addEventListener("keydown", [](kui::Event& e) {
        if (static_cast<kui::KeyboardEvent&>(e).key() != "Escape") return;
        kui::examples::setControlValue(byId("search"), "");
        render("");
    });
    byId("range")->addEventListener("change", [](kui::Event&) {
        g.range = std::stoi(kui::examples::controlValue(byId("range")));
        render("");
    });
    byId("statusFilter")->addEventListener("change", [](kui::Event&) {
        g.statusFilter = kui::examples::controlValue(byId("statusFilter"));
        render("");
    });
    byId("newOrder")->addEventListener("click", [](kui::Event&) {
        const Order order = newOrder();
        g.orders.push_back(order);
        ++g.newCount;
        render("Order #" + std::to_string(order.id) + " added");
    });
    byId("view")->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* button = target ? target->closest("button[data-complete]") : nullptr;
        if (!button) return;
        const int id = std::stoi(std::string(button->getAttribute("data-complete")));
        for (Order& o : g.orders) {
            if (o.id == id) o.status = 0;
        }
        render("Order #" + std::to_string(id) + " completed");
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
