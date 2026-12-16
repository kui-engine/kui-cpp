#pragma once
// Canvas 2D for the C++ Wrapper (C ABI section 20, 3.62.0), with the native SDK's type and member
// names (<kui/html/canvas_rendering_context_2d.h>): Element::context2D() gives the canvas's
// CanvasRenderingContext2D, and CanvasGradient / CanvasPattern / CanvasPath2D / CanvasImageBitmap /
// CanvasImageData / OffscreenCanvas are the same words the native API uses. Included by full_profile.h.
//
// Differences from the native SDK, all because only the C ABI is visible here:
//   - Errors: a call the C ABI rejects (NaN, a negative radius, an out-of-range enum ...) throws
//     kui::Error with the KuiStatus; the native API ignores such calls as the HTML spec says.
//     setFillStyle / setStrokeStyle / setFont / CanvasPath2D::addSVG return false for text that does
//     not parse (KUI_ERR_PARSE), like the native ones.
//   - isPointInPath(x, y) without a fill rule asks with "nonzero", as the specification says; the native
//     two-argument version uses the rule of the current path's last fill / clip.
//   - lineDash() returns a copy (std::vector) instead of a reference. setShadow(blur, x, y, color) sets
//     all four shadow values in one call (the four native setters are there too).
//   - CanvasPattern::fromElement returns null for an element it cannot take an image of (the native one
//     returns a pattern that paints nothing); drawElement of an <img> that has not loaded draws nothing,
//     of a WebGL / native GL canvas or of another kind of element it throws.
//   - OffscreenCanvas needs a size of at least 1 x 1 (kui::Error otherwise); setSize replaces the bitmap
//     with a new one; transferToImageBitmap also resets the drawing state, as the specification says (the
//     native one keeps it, TODO T-BUG-CANVAS-TRANSFER-TO-IMAGE-BITMAP-DOES-NOT-RESET-THE-CONTEXT-STATE).
//   - No toDataURL, canvasElement() / offscreenCanvas(), drawCircle / drawLine.
//   - CanvasPath2D keeps its verbs locally and hands them to the C ABI in one call when the path is
//     used (fill / stroke / clip / isPointIn* / addPath / clone), so a bad number in a path shows up
//     there, not at moveTo / lineTo.
//   - CanvasImageBitmap::fromFile takes the context (the C ABI resolves the path through the
//     canvas's document), not a Document.
//   - Element::context2D() returns the same context every time; it is owned by the element.

#include <kui/kui.h>

#include <cmath>
#include <initializer_list>
#include <memory>
#include <string_view>

KUI_CPP_HIDDEN_BEGIN
namespace kui {

using StringView = std::string_view;

// Same members and order as the native enums (and as the C ABI's, so a cast converts).
enum class CanvasLineCap : u8 { Butt, Round, Square };
enum class CanvasLineJoin : u8 { Miter, Round, Bevel };
enum class CanvasTextAlign : u8 { Start, End, Left, Right, Center };
enum class CanvasTextBaseline : u8 { Top, Hanging, Middle, Alphabetic, Ideographic, Bottom };
enum class CanvasFillRule : u8 { NonZero, EvenOdd };
enum class CanvasRepetition : u8 { Repeat, RepeatX, RepeatY, NoRepeat };
enum class CanvasCompositeOp : u8 {
    SourceOver, SourceIn, SourceOut, SourceAtop,
    DestinationOver, DestinationIn, DestinationOut, DestinationAtop,
    Lighter, Copy, Xor,
    Multiply, Screen, Overlay, Darken, Lighten, ColorDodge, ColorBurn, HardLight, SoftLight,
    Difference, Exclusion, Hue, Saturation, Color, Luminosity
};
// Rgba8Unpremul: R G B A, straight alpha (ImageData). Bgra8Premul: B G R A, premultiplied.
enum class CanvasPixelFormat : u8 { Rgba8Unpremul, Bgra8Premul };

struct CanvasMatrix {
    f32 a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
};

// roundRect corner radii: top-left, top-right, bottom-right, bottom-left.
struct CanvasCornerRadii {
    f32 topLeft = 0, topRight = 0, bottomRight = 0, bottomLeft = 0;
};

struct CanvasTextMetrics {
    f32 width = 0;
    f32 actualBoundingBoxLeft = 0;
    f32 actualBoundingBoxRight = 0;
    f32 actualBoundingBoxAscent = 0;
    f32 actualBoundingBoxDescent = 0;
    f32 fontBoundingBoxAscent = 0;
    f32 fontBoundingBoxDescent = 0;
};

// ImageData: RGBA8888, straight alpha, row-major, data.size() == width * height * 4.
struct CanvasImageData {
    u32 width = 0;
    u32 height = 0;
    std::vector<u8> data;

    CanvasImageData() = default;
    CanvasImageData(u32 w, u32 h) : width(w), height(h), data(static_cast<std::size_t>(w) * h * 4, 0) {}
};

namespace detail {

// Color -> 0xRRGGBBAA.
inline u32 canvasRgba(const Color& c) {
    return (static_cast<u32>(c.r) << 24) | (static_cast<u32>(c.g) << 16) | (static_cast<u32>(c.b) << 8) | c.a;
}

// A call that may report KUI_ERR_PARSE for text that does not parse: true when it did, false on PARSE,
// anything else throws.
template <typename Fn>
inline bool canvasParsed(Fn&& fn, const char* context) {
    const KuiStatus status = fn();
    if (status == KUI_OK) return true;
    if (status == KUI_ERR_PARSE) return false;
    throw Error(status, context);
}

inline KuiCanvasPixelFormat canvasFormat(CanvasPixelFormat f) { return static_cast<KuiCanvasPixelFormat>(f); }

// 0xRRGGBBAA -> Color.
inline Color canvasColor(u32 rgba) {
    return Color(static_cast<u8>(rgba >> 24), static_cast<u8>(rgba >> 16), static_cast<u8>(rgba >> 8), static_cast<u8>(rgba));
}

}  // namespace detail

// ---------------------------------------------------------------------------------------------
class CanvasGradient {
public:
    ~CanvasGradient() { if (raw_) kui_canvas_gradient_release(raw_); }
    CanvasGradient(const CanvasGradient&) = delete;
    CanvasGradient& operator=(const CanvasGradient&) = delete;

