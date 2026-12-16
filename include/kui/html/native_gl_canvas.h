#pragma once
// Native GL canvas for the C++ Wrapper (C ABI section 21, 3.62.0), with the native SDK's type and member
// names (<kui/html/native_gl_canvas.h>): Element::createNativeGL(options) gives the canvas's NativeGLCanvas,
// the host draws into it with its own OpenGL calls inside the draw callback (setDrawCallback with
// requestFrame / setContinuous) or between beginFrame and endFrame, and KUI composites the result into the
// page. Windows and Linux (X11) with a real GPU renderer; everywhere else (macOS, the CPU renderer, a
// software OpenGL unless KUI_GL_CANVAS_ALLOW_SOFTWARE_GL=1, which is for tests / diagnostics only)
// createNativeGL returns null and NativeGLCanvas::isSupported is false. Included by full_profile.h.
//
// The rules about when GL may be called, the state KUI hands over and takes back, size / auto_size and
// losing the context are those of C ABI section 21 in kui_c.h (and docs/design_C_ABI_Canvas2D与原生GL画布.md).
//
// Differences from the native SDK, all because only the C ABI is visible here:
//   - isSupported takes the Window (the C ABI asks the window); the native one also takes a Document*.
//   - No framePending(); readPixels() reads through the C ABI (BGRA premultiplied, then converted to the native layout); hasContext() asks the context (false once it is lost); contextGeneration() is
//     what the last frame, beginFrame or Restored event reported.
//   - A call the C ABI rejects as a bad argument throws kui::Error; a context that is lost or cannot be
//     had (macOS, CPU renderer, software OpenGL, canvas already 2D) is a null return / false, never an exception.
//   - An exception thrown by your draw or event callback is swallowed at the C boundary.
//   - Element::nativeGL() returns the context created by this Element object's createNativeGL(); the
//     context is owned by the element, like context2D().

#include <kui/kui.h>

#include <functional>
#include <memory>
#include <utility>
#include <vector>

KUI_CPP_HIDDEN_BEGIN
namespace kui {

struct NativeGLCanvasOptions {
    bool depthStencil = false;  // 24-bit depth + 8-bit stencil attachment (extra memory)
    bool autoSize = false;      // bitmap = content box x device pixel ratio, kept up to date
    u32 msaaSamples = 0;        // 0 = single sampled; clamped to what the driver supports
};

struct NativeGLFrame {
    u32 framebuffer = 0;           // already bound; with multisampling the multisampled one
    u32 colorTexture = 0;          // the single-sampled color texture behind it
    u32 width = 0;                 // bitmap size in device pixels
    u32 height = 0;
    f32 devicePixelRatio = 1.0f;
    f64 timeMs = 0.0;              // milliseconds since the document's time origin
    bool originBottomLeft = true;  // always true
    u32 contextGeneration = 0;     // +1 every time the context was lost and rebuilt
};

enum class NativeGLEvent : u8 { Lost = 0, Restored = 1, Resized = 2 };

struct NativeGLInfo {
    String glVersion;
    String glRenderer;
    String glVendor;
    u32 maxTextureSize = 0;
    u32 maxSamples = 0;  // 0 = the driver has no multisampling
    u32 samples = 0;     // what this canvas really uses
};

class NativeGLCanvas {
public:
    using DrawCallback = std::function<void(NativeGLCanvas&, const NativeGLFrame&)>;
    using EventCallback = std::function<void(NativeGLCanvas&, NativeGLEvent, u32 width, u32 height)>;

    ~NativeGLCanvas() {
        // KUI may keep calling back until the element dies: make sure nothing points at this object then.
        if (raw_) {
            kui_glcanvas_set_draw_callback(raw_, nullptr, nullptr, nullptr);
            kui_glcanvas_set_event_callback(raw_, nullptr, nullptr, nullptr);
            kui_glcanvas_release(raw_);
        }
    }
    NativeGLCanvas(const NativeGLCanvas&) = delete;
    NativeGLCanvas& operator=(const NativeGLCanvas&) = delete;

