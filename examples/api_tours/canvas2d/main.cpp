// API 巡览：Canvas 2D（examples/api_tours/canvas2d）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/canvas2d/。
// 页面上有九块 <canvas>（200×100）：宿主用 Canvas 2D 调用往里画——形状与线型、渐变、文字与 measureText、像素图像与文件图像
// （含 getImageData / putImageData 往返）、路径对象一次提交与逐个调用（两半必须逐字节相同）、状态 / 合成 / 阴影 / 裁剪、
// 定时器动画、位图尺寸，以及二期的图案（离屏画布做图块）、滤镜、元素图源、编码图像、路径复制与合并。
// 画好之后宿主再按下面的检查读回像素逐项核对（读回的期望值是按绘制调用手算的，不是拿同一份结果比），
// #tour-result 最后是「PASS n/n」。画面本身由用例的像素步骤再核一遍，按钮改参数后重画。
//
// 这份源码同时编成原生 C++（kui_api_canvas2d）与 C++ Wrapper（kui_cpp_api_canvas2d），差异在下面的几个小函数里抹平：
//   * 画布的 2D 上下文：原生是 HTMLCanvasElement::context2D()，Wrapper 是 Element::context2D()（同一个对象、归元素所有）；
//   * 阴影：原生是 shadowBlur / shadowOffsetX / shadowOffsetY / shadowColor 四个设置，Wrapper 合成一个 setShadow；
//   * 文件图像：原生 CanvasImageBitmap::fromFile(Document&, path)，Wrapper 要传上下文（C ABI 经画布所在文档解析路径）；
//   * 出错：C ABI 拒绝的调用（NaN、线宽 0、色标越界、非画布元素）在 Wrapper 里抛 kui::Error，原生按规范静默忽略——这几条检查
//     只在 Wrapper 侧核（kui::tour::kHasStatusCodes），原生记 skip，所以原生的 PASS 总数比其它四路少几条。
#include <kui/kui.h>
#include <kui/html/canvas_rendering_context_2d.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../../native/common/tour_runtime.h"