    static RefPtr<CanvasGradient> createLinear(f32 x0, f32 y0, f32 x1, f32 y1) {
        KuiCanvasGradient* raw = nullptr;
        detail::check(kui_canvas_gradient_create_linear(x0, y0, x1, y1, &raw), "CanvasGradient::createLinear");
        return wrap(raw);
    }
    static RefPtr<CanvasGradient> createRadial(f32 x0, f32 y0, f32 r0, f32 x1, f32 y1, f32 r1) {
        KuiCanvasGradient* raw = nullptr;
        detail::check(kui_canvas_gradient_create_radial(x0, y0, r0, x1, y1, r1, &raw), "CanvasGradient::createRadial");
        return wrap(raw);
    }
    static RefPtr<CanvasGradient> createConic(f32 startAngle, f32 x, f32 y) {
        KuiCanvasGradient* raw = nullptr;
        detail::check(kui_canvas_gradient_create_conic(startAngle, x, y, &raw), "CanvasGradient::createConic");
        return wrap(raw);
    }

    // offset must be in [0, 1].
    void addColorStop(f32 offset, const Color& color) {
        detail::check(kui_canvas_gradient_add_color_stop(raw_, offset, detail::canvasRgba(color)),
                      "CanvasGradient::addColorStop");
    }
    KuiCanvasGradient* cHandle() const noexcept { return raw_; }

private:
    explicit CanvasGradient(KuiCanvasGradient* raw) : raw_(raw) {}
    static RefPtr<CanvasGradient> wrap(KuiCanvasGradient* raw) {
        return RefPtr<CanvasGradient>(std::shared_ptr<CanvasGradient>(new CanvasGradient(raw)));
    }
    KuiCanvasGradient* raw_ = nullptr;
};

// ---------------------------------------------------------------------------------------------
class CanvasPath2D {
public:
    ~CanvasPath2D() { if (raw_) kui_canvas_path_release(raw_); }
    CanvasPath2D(const CanvasPath2D&) = delete;
    CanvasPath2D& operator=(const CanvasPath2D&) = delete;

    static RefPtr<CanvasPath2D> create() {
        KuiCanvasPath* raw = nullptr;
        detail::check(kui_canvas_path_create(&raw), "CanvasPath2D::create");
        return RefPtr<CanvasPath2D>(std::shared_ptr<CanvasPath2D>(new CanvasPath2D(raw)));
    }
    // A path made from SVG path data. Like the native one it never returns null: data that does not parse gives an
    // empty path (the native one keeps the part that did parse; the C ABI adds nothing from a call that fails).
    static RefPtr<CanvasPath2D> fromSVG(StringView svgPathData) {
        auto path = create();
        path->addSVG(svgPathData);
        return path;
    }
    // Appends SVG path data (M L H V C S Q T Z; A becomes a straight line). False for data that does
    // not parse; nothing of that call is added.
    bool addSVG(StringView svgPathData) {
        flush();
        return detail::canvasParsed(
            [&] { return kui_canvas_path_add_svg(raw_, svgPathData.data(), svgPathData.size()); },
            "CanvasPath2D::addSVG");
    }

    void moveTo(f32 x, f32 y) { add(KUI_CANVAS_PATH_MOVE_TO, {x, y}); }
    void lineTo(f32 x, f32 y) { add(KUI_CANVAS_PATH_LINE_TO, {x, y}); }
    void quadraticCurveTo(f32 cpx, f32 cpy, f32 x, f32 y) { add(KUI_CANVAS_PATH_QUAD_TO, {cpx, cpy, x, y}); }
    void bezierCurveTo(f32 cp1x, f32 cp1y, f32 cp2x, f32 cp2y, f32 x, f32 y) {
        add(KUI_CANVAS_PATH_CUBIC_TO, {cp1x, cp1y, cp2x, cp2y, x, y});
    }
    void arc(f32 x, f32 y, f32 radius, f32 startAngle, f32 endAngle, bool counterclockwise = false) {
        add(KUI_CANVAS_PATH_ARC, {x, y, radius, startAngle, endAngle, counterclockwise ? 1.0f : 0.0f});
    }
    void arcTo(f32 x1, f32 y1, f32 x2, f32 y2, f32 radius) { add(KUI_CANVAS_PATH_ARC_TO, {x1, y1, x2, y2, radius}); }
    void ellipse(f32 x, f32 y, f32 rx, f32 ry, f32 rotation, f32 startAngle, f32 endAngle,
                 bool counterclockwise = false) {
        add(KUI_CANVAS_PATH_ELLIPSE, {x, y, rx, ry, rotation, startAngle, endAngle, counterclockwise ? 1.0f : 0.0f});
    }
    void rect(f32 x, f32 y, f32 w, f32 h) { add(KUI_CANVAS_PATH_RECT, {x, y, w, h}); }
    void roundRect(f32 x, f32 y, f32 w, f32 h, f32 radius = 0) {
        roundRect(x, y, w, h, CanvasCornerRadii{radius, radius, radius, radius});
    }
    void roundRect(f32 x, f32 y, f32 w, f32 h, const CanvasCornerRadii& r) {
        add(KUI_CANVAS_PATH_ROUND_RECT, {x, y, w, h, r.topLeft, r.topRight, r.bottomRight, r.bottomLeft});
    }
    void closePath() { add(KUI_CANVAS_PATH_CLOSE, {}); }