    // True when canvases of this window can have a native GL context (Windows or Linux / X11, real GPU
    // renderer; a software OpenGL only with KUI_GL_CANVAS_ALLOW_SOFTWARE_GL=1).
    static bool isSupported(const Window* window) {
        if (!window) return false;
        int supported = 0;
        detail::check(kui_glcanvas_is_supported(window->cHandle(), &supported), "NativeGLCanvas::isSupported");
        return supported != 0;
    }

    HTMLCanvasElement* canvasElement() const { return canvas_; }
    const NativeGLCanvasOptions& options() const { return options_; }

    // ---- bitmap ----
    // False once the window / renderer is gone (Lost) until a new one arrives (Restored).
    bool hasContext() const {
        KuiGLCanvasInfo info{};
        info.struct_size = sizeof info;
        return kui_glcanvas_get_info(raw_, &info) == KUI_OK;
    }
    u32 width() const { return size().first; }
    u32 height() const { return size().second; }
    u32 contextGeneration() const { return generation_; }
    // Same as Element::setCanvasSize; ignored for an autoSize canvas. Changing the size discards the
    // content and fires Resized.
    void resize(u32 width, u32 height) {
        detail::check(kui_canvas_set_backing_size(element_, width, height), "NativeGLCanvas::resize");
    }

    // ---- callbacks ----
    // Both callbacks (and whatever they capture) are kept until you replace or clear them, or until every
    // wrapper of the document is gone -- not until the Window goes: ~Window releases the window first, and
    // that calls the event callback with Lost. A callback that captures locals by reference must be cleared
    // (pass an empty function) before those locals go out of scope.
    //
    // Called once per requested frame with the GL context current and the canvas framebuffer bound.
    // Pass an empty function to clear.
    void setDrawCallback(DrawCallback callback) {
        draw_ = std::move(callback);
        detail::check(kui_glcanvas_set_draw_callback(raw_, draw_ ? &NativeGLCanvas::drawTrampoline : nullptr, this, nullptr),
                      "NativeGLCanvas::setDrawCallback");
    }
    // Lost / Restored / Resized. Lost also arrives from inside ~Window, which releases the window while its
    // GL context still exists. Pass an empty function to clear.
    void setEventCallback(EventCallback callback) {
        event_ = std::move(callback);
        detail::check(kui_glcanvas_set_event_callback(raw_, event_ ? &NativeGLCanvas::eventTrampoline : nullptr, this, nullptr),
                      "NativeGLCanvas::setEventCallback");
    }
    // One draw callback in the next frame (and wakes an idle window).
    void requestFrame() { detail::check(kui_glcanvas_request_frame(raw_), "NativeGLCanvas::requestFrame"); }
    // A draw callback every frame until switched off (the window never goes idle meanwhile).
    void setContinuous(bool continuous) {
        detail::check(kui_glcanvas_set_continuous(raw_, continuous ? 1 : 0), "NativeGLCanvas::setContinuous");
        continuous_ = continuous;
    }
    bool continuous() const { return continuous_; }

    // ---- draw right now, outside the draw callback ----
    // False when it cannot start: nested, inside the draw callback or while KUI paints, or the context is lost.
    bool beginFrame(NativeGLFrame* out = nullptr) {
        KuiGLCanvasFrame frame{};
        frame.struct_size = sizeof frame;
        const KuiStatus status = kui_glcanvas_begin(raw_, &frame);
        if (status == KUI_ERR_NOT_SUPPORTED) return false;
        detail::check(status, "NativeGLCanvas::beginFrame");
        generation_ = frame.context_generation;
        inExplicit_ = true;
        if (out) *out = convert(frame);
        return true;
    }
    // False when there was no beginFrame to end.
    bool endFrame() {
        const KuiStatus status = kui_glcanvas_end(raw_);
        if (status == KUI_ERR_NOT_FOUND) return false;
        detail::check(status, "NativeGLCanvas::endFrame");
        inExplicit_ = false;
        return true;
    }
    bool inFrame() const { return inCallback_ || inExplicit_; }

