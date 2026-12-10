#include "game/frontend/WideText.h"

namespace ma::game::wide {

std::u16string format(std::u16string_view fmt, std::span<const Arg> args, std::size_t capacity) {
    std::u16string out;
    std::size_t next = 0;
    for (std::size_t i = 0; i < fmt.size(); ++i) {
        const char16_t c = fmt[i];
        if (c != u'%' || i + 1 >= fmt.size()) {
            out.push_back(c);
            continue;
        }
        std::size_t j = i + 1;
        if (fmt[j] == u'%') {
            out.push_back(u'%');
            i = j;
            continue;
        }
        bool zero = false;
        if (fmt[j] == u'0') {
            zero = true;
            ++j;
        }
        std::size_t width = 0;
        while (j < fmt.size() && fmt[j] >= u'0' && fmt[j] <= u'9')
            width = width * 10 + static_cast<std::size_t>(fmt[j++] - u'0');
        if (j < fmt.size() && (fmt[j] == u'l' || fmt[j] == u'h'))
            ++j;
        if (j >= fmt.size()) {
            out.append(fmt.substr(i));
            break;
        }
        const char16_t conv = fmt[j];
        std::u16string piece;
        if ((conv == u's' || conv == u'S') && next < args.size() &&
            std::holds_alternative<std::u16string_view>(args[next])) {
            piece = std::get<std::u16string_view>(args[next++]);
        } else if ((conv == u'd' || conv == u'i') && next < args.size() &&
                   std::holds_alternative<std::int32_t>(args[next])) {
            const std::int64_t v = std::get<std::int32_t>(args[next++]);
            const std::u16string digits = widen(std::to_string(v < 0 ? -v : v));
            if (v < 0)
                piece.push_back(u'-');
            const std::size_t used = digits.size() + piece.size();
            if (width > used)
                piece.insert(zero ? piece.size() : 0, width - used, zero ? u'0' : u' ');
            piece += digits;
            i = j;
            out += piece;
            continue;
        } else {
            out.append(fmt.substr(i, j - i + 1));
            i = j;
            continue;
        }
        if (width > piece.size())
            piece.insert(0, width - piece.size(), u' ');
        out += piece;
        i = j;
    }
    if (capacity > 0 && out.size() > capacity - 1)
        out.resize(capacity - 1);
    return out;
}

std::int32_t toInt(std::u16string_view text) {
    std::size_t i = 0;
    while (i < text.size() && (text[i] == u' ' || (text[i] >= u'\t' && text[i] <= u'\r')))
        ++i;
    bool negative = false;
    if (i < text.size() && (text[i] == u'-' || text[i] == u'+'))
        negative = text[i++] == u'-';
    std::uint32_t value = 0;
    while (i < text.size() && text[i] >= u'0' && text[i] <= u'9')
        value = value * 10u + static_cast<std::uint32_t>(text[i++] - u'0');
    return static_cast<std::int32_t>(negative ? 0u - value : value);
}

std::u16string widen(std::string_view text) {
    return {text.begin(), text.end()};
}

} // namespace ma::game::wide