    // new Path2D(other): an independent copy.
    static RefPtr<CanvasPath2D> clone(const CanvasPath2D& other) {
        KuiCanvasPath* raw = nullptr;
        detail::check(kui_canvas_path_clone(other.cHandle(), &raw), "CanvasPath2D::clone");
        return RefPtr<CanvasPath2D>(std::shared_ptr<CanvasPath2D>(new CanvasPath2D(raw)));
    }
    // Path2D.addPath(other[, transform]); other may be this path.
    void addPath(const CanvasPath2D& other) {
        flush();
        detail::check(kui_canvas_path_add_path(raw_, other.cHandle(), nullptr), "CanvasPath2D::addPath");
    }
    void addPath(const CanvasPath2D& other, const CanvasMatrix& transform) {
        flush();
        const KuiCanvasMatrix m{transform.a, transform.b, transform.c, transform.d, transform.e, transform.f};
        detail::check(kui_canvas_path_add_path(raw_, other.cHandle(), &m), "CanvasPath2D::addPath");
    }

    // The C handle with everything added so far in it (throws kui::Error for a bad number in a verb).
    KuiCanvasPath* cHandle() const {
        flush();
        return raw_;
    }

private:
    explicit CanvasPath2D(KuiCanvasPath* raw) : raw_(raw) {}
    void add(KuiCanvasPathVerb verb, std::initializer_list<f32> numbers) {
        verbs_.push_back(static_cast<u8>(verb));
        points_.insert(points_.end(), numbers.begin(), numbers.end());
    }
    // One C call for all the verbs added since the last one; a rejected batch is dropped (and thrown).
    void flush() const {
        if (verbs_.empty()) return;
        const KuiStatus status = kui_canvas_path_append(raw_, verbs_.data(), verbs_.size(), points_.data(), points_.size());
        verbs_.clear();
        points_.clear();
        detail::check(status, "CanvasPath2D");
    }
    KuiCanvasPath* raw_ = nullptr;
    mutable std::vector<u8> verbs_;
    mutable std::vector<f32> points_;
};

// ---------------------------------------------------------------------------------------------
class CanvasRenderingContext2D;
class OffscreenCanvas;

class CanvasImageBitmap {
public:
    ~CanvasImageBitmap() { if (raw_) kui_canvas_image_release(raw_); }
    CanvasImageBitmap(const CanvasImageBitmap&) = delete;
    CanvasImageBitmap& operator=(const CanvasImageBitmap&) = delete;

    // Copies the pixels; null when the size is zero.
    static RefPtr<CanvasImageBitmap> fromImageData(const CanvasImageData& data) {
        if (data.width == 0 || data.height == 0 || data.data.size() < static_cast<std::size_t>(data.width) * data.height * 4)
            return {};
        return fromPixels(data.width, data.height, data.data.data(), 0, CanvasPixelFormat::Rgba8Unpremul);
    }
    // rowBytes 0 means tightly packed.
    static RefPtr<CanvasImageBitmap> fromPixels(u32 width, u32 height, const u8* pixels, std::size_t rowBytes,
                                                CanvasPixelFormat format) {
        KuiCanvasImage* raw = nullptr;
        detail::check(kui_canvas_image_create_rgba(pixels, width, height, rowBytes, detail::canvasFormat(format), &raw),
                      "CanvasImageBitmap::fromPixels");
        return wrap(raw);
    }
    // A local image file (png / jpeg / bmp ...) the way <img> loads it. Null when it cannot be read or
    // decoded, or for an http(s) URL.
    static RefPtr<CanvasImageBitmap> fromFile(CanvasRenderingContext2D& context, StringView path);
    // PNG / JPEG / BMP / GIF (first frame) / WebP bytes in memory, decoded like <img> (EXIF orientation
    // applied); the bytes are copied. Null when they do not decode.
    static RefPtr<CanvasImageBitmap> fromEncoded(const u8* data, std::size_t size) {
        KuiCanvasImage* raw = nullptr;
        const KuiStatus status = kui_canvas_image_create_encoded(data, size, &raw);
        if (status == KUI_ERR_PARSE) return {};
        detail::check(status, "CanvasImageBitmap::fromEncoded");
        return wrap(raw);
    }
    // A snapshot of a 2D <canvas> or the decoded picture of an <img>. Null for any other element, an <img>
    // that has not loaded, a WebGL / native GL canvas, or a canvas without a renderer.
    static RefPtr<CanvasImageBitmap> fromElement(Element& source) {
        KuiCanvasImage* raw = nullptr;
        const KuiStatus status = kui_canvas_image_from_element(source.cHandle(), &raw);
        if (status == KUI_ERR_INVALID_ARG || status == KUI_ERR_NOT_FOUND || status == KUI_ERR_NOT_SUPPORTED) return {};
        detail::check(status, "CanvasImageBitmap::fromElement");
        return wrap(raw);
    }
    // A snapshot of an offscreen canvas; the canvas keeps its content and state.
    static RefPtr<CanvasImageBitmap> fromOffscreen(OffscreenCanvas& canvas);

    u32 width() const { u32 w = 0, h = 0; detail::check(kui_canvas_image_get_size(raw_, &w, &h), "CanvasImageBitmap::width"); return w; }
    u32 height() const { u32 w = 0, h = 0; detail::check(kui_canvas_image_get_size(raw_, &w, &h), "CanvasImageBitmap::height"); return h; }
    KuiCanvasImage* cHandle() const noexcept { return raw_; }

private:
    friend class CanvasRenderingContext2D;
    explicit CanvasImageBitmap(KuiCanvasImage* raw) : raw_(raw) {}
    static RefPtr<CanvasImageBitmap> wrap(KuiCanvasImage* raw) {
        return RefPtr<CanvasImageBitmap>(std::shared_ptr<CanvasImageBitmap>(new CanvasImageBitmap(raw)));
    }
    KuiCanvasImage* raw_ = nullptr;
};

// ---------------------------------------------------------------------------------------------
class CanvasPattern {
public:
    ~CanvasPattern() { if (raw_) kui_canvas_pattern_release(raw_); }
    CanvasPattern(const CanvasPattern&) = delete;
    CanvasPattern& operator=(const CanvasPattern&) = delete;