    // ---- read the bitmap back ----
    // Synchronous readback of what has been drawn (a GPU read: for screenshots and tests, not every frame): RGBA8,
    // premultiplied alpha, rows bottom to top (GL's own order), out must hold width() * height() * 4 bytes.
    // Same layout as the native SDK's readPixels. False while the context is lost or the bitmap is empty.
    bool readPixels(u8* out) const {
        const u32 w = width(), h = height();
        if (!out || w == 0 || h == 0) return false;
        std::vector<u8> bgra(static_cast<std::size_t>(w) * h * 4);
        u32 outW = 0, outH = 0;
        const KuiStatus status = kui_canvas_read_pixels(element_, KUI_CANVAS_PIXEL_BGRA8_PREMUL, bgra.data(), bgra.size(),
                                                        static_cast<std::size_t>(w) * 4, &outW, &outH);
        if (status == KUI_ERR_NOT_SUPPORTED) return false;
        detail::check(status, "NativeGLCanvas::readPixels");
        for (u32 y = 0; y < h; ++y) {
            const u8* src = bgra.data() + static_cast<std::size_t>(h - 1 - y) * w * 4;  // the C ABI is top row first
            u8* dst = out + static_cast<std::size_t>(y) * w * 4;
            for (u32 x = 0; x < w; ++x, src += 4, dst += 4) {
                dst[0] = src[2];
                dst[1] = src[1];
                dst[2] = src[0];
                dst[3] = src[3];
            }
        }
        return true;
    }

    // ---- GL function loading and info ----
    // The address of a GL function (core or extension), null when the lookup finds nothing or while the
    // context is lost. Works anywhere on the main thread. On Linux (GLX) a non-null address does not prove
    // the driver has the function (glXGetProcAddress may return a stub for any name): check the GL version
    // or extensions before using an optional one. On Windows a name the driver does not have gives null.
    void* getProcAddress(const char* name) {
        void* address = nullptr;
        const KuiStatus status = kui_glcanvas_get_proc_address(raw_, name, &address);
        if (status == KUI_ERR_NOT_FOUND || status == KUI_ERR_NOT_SUPPORTED) return nullptr;
        detail::check(status, "NativeGLCanvas::getProcAddress");
        return address;
    }
    // False while the context is lost.
    bool info(NativeGLInfo* out) const {
        KuiGLCanvasInfo info{};
        info.struct_size = sizeof info;
        const KuiStatus status = kui_glcanvas_get_info(raw_, &info);
        if (status == KUI_ERR_NOT_SUPPORTED) return false;
        detail::check(status, "NativeGLCanvas::info");
        if (out) {
            out->glVersion = info.gl_version;
            out->glRenderer = info.gl_renderer;
            out->glVendor = info.gl_vendor;
            out->maxTextureSize = info.max_texture_size;
            out->maxSamples = info.max_samples;
            out->samples = info.samples;
        }
        return true;
    }

private:
    friend class Element;
    NativeGLCanvas(KuiGLCanvas* raw, HTMLCanvasElement* canvas, KuiElement* element,
                   const NativeGLCanvasOptions& options)
        : raw_(raw), canvas_(canvas), element_(element), options_(options) {}

    // The document's wrappers are gone (Element::releaseDocumentCallbacks): KUI stops calling back, then the
    // callbacks (and whatever they captured, such as the canvas element) are freed.
    void releaseCallbacks() noexcept {
        if (raw_) {
            kui_glcanvas_set_draw_callback(raw_, nullptr, nullptr, nullptr);
            kui_glcanvas_set_event_callback(raw_, nullptr, nullptr, nullptr);
        }
        DrawCallback draw = std::move(draw_);
        EventCallback event = std::move(event_);
        draw_ = nullptr;
        event_ = nullptr;
    }

    std::pair<u32, u32> size() const {
        u32 w = 0, h = 0;
        detail::check(kui_canvas_get_backing_size(element_, &w, &h), "NativeGLCanvas::width");
        return {w, h};
    }

