// 3D 示例共用的宿主小工具：对扩展 kui_ext_3d 方法的薄封装（不含页面、不含场景）。
// 每个示例的 main.cpp 自己搭场景、自己接页面；这里只有「调一个扩展方法并取结果」「读控件」这类与具体示例无关的几行。
#pragma once

#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../common/demo_runtime.h"
#include "../extension/_find_extensions_dir.h"

namespace kui::examples::three_d {

// 一个 <kui-3d-view> 与它所在的文档：所有扩展调用都经这里。
struct View {
    Document* doc = nullptr;
    Element* element = nullptr;

    ExtensionManager* manager() const { return doc ? doc->extensionManager() : nullptr; }

    // 调一个扩展方法；失败（方法不存在、参数个数不对……）得到空结果。maxResults 要不小于方法返回的值个数。
    std::vector<ExtensionValue> call(const std::string& method, std::vector<ExtensionValue> args = {},
                                     std::size_t maxResults = 16) const {
        auto* mgr = manager();
        if (!mgr || !element) return {};
        auto result = mgr->invoke(element, method, std::move(args), maxResults);
        return result ? std::move(result.values) : std::vector<ExtensionValue>{};
    }
    std::int64_t id(const std::string& method, std::vector<ExtensionValue> args = {}) const {
        const auto values = call(method, std::move(args), 1);
        return values.empty() ? 0 : values[0].intValue;
    }
};

inline ExtensionValue num(double value) { return ExtensionValue::number(value); }
inline ExtensionValue integer(std::int64_t value) { return ExtensionValue::integer(value); }
inline ExtensionValue text(std::string value) { return ExtensionValue::string(std::move(value)); }
inline ExtensionValue flag(bool value) { return ExtensionValue::boolean(value); }

// 第 index 个结果当数 / 整数 / 字符串读（缺失给 0 / 空串）。
inline double numberAt(const std::vector<ExtensionValue>& values, std::size_t index) {
    if (index >= values.size()) return 0.0;
    const auto& v = values[index];
    // 整数结果只填 intValue、浮点结果只填 floatValue（原生与 Wrapper 的类型枚举不同，所以不看 type）。
    return v.floatValue != 0.0 ? v.floatValue : static_cast<double>(v.intValue);
}
inline std::int64_t intAt(const std::vector<ExtensionValue>& values, std::size_t index) {
    return index < values.size() ? values[index].intValue : 0;
}
inline std::string stringAt(const std::vector<ExtensionValue>& values, std::size_t index) {
    return index < values.size() ? values[index].stringValue : std::string();
}

// printf 到 std::string。
template <typename... Args>
inline std::string format(const char* pattern, Args... args) {
    char buffer[256];
    std::snprintf(buffer, sizeof buffer, pattern, args...);
    return buffer;
}

inline void setText(Document& doc, const char* id, const std::string& value) {
    if (auto* element = doc.getElementById(id)) element->setTextContent(value);
}

// 绕 +Y / 任意单位轴转 angle 弧度的四元数（x y z w）。
inline void axisAngle(double ax, double ay, double az, double angle, double out[4]) {
    const double len = std::sqrt(ax * ax + ay * ay + az * az);
    const double s = len > 0 ? std::sin(angle * 0.5) / len : 0.0;
    out[0] = ax * s;
    out[1] = ay * s;
    out[2] = az * s;
    out[3] = len > 0 ? std::cos(angle * 0.5) : 1.0;
}

// setEntityTransform(id, 位置, 四元数, 缩放)。
inline void setTransform(const View& view, std::int64_t entity, double x, double y, double z, const double q[4],
                         double sx, double sy, double sz) {
    view.call("setEntityTransform", {integer(entity), num(x), num(y), num(z), num(q[0]), num(q[1]), num(q[2]), num(q[3]),
                                     num(sx), num(sy), num(sz)});
}

}  // namespace kui::examples::three_d