    // A pattern tiling bitmap (the pattern keeps its own reference). Null for a null bitmap.
    static RefPtr<CanvasPattern> fromBitmap(const RefPtr<CanvasImageBitmap>& bitmap, CanvasRepetition repetition) {
        if (!bitmap) return {};
        KuiCanvasPattern* raw = nullptr;
        detail::check(kui_canvas_pattern_create(bitmap->cHandle(), static_cast<KuiCanvasRepetition>(repetition), &raw),
                      "CanvasPattern::fromBitmap");
        return RefPtr<CanvasPattern>(std::shared_ptr<CanvasPattern>(new CanvasPattern(raw)));
    }
    // A pattern tiling a snapshot of a <canvas> (or an <img>); null when no image can be taken of source.
    static RefPtr<CanvasPattern> fromElement(Element* source, CanvasRepetition repetition) {
        return source ? fromBitmap(CanvasImageBitmap::fromElement(*source), repetition) : RefPtr<CanvasPattern>();
    }
    KuiCanvasPattern* cHandle() const noexcept { return raw_; }

private:
    explicit CanvasPattern(KuiCanvasPattern* raw) : raw_(raw) {}
    KuiCanvasPattern* raw_ = nullptr;
};

// ---------------------------------------------------------------------------------------------
class CanvasRenderingContext2D {
public:
    ~CanvasRenderingContext2D() { if (raw_) kui_canvas2d_release(raw_); }
    CanvasRenderingContext2D(const CanvasRenderingContext2D&) = delete;
    CanvasRenderingContext2D& operator=(const CanvasRenderingContext2D&) = delete;

    // Bitmap size in pixels.
    u32 width() const { return state().width; }
    u32 height() const { return state().height; }
    KuiCanvas2D* cHandle() const noexcept { return raw_; }

    // ---- fill / stroke style ----
    // CSS color; false (style unchanged) when it does not parse.
    bool setFillStyle(StringView css) {
        return detail::canvasParsed([&] { return kui_canvas2d_set_fill_style_css(raw_, css.data(), css.size()); },
                                    "CanvasRenderingContext2D::setFillStyle");
    }
    bool setStrokeStyle(StringView css) {
        return detail::canvasParsed([&] { return kui_canvas2d_set_stroke_style_css(raw_, css.data(), css.size()); },
                                    "CanvasRenderingContext2D::setStrokeStyle");
    }
    void setFillColor(const Color& color) { detail::check(kui_canvas2d_set_fill_color(raw_, detail::canvasRgba(color)), "setFillColor"); }
    void setStrokeColor(const Color& color) { detail::check(kui_canvas2d_set_stroke_color(raw_, detail::canvasRgba(color)), "setStrokeColor"); }
    void setFillGradient(const RefPtr<CanvasGradient>& gradient) {
        detail::check(kui_canvas2d_set_fill_gradient(raw_, gradient ? gradient->cHandle() : nullptr), "setFillGradient");
    }
    void setStrokeGradient(const RefPtr<CanvasGradient>& gradient) {
        detail::check(kui_canvas2d_set_stroke_gradient(raw_, gradient ? gradient->cHandle() : nullptr), "setStrokeGradient");
    }
    void setFillPattern(const RefPtr<CanvasPattern>& pattern) {
        detail::check(kui_canvas2d_set_fill_pattern(raw_, pattern ? pattern->cHandle() : nullptr), "setFillPattern");
    }
    void setStrokePattern(const RefPtr<CanvasPattern>& pattern) {
        detail::check(kui_canvas2d_set_stroke_pattern(raw_, pattern ? pattern->cHandle() : nullptr), "setStrokePattern");
    }
    // "#rrggbb", "rgba(r,g,b,a)", "[CanvasGradient]" or "[CanvasPattern]".
    String fillStyle() const { return stateString(KUI_CANVAS_STATE_FILL_STYLE, "fillStyle"); }
    String strokeStyle() const { return stateString(KUI_CANVAS_STATE_STROKE_STYLE, "strokeStyle"); }

    // ---- line style ----
    void setLineWidth(f32 width) { detail::check(kui_canvas2d_set_line_width(raw_, width), "setLineWidth"); }
    void setLineCap(CanvasLineCap cap) { detail::check(kui_canvas2d_set_line_cap(raw_, static_cast<KuiCanvasLineCap>(cap)), "setLineCap"); }
    void setLineJoin(CanvasLineJoin join) { detail::check(kui_canvas2d_set_line_join(raw_, static_cast<KuiCanvasLineJoin>(join)), "setLineJoin"); }
    void setMiterLimit(f32 limit) { detail::check(kui_canvas2d_set_miter_limit(raw_, limit), "setMiterLimit"); }
    void setLineDash(const std::vector<f32>& segments) {
        detail::check(kui_canvas2d_set_line_dash(raw_, segments.empty() ? nullptr : segments.data(), segments.size()), "setLineDash");
    }
    void setLineDashOffset(f32 offset) { detail::check(kui_canvas2d_set_line_dash_offset(raw_, offset), "setLineDashOffset"); }
    f32 lineWidth() const { return state().line_width; }
    CanvasLineCap lineCap() const { return static_cast<CanvasLineCap>(state().line_cap); }
    CanvasLineJoin lineJoin() const { return static_cast<CanvasLineJoin>(state().line_join); }
    f32 miterLimit() const { return state().miter_limit; }
    f32 lineDashOffset() const { return state().line_dash_offset; }
    // The dash list as the context uses it (an odd list set with setLineDash comes back doubled).
    std::vector<f32> lineDash() const {
        std::size_t count = 0;
        detail::check(kui_canvas2d_get_line_dash(raw_, nullptr, 0, &count), "lineDash");
        std::vector<f32> out(count);
        if (count) detail::check(kui_canvas2d_get_line_dash(raw_, out.data(), out.size(), &count), "lineDash");
        return out;
    }

