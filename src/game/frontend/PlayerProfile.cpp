#include "game/frontend/PlayerProfile.h"

#include "core/Crc32.h"

#include <algorithm>
#include <cstring>

namespace ma::game {

namespace {

PlayerProfile g_slot1;          // 0x00386260
PlayerProfile g_slot2;          // 0x003849f0
ProfileName g_name1;            // 0x00384078
ProfileName g_name2;            // 0x00383ff8
settings::Game g_newDefaults{}; // OpenMA

} // namespace

// MA 0x00088db0 MACampaignManager::ResetProfile (the body every caller inlines)
void PlayerProfile::setDefaults() {
    clear();
    setSection(kStartSection);
    const settings::Game& d = profiles::newProfileDefaults();
    // The original stores 1 in each; OpenMA's defaults give the same.
    setVibration(d.vibration);                                      // +0x11d
    setInvertY(d.invertY);                                          // +0x11c
    setFootVibration(d.vibration);                                  // +0x128
    setDifficulty(static_cast<std::uint32_t>(d.difficulty));        // +0x134
    setThumbstickLayout(static_cast<std::uint32_t>(d.thumbsticks)); // OpenMA: 0 unless changed
    setButtonLayout(static_cast<std::uint32_t>(d.buttons));         // OpenMA: 0 unless changed
}

std::uint8_t PlayerProfile::u8(std::size_t offset) const {
    return offset < kSize ? static_cast<std::uint8_t>(m_bytes[offset]) : 0;
}

void PlayerProfile::setU8(std::size_t offset, std::uint8_t value) {
    if (offset < kSize)
        m_bytes[offset] = static_cast<std::byte>(value);
}

std::uint32_t PlayerProfile::u32(std::size_t offset) const {
    if (offset + 4 > kSize)
        return 0;
    std::uint32_t v = 0;
    for (std::size_t i = 0; i < 4; ++i)
        v |= static_cast<std::uint32_t>(m_bytes[offset + i]) << (8 * i);
    return v;
}

void PlayerProfile::setU32(std::size_t offset, std::uint32_t value) {
    if (offset + 4 > kSize)
        return;
    for (std::size_t i = 0; i < 4; ++i)
        m_bytes[offset + i] = static_cast<std::byte>((value >> (8 * i)) & 0xffu);
}

std::string PlayerProfile::text(std::size_t offset, std::size_t size) const {
    std::string out;
    for (std::size_t i = 0; i < size && offset + i < kSize; ++i) {
        const char c = static_cast<char>(m_bytes[offset + i]);
        if (c == '\0')
            break;
        out.push_back(c);
    }
    return out;
}

void PlayerProfile::setText(std::size_t offset, std::string_view value, std::size_t size) {
    if (offset >= kSize || size == 0)
        return;
    const std::size_t room = std::min(size, kSize - offset);
    const std::size_t n = std::min(value.size(), room - 1);
    for (std::size_t i = 0; i < n; ++i)
        m_bytes[offset + i] = static_cast<std::byte>(value[i]);
    m_bytes[offset + n] = std::byte{0};
}

std::size_t PlayerProfile::recordOffset(std::int32_t index) const {
    return kRecordsOffset + static_cast<std::size_t>(index) * kRecordSize;
}

std::string PlayerProfile::recordSection(std::int32_t index) const {
    if (index < 0)
        return {};
    return text(recordOffset(index));
}

std::string PlayerProfile::recordFile(std::int32_t index) const {
    if (index < 0)
        return {};
    return text(recordOffset(index) + 0x40);
}

std::uint32_t PlayerProfile::recordMissionsEnded(std::int32_t index) const {
    if (index < 0)
        return 0;
    return u32(recordOffset(index) + 0x90);
}

void PlayerProfile::setRecord(std::int32_t index, std::string_view section, std::string_view file,
                              std::uint32_t ended) {
    if (index < 0)
        return;
    const std::size_t at = recordOffset(index);
    setText(at, section);
    setText(at + 0x40, file);
    setU32(at + 0x90, ended);
}

void ProfileName::assign(std::u16string_view text) {
    const std::size_t end = text.find(u'\0');
    if (end != std::u16string_view::npos)
        text = text.substr(0, end);
    const std::size_t n = std::min(text.size(), kLength - 1);
    std::copy_n(text.begin(), n, m_chars.begin());
    m_chars[n] = u'\0';
}

std::u16string_view ProfileName::view() const {
    std::size_t n = 0;
    while (n < kLength && m_chars[n] != u'\0')
        ++n;
    return {m_chars.data(), n};
}

std::array<std::byte, ProfileName::kLength * 2> ProfileName::toBytes() const {
    std::array<std::byte, kLength * 2> out{};
    for (std::size_t i = 0; i < kLength; ++i) {
        out[2 * i] = static_cast<std::byte>(m_chars[i] & 0xffu);
        out[2 * i + 1] = static_cast<std::byte>((m_chars[i] >> 8) & 0xffu);
    }
    return out;
}

void ProfileName::readBytes(std::span<const std::byte> bytes) {
    const std::size_t n = std::min(bytes.size(), kLength * 2);
    for (std::size_t i = 0; i < n; ++i) {
        char16_t& c = m_chars[i / 2];
        const auto b = static_cast<char16_t>(bytes[i]);
        c = (i % 2 == 0) ? static_cast<char16_t>((c & 0xff00u) | b)
                         : static_cast<char16_t>((c & 0x00ffu) | static_cast<char16_t>(b << 8));
    }
}

namespace profiles {

PlayerProfile& slot(int index) {
    return index == 0 ? g_slot1 : g_slot2;
}

ProfileName& name(int index) {
    return index == 0 ? g_name1 : g_name2;
}

const settings::Game& newProfileDefaults() {
    return g_newDefaults;
}

void setNewProfileDefaults(const settings::Game& game) {
    g_newDefaults = game;
}

void reset() {
    g_slot1.clear();
    g_slot2.clear();
    g_name1 = ProfileName();
    g_name2 = ProfileName();
}

} // namespace profiles

namespace masave {

namespace {

std::uint32_t readU32(std::span<const std::byte> in, std::size_t at) {
    std::uint32_t v = 0;
    for (std::size_t i = 0; i < 4; ++i)
        v |= static_cast<std::uint32_t>(in[at + i]) << (8 * i);
    return v;
}

} // namespace

std::array<std::byte, 20> signature(std::span<const std::byte> block) {
    std::array<std::byte, 20> sig{};
    const std::uint32_t crc = crc32::update(block);
    for (std::size_t i = 0; i < 4; ++i)
        sig[i] = static_cast<std::byte>((crc >> (8 * i)) & 0xffu);
    return sig;
}

std::vector<std::byte> encode(const PlayerProfile& profile) {
    std::vector<std::byte> file(kFileSize);
    const std::uint32_t size = static_cast<std::uint32_t>(kFileSize);
    for (std::size_t i = 0; i < 4; ++i)
        file[i] = static_cast<std::byte>((size >> (8 * i)) & 0xffu);
    const auto sig = signature(profile.bytes());
    std::copy(sig.begin(), sig.end(), file.begin() + 4);
    std::copy(profile.bytes().begin(), profile.bytes().end(), file.begin() + kHeaderSize);
    return file;
}

std::optional<PlayerProfile> decode(std::span<const std::byte> file) {
    if (file.size() < kHeaderSize)
        return std::nullopt;
    if (readU32(file, 0) != file.size()) // GetFileSize
        return std::nullopt;
    if (file.size() < kFileSize)
        return std::nullopt;
    const std::span<const std::byte> block = file.subspan(kHeaderSize, PlayerProfile::kSize);
    const auto sig = signature(block);
    if (std::memcmp(sig.data(), file.data() + 4, sig.size()) != 0)
        return std::nullopt;
    PlayerProfile out;
    std::copy(block.begin(), block.end(), out.bytes().begin());
    return out;
}

} // namespace masave

} // namespace ma::game
