# Analytics Dashboard

实时监控仪表盘：宿主用定时器驱动一条数据流，同一份数据绑到指标卡、两张行内 SVG 折线图、服务表和告警列表上，侧栏切换三个面板。

- **怎么操作**：放着不动，数字与图每秒刷新一次（工具栏「Every」改成 0.5 / 1 / 2 秒）；Pause 暂停后可以 Step 一拍一拍走，Reset 重新播种并预跑 30 拍（图从一开始就是满的）。
  侧栏切 Overview / Services / Alerts；Services 里按名字 / 延迟 / 请求数排序、勾「Only problems」只看有问题的服务；Alerts 里逐条 Ack 或 Acknowledge all。右上角按钮切明暗主题。
- **数据**：四个服务（API Gateway、Auth Service、Search、Database）每拍各出一组延迟 / 每秒请求数 / 错误数，由固定种子（20261210）的线性同余发生器产生，
  延迟 = 基准 ± 30 ms，7% 的机会突增 110 ms；所以重置后的每一拍都是确定的（用例靠这个逐拍核对）。延迟 ≥ 160 ms 是 Warning，≥ 200 ms 是 Critical 并追加一条告警（只留最近 8 条）。
- **看哪里**：指标卡下面是与上一拍的差；两张图是最近 30 拍的总请求数与平均延迟，图下写最小 / 最大值；侧栏 Alerts 上的红色数字是未确认的告警数。
- **图怎么画的**：`<svg viewBox="0 0 290 100" preserveAspectRatio="none">` 里一个 `<polygon>`（面积）加一个 `<polyline>`（折线），宿主每拍改它们的 `points` 属性（横轴每拍 10 个单位，纵轴按固定范围换算，全是整数）。
  颜色用 `currentColor`，由 svg 元素在页面 CSS 里的 `color: var(--kx-accent)` 给，所以切主题时图跟着换色。图形的填充 / 描边写成 SVG 属性而不是 CSS 规则：行内 SVG 由独立的 SVG 渲染器画，
  页面的作者样式会被原样注入过去，而那边遇到共享样式里的 `::placeholder` 规则会让整张样式表失效（CSS 规则里的 `fill` / `stroke` 全部不生效）。
- **与 `native/showcase/01_dashboard` 的分工**：那边是销售仪表盘（订单、搜索、时间范围、CSS 柱状图、新建 / 完成订单）；这里是定时器驱动的数据流、行内 SVG 图表、阈值告警与确认。
- **文件**：`page.html` 是各语言共用的页面（共享样式 `../../_shared/kui-example.css`，页面没有脚本），`main.cpp` 是 C++ 母版；C / Go / Rust 的入口在 `examples/{c,go,rust}/apps/dashboard/`，
  C++ Wrapper 与母版同源编译。
- **平台**：Windows 实测；页面与宿主不含平台相关代码。