    // ---- compositing / shadow ----
    void setGlobalAlpha(f32 alpha) { detail::check(kui_canvas2d_set_global_alpha(raw_, alpha), "setGlobalAlpha"); }
    void setGlobalCompositeOperation(CanvasCompositeOp op) {
        detail::check(kui_canvas2d_set_composite_op(raw_, static_cast<KuiCanvasCompositeOp>(op)), "setGlobalCompositeOperation");
    }
    // Wrapper-only: the four native shadow setters are one call here (blur 0 and a transparent color switch it off).
    void setShadow(f32 blur, f32 offsetX, f32 offsetY, const Color& color) {
        detail::check(kui_canvas2d_set_shadow(raw_, blur, offsetX, offsetY, detail::canvasRgba(color)), "setShadow");
    }
    // The native SDK's four shadow setters: each changes its own part and keeps the other three (read back first).
    void setShadowBlur(f32 blur) {
        const auto s = state();
        setShadow(blur, s.shadow_offset_x, s.shadow_offset_y, detail::canvasColor(s.shadow_color));
    }
    void setShadowOffsetX(f32 offset) {
        const auto s = state();
        setShadow(s.shadow_blur, offset, s.shadow_offset_y, detail::canvasColor(s.shadow_color));
    }
    void setShadowOffsetY(f32 offset) {
        const auto s = state();
        setShadow(s.shadow_blur, s.shadow_offset_x, offset, detail::canvasColor(s.shadow_color));
    }
    void setShadowColor(const Color& color) {
        const auto s = state();
        setShadow(s.shadow_blur, s.shadow_offset_x, s.shadow_offset_y, color);
    }
    void setImageSmoothingEnabled(bool enabled) { detail::check(kui_canvas2d_set_image_smoothing(raw_, enabled ? 1 : 0), "setImageSmoothingEnabled"); }
    f32 globalAlpha() const { return state().global_alpha; }
    CanvasCompositeOp globalCompositeOperation() const { return static_cast<CanvasCompositeOp>(state().composite_op); }
    f32 shadowBlur() const { return state().shadow_blur; }
    Color shadowColor() const { return detail::canvasColor(state().shadow_color); }
    f32 shadowOffsetX() const { return state().shadow_offset_x; }
    f32 shadowOffsetY() const { return state().shadow_offset_y; }
    bool imageSmoothingEnabled() const { return state().image_smoothing != 0; }
    // CSS filter functions (blur(), grayscale() ...) for later fills, strokes and text; "none" switches it off.
    // Kept as given: what KUI does not understand is skipped when drawing (see kui_c.h for the known gaps).
    void setFilter(StringView css) { detail::check(kui_canvas2d_set_filter_css(raw_, css.data(), css.size()), "setFilter"); }
    String filter() const { return stateString(KUI_CANVAS_STATE_FILTER, "filter"); }

    // ---- text ----
    // CSS font shorthand ("bold 16px sans-serif"); false (font unchanged) when it does not parse.
    bool setFont(StringView css) {
        return detail::canvasParsed([&] { return kui_canvas2d_set_font(raw_, css.data(), css.size()); },
                                    "CanvasRenderingContext2D::setFont");
    }
    void setTextAlign(CanvasTextAlign align) { detail::check(kui_canvas2d_set_text_align(raw_, static_cast<KuiCanvasTextAlign>(align)), "setTextAlign"); }
    void setTextBaseline(CanvasTextBaseline baseline) {
        detail::check(kui_canvas2d_set_text_baseline(raw_, static_cast<KuiCanvasTextBaseline>(baseline)), "setTextBaseline");
    }
    String font() const { return stateString(KUI_CANVAS_STATE_FONT, "font"); }
    CanvasTextAlign textAlign() const { return static_cast<CanvasTextAlign>(state().text_align); }
    CanvasTextBaseline textBaseline() const { return static_cast<CanvasTextBaseline>(state().text_baseline); }
    // maxWidth 0 = no limit; wider text is squeezed horizontally around x.
    void fillText(StringView text, f32 x, f32 y, f32 maxWidth = 0) {
        detail::check(kui_canvas2d_fill_text(raw_, text.data(), text.size(), x, y, maxWidth), "fillText");
    }
    void strokeText(StringView text, f32 x, f32 y, f32 maxWidth = 0) {
        detail::check(kui_canvas2d_stroke_text(raw_, text.data(), text.size(), x, y, maxWidth), "strokeText");
    }
    CanvasTextMetrics measureText(StringView text) const {
        KuiCanvasTextMetrics m{};
        m.struct_size = sizeof m;
        detail::check(kui_canvas2d_measure_text(raw_, text.data(), text.size(), &m), "measureText");
        CanvasTextMetrics out;
        out.width = m.width;
        out.actualBoundingBoxLeft = m.actual_left;
        out.actualBoundingBoxRight = m.actual_right;
        out.actualBoundingBoxAscent = m.actual_ascent;
        out.actualBoundingBoxDescent = m.actual_descent;
        out.fontBoundingBoxAscent = m.font_ascent;
        out.fontBoundingBoxDescent = m.font_descent;
        return out;
    }