namespace {

using kui::tour::check;

constexpr const char* kEntryId = "api_tours/canvas2d";
constexpr float kPi = 3.14159265358979f;

kui::Document* g_doc = nullptr;

// 尺寸 / 数字按整数显示（与 C / Go / Rust 的 "%.0f" 一致）。
template <typename... Parts>
std::string cat(const Parts&... parts) {
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out.precision(0);
    (out << ... << parts);
    return out.str();
}

void set_text(const char* id, const std::string& text) {
    if (kui::Element* element = g_doc->getElementById(id)) element->setTextContent(text);
}

// ---- 原生 C++ 与 Wrapper 的差异 ---------------------------------------------------------------

kui::CanvasRenderingContext2D* context_of(kui::Element& element) {
#ifdef KUI_CPP_WRAPPER
    return element.context2D();
#else
    auto* canvas = dynamic_cast<kui::HTMLCanvasElement*>(&element);
    return canvas ? canvas->context2D() : nullptr;
#endif
}

void resize_canvas(kui::Element& element, kui::u32 width, kui::u32 height) {
#ifdef KUI_CPP_WRAPPER
    element.setCanvasSize(width, height);
#else
    if (auto* canvas = dynamic_cast<kui::HTMLCanvasElement*>(&element)) canvas->setCanvasSize(width, height);
#endif
}

void set_shadow(kui::CanvasRenderingContext2D& ctx, float blur, float dx, float dy, const kui::Color& color) {
#ifdef KUI_CPP_WRAPPER
    ctx.setShadow(blur, dx, dy, color);
#else
    ctx.setShadowBlur(blur);
    ctx.setShadowOffsetX(dx);
    ctx.setShadowOffsetY(dy);
    ctx.setShadowColor(color);
#endif
}

kui::RefPtr<kui::CanvasImageBitmap> image_from_file(kui::CanvasRenderingContext2D& ctx, const std::string& path) {
#ifdef KUI_CPP_WRAPPER
    return kui::CanvasImageBitmap::fromFile(ctx, path);
#else
    (void)ctx;
    return kui::CanvasImageBitmap::fromFile(*g_doc, path);
#endif
}

// ---- 八块画布与它们当前画的内容（按钮改这些） -----------------------------------------------------

enum { SHAPES, GRAD, TEXT, IMAGE, PATH, COMP, ANIM, SIZE, MORE, PANES };
const char* const k_ids[PANES] = {"cv-shapes", "cv-grad", "cv-text", "cv-image", "cv-path",
                                  "cv-comp",   "cv-anim", "cv-size", "cv-more"};

kui::Element* g_el[PANES] = {};
kui::CanvasRenderingContext2D* g_ctx[PANES] = {};

bool g_fill_red = true;      // Shapes：第一块矩形的颜色
bool g_swap = false;         // Gradients：线性渐变两端对调
int g_align = 0;             // Text：对齐词的 textAlign（0 start / 1 center / 2 right）
int g_shift = 0;             // Images：转动 2×2 像素图像
bool g_evenodd = false;      // Paths：星形的填充规则
int g_op = 0;                // Compositing：蓝色方块的合成方式
bool g_running = true;       // Animation：是否在动
int g_frames = 0;            // Animation：已画的帧数
kui::u32 g_size_w = 200;     // Backing size：位图宽（高是它的一半）
int g_rep = 0;               // More：图案的平铺方式
int g_filter = 0;            // More：右边方块的滤镜
std::string g_image_path;
std::vector<unsigned char> g_bmp;  // 8×8 青绿 BMP 的字节：写成文件给 image_from_file，也直接解码（fromEncoded）

const char* const k_aligns[] = {"start", "center", "right"};
const char* const k_ops[] = {"source-over", "multiply", "lighter", "xor"};
const kui::CanvasCompositeOp k_op_values[] = {kui::CanvasCompositeOp::SourceOver, kui::CanvasCompositeOp::Multiply,
                                              kui::CanvasCompositeOp::Lighter, kui::CanvasCompositeOp::Xor};
const char* const k_corner_names[4] = {"#ff0000", "#00ff00", "#0000ff", "#ffff00"};
const char* const k_reps[4] = {"repeat", "repeat-x", "repeat-y", "no-repeat"};
const kui::CanvasRepetition k_rep_values[4] = {kui::CanvasRepetition::Repeat, kui::CanvasRepetition::RepeatX,
                                               kui::CanvasRepetition::RepeatY, kui::CanvasRepetition::NoRepeat};
const char* const k_filters[3] = {"grayscale(1)", "invert(1)", "none"};
const kui::u8 k_corners[4][4] = {{255, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 255, 255}, {255, 255, 0, 255}};

// 读回的一个像素与比较。
struct Px {
    int r, g, b, a;
};

Px px(kui::CanvasRenderingContext2D& ctx, int x, int y) {
    const kui::CanvasImageData data = ctx.getImageData(x, y, 1, 1);
    return {data.data[0], data.data[1], data.data[2], data.data[3]};
}

bool is(const Px& p, int r, int g, int b, int a, int tol = 3) {
    return std::abs(p.r - r) <= tol && std::abs(p.g - g) <= tol && std::abs(p.b - b) <= tol && std::abs(p.a - a) <= tol;
}

std::string text_of(const Px& p) { return cat("(", p.r, ",", p.g, ",", p.b, ",", p.a, ")"); }

// ---- 各块画布怎么画 -----------------------------------------------------------------------------

void draw_shapes() {
    kui::CanvasRenderingContext2D& c = *g_ctx[SHAPES];
    c.reset();
    c.setFillColor(g_fill_red ? kui::Color(0xef, 0x44, 0x44) : kui::Color(0xf9, 0x73, 0x16));
    c.fillRect(8, 8, 40, 40);
    c.clearRect(20, 20, 16, 16);
    c.setStrokeStyle("#3b82f6");
    c.setLineWidth(6);
    c.strokeRect(62, 8, 40, 40);
    c.setFillStyle("#22c55e");
    c.beginPath();
    c.roundRect(116, 8, 40, 40, 12);
    c.fill();
    c.setFillStyle("#a855f7");
    c.beginPath();
    c.arc(178, 28, 16, 0, 2 * kPi);
    c.fill();
    c.setStrokeStyle("#f59e0b");
    c.setLineWidth(4);
    c.stroke();
    // 虚线：画 8 空 4，线宽 3
    c.setStrokeColor(kui::Color(0x0f, 0x17, 0x2a));
    c.setLineWidth(3);
    c.setLineDash({8, 4});
    c.setLineDashOffset(0);
    c.beginPath();
    c.moveTo(8, 64);
    c.lineTo(100, 64);
    c.stroke();
    c.setLineDash({});
    // 圆头与平头
    c.setStrokeStyle("#e11d48");
    c.setLineWidth(10);
    c.setLineCap(kui::CanvasLineCap::Round);
    c.beginPath();
    c.moveTo(126, 64);
    c.lineTo(150, 64);
    c.stroke();
    c.setStrokeStyle("#0ea5e9");
    c.setLineCap(kui::CanvasLineCap::Butt);
    c.beginPath();
    c.moveTo(126, 84);
    c.lineTo(150, 84);
    c.stroke();
    // 斜角连接
    c.setStrokeStyle("#7c3aed");
    c.setLineWidth(6);
    c.setLineJoin(kui::CanvasLineJoin::Bevel);
    c.setMiterLimit(2);
    c.beginPath();
    c.moveTo(165, 92);
    c.lineTo(180, 70);
    c.lineTo(195, 92);
    c.stroke();
}

void draw_gradients() {
    kui::CanvasRenderingContext2D& c = *g_ctx[GRAD];
    c.reset();
    {
        auto linear = kui::CanvasGradient::createLinear(6, 0, 62, 0);
        linear->addColorStop(0, g_swap ? kui::Color(0x3b, 0x82, 0xf6) : kui::Color(0xef, 0x44, 0x44));
        linear->addColorStop(1, g_swap ? kui::Color(0xef, 0x44, 0x44) : kui::Color(0x3b, 0x82, 0xf6));
        c.setFillGradient(linear);
    }  // 渐变对象在这里放掉，上下文自己持有一份引用
    c.fillRect(6, 10, 56, 80);
    auto radial = kui::CanvasGradient::createRadial(100, 50, 4, 100, 50, 36);
    radial->addColorStop(0, kui::Color(0xfd, 0xe0, 0x47));
    radial->addColorStop(1, kui::Color(0x7c, 0x3a, 0xed));
    c.setFillGradient(radial);
    c.beginPath();
    c.arc(100, 50, 36, 0, 2 * kPi);
    c.fill();
    auto conic = kui::CanvasGradient::createConic(0, 169, 50);
    conic->addColorStop(0, kui::Color(0xef, 0x44, 0x44));
    conic->addColorStop(0.25f, kui::Color(0xea, 0xb3, 0x08));
    conic->addColorStop(0.5f, kui::Color(0x22, 0xc5, 0x5e));
    conic->addColorStop(0.75f, kui::Color(0x3b, 0x82, 0xf6));
    conic->addColorStop(1, kui::Color(0xef, 0x44, 0x44));
    c.setFillGradient(conic);
    c.fillRect(140, 10, 58, 80);
    auto frame = kui::CanvasGradient::createLinear(0, 0, 200, 0);
    frame->addColorStop(0, kui::Color(0x0e, 0xa5, 0xe9));
    frame->addColorStop(1, kui::Color(0xa8, 0x55, 0xf7));
    c.setStrokeGradient(frame);
    c.setLineWidth(4);
    c.strokeRect(2, 2, 196, 96);
}

// 对齐词的条：宽度是 measureText 报的宽度，位置随 textAlign（start 从锚点起，center 以锚点居中，right 到锚点止）。
void draw_text() {
    kui::CanvasRenderingContext2D& c = *g_ctx[TEXT];
    c.reset();
    c.setFillStyle("#0f172a");
    c.setFont("bold 18px sans-serif");
    c.fillText("KUI canvas", 8, 24);
    c.setFont("20px sans-serif");
    c.setStrokeStyle("#2563eb");
    c.setLineWidth(1);
    c.strokeText("outline", 8, 50);
    c.setFont("16px sans-serif");
    c.setTextAlign(g_align == 0 ? kui::CanvasTextAlign::Start
                   : g_align == 1 ? kui::CanvasTextAlign::Center
                                  : kui::CanvasTextAlign::Right);
    c.fillText("Align", 100, 76);
    const float width = c.measureText("Align").width;
    const float left = g_align == 0 ? 100.0f : g_align == 1 ? 100.0f - width / 2 : 100.0f - width;
    c.setFillStyle("#f97316");
    c.fillRect(left, 82, width, 3);
    c.setTextAlign(kui::CanvasTextAlign::Start);
    c.setTextBaseline(kui::CanvasTextBaseline::Middle);
    c.setFillStyle("#0f172a");
    c.setFont("14px sans-serif");
    c.fillText("compressed sample text goes here", 8, 94, 90);
}

void draw_images() {
    kui::CanvasRenderingContext2D& c = *g_ctx[IMAGE];
    c.reset();
    c.setImageSmoothingEnabled(false);
    kui::CanvasImageData pixels(2, 2);
    for (int index = 0; index < 4; ++index) {
        for (int channel = 0; channel < 4; ++channel) {
            pixels.data[static_cast<std::size_t>(index) * 4 + channel] = k_corners[(index + g_shift) % 4][channel];
        }
    }
    if (auto bitmap = kui::CanvasImageBitmap::fromImageData(pixels)) c.drawImage(*bitmap, 6, 6, 60, 60);
    c.setImageSmoothingEnabled(true);
    if (auto file = image_from_file(c, g_image_path)) {
        c.drawImage(*file, 72, 6, 60, 60);
        c.drawImage(*file, 0, 0, 4, 4, 72, 70, 24, 24);
    }
    // 把像素图像读回来再写到右边（getImageData / putImageData 往返）
    const kui::CanvasImageData copy = c.getImageData(6, 6, 60, 60);
    c.putImageData(copy, 138.0f, 6.0f);
}

void star_points(float cx, float cy, float radius, float out[5][2]) {
    for (int k = 0; k < 5; ++k) {
        const float angle = (-90.0f + 144.0f * static_cast<float>(k)) * kPi / 180.0f;
        out[k][0] = cx + radius * std::cos(angle);
        out[k][1] = cy + radius * std::sin(angle);
    }
}

// 左半：路径对象（verb 一次提交）；右半：同样的图形逐个调用。
void draw_paths() {
    kui::CanvasRenderingContext2D& c = *g_ctx[PATH];
    c.reset();
    float p[5][2];
    star_points(50, 45, 38, p);
    const kui::CanvasFillRule rule = g_evenodd ? kui::CanvasFillRule::EvenOdd : kui::CanvasFillRule::NonZero;

    auto star = kui::CanvasPath2D::create();
    star->moveTo(p[0][0], p[0][1]);
    for (int k = 1; k < 5; ++k) star->lineTo(p[k][0], p[k][1]);
    star->closePath();
    auto decor = kui::CanvasPath2D::create();
    decor->moveTo(4, 92);
    decor->quadraticCurveTo(16, 82, 28, 92);
    decor->bezierCurveTo(34, 100, 44, 84, 50, 92);
    decor->arcTo(58, 92, 58, 98, 4);
    decor->ellipse(70, 92, 7, 4, 0.3f, 0, 2 * kPi, false);
    decor->rect(82, 86, 6, 6);
    decor->roundRect(90, 84, 8, 12, 3);
    decor->moveTo(90, 66);
    decor->arc(90, 66, 4, 0, 2 * kPi, false);
    decor->closePath();
    auto triangle = kui::CanvasPath2D::fromSVG("M 4 4 L 24 4 L 4 24 Z");

    c.setFillStyle("#6366f1");
    c.fill(*star, rule);
    c.setStrokeStyle("#0f766e");
    c.setLineWidth(1.5f);
    c.stroke(*decor);
    c.setFillStyle("#16a34a");
    if (triangle) c.fill(*triangle);

    c.save();
    c.translate(100, 0);
    c.setFillStyle("#6366f1");
    c.beginPath();
    c.moveTo(p[0][0], p[0][1]);
    for (int k = 1; k < 5; ++k) c.lineTo(p[k][0], p[k][1]);
    c.closePath();
    c.fill(rule);
    c.setStrokeStyle("#0f766e");
    c.setLineWidth(1.5f);
    c.beginPath();
    c.moveTo(4, 92);
    c.quadraticCurveTo(16, 82, 28, 92);
    c.bezierCurveTo(34, 100, 44, 84, 50, 92);
    c.arcTo(58, 92, 58, 98, 4);
    c.ellipse(70, 92, 7, 4, 0.3f, 0, 2 * kPi, false);
    c.rect(82, 86, 6, 6);
    c.roundRect(90, 84, 8, 12, 3);
    c.moveTo(90, 66);
    c.arc(90, 66, 4, 0, 2 * kPi, false);
    c.closePath();
    c.stroke();
    c.setFillStyle("#16a34a");
    c.beginPath();
    c.moveTo(4, 4);
    c.lineTo(24, 4);
    c.lineTo(4, 24);
    c.closePath();
    c.fill();
    c.restore();
}

void draw_composite() {
    kui::CanvasRenderingContext2D& c = *g_ctx[COMP];
    c.reset();
    c.setFillStyle("#ff0000");
    c.fillRect(6, 10, 40, 40);
    c.setGlobalCompositeOperation(k_op_values[g_op]);
    c.setFillStyle("#0000ff");
    c.fillRect(26, 30, 40, 40);
    c.setGlobalCompositeOperation(kui::CanvasCompositeOp::SourceOver);
    // 半透明
    c.setGlobalAlpha(0.5f);
    c.setFillStyle("#00ff00");
    c.fillRect(78, 10, 36, 36);
    c.setGlobalAlpha(1);
    // 阴影
    set_shadow(c, 0, 8, 8, kui::Color(0, 0, 0));
    c.setFillStyle("#1e3a8a");
    c.fillRect(128, 10, 30, 30);
    set_shadow(c, 0, 0, 0, kui::Color(0, 0, 0, 0));
    // 平移 / 旋转 / 缩放
    c.save();
    c.translate(170, 76);
    c.rotate(kPi / 4);
    c.scale(1.5f, 1);
    c.setFillStyle("#f97316");
    c.fillRect(-10, -10, 20, 20);
    c.restore();
    // setTransform 再 transform：净平移 (102, 70)
    c.save();
    c.setTransform(1, 0, 0, 1, 96, 70);
    c.transform(1, 0, 0, 1, 6, 0);
    c.setFillStyle("#a855f7");
    c.fillRect(0, 0, 16, 16);
    c.resetTransform();
    c.restore();
    // 圆形裁剪
    c.save();
    c.beginPath();
    c.arc(30, 84, 13, 0, 2 * kPi);
    c.clip();
    c.setFillStyle("#14b8a6");
    c.fillRect(0, 60, 70, 40);
    c.restore();
}

// 动画一帧：球沿 x 往返（12..188），基线固定在 y=80。
float ball_x(int frame) {
    const int phase = (frame * 5) % 352;
    return 12.0f + static_cast<float>(phase < 176 ? phase : 352 - phase);
}

void draw_anim() {
    kui::CanvasRenderingContext2D& c = *g_ctx[ANIM];
    c.clearRect(0, 0, 200, 100);
    c.setStrokeStyle("#94a3b8");
    c.setLineWidth(2);
    c.beginPath();
    c.moveTo(0, 80);
    c.lineTo(200, 80);
    c.stroke();
    c.setFillStyle("#ef4444");
    c.beginPath();
    c.arc(ball_x(g_frames), 50, 10, 0, 2 * kPi);
    c.fill();
}

void draw_size() {
    kui::CanvasRenderingContext2D& c = *g_ctx[SIZE];
    const float w = static_cast<float>(c.width());
    const float h = static_cast<float>(c.height());
    const float s = w / 200.0f;
    c.reset();
    c.setFillStyle("#e2e8f0");
    c.fillRect(0, 0, w, h);
    c.setFillStyle("#d946ef");
    c.fillRect(0, 0, 20 * s, 20 * s);
    c.setStrokeStyle("#0ea5e9");
    c.setLineWidth(4 * s);
    c.beginPath();
    c.moveTo(0, h / 2);
    c.lineTo(w, h / 2);
    c.moveTo(w / 2, 0);
    c.lineTo(w / 2, h);
    c.stroke();
}

// 二期：左边是离屏画布做的 8×8 图块平铺出来的图案（填充与一条粗线的描边），中间两个同色方块、右边那个带滤镜，
// 右上角是这块画布自己左上角的一角放大两倍（元素图源、画到自己身上）与内存里解码的 BMP，下面两个三角形是同一条路径
// 复制后平移追加（路径复制与合并）。
std::string g_more_filter;   // 画的时候读回的滤镜串（读数里显示）

void draw_more() {
    kui::CanvasRenderingContext2D& c = *g_ctx[MORE];
    c.reset();
    // 图块：左上 4×4 天蓝、右下 4×4 琥珀，其余透明
    auto offscreen = kui::OffscreenCanvas(8, 8);
    kui::CanvasRenderingContext2D& o = *offscreen.context2D();
    o.setFillColor(kui::Color(0x0e, 0xa5, 0xe9));
    o.fillRect(0, 0, 4, 4);
    o.setFillColor(kui::Color(0xf5, 0x9e, 0x0b));
    o.fillRect(4, 4, 4, 4);
    auto tile = kui::CanvasImageBitmap::fromOffscreen(offscreen);
    c.setFillPattern(kui::CanvasPattern::fromBitmap(tile, k_rep_values[g_rep]));
    c.fillRect(4, 4, 60, 60);
    c.setStrokePattern(kui::CanvasPattern::fromBitmap(tile, kui::CanvasRepetition::Repeat));
    c.setLineWidth(8);
    c.beginPath();
    c.moveTo(4, 82);
    c.lineTo(64, 82);
    c.stroke();
    // 滤镜：同一个颜色，左边不带、右边带
    c.setFillColor(kui::Color(0xe1, 0x1d, 0x48));
    c.fillRect(72, 4, 28, 28);
    c.setFilter(k_filters[g_filter]);
    c.fillRect(104, 4, 28, 28);
    g_more_filter = c.filter();
    c.setFilter("none");
    // 元素图源：本画布左上角 (4, 4, 16, 16) 放大两倍画到 (140, 4)；不插值，一个像素变 2×2
    c.setImageSmoothingEnabled(false);
    c.drawElement(*g_el[MORE], 4, 4, 16, 16, 140, 4, 32, 32);
    c.setImageSmoothingEnabled(true);
    // 内存里的编码图像
    if (auto decoded = kui::CanvasImageBitmap::fromEncoded(g_bmp.data(), g_bmp.size())) c.drawImage(*decoded, 176, 4, 20, 20);
    // 路径复制与合并：三角形复制一份，再把原来的平移 56 追加进去
    auto tri = kui::CanvasPath2D::create();
    tri->moveTo(80, 90);
    tri->lineTo(100, 50);
    tri->lineTo(120, 90);
    tri->closePath();
    auto pair = kui::CanvasPath2D::clone(*tri);
    pair->addPath(*tri, kui::CanvasMatrix{1, 0, 0, 1, 56, 0});
    c.setFillColor(kui::Color(0x63, 0x66, 0xf1));
    c.fill(*pair);
}

void set_more_text() { set_text("more-out", cat("repetition=", k_reps[g_rep], " | filter=", g_more_filter)); }

// ---- 自检 -----------------------------------------------------------------------------------

struct Ink {
    int min_x = 100000, max_x = -1, min_y = 100000, max_y = -1, count = 0;
};

// 画布上 alpha 明显不为 0 的像素的包围盒（max 是最后一个有墨的像素，所以右缘是 max + 1）。
Ink ink_of(kui::CanvasRenderingContext2D& ctx) {
    Ink ink;
    const kui::CanvasImageData data = ctx.getImageData(0, 0, 200, 100);
    for (int y = 0; y < 100; ++y) {
        for (int x = 0; x < 200; ++x) {
            if (data.data[(static_cast<std::size_t>(y) * 200 + x) * 4 + 3] <= 64) continue;
            ink.count++;
            if (x < ink.min_x) ink.min_x = x;
            if (x > ink.max_x) ink.max_x = x;
            if (y < ink.min_y) ink.min_y = y;
            if (y > ink.max_y) ink.max_y = y;
        }
    }
    return ink;
}

bool matrix_is(const kui::Optional<kui::CanvasMatrix>& m, float a, float b, float c, float d, float e, float f) {
    auto close = [](float x, float y) { return std::fabs(x - y) < 1e-3f; };
    return m && close(m->a, a) && close(m->b, b) && close(m->c, c) && close(m->d, d) && close(m->e, e) && close(m->f, f);
}

void check_context() {
    bool all = true;
    for (int pane = 0; pane < PANES; ++pane) all = all && g_ctx[pane] != nullptr;
    // 同一画布每次拿到的是同一份状态：经第一次取到的对象平移，经第二次取到的对象读回
    kui::CanvasRenderingContext2D* again = g_el[ANIM] ? context_of(*g_el[ANIM]) : nullptr;
    bool same = false;
    if (all && again) {
        g_ctx[ANIM]->translate(3, 4);
        same = matrix_is(again->getTransform(), 1, 0, 0, 1, 3, 4);
        g_ctx[ANIM]->resetTransform();
    }
    check("canvas2d.context", all && same, cat("all ", all, ", same state through a second handle ", same));
    if (kui::tour::kHasStatusCodes) {
        kui::Element* notCanvas = g_doc->getElementById("tour-result");
        const int status = notCanvas ? kui::tour::statusOf([&] { (void)context_of(*notCanvas); }) : -1;
        check("canvas2d.not_a_canvas", status == kui::tour::kStatusInvalidArg, cat("status ", status));
    } else {
        kui::tour::skip("canvas2d.not_a_canvas", "native C++ has no context2D() on a non-canvas element (a C ABI contract)");
    }
}

void check_shapes() {
    kui::CanvasRenderingContext2D& c = *g_ctx[SHAPES];
    const Px red = px(c, 12, 12), hole = px(c, 28, 28), ring = px(c, 62, 28), inner = px(c, 82, 28);
    const Px green = px(c, 136, 28), corner = px(c, 117, 9), disc = px(c, 178, 28), rim = px(c, 194, 28);
    check("canvas2d.rects",
          is(red, 239, 68, 68, 255) && hole.a == 0 && is(ring, 59, 130, 246, 255) && inner.a == 0 &&
              is(green, 34, 197, 94, 255) && corner.a == 0 && is(disc, 168, 85, 247, 255) && is(rim, 245, 158, 11, 255),
          cat("red ", text_of(red), " hole ", text_of(hole), " ring ", text_of(ring), " inner ", text_of(inner), " green ",
              text_of(green), " corner ", text_of(corner), " disc ", text_of(disc), " rim ", text_of(rim)));
    const Px on1 = px(c, 12, 64), gap = px(c, 17, 64), on2 = px(c, 24, 64);
    const Px round_cap = px(c, 123, 64), butt_cap = px(c, 123, 84), butt_body = px(c, 138, 84);
    check("canvas2d.line_styles",
          on1.a == 255 && gap.a == 0 && on2.a == 255 && round_cap.a == 255 && butt_cap.a == 0 && butt_body.a == 255,
          cat("dash ", on1.a, "/", gap.a, "/", on2.a, " caps ", round_cap.a, "/", butt_cap.a, "/", butt_body.a));
}

void check_gradients() {
    kui::CanvasRenderingContext2D& c = *g_ctx[GRAD];
    const Px lin_left = px(c, 8, 50), lin_right = px(c, 59, 50), centre = px(c, 100, 50), edge = px(c, 130, 50);
    const Px below = px(c, 169, 86), left = px(c, 142, 50), above = px(c, 169, 14), right = px(c, 194, 50);
    const bool linear_ok = is(lin_left, 231, 71, 76, 255, 12) && is(lin_right, 67, 127, 238, 255, 12);
    const bool radial_ok = is(centre, 253, 224, 71, 255, 6) && is(edge, 146, 87, 209, 255, 16);
    const bool conic_ok = is(below, 234, 179, 8, 255, 20) && is(left, 34, 197, 94, 255, 20) &&
                          is(above, 59, 130, 246, 255, 20) && is(right, 239, 68, 68, 255, 20);
    check("canvas2d.gradients", linear_ok && radial_ok && conic_ok,
          cat("linear ", text_of(lin_left), text_of(lin_right), " radial ", text_of(centre), text_of(edge), " conic ",
              text_of(below), text_of(left), text_of(above), text_of(right)));
}

void check_arguments() {
    kui::CanvasRenderingContext2D& c = *g_ctx[ANIM];
    // 写坏的文本：颜色串 / 字体串 / SVG 路径都按「没解析」处理（C ABI 是 KUI_ERR_PARSE，C++ 是返回 false），状态不变
    const bool bad_color = !c.setFillStyle("not a color");
    const bool bad_font = !c.setFont("nonsense");
    auto scratch = kui::CanvasPath2D::create();
    const bool bad_svg = !scratch->addSVG("M 0 0 L 4");
    const bool stray = !scratch->addSVG("M 0 0 Q 5 5 7 7 !");  // 杂散字符不能让解析器死循环
    const bool good_svg = scratch->addSVG("M 0 0 L 4 0 L 4 4 Z");
    check("canvas2d.parse_errors", bad_color && bad_font && bad_svg && stray && good_svg,
          cat("colour ", bad_color, " font ", bad_font, " svg ", bad_svg, " stray ", stray, " good ", good_svg));
    if (kui::tour::kHasStatusCodes) {
        const int nan = kui::tour::statusOf([&] { c.fillRect(std::nanf(""), 0, 1, 1); });
        const int width = kui::tour::statusOf([&] { c.setLineWidth(0); });
        const int alpha = kui::tour::statusOf([&] { c.setGlobalAlpha(1.5f); });
        auto gradient = kui::CanvasGradient::createLinear(0, 0, 10, 0);
        const int stop = kui::tour::statusOf([&] { gradient->addColorStop(1.5f, kui::Color(0, 0, 0)); });
        const int bad = kui::tour::kStatusInvalidArg;
        check("canvas2d.invalid_args", nan == bad && width == bad && alpha == bad && stop == bad,
              cat("NaN ", nan, " width 0 ", width, " alpha 1.5 ", alpha, " stop 1.5 ", stop));
    } else {
        kui::tour::skip("canvas2d.invalid_args", "native C++ ignores NaN / out-of-range values as the HTML spec says (a C ABI contract)");
    }
}

void check_text() {
    kui::CanvasRenderingContext2D& c = *g_ctx[ANIM];
    c.reset();
    c.setFont("bold 24px sans-serif");
    c.setFillStyle("#000000");
    const kui::CanvasTextMetrics wide = c.measureText("MMMM");
    const kui::CanvasTextMetrics narrow = c.measureText("iiii");
    const kui::CanvasTextMetrics empty = c.measureText("");
    c.fillText("MMMM", 20, 60);
    const Ink ink = ink_of(c);
    const float want_left = 20.0f - wide.actualBoundingBoxLeft;
    const float want_right = 20.0f + wide.actualBoundingBoxRight;
    const float want_top = 60.0f - wide.actualBoundingBoxAscent;
    const bool metrics_ok = wide.width > narrow.width && narrow.width > 0 && empty.width == 0 && wide.fontBoundingBoxAscent > 0 &&
                            wide.actualBoundingBoxAscent > 0;
    const bool ink_ok = ink.count > 0 && std::fabs(static_cast<float>(ink.min_x) - want_left) <= 2.5f &&
                        std::fabs(static_cast<float>(ink.max_x + 1) - want_right) <= 2.5f &&
                        std::fabs(static_cast<float>(ink.min_y) - want_top) <= 2.5f;
    check("canvas2d.text_metrics", metrics_ok && ink_ok,
          cat("widths ", wide.width, "/", narrow.width, "/", empty.width, " ink x ", ink.min_x, "..", ink.max_x + 1, " want ",
              want_left, "..", want_right, " top ", ink.min_y, " want ", want_top));

    // 三种 textAlign：字形真实落在锚点的哪一侧（只看读回的墨迹，不用 measureText）
    bool align_ok = true;
    std::string seen;
    for (int mode = 0; mode < 3; ++mode) {
        c.clearRect(0, 0, 200, 100);
        c.setTextAlign(mode == 0 ? kui::CanvasTextAlign::Start : mode == 1 ? kui::CanvasTextAlign::Center : kui::CanvasTextAlign::Right);
        c.fillText("Align", 100, 60);
        const Ink a = ink_of(c);
        const float mid = static_cast<float>(a.min_x + a.max_x + 1) / 2.0f;
        const bool here = a.count > 0 && (mode == 0 ? std::fabs(static_cast<float>(a.min_x) - 100.0f) <= 4.0f
                                          : mode == 1 ? std::fabs(mid - 100.0f) <= 4.0f
                                                      : std::fabs(static_cast<float>(a.max_x + 1) - 100.0f) <= 4.0f);
        align_ok = align_ok && here;
        seen += cat(mode ? " " : "", a.min_x, "..", a.max_x + 1);
    }
    check("canvas2d.text_align", align_ok, cat("ink ", seen));
    // 可见面板上的文字有墨迹，压缩的那行不超出 maxWidth（8..98）
    const kui::CanvasImageData band = g_ctx[TEXT]->getImageData(0, 86, 200, 14);
    int right_most = -1;
    int painted = 0;
    for (int y = 0; y < 14; ++y) {
        for (int x = 0; x < 200; ++x) {
            if (band.data[(static_cast<std::size_t>(y) * 200 + x) * 4 + 3] > 64) {
                painted++;
                if (x > right_most) right_most = x;
            }
        }
    }
    int title_ink = 0;
    {
        const kui::CanvasImageData title_band = g_ctx[TEXT]->getImageData(0, 4, 120, 24);
        for (std::size_t i = 3; i < title_band.data.size(); i += 4) title_ink += title_band.data[i] > 64 ? 1 : 0;
    }
    check("canvas2d.text_drawn", title_ink > 60 && painted > 30 && right_most <= 99,
          cat("title ink ", title_ink, " squeezed line ink ", painted, " rightmost ", right_most));
    c.reset();
}

void check_paths() {
    kui::CanvasRenderingContext2D& c = *g_ctx[PATH];
    const kui::CanvasImageData left = c.getImageData(0, 0, 100, 100);
    const kui::CanvasImageData right = c.getImageData(100, 0, 100, 100);
    int strip = 0;
    for (int y = 80; y < 100; ++y) {
        for (int x = 0; x < 100; ++x) strip += left.data[(static_cast<std::size_t>(y) * 100 + x) * 4 + 3] != 0 ? 1 : 0;
    }
    check("canvas2d.path_batch", left.data == right.data && strip > 20,
          cat("halves equal ", left.data == right.data, " decor pixels ", strip));
    const Px star_mid = px(c, 50, 45), arm = px(c, 50, 15), tri = px(c, 8, 8), star_mid2 = px(c, 150, 45);
    check("canvas2d.path_shapes", is(star_mid, 99, 102, 241, 255) && is(arm, 99, 102, 241, 255) && is(tri, 22, 163, 74, 255) &&
                                    is(star_mid2, 99, 102, 241, 255),
          cat("star ", text_of(star_mid), " arm ", text_of(arm), " svg triangle ", text_of(tri), " twin ", text_of(star_mid2)));
    // 填充规则：奇偶规则下五角星中心是空的，非零环绕下是实的（在草稿画布上各画一遍）
    kui::CanvasRenderingContext2D& s = *g_ctx[ANIM];
    float p[5][2];
    star_points(100, 50, 40, p);
    auto star = kui::CanvasPath2D::create();
    star->moveTo(p[0][0], p[0][1]);
    for (int k = 1; k < 5; ++k) star->lineTo(p[k][0], p[k][1]);
    star->closePath();
    s.reset();
    s.setFillStyle("#000000");
    s.fill(*star, kui::CanvasFillRule::NonZero);
    const Px solid = px(s, 100, 50);
    s.clearRect(0, 0, 200, 100);
    s.fill(*star, kui::CanvasFillRule::EvenOdd);
    const Px hollow = px(s, 100, 50);
    const Px arm_tip = px(s, 100, 17);
    check("canvas2d.fill_rule", solid.a == 255 && hollow.a == 0 && arm_tip.a == 255,
          cat("non-zero centre ", text_of(solid), " even-odd centre ", text_of(hollow), " arm ", text_of(arm_tip)));
    // C++ 直接填一个 CanvasPath2D：把一批 verb 追加到「当前路径」再填是 C / Go / Rust 的调用（kui_canvas2d_append_path）
    kui::tour::skip("canvas2d.append_path", "C++ fills a CanvasPath2D directly; appending verbs to the current path is a C / Go / Rust call");
    // 用当前路径裁剪：只有 20x20 的方块里能画上
    s.reset();
    s.save();
    s.beginPath();
    s.rect(10, 10, 20, 20);
    s.clip(kui::CanvasFillRule::NonZero);
    s.setFillStyle("#000000");
    s.fillRect(0, 0, 200, 100);
    s.restore();
    const Px inside = px(s, 15, 15), outside = px(s, 50, 50), corner = px(s, 5, 5);
    check("canvas2d.clip_current_path", inside.a == 255 && outside.a == 0 && corner.a == 0,
          cat("inside ", inside.a, " outside ", outside.a, "/", corner.a));
    s.reset();
}

void check_composite() {
    kui::CanvasRenderingContext2D& c = *g_ctx[COMP];
    const Px red_only = px(c, 12, 16), overlap = px(c, 36, 40), blue_only = px(c, 60, 64);
    check("canvas2d.composite", is(red_only, 255, 0, 0, 255) && is(overlap, 0, 0, 255, 255) && is(blue_only, 0, 0, 255, 255),
          cat("red ", text_of(red_only), " overlap ", text_of(overlap), " blue ", text_of(blue_only)));
    // 其它合成方式：在草稿画布上各画一次，读回重叠处
    kui::CanvasRenderingContext2D& s = *g_ctx[ANIM];
    Px results[3];
    const kui::CanvasCompositeOp ops[3] = {kui::CanvasCompositeOp::Multiply, kui::CanvasCompositeOp::Lighter, kui::CanvasCompositeOp::Xor};
    for (int i = 0; i < 3; ++i) {
        s.reset();
        s.setFillStyle("#ff0000");
        s.fillRect(6, 10, 40, 40);
        s.setGlobalCompositeOperation(ops[i]);
        s.setFillStyle("#0000ff");
        s.fillRect(26, 30, 40, 40);
        results[i] = px(s, 36, 40);
    }
    check("canvas2d.composite_ops", is(results[0], 0, 0, 0, 255) && is(results[1], 255, 0, 255, 255) && results[2].a == 0,
          cat("multiply ", text_of(results[0]), " lighter ", text_of(results[1]), " xor ", text_of(results[2])));
    s.reset();
    const Px half = px(c, 96, 28), shadow = px(c, 162, 44), body = px(c, 140, 22), rotated = px(c, 170, 76);
    check("canvas2d.alpha_shadow",
          is(half, 0, 255, 0, 128, 2) && is(shadow, 0, 0, 0, 255) && is(body, 30, 58, 138, 255) && is(rotated, 249, 115, 22, 255),
          cat("alpha ", text_of(half), " shadow ", text_of(shadow), " body ", text_of(body), " rotated ", text_of(rotated)));
    const Px moved = px(c, 110, 78), clipped = px(c, 30, 84), outside = px(c, 50, 92);
    check("canvas2d.clip_transform", is(moved, 168, 85, 247, 255) && is(clipped, 20, 184, 166, 255) && outside.a == 0,
          cat("transformed square ", text_of(moved), " clip inside ", text_of(clipped), " clip outside ", text_of(outside)));
}

void check_transform() {
    kui::CanvasRenderingContext2D& c = *g_ctx[ANIM];
    c.reset();
    c.translate(10, 20);
    c.transform(1, 0, 0, 1, 5, 5);
    const bool composed = matrix_is(c.getTransform(), 1, 0, 0, 1, 15, 25);
    c.setTransform(2, 0, 0, 3, 7, 8);
    const bool set = matrix_is(c.getTransform(), 2, 0, 0, 3, 7, 8);
    c.save();
    c.scale(2, 2);
    const bool scaled = matrix_is(c.getTransform(), 4, 0, 0, 6, 7, 8);
    c.restore();
    const bool restored = matrix_is(c.getTransform(), 2, 0, 0, 3, 7, 8);
    c.resetTransform();
    const bool identity = matrix_is(c.getTransform(), 1, 0, 0, 1, 0, 0);
    c.rotate(kPi / 2);
    const bool rotated = matrix_is(c.getTransform(), 0, 1, -1, 0, 0, 0);
    // reset 清空位图与状态
    c.reset();
    c.setFillStyle("#ff0000");
    c.fillRect(0, 0, 10, 10);
    c.translate(3, 4);
    const bool drawn = px(c, 5, 5).a == 255;
    c.reset();
    const bool cleared = px(c, 5, 5).a == 0 && matrix_is(c.getTransform(), 1, 0, 0, 1, 0, 0);
    check("canvas2d.transform", composed && set && scaled && restored && identity && rotated,
          cat("composed ", composed, " set ", set, " scaled ", scaled, " restored ", restored, " identity ", identity, " rotated ", rotated));
    check("canvas2d.reset", drawn && cleared, cat("drawn ", drawn, " cleared ", cleared));
}

void check_images() {
    kui::CanvasRenderingContext2D& c = *g_ctx[IMAGE];
    const Px tl = px(c, 21, 21), tr = px(c, 51, 21), bl = px(c, 21, 51), br = px(c, 51, 51);
    check("canvas2d.image_pixels",
          is(tl, 255, 0, 0, 255, 1) && is(tr, 0, 255, 0, 255, 1) && is(bl, 0, 0, 255, 255, 1) && is(br, 255, 255, 0, 255, 1),
          cat("quadrants ", text_of(tl), text_of(tr), text_of(bl), text_of(br)));
    const Px whole = px(c, 102, 36), cropped = px(c, 84, 82);
    auto missing = image_from_file(c, "no/such/dir/kui_canvas_missing.png");
    auto remote = image_from_file(c, "https://example.invalid/a.png");
    check("canvas2d.image_file", is(whole, 20, 184, 166, 255, 2) && is(cropped, 20, 184, 166, 255, 2) && !missing && !remote,
          cat("whole ", text_of(whole), " cropped ", text_of(cropped), " missing file ", static_cast<bool>(missing), " http ",
              static_cast<bool>(remote)));
    // getImageData / putImageData 往返；画布外读成透明黑
    const kui::CanvasImageData source = c.getImageData(6, 6, 60, 60);
    const kui::CanvasImageData copy = c.getImageData(138, 6, 60, 60);
    const kui::CanvasImageData outside = c.getImageData(-6, -6, 4, 4);
    bool all_clear = true;
    for (const kui::u8 byte : outside.data) all_clear = all_clear && byte == 0;
    check("canvas2d.image_data", source.data == copy.data && source.data.size() == 60 * 60 * 4 && all_clear,
          cat("copy equals source ", source.data == copy.data, " outside is transparent black ", all_clear));
}

void check_pixel_io() {
    kui::CanvasRenderingContext2D& shapes = *g_ctx[SHAPES];
    kui::CanvasRenderingContext2D& comp = *g_ctx[COMP];
    // 整张画布读成 RGBA 非预乘与 BGRA 预乘，与 getImageData 一致
    std::vector<kui::u8> rgba(200 * 100 * 4), bgra(200 * 100 * 4);
    shapes.readPixels(0, 0, 200, 100, kui::CanvasPixelFormat::Rgba8Unpremul, rgba.data(), 200 * 4);
    shapes.readPixels(0, 0, 200, 100, kui::CanvasPixelFormat::Bgra8Premul, bgra.data(), 200 * 4);
    const kui::CanvasImageData reference = shapes.getImageData(0, 0, 200, 100);
    const std::size_t red = (12 * 200 + 12) * 4;
    const bool opaque_swap = bgra[red] == rgba[red + 2] && bgra[red + 1] == rgba[red + 1] && bgra[red + 2] == rgba[red] && bgra[red + 3] == 255;
    // 半透明像素：预乘后的 G 约为 255 * 128 / 255
    kui::u8 translucent[4] = {};
    kui::u8 translucent_rgba[4] = {};
    comp.readPixels(96, 28, 1, 1, kui::CanvasPixelFormat::Bgra8Premul, translucent, 4);
    comp.readPixels(96, 28, 1, 1, kui::CanvasPixelFormat::Rgba8Unpremul, translucent_rgba, 4);
    const bool premul = translucent[0] == 0 && std::abs(translucent[1] - 128) <= 2 && translucent[2] == 0 && std::abs(translucent[3] - 128) <= 2 &&
                        translucent_rgba[1] == 255 && std::abs(translucent_rgba[3] - 128) <= 2;
    check("canvas2d.read_pixels", rgba == reference.data && opaque_swap && premul,
          cat("whole canvas equals getImageData ", rgba == reference.data, " BGRA swap ", opaque_swap, " premultiplied ", premul));
    // 写回：RGBA 与 BGRA 两种排布写同一个颜色，读回一致
    kui::CanvasRenderingContext2D& s = *g_ctx[ANIM];
    s.reset();
    const kui::u8 one_rgba[4] = {10, 200, 30, 255};
    const kui::u8 one_bgra[4] = {30, 200, 10, 255};
    s.writePixels(2, 2, 1, 1, kui::CanvasPixelFormat::Rgba8Unpremul, one_rgba, 4);
    s.writePixels(4, 2, 1, 1, kui::CanvasPixelFormat::Bgra8Premul, one_bgra, 4);
    check("canvas2d.write_pixels", is(px(s, 2, 2), 10, 200, 30, 255, 1) && is(px(s, 4, 2), 10, 200, 30, 255, 1),
          cat("rgba ", text_of(px(s, 2, 2)), " bgra ", text_of(px(s, 4, 2))));
    s.reset();
}

void check_backing_size() {
    bool sizes = true;
    for (int pane = 0; pane < PANES; ++pane) sizes = sizes && g_ctx[pane]->width() == 200 && g_ctx[pane]->height() == 100;
    kui::CanvasRenderingContext2D& c = *g_ctx[SIZE];
    c.setFillStyle("#ff0000");
    c.translate(5, 6);
    c.fillRect(0, 0, 10, 10);
    resize_canvas(*g_el[SIZE], 100, 50);
    const bool resized = c.width() == 100 && c.height() == 50;
    const bool cleared = px(c, 6, 7).a == 0 && matrix_is(c.getTransform(), 1, 0, 0, 1, 0, 0);
    c.setFillStyle("#00ff00");
    c.fillRect(0, 0, 4, 4);
    resize_canvas(*g_el[SIZE], 100, 50);  // 同尺寸什么也不做
    const bool kept = px(c, 1, 1).a == 255;
    resize_canvas(*g_el[SIZE], 200, 100);
    check("canvas2d.backing_size", sizes && resized && cleared && kept && c.width() == 200 && c.height() == 100,
          cat("all 200x100 ", sizes, " resized ", resized, " cleared+reset ", cleared, " same size keeps ", kept));
    draw_size();
}

// 二期的检查：可见的第九块画布读回，加上在草稿画布（动画那块，开场时还没开始动）上做的命中测试与状态读回。
void check_more() {
    kui::CanvasRenderingContext2D& c = *g_ctx[MORE];
    // 图案：图块左上天蓝、右下琥珀，从用户空间原点起排；粗线描边用同一个图块
    const Px amber = px(c, 5, 5), sky = px(c, 9, 9), gap = px(c, 13, 9), amber2 = px(c, 13, 13);
    const Px line_sky = px(c, 9, 81), line_amber = px(c, 13, 85), line_gap = px(c, 13, 81);
    check("canvas2d.pattern",
          is(amber, 245, 158, 11, 255) && is(sky, 14, 165, 233, 255) && gap.a == 0 && is(amber2, 245, 158, 11, 255) &&
              is(line_sky, 14, 165, 233, 255) && is(line_amber, 245, 158, 11, 255) && line_gap.a == 0 &&
              c.strokeStyle() == "[CanvasPattern]",
          cat("fill ", text_of(amber), text_of(sky), text_of(gap), text_of(amber2), " stroke ", text_of(line_sky),
              text_of(line_amber), text_of(line_gap), " strokeStyle ", c.strokeStyle()));
    // 滤镜：#e11d48 的亮度 0.2126×225 + 0.7152×29 + 0.0722×72 ≈ 74；读回串
    const Px plain = px(c, 86, 18), gray = px(c, 118, 18);
    kui::CanvasRenderingContext2D& s = *g_ctx[ANIM];
    s.reset();
    s.setFilter("blur(2px)");
    const std::string set_back = s.filter();
    s.setFilter("none");
    const std::string none_back = s.filter();
    check("canvas2d.filter",
          is(plain, 225, 29, 72, 255) && is(gray, 74, 74, 74, 255) && g_more_filter == "grayscale(1)" &&
              set_back == "blur(2px)" && none_back == "none",
          cat("plain ", text_of(plain), " grayscale ", text_of(gray), " read back ", g_more_filter, " / ", set_back, " / ",
              none_back));
    // 离屏画布：取快照不清空、尺寸、快照的像素
    {
        auto offscreen = kui::OffscreenCanvas(8, 4);
        kui::CanvasRenderingContext2D& o = *offscreen.context2D();
        o.setFillColor(kui::Color(255, 0, 0));
        o.fillRect(0, 0, 8, 4);
        auto shot = kui::CanvasImageBitmap::fromOffscreen(offscreen);
        const Px kept = px(o, 3, 1);
        s.reset();
        if (shot) s.drawImage(*shot, 10, 10);
        const Px drawn = px(s, 17, 13), beyond = px(s, 18, 13);
        check("canvas2d.offscreen",
              shot && shot->width() == 8 && shot->height() == 4 && o.width() == 8 && is(kept, 255, 0, 0, 255) &&
                  is(drawn, 255, 0, 0, 255) && beyond.a == 0,
              cat("snapshot ", shot ? shot->width() : 0, "x", shot ? shot->height() : 0, " kept ", text_of(kept), " drawn ",
                  text_of(drawn), " beyond ", text_of(beyond)));
    }
    // 命中测试：当前路径（五角星，两种填充规则）与描边、路径对象
    {
        float p[5][2];
        star_points(100, 50, 40, p);
        s.reset();
        s.beginPath();
        s.moveTo(p[0][0], p[0][1]);
        for (int k = 1; k < 5; ++k) s.lineTo(p[k][0], p[k][1]);
        s.closePath();
        const bool centre_nonzero = s.isPointInPath(100, 50, kui::CanvasFillRule::NonZero);
        const bool centre_evenodd = s.isPointInPath(100, 50, kui::CanvasFillRule::EvenOdd);
        const bool arm_evenodd = s.isPointInPath(100, 17, kui::CanvasFillRule::EvenOdd);
        s.beginPath();
        s.moveTo(10, 90);
        s.lineTo(190, 90);
        s.setLineWidth(4);
        const bool on_line = s.isPointInStroke(100, 91.5f), off_line = s.isPointInStroke(100, 94);
        auto tri = kui::CanvasPath2D::create();
        tri->moveTo(80, 90);
        tri->lineTo(100, 50);
        tri->lineTo(120, 90);
        tri->closePath();
        const bool inside = s.isPointInPath(*tri, 100, 80, kui::CanvasFillRule::NonZero);
        const bool above = s.isPointInPath(*tri, 100, 45, kui::CanvasFillRule::NonZero);
        const bool corner = s.isPointInStroke(*tri, 80, 90), middle = s.isPointInStroke(*tri, 100, 70);
        check("canvas2d.hit_test",
              centre_nonzero && !centre_evenodd && arm_evenodd && on_line && !off_line && inside && !above && corner && !middle,
              cat("star centre ", centre_nonzero, "/", centre_evenodd, " arm ", arm_evenodd, " stroke ", on_line, "/", off_line,
                  " triangle ", inside, "/", above, " edge ", corner, "/", middle));
        // 路径复制与合并：复制品加上平移 56 的原路径，原路径不变；可见画布上两个三角形，中间是空的
        auto pair = kui::CanvasPath2D::clone(*tri);
        pair->addPath(*tri, kui::CanvasMatrix{1, 0, 0, 1, 56, 0});
        const bool both = s.isPointInPath(*pair, 100, 80, kui::CanvasFillRule::NonZero) &&
                          s.isPointInPath(*pair, 156, 80, kui::CanvasFillRule::NonZero);
        const bool original = !s.isPointInPath(*tri, 156, 80, kui::CanvasFillRule::NonZero);
        const Px left = px(c, 100, 80), right = px(c, 156, 80), between = px(c, 128, 80);
        check("canvas2d.path_copy",
              both && original && is(left, 99, 102, 241, 255) && is(right, 99, 102, 241, 255) && between.a == 0,
              cat("copy holds both ", both, " original unchanged ", original, " pixels ", text_of(left), text_of(right),
                  text_of(between)));
    }
    // 编码图像：内存里的 8×8 BMP；乱码解不出来
    {
        auto decoded = kui::CanvasImageBitmap::fromEncoded(g_bmp.data(), g_bmp.size());
        const unsigned char junk[] = {'n', 'o', 't', ' ', 'a', 'n', ' ', 'i', 'm', 'a', 'g', 'e'};
        auto rejected = kui::CanvasImageBitmap::fromEncoded(junk, sizeof junk);
        const Px teal = px(c, 186, 14);
        check("canvas2d.encoded_image",
              decoded && decoded->width() == 8 && decoded->height() == 8 && !rejected && is(teal, 20, 184, 166, 255, 2),
              cat("decoded ", decoded ? decoded->width() : 0, "x", decoded ? decoded->height() : 0, " junk rejected ", !rejected,
                  " drawn ", text_of(teal)));
    }
    // 元素图源：Shapes 画布的快照、不是图源的元素、可见画布右上角放大的一角
    {
        auto shot = kui::CanvasImageBitmap::fromElement(*g_el[SHAPES]);
        kui::Element* not_image = g_doc->getElementById("tour-result");
        kui::RefPtr<kui::CanvasImageBitmap> none;
        if (not_image) none = kui::CanvasImageBitmap::fromElement(*not_image);
        s.reset();
        if (shot) s.drawImage(*shot, 0, 0);
        const Px red = px(s, 12, 12);
        const Px zoom_amber = px(c, 141, 5), zoom_gap = px(c, 153, 5), zoom_sky = px(c, 151, 15);
        check("canvas2d.element_image",
              shot && shot->width() == 200 && shot->height() == 100 && !none && is(red, 239, 68, 68, 255) &&
                  is(zoom_amber, 245, 158, 11, 255) && zoom_gap.a == 0 && is(zoom_sky, 14, 165, 233, 255),
              cat("snapshot ", shot ? shot->width() : 0, "x", shot ? shot->height() : 0, " pixel ", text_of(red), " <div> ",
                  static_cast<bool>(none), " zoomed ", text_of(zoom_amber), text_of(zoom_gap), text_of(zoom_sky)));
    }
    // 状态读回
    {
        s.reset();
        s.setLineWidth(3);
        s.setLineDash({4, 2, 1});
        s.setFont("bold 12px serif");
        s.setFillColor(kui::Color(0x33, 0x66, 0x99));
        s.setGlobalAlpha(0.5f);
        s.setTextAlign(kui::CanvasTextAlign::Center);
        const auto dash = s.lineDash();
        const bool ok = s.lineWidth() == 3 && dash.size() == 6 && dash[3] == 4 && s.font() == "bold 12px serif" &&
                        s.fillStyle() == "#336699" && s.globalAlpha() == 0.5f &&
                        s.textAlign() == kui::CanvasTextAlign::Center && s.width() == 200;
        check("canvas2d.state_readback", ok,
              cat("lineWidth ", s.lineWidth(), " dash ", dash.size(), " font ", s.font(), " fill ", s.fillStyle(), " alpha*100 ",
                  s.globalAlpha() * 100));
        s.reset();
    }
}

// ---- 动画 --------------------------------------------------------------------------------------

void tick() {
    if (!g_running) return;
    g_frames++;
    draw_anim();
    set_text("anim-out", cat("state=running | frames=", g_frames));
}

int g_frames_at_start = 0;

// 定时器真的在驱动重画：计数涨了，球在它此刻的位置上（读回），基线还在。
void phase_animated() {
    kui::CanvasRenderingContext2D& c = *g_ctx[ANIM];
    const int advanced = g_frames - g_frames_at_start;
    const Px ball = px(c, static_cast<int>(ball_x(g_frames)), 50);
    const Px baseline = px(c, 100, 79);
    check("canvas2d.animation", advanced >= 3 && is(ball, 239, 68, 68, 255) && is(baseline, 148, 163, 184, 255),
          cat("frames +", advanced, " ball ", text_of(ball), " baseline ", text_of(baseline)));
    kui::tour::finish();
}

// ---- 开场：图像文件、取上下文、画、核对 ---------------------------------------------------------

void put_u32(unsigned char* at, std::uint32_t value) {
    at[0] = static_cast<unsigned char>(value);
    at[1] = static_cast<unsigned char>(value >> 8);
    at[2] = static_cast<unsigned char>(value >> 16);
    at[3] = static_cast<unsigned char>(value >> 24);
}

// 一个 8×8 的 24 位 BMP，整张 #14b8a6（青绿）：字节留在 g_bmp（fromEncoded 直接解码），再写成文件（image_from_file）。
bool write_image() {
    std::string dir = kui::examples::environmentValue("TEMP");
    if (dir.empty()) dir = kui::examples::environmentValue("TMPDIR");
    if (dir.empty()) dir = "/tmp";
    g_image_path = dir + "/kui_api_canvas2d_cpp.bmp";
    g_bmp.assign(54 + 8 * 24, 0);
    unsigned char* header = g_bmp.data();
    header[0] = 'B';
    header[1] = 'M';
    put_u32(header + 2, 54 + 8 * 24);
    put_u32(header + 10, 54);
    put_u32(header + 14, 40);
    put_u32(header + 18, 8);
    put_u32(header + 22, 8);
    header[26] = 1;   // planes
    header[28] = 24;  // bits per pixel
    put_u32(header + 34, 8 * 24);
    for (int index = 0; index < 64; ++index) {  // blue, green, red
        g_bmp[54 + index * 3] = 0xa6;
        g_bmp[54 + index * 3 + 1] = 0xb8;
        g_bmp[54 + index * 3 + 2] = 0x14;
    }
    std::ofstream file(g_image_path, std::ios::binary);
    if (!file) return false;
    file.write(reinterpret_cast<const char*>(g_bmp.data()), static_cast<std::streamsize>(g_bmp.size()));
    return static_cast<bool>(file);
}

bool acquire() {
    bool all = true;
    for (int pane = 0; pane < PANES; ++pane) {
        g_el[pane] = g_doc->getElementById(k_ids[pane]);
        g_ctx[pane] = g_el[pane] ? context_of(*g_el[pane]) : nullptr;
        all = all && g_ctx[pane] != nullptr;
    }
    return all;
}

// 开场：页面一加载画布就有位图和上下文（不必等第一帧），取上下文、画、读回核对，再起定时器。
void phase_draw() {
    if (!acquire()) {
        check("canvas2d.context", false, "a <canvas> has no 2D context");
        kui::tour::finish();
        return;
    }
    draw_shapes();
    draw_gradients();
    draw_text();
    draw_images();
    draw_paths();
    draw_composite();
    draw_size();
    draw_more();
    set_more_text();
    check_context();
    check_shapes();
    check_gradients();
    check_arguments();
    check_text();
    check_paths();
    check_composite();
    check_transform();
    check_images();
    check_pixel_io();
    check_backing_size();
    check_more();
    g_ctx[ANIM]->reset();
    draw_anim();
    g_frames_at_start = g_frames;
    kui::Platform::setInterval([] { tick(); }, 33);
    kui::Platform::setTimeout([] { phase_animated(); }, 450);
}

// ---- 面板按钮：改参数、重画、更新读数 -----------------------------------------------------------

void on_shapes_color() {
    g_fill_red = !g_fill_red;
    if (g_ctx[SHAPES]) draw_shapes();
    set_text("shapes-out", g_fill_red ? "fill=#ef4444" : "fill=#f97316");
}

void on_grad_swap() {
    g_swap = !g_swap;
    if (g_ctx[GRAD]) draw_gradients();
    set_text("grad-out", g_swap ? "linear=blue>red" : "linear=red>blue");
}

void on_text_align() {
    g_align = (g_align + 1) % 3;
    if (g_ctx[TEXT]) draw_text();
    set_text("text-out", cat("align=", k_aligns[g_align]));
}

void on_image_rotate() {
    g_shift = (g_shift + 1) % 4;
    if (g_ctx[IMAGE]) draw_images();
    set_text("image-out", cat("top-left=", k_corner_names[g_shift]));
}

void on_path_rule() {
    g_evenodd = !g_evenodd;
    if (g_ctx[PATH]) draw_paths();
    set_text("path-out", g_evenodd ? "rule=evenodd" : "rule=nonzero");
}

void on_comp_next() {
    g_op = (g_op + 1) % 4;
    if (g_ctx[COMP]) draw_composite();
    set_text("comp-out", cat("op=", k_ops[g_op]));
}

void on_anim_toggle() {
    g_running = !g_running;
    set_text("anim-out", cat(g_running ? "state=running" : "state=paused", " | frames=", g_frames));
    set_text("btn-anim-toggle", g_running ? "Pause" : "Resume");
}

void on_size_toggle() {
    g_size_w = g_size_w == 200 ? 100 : 200;
    if (g_el[SIZE] && g_ctx[SIZE]) {
        resize_canvas(*g_el[SIZE], g_size_w, g_size_w / 2);
        draw_size();
    }
    set_text("size-out", cat("backing=", g_size_w, "x", g_size_w / 2));
}

void on_more_pattern() {
    g_rep = (g_rep + 1) % 4;
    if (g_ctx[MORE]) draw_more();
    set_more_text();
}

void on_more_filter() {
    g_filter = (g_filter + 1) % 3;
    if (g_ctx[MORE]) draw_more();
    set_more_text();
}

void on_info() {
    const kui::u32 w = g_ctx[SIZE] ? g_ctx[SIZE]->width() : 0;
    const kui::u32 h = g_ctx[SIZE] ? g_ctx[SIZE]->height() : 0;
    set_text("canvas-info-out", cat("canvases=", PANES, " | size=", w, "x", h, " | frames=", g_frames));
}

// 点 #id 就跑 handler（找不到按钮记一条失败的检查）。
void on_click(const char* id, void (*handler)()) {
    kui::Element* button = g_doc->getElementById(id);
    if (!button) {
        check(cat("ui.", id), false, "button missing");
        return;
    }
    button->addEventListener("click", [handler](kui::Event&) { handler(); });
}

}  // namespace

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = "KUI API — Canvas 2D",
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    if (!write_image()) std::fprintf(stderr, "kui_api_canvas2d: cannot write %s\n", g_image_path.c_str());
    if (!host.load(kEntryId)) return 2;
    host.start();
    g_doc = window->document();
    kui::tour::begin(*g_doc);
    kui::tour::bindThemeButton(*g_doc);

    on_click("btn-shapes-color", on_shapes_color);
    on_click("btn-grad-swap", on_grad_swap);
    on_click("btn-text-align", on_text_align);
    on_click("btn-image-rotate", on_image_rotate);
    on_click("btn-path-rule", on_path_rule);
    on_click("btn-comp-next", on_comp_next);
    on_click("btn-anim-toggle", on_anim_toggle);
    on_click("btn-size-toggle", on_size_toggle);
    on_click("btn-canvas-info", on_info);
    on_click("btn-more-pattern", on_more_pattern);
    on_click("btn-more-filter", on_more_filter);

    phase_draw();
    return kui::Platform::run();
}