    static NativeGLFrame convert(const KuiGLCanvasFrame& in) {
        NativeGLFrame out;
        out.framebuffer = in.framebuffer;
        out.colorTexture = in.color_texture;
        out.width = in.width;
        out.height = in.height;
        out.devicePixelRatio = in.device_pixel_ratio;
        out.timeMs = in.time_ms;
        out.originBottomLeft = in.origin_bottom_left != 0;
        out.contextGeneration = in.context_generation;
        return out;
    }

    static void drawTrampoline(KuiGLCanvas*, const KuiGLCanvasFrame* frame, void* userData) {
        auto* self = static_cast<NativeGLCanvas*>(userData);
        self->generation_ = frame->context_generation;
        DrawCallback callback = self->draw_;  // a copy: the callback may replace itself
        if (!callback) return;
        const bool wasInCallback = self->inCallback_;
        self->inCallback_ = true;
        try {
            callback(*self, convert(*frame));
        } catch (...) {
            // Exceptions must never unwind through the C callback boundary.
        }
        self->inCallback_ = wasInCallback;
    }

    static void eventTrampoline(KuiGLCanvas*, KuiGLCanvasEvent event, uint32_t width, uint32_t height,
                                void* userData) {
        auto* self = static_cast<NativeGLCanvas*>(userData);
        if (event == KUI_GLCANVAS_EVENT_RESTORED) ++self->generation_;
        EventCallback callback = self->event_;
        if (!callback) return;
        try {
            callback(*self, static_cast<NativeGLEvent>(event), width, height);
        } catch (...) {
        }
    }

    KuiGLCanvas* raw_ = nullptr;
    HTMLCanvasElement* canvas_ = nullptr;  // borrowed: the element owns this object
    KuiElement* element_ = nullptr;        // borrowed: the context handle holds a reference to the element
    NativeGLCanvasOptions options_;
    DrawCallback draw_;
    EventCallback event_;
    bool continuous_ = false;
    bool inCallback_ = false;
    bool inExplicit_ = false;
    u32 generation_ = 1;
};

// ---------------------------------------------------------------------------------------------
// <canvas> elements (HTMLCanvasElement is Element in the Wrapper; see canvas_rendering_context_2d.h).

// The element's native GL context, created on first use and the same every time after (options of later
// calls are ignored). Null when it cannot be had: not Windows / Linux with a GPU renderer, no window yet, or the
// canvas is already a 2D / WebGL canvas (nothing is locked then). Throws kui::Error (INVALID_ARG) when the
// element is not a <canvas>. Owned by the element.
inline NativeGLCanvas* Element::createNativeGL(const NativeGLCanvasOptions& options) {
    if (!nativeGLContext_) {
        KuiGLCanvasOptions cOptions{};
        cOptions.struct_size = sizeof cOptions;
        cOptions.depth_stencil = options.depthStencil ? 1 : 0;
        cOptions.auto_size = options.autoSize ? 1 : 0;
        cOptions.msaa_samples = options.msaaSamples;
        KuiGLCanvas* raw = nullptr;
        const KuiStatus status = kui_glcanvas_get(raw_, &cOptions, &raw);
        if (status == KUI_ERR_NOT_SUPPORTED) return nullptr;
        detail::check(status, "Element::createNativeGL");
        nativeGLContext_ = std::shared_ptr<NativeGLCanvas>(new NativeGLCanvas(raw, this, raw_, options));
    }
    return nativeGLContext_.get();
}
inline NativeGLCanvas* Element::nativeGL() const { return nativeGLContext_.get(); }

// Declared in kui.h (called by DocumentState::~DocumentState). The registrations go first: KUI must never call a
// closure that is already freed. The closures are moved out before they are freed, so whatever their captures do in
// their destructors finds this element's bookkeeping already consistent.
inline void Element::releaseDocumentCallbacks() noexcept {
    for (const auto& listener : listeners_)
        kui_element_remove_event_listener(raw_, listener.type.data(), listener.type.size(), listener.id);
    std::vector<ListenerRegistration> released = std::move(listeners_);
    listeners_.clear();
    released.clear();
    if (nativeGLContext_) nativeGLContext_->releaseCallbacks();
}

}  // namespace kui
KUI_CPP_HIDDEN_END