    // ---- rectangles ----
    void fillRect(f32 x, f32 y, f32 w, f32 h) { detail::check(kui_canvas2d_fill_rect(raw_, x, y, w, h), "fillRect"); }
    void strokeRect(f32 x, f32 y, f32 w, f32 h) { detail::check(kui_canvas2d_stroke_rect(raw_, x, y, w, h), "strokeRect"); }
    void clearRect(f32 x, f32 y, f32 w, f32 h) { detail::check(kui_canvas2d_clear_rect(raw_, x, y, w, h), "clearRect"); }

    // ---- current path ----
    void beginPath() { detail::check(kui_canvas2d_begin_path(raw_), "beginPath"); }
    void closePath() { detail::check(kui_canvas2d_close_path(raw_), "closePath"); }
    void moveTo(f32 x, f32 y) { detail::check(kui_canvas2d_move_to(raw_, x, y), "moveTo"); }
    void lineTo(f32 x, f32 y) { detail::check(kui_canvas2d_line_to(raw_, x, y), "lineTo"); }
    void quadraticCurveTo(f32 cpx, f32 cpy, f32 x, f32 y) { detail::check(kui_canvas2d_quadratic_curve_to(raw_, cpx, cpy, x, y), "quadraticCurveTo"); }
    void bezierCurveTo(f32 cp1x, f32 cp1y, f32 cp2x, f32 cp2y, f32 x, f32 y) {
        detail::check(kui_canvas2d_bezier_curve_to(raw_, cp1x, cp1y, cp2x, cp2y, x, y), "bezierCurveTo");
    }
    void arc(f32 x, f32 y, f32 radius, f32 startAngle, f32 endAngle, bool counterclockwise = false) {
        detail::check(kui_canvas2d_arc(raw_, x, y, radius, startAngle, endAngle, counterclockwise ? 1 : 0), "arc");
    }
    void arcTo(f32 x1, f32 y1, f32 x2, f32 y2, f32 radius) { detail::check(kui_canvas2d_arc_to(raw_, x1, y1, x2, y2, radius), "arcTo"); }
    void ellipse(f32 x, f32 y, f32 rx, f32 ry, f32 rotation, f32 startAngle, f32 endAngle, bool counterclockwise = false) {
        detail::check(kui_canvas2d_ellipse(raw_, x, y, rx, ry, rotation, startAngle, endAngle, counterclockwise ? 1 : 0), "ellipse");
    }
    void rect(f32 x, f32 y, f32 w, f32 h) { detail::check(kui_canvas2d_rect(raw_, x, y, w, h), "rect"); }
    void roundRect(f32 x, f32 y, f32 w, f32 h, f32 radius = 0) {
        detail::check(kui_canvas2d_round_rect(raw_, x, y, w, h, &radius, 1), "roundRect");
    }
    void roundRect(f32 x, f32 y, f32 w, f32 h, const CanvasCornerRadii& r) {
        const f32 radii[4] = {r.topLeft, r.topRight, r.bottomRight, r.bottomLeft};
        detail::check(kui_canvas2d_round_rect(raw_, x, y, w, h, radii, 4), "roundRect");
    }
    void fill(CanvasFillRule rule = CanvasFillRule::NonZero) { detail::check(kui_canvas2d_fill(raw_, static_cast<KuiCanvasFillRule>(rule)), "fill"); }
    void stroke() { detail::check(kui_canvas2d_stroke(raw_), "stroke"); }
    void clip(CanvasFillRule rule = CanvasFillRule::NonZero) { detail::check(kui_canvas2d_clip(raw_, static_cast<KuiCanvasFillRule>(rule)), "clip"); }
    // (x, y) in canvas pixels; the transform does not apply to the point.
    bool isPointInPath(f32 x, f32 y, CanvasFillRule rule = CanvasFillRule::NonZero) const {
        int inside = 0;
        detail::check(kui_canvas2d_is_point_in_path(raw_, x, y, static_cast<KuiCanvasFillRule>(rule), &inside), "isPointInPath");
        return inside != 0;
    }
    bool isPointInStroke(f32 x, f32 y) const {
        int inside = 0;
        detail::check(kui_canvas2d_is_point_in_stroke(raw_, x, y, &inside), "isPointInStroke");
        return inside != 0;
    }

    // ---- Path2D objects ----
    void fill(CanvasPath2D& path, CanvasFillRule rule = CanvasFillRule::NonZero) {
        detail::check(kui_canvas2d_fill_path(raw_, path.cHandle(), static_cast<KuiCanvasFillRule>(rule)), "fill(path)");
    }
    void stroke(CanvasPath2D& path) { detail::check(kui_canvas2d_stroke_path(raw_, path.cHandle()), "stroke(path)"); }
    void clip(CanvasPath2D& path, CanvasFillRule rule = CanvasFillRule::NonZero) {
        detail::check(kui_canvas2d_clip_path(raw_, path.cHandle(), static_cast<KuiCanvasFillRule>(rule)), "clip(path)");
    }
    // A path object is in the current user space: the point goes through the inverse transform.
    bool isPointInPath(const CanvasPath2D& path, f32 x, f32 y, CanvasFillRule rule = CanvasFillRule::NonZero) const {
        int inside = 0;
        detail::check(kui_canvas2d_is_point_in_path_object(raw_, path.cHandle(), x, y, static_cast<KuiCanvasFillRule>(rule), &inside),
                      "isPointInPath(path)");
        return inside != 0;
    }
    bool isPointInStroke(const CanvasPath2D& path, f32 x, f32 y) const {
        int inside = 0;
        detail::check(kui_canvas2d_is_point_in_stroke_object(raw_, path.cHandle(), x, y, &inside), "isPointInStroke(path)");
        return inside != 0;
    }

