// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "ui/OptionModel.h"

#include "ui/SettingsWidgets.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>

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
    }
    return v;
}

float Option::value() const {
    return clamp(get ? get() : fallback);
}

bool Option::assign(float v) const {
    if (!isEnabled() || !set)
        return false;
    const float next = clamp(v);
    if (next == value() || (kind == Kind::Choice && next < 0.0f))
        return false;
    set(next);
    return true;
}

Option& OptionList::add(Option option) {
    Entry& e = m_entries.emplace_back();
    e.type = Entry::Type::Option;
    e.option = std::move(option);
    return e.option;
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

void OptionList::section(std::string title) {
    Entry& e = m_entries.emplace_back();
    e.type = Entry::Type::Section;
    e.title = std::move(title);
}

void OptionList::custom(std::function<bool(Rows&)> draw) {
    Entry& e = m_entries.emplace_back();
    e.type = Entry::Type::Custom;
    e.custom = std::move(draw);
}

const Option* OptionList::find(std::string_view id) const {
    for (const Entry& e : m_entries)
        if (e.type == Entry::Type::Option && e.option.id == id)
            return &e.option;
    return nullptr;
}

std::vector<const Option*> OptionList::options() const {
    std::vector<const Option*> out;
    for (const Entry& e : m_entries)
        if (e.type == Entry::Type::Option)
            out.push_back(&e.option);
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

bool OptionList::draw(Rows& rows) const {
    bool changed = false;
    for (const Entry& e : m_entries) {
        switch (e.type) {
        case Entry::Type::Section:
            rows.section(e.title.c_str());
            break;
        case Entry::Type::Custom:
            changed |= e.custom(rows);
            break;
        case Entry::Type::Option: {
            const Option& o = e.option;
            const bool enabled = o.isEnabled();
            switch (o.kind) {
            case Option::Kind::Choice:
            case Option::Kind::Toggle: {
                int v = o.index();
                const bool picked =
                    o.dropDown ? rows.combo(o.label.c_str(), ("##" + o.id).c_str(), v, o.choices, o.help,
                                            nullptr, enabled)
                               : rows.buttons(o.label.c_str(), o.id.c_str(), v, o.choices, o.help, enabled);
                if (picked)
                    changed |= o.assign(static_cast<float>(v));
                break;
            }
            case Option::Kind::Slider: {
                float v = o.value();
                if (rows.slider(o.label.c_str(), ("##" + o.id).c_str(), v, o.min, o.max, o.format.c_str(),
                                o.help, enabled, ImGuiSliderFlags_AlwaysClamp))
                    changed |= o.assign(v);
                break;
            }
            }
            break;
        }
        }
    }
    return changed;
}

} // namespace ma::ui
