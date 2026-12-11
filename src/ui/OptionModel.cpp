// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "ui/OptionModel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ma::ui {

float Option::clamp(float v) const {
    if (!std::isfinite(v))
        v = fallback;
    switch (kind) {
    case Kind::Choice:
        if (choices.empty())
            return -1.0f;
        return std::clamp(std::round(v), 0.0f, static_cast<float>(choices.size() - 1));
    case Kind::Toggle:
        return v != 0.0f ? 1.0f : 0.0f;
    case Kind::Slider:
        if (step > 0.0f)
            v = min + std::round((v - min) / step) * step;
        return std::clamp(v, min, max);
    case Kind::Action:
    case Kind::Text:
    case Kind::Section:
    case Kind::Binding:
        return 0.0f;
    }
    return v;
}

float Option::value() const {
    if (!hasValue())
        return 0.0f;
    return clamp(get ? get() : fallback);
}

bool Option::assign(float v) const {
    if (!hasValue() || !isEnabled() || !set)
        return false;
    const float next = clamp(v);
    if (next == value() || (kind == Kind::Choice && next < 0.0f))
        return false;
    set(next);
    return true;
}

std::string Option::valueText() const {
    switch (kind) {
    case Kind::Choice:
    case Kind::Toggle: {
        const int i = index();
        return i >= 0 && i < static_cast<int>(choices.size()) ? choices[static_cast<std::size_t>(i)]
                                                              : std::string();
    }
    case Kind::Slider:
        return formatValue(format, value());
    case Kind::Text:
        return text ? text() : std::string();
    case Kind::Action:
    case Kind::Section:
    case Kind::Binding:
        break;
    }
    return {};
}

int Option::positions() const {
    if (kind != Kind::Slider || !(max > min))
        return 2;
    if (step > 0.0f) {
        const float n = std::round((max - min) / step) + 1.0f;
        if (n <= static_cast<float>(kMaxSliderPositions))
            return std::max(2, static_cast<int>(n));
    }
    return kMaxSliderPositions;
}

int Option::position() const {
    const int n = positions();
    if (kind != Kind::Slider || !(max > min))
        return 0;
    const float t = (value() - min) / (max - min);
    return std::clamp(static_cast<int>(std::lround(t * static_cast<float>(n - 1))), 0, n - 1);
}

float Option::positionValue(int position) const {
    const int n = positions();
    const int p = std::clamp(position, 0, n - 1);
    if (p == n - 1)
        return max; // exactly the end, whatever the rounding of the steps
    return min + (max - min) * static_cast<float>(p) / static_cast<float>(n - 1);
}

Option& OptionList::add(Option option) {
    return m_rows.emplace_back(std::move(option));
}

Option& OptionList::choice(std::string id, std::string label, std::vector<std::string> choices,
                           std::function<int()> get, std::function<void(int)> set, int fallback,
                           std::string help) {
    Option o;
    o.kind = Option::Kind::Choice;
    o.id = std::move(id);
    o.label = std::move(label);
    o.help = std::move(help);
    o.choices = std::move(choices);
    o.get = [get = std::move(get)] { return static_cast<float>(get()); };
    o.set = [set = std::move(set)](float v) { set(static_cast<int>(v)); };
    o.fallback = static_cast<float>(fallback);
    return add(std::move(o));
}

Option& OptionList::toggle(std::string id, std::string label, std::function<bool()> get,
                           std::function<void(bool)> set, bool fallback, std::string help,
                           std::string offText, std::string onText) {
    Option o;
    o.kind = Option::Kind::Toggle;
    o.id = std::move(id);
    o.label = std::move(label);
    o.help = std::move(help);
    o.choices = {std::move(offText), std::move(onText)};
    o.get = [get = std::move(get)] { return get() ? 1.0f : 0.0f; };
    o.set = [set = std::move(set)](float v) { set(v != 0.0f); };
    o.fallback = fallback ? 1.0f : 0.0f;
    return add(std::move(o));
}

Option& OptionList::toggleOf(std::string id, std::string label, bool& field, bool fallback, std::string help,
                             std::string offText, std::string onText) {
    return toggle(
        std::move(id), std::move(label), [&field] { return field; }, [&field](bool v) { field = v; },
        fallback, std::move(help), std::move(offText), std::move(onText));
}

Option& OptionList::slider(std::string id, std::string label, float min, float max, float step,
                           std::string format, std::function<float()> get, std::function<void(float)> set,
                           float fallback, std::string help) {
    Option o;
    o.kind = Option::Kind::Slider;
    o.id = std::move(id);
    o.label = std::move(label);
    o.help = std::move(help);
    o.min = min;
    o.max = max;
    o.step = step;
    o.format = std::move(format);
    o.get = std::move(get);
    o.set = std::move(set);
    o.fallback = fallback;
    return add(std::move(o));
}

Option& OptionList::section(std::string title) {
    Option o;
    o.kind = Option::Kind::Section;
    o.label = std::move(title);
    return add(std::move(o));
}

Option& OptionList::text(std::string id, std::string label, std::function<std::string()> value,
                         std::string help) {
    Option o;
    o.kind = Option::Kind::Text;
    o.id = std::move(id);
    o.label = std::move(label);
    o.help = std::move(help);
    o.text = std::move(value);
    return add(std::move(o));
}

Option& OptionList::action(std::string id, std::string label, std::function<void()> activate,
                           std::string help) {
    Option o;
    o.kind = Option::Kind::Action;
    o.id = std::move(id);
    o.label = std::move(label);
    o.help = std::move(help);
    o.activate = std::move(activate);
    return add(std::move(o));
}

Option& OptionList::binding(input::Control control, std::string label, std::string help) {
    Option o;
    o.kind = Option::Kind::Binding;
    o.id = input::controlKey(control);
    o.label = std::move(label);
    o.help = std::move(help);
    o.control = control;
    return add(std::move(o));
}

const Option* OptionList::find(std::string_view id) const {
    for (const Option& o : m_rows)
        if (o.kind != Option::Kind::Section && o.id == id)
            return &o;
    return nullptr;
}

std::vector<const Option*> OptionList::options() const {
    std::vector<const Option*> out;
    for (const Option& o : m_rows)
        if (o.hasValue())
            out.push_back(&o);
    return out;
}

bool OptionList::allDefault() const {
    return std::ranges::all_of(options(), [](const Option* o) { return o->isDefault(); });
}

bool OptionList::resetAll() const {
    bool changed = false;
    for (const Option* o : options())
        changed |= o->assign(o->fallback);
    return changed;
}

std::string formatValue(std::string_view format, float v) {
    std::string out;
    for (std::size_t i = 0; i < format.size(); ++i) {
        const char c = format[i];
        if (c != '%' || i + 1 >= format.size()) {
            out += c;
            continue;
        }
        if (format[i + 1] == '%') {
            out += '%';
            ++i;
            continue;
        }
        // "%.Nf" or "%f"
        std::size_t j = i + 1;
        int decimals = 6;
        if (format[j] == '.' && j + 1 < format.size() && format[j + 1] >= '0' && format[j + 1] <= '6') {
            decimals = format[j + 1] - '0';
            j += 2;
        }
        if (j < format.size() && format[j] == 'f') {
            char buf[64];
            std::snprintf(buf, sizeof buf, "%.*f", decimals, static_cast<double>(v));
            out += buf;
            i = j;
            continue;
        }
        out += c;
    }
    return out;
}

} // namespace ma::ui