    // ---- state / transform ----
    void reset() { detail::check(kui_canvas2d_reset(raw_), "reset"); }
    void save() { detail::check(kui_canvas2d_save(raw_), "save"); }
    void restore() { detail::check(kui_canvas2d_restore(raw_), "restore"); }
    void translate(f32 x, f32 y) { detail::check(kui_canvas2d_translate(raw_, x, y), "translate"); }
    void rotate(f32 angle) { detail::check(kui_canvas2d_rotate(raw_, angle), "rotate"); }
    void scale(f32 x, f32 y) { detail::check(kui_canvas2d_scale(raw_, x, y), "scale"); }
    void transform(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f) {
        const KuiCanvasMatrix m{a, b, c, d, e, f};
        detail::check(kui_canvas2d_transform(raw_, &m), "transform");
    }
    void setTransform(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f) {
        const KuiCanvasMatrix m{a, b, c, d, e, f};
        detail::check(kui_canvas2d_set_transform(raw_, &m), "setTransform");
    }
    void resetTransform() { detail::check(kui_canvas2d_reset_transform(raw_), "resetTransform"); }
    Optional<CanvasMatrix> getTransform() const {
        KuiCanvasMatrix m{};
        detail::check(kui_canvas2d_get_transform(raw_, &m), "getTransform");
        return CanvasMatrix{m.a, m.b, m.c, m.d, m.e, m.f};
    }

    // ---- images ----
    void drawImage(const CanvasImageBitmap& image, f32 dx, f32 dy) {
        draw(image, nullptr, KuiRect{dx, dy, static_cast<f32>(image.width()), static_cast<f32>(image.height())});
    }
    void drawImage(const CanvasImageBitmap& image, f32 dx, f32 dy, f32 dw, f32 dh) { draw(image, nullptr, KuiRect{dx, dy, dw, dh}); }
    void drawImage(const CanvasImageBitmap& image, f32 sx, f32 sy, f32 sw, f32 sh, f32 dx, f32 dy, f32 dw, f32 dh) {
        const KuiRect src{sx, sy, sw, sh};
        draw(image, &src, KuiRect{dx, dy, dw, dh});
    }
    // A <canvas> (its 2D bitmap) or an <img> as the image, in the same three forms. An <img> that has not
    // loaded draws nothing; a WebGL / native GL canvas or another kind of element throws kui::Error.
    void drawElement(Element& source, f32 dx, f32 dy) {
        // at its natural size: the C ABI draws the whole image at (0, 0) without a rectangle, so move there
        save();
        translate(dx, dy);
        const KuiStatus status = kui_canvas2d_draw_element(raw_, source.cHandle(), nullptr, nullptr);
        restore();
        drawn(status);
    }
    void drawElement(Element& source, f32 dx, f32 dy, f32 dw, f32 dh) {
        const KuiRect dst{dx, dy, dw, dh};
        drawn(kui_canvas2d_draw_element(raw_, source.cHandle(), nullptr, &dst));
    }
    void drawElement(Element& source, f32 sx, f32 sy, f32 sw, f32 sh, f32 dx, f32 dy, f32 dw, f32 dh) {
        const KuiRect src{sx, sy, sw, sh};
        const KuiRect dst{dx, dy, dw, dh};
        drawn(kui_canvas2d_draw_element(raw_, source.cHandle(), &src, &dst));
    }

    // ---- pixels ----
    // The pixels of a rectangle (outside the canvas reads as transparent black), RGBA straight alpha.
    CanvasImageData getImageData(i32 sx, i32 sy, u32 sw, u32 sh) const {
        CanvasImageData out(sw, sh);
        if (out.data.empty()) return out;
        detail::check(kui_canvas2d_get_image_data(raw_, sx, sy, sw, sh, KUI_CANVAS_PIXEL_RGBA8_UNPREMUL, out.data.data(),
                                                  out.data.size(), 0),
                      "getImageData");
        return out;
    }
    // Writes the pixels as they are (no transform, alpha, compositing or clip); dirty rectangle optional.
    void putImageData(const CanvasImageData& data, f32 dx, f32 dy) {
        putPixels(data.data.data(), data.width, data.height, 0, CanvasPixelFormat::Rgba8Unpremul, static_cast<i32>(dx),
                  static_cast<i32>(dy), nullptr);
    }
    void putImageData(const CanvasImageData& data, i32 dx, i32 dy, i32 dirtyX, i32 dirtyY, i32 dirtyWidth, i32 dirtyHeight) {
        const KuiRect dirty{static_cast<f32>(dirtyX), static_cast<f32>(dirtyY), static_cast<f32>(dirtyWidth),
                            static_cast<f32>(dirtyHeight)};
        putPixels(data.data.data(), data.width, data.height, 0, CanvasPixelFormat::Rgba8Unpremul, dx, dy, &dirty);
    }
    // Native names for the pixel-buffer pair: same layouts and strides as the C ABI.
    bool readPixels(i32 sx, i32 sy, u32 sw, u32 sh, CanvasPixelFormat format, u8* dst, std::size_t dstRowBytes) {
        const std::size_t row = dstRowBytes ? dstRowBytes : static_cast<std::size_t>(sw) * 4;
        const std::size_t capacity = sh ? row * (sh - 1) + static_cast<std::size_t>(sw) * 4 : 0;
        detail::check(kui_canvas2d_get_image_data(raw_, sx, sy, sw, sh, detail::canvasFormat(format), dst, capacity,
                                                  dstRowBytes),
                      "readPixels");
        return true;
    }
    void writePixels(i32 dx, i32 dy, u32 sw, u32 sh, CanvasPixelFormat format, const u8* src, std::size_t srcRowBytes) {
        putPixels(src, sw, sh, srcRowBytes, format, dx, dy, nullptr);
    }

private:
    friend class Element;
    friend class CanvasImageBitmap;
    friend class OffscreenCanvas;
    explicit CanvasRenderingContext2D(KuiCanvas2D* raw) : raw_(raw) {}

    KuiCanvas2DState state() const {
        KuiCanvas2DState s{};
        s.struct_size = sizeof s;
        detail::check(kui_canvas2d_get_state(raw_, &s), "CanvasRenderingContext2D state");
        return s;
    }
    String stateString(KuiCanvas2DStateString which, const char* context) const {
        return detail::readString([this, which](char* buffer, std::size_t capacity, std::size_t* size) {
            return kui_canvas2d_get_state_string(raw_, which, buffer, capacity, size);
        }, context);
    }
    void draw(const CanvasImageBitmap& image, const KuiRect* src, const KuiRect& dst) {
        detail::check(kui_canvas2d_draw_image(raw_, image.cHandle(), src, &dst), "drawImage");
    }
    // drawElement's result: an <img> that has not loaded (KUI_ERR_NOT_FOUND) draws nothing, as in the browser.
    static void drawn(KuiStatus status) {
        if (status != KUI_ERR_NOT_FOUND) detail::check(status, "drawElement");
    }
    void putPixels(const u8* src, u32 w, u32 h, std::size_t rowBytes, CanvasPixelFormat format, i32 dx, i32 dy,
                   const KuiRect* dirty) {
        detail::check(kui_canvas2d_put_image_data(raw_, src, w, h, rowBytes, detail::canvasFormat(format), dx, dy, dirty),
                      "putImageData");
    }

    KuiCanvas2D* raw_ = nullptr;
};

inline RefPtr<CanvasImageBitmap> CanvasImageBitmap::fromFile(CanvasRenderingContext2D& context, StringView path) {
    KuiCanvasImage* raw = nullptr;
    const KuiStatus status = kui_canvas_image_load_file(context.cHandle(), path.data(), path.size(), &raw);
    if (status == KUI_ERR_IO || status == KUI_ERR_NOT_SUPPORTED || status == KUI_ERR_NOT_FOUND) return {};
    detail::check(status, "CanvasImageBitmap::fromFile");
    return wrap(raw);
}

// ---------------------------------------------------------------------------------------------
// An offscreen canvas: a bitmap that belongs to no document, with its own 2D context. Needs no window.
class OffscreenCanvas {
public:
    // Each side 1..32768 (kui::Error otherwise). Starts transparent black.
    OffscreenCanvas(u32 width, u32 height) : context_(new CanvasRenderingContext2D(create(width, height))) {}
    OffscreenCanvas(const OffscreenCanvas&) = delete;
    OffscreenCanvas& operator=(const OffscreenCanvas&) = delete;

    u32 width() const { return context_->width(); }
    u32 height() const { return context_->height(); }
    // A new size gives a new transparent bitmap and resets the context state (the same size changes nothing).
    // context2D() keeps returning the same object.
    void setSize(u32 width, u32 height) {
        if (width == this->width() && height == this->height()) return;
        KuiCanvas2D* fresh = create(width, height);
        kui_canvas2d_release(context_->raw_);
        context_->raw_ = fresh;
    }
    // The canvas's 2D context, owned by the canvas.
    CanvasRenderingContext2D* context2D() { return context_.get(); }
    // The content as a bitmap; the canvas is then cleared and its state reset (transferToImageBitmap).
    RefPtr<CanvasImageBitmap> transferToImageBitmap() {
        auto bitmap = CanvasImageBitmap::fromOffscreen(*this);
        context_->reset();
        return bitmap;
    }
    KuiCanvas2D* cHandle() const noexcept { return context_->raw_; }

private:
    static KuiCanvas2D* create(u32 width, u32 height) {
        KuiCanvas2D* raw = nullptr;
        detail::check(kui_canvas_offscreen_create(width, height, &raw), "OffscreenCanvas");
        return raw;
    }
    // Its destructor releases the handle, which destroys the offscreen canvas.
    std::unique_ptr<CanvasRenderingContext2D> context_;
};

inline RefPtr<CanvasImageBitmap> CanvasImageBitmap::fromOffscreen(OffscreenCanvas& canvas) {
    KuiCanvasImage* raw = nullptr;
    detail::check(kui_canvas_offscreen_to_image(canvas.cHandle(), &raw), "CanvasImageBitmap::fromOffscreen");
    return wrap(raw);
}

// ---------------------------------------------------------------------------------------------
// <canvas> elements (the Wrapper's HTMLCanvasElement is Element, like HTMLInputElement).
using HTMLCanvasElement = Element;

// The element's 2D context, created on first use and the same every time after; null when the canvas
// cannot have one (it is locked to WebGL, or the document has no window / renderer yet). Throws
// kui::Error (INVALID_ARG) when the element is not a <canvas>. Owned by the element.
inline CanvasRenderingContext2D* Element::context2D() {
    if (!canvas2dContext_) {
        KuiCanvas2D* raw = nullptr;
        const KuiStatus status = kui_canvas2d_get(raw_, &raw);
        if (status == KUI_ERR_NOT_SUPPORTED) return nullptr;
        detail::check(status, "Element::context2D");
        canvas2dContext_ = std::shared_ptr<CanvasRenderingContext2D>(new CanvasRenderingContext2D(raw));
    }
    return canvas2dContext_.get();
}
inline u32 Element::canvasWidth() const {
    u32 w = 0, h = 0;
    detail::check(kui_canvas_get_backing_size(raw_, &w, &h), "Element::canvasWidth");
    return w;
}
inline u32 Element::canvasHeight() const {
    u32 w = 0, h = 0;
    detail::check(kui_canvas_get_backing_size(raw_, &w, &h), "Element::canvasHeight");
    return h;
}
// Resizing clears the bitmap and resets the context state (a same-size call changes nothing).
inline void Element::setCanvasSize(u32 w, u32 h) { detail::check(kui_canvas_set_backing_size(raw_, w, h), "Element::setCanvasSize"); }

}  // namespace kui
KUI_CPP_HIDDEN_END
