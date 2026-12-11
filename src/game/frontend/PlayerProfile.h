#pragma once

// The player profiles (MACampaignManager.cpp, unit G33; frontend map 7,
// files map 8.1): the 0x186c-byte block the campaign, the controller
// options and the difficulty live in, two slots of it (player 1 at
// 0x00386260, player 2 at 0x003849f0) and the two profile names (64 wide
// characters each: 0x00384078 for player 1, 0x00383ff8 for player 2).
//
// The block is kept as the bytes the original keeps: its save file
// (MASave.sav) is a raw copy of them, so the layout is observable. The
// fields the code reads and writes have accessors; the rest stays as it was
// loaded. Known fields (little endian):
//   +0x014 char[0x40]  the campaign.ini section the campaign is at
//                      ("StartCampaign" in a new profile)
//   +0x054 char[0x40]  that section's file (a level or a movie)
//   +0x094 u8          a mission's end is pending: Open records the mission
//                      as completed and moves on (OnMissionEnd sets it)
//   +0x095 u8          the campaign's END was reached (the extra 'Mechs are
//                      unlocked, World::firstAllowedMech)
//   +0x098 u32         the missions ended (OnMissionEnd counts them)
//   +0x11c u8          invert Y (the Controller Options' first barrel)
//   +0x11d u8          vibration (the second barrel)
//   +0x120 u32         thumbstick layout (0 Normal, 1 Southpaw)
//   +0x124 u32         button layout (0 Normal, 1 Alternate, 2 Wacky)
//   +0x128 u8          foot vibration (written with +0x11d)
//   +0x134 u32         difficulty (0 Green .. 3 Elite)
//   +0x138 u32         the last 'Mech's template (the player's +0x194)
//   +0x13c u32         the vehicle's hit points at the end of a won mission
//                      (OnMissionEnd's end reason 2)
//   +0x170 u32         the completed missions recorded
//   +0x178 0xc4 each   the records: +0x00 char[0x40] section, +0x40
//                      char[0x40] file, +0x90 u32 the missions ended then

#include "core/GameSettings.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::game {

class PlayerProfile {
public:
    static constexpr std::size_t kSize = 0x186c;
    static constexpr std::size_t kTextSize = 0x40; // the section and file names
    static constexpr std::size_t kSectionOffset = 0x14;
    static constexpr std::size_t kFileOffset = 0x54;
    static constexpr std::size_t kRecordsOffset = 0x178;
    static constexpr std::size_t kRecordSize = 0xc4;
    // The records that fit in the block whole (the original writes the next
    // one without a check; see appendRecord).
    static constexpr std::int32_t kMaxRecords =
        static_cast<std::int32_t>((kSize - kRecordsOffset) / kRecordSize);
    // A new profile's campaign section.
    static constexpr std::string_view kStartSection = "StartCampaign";

    // The bytes zeroed (the original's REP STOSD of 0x61b dwords).
    void clear() { m_bytes.fill(std::byte{0}); }
    // MA 0x00088db0 MACampaignManager::ResetProfile's body (also inlined in
    // MA 0x00088e10 NewProfile, MA 0x00089ac0 CreateDefaultProfile and the
    // RESET step of MA 0x0008b060 Open): cleared, "StartCampaign" at +0x14,
    // the bytes +0x11d, +0x11c and +0x128 and the dword +0x134 set to 1.
    // OpenMA: the four values come from newProfileDefaults() (the
    // original's unless OpenMA's options changed them).
    void setDefaults();

    std::span<std::byte, kSize> bytes() { return m_bytes; }
    std::span<const std::byte, kSize> bytes() const { return m_bytes; }

    std::uint8_t u8(std::size_t offset) const;
    void setU8(std::size_t offset, std::uint8_t value);
    std::uint32_t u32(std::size_t offset) const;
    void setU32(std::size_t offset, std::uint32_t value);
    // A NUL-terminated text of at most `size` bytes at `offset`.
    std::string text(std::size_t offset, std::size_t size = kTextSize) const;
    // strcpy into the field: the text and its NUL. OpenMA: cut to the
    // field's size (the original's sources are never longer).
    void setText(std::size_t offset, std::string_view value, std::size_t size = kTextSize);

    std::string section() const { return text(kSectionOffset); }
    void setSection(std::string_view s) { setText(kSectionOffset, s); }
    std::string file() const { return text(kFileOffset); }
    void setFile(std::string_view s) { setText(kFileOffset, s); }
    bool missionEndPending() const { return u8(0x94) != 0; }
    void setMissionEndPending(bool on) { setU8(0x94, on ? 1 : 0); }
    bool campaignFinished() const { return u8(0x95) != 0; }
    void setCampaignFinished(bool on) { setU8(0x95, on ? 1 : 0); }
    std::uint32_t missionsEnded() const { return u32(0x98); }
    void setMissionsEnded(std::uint32_t n) { setU32(0x98, n); }
    bool invertY() const { return u8(0x11c) != 0; }
    void setInvertY(bool on) { setU8(0x11c, on ? 1 : 0); }
    bool vibration() const { return u8(0x11d) != 0; }
    void setVibration(bool on) { setU8(0x11d, on ? 1 : 0); }
    std::uint32_t thumbstickLayout() const { return u32(0x120); }
    void setThumbstickLayout(std::uint32_t v) { setU32(0x120, v); }
    std::uint32_t buttonLayout() const { return u32(0x124); }
    void setButtonLayout(std::uint32_t v) { setU32(0x124, v); }
    bool footVibration() const { return u8(0x128) != 0; }
    void setFootVibration(bool on) { setU8(0x128, on ? 1 : 0); }
    std::uint32_t difficulty() const { return u32(0x134); }
    void setDifficulty(std::uint32_t v) { setU32(0x134, v); }
    std::uint32_t lastMech() const { return u32(0x138); }
    void setLastMech(std::uint32_t v) { setU32(0x138, v); }
    std::uint32_t lastHitPoints() const { return u32(0x13c); }
    void setLastHitPoints(std::uint32_t v) { setU32(0x13c, v); }
    std::int32_t recordCount() const { return static_cast<std::int32_t>(u32(0x170)); }
    void setRecordCount(std::int32_t n) { setU32(0x170, static_cast<std::uint32_t>(n)); }

    // The record `index`'s fields (+0x178 + index * 0xc4). OpenMA: a field
    // outside the block reads empty or 0 and takes no write (the original
    // reads and writes past the block into the next globals).
    std::string recordSection(std::int32_t index) const;
    std::string recordFile(std::int32_t index) const;
    std::uint32_t recordMissionsEnded(std::int32_t index) const;
    void setRecord(std::int32_t index, std::string_view section, std::string_view file, std::uint32_t ended);

    bool operator==(const PlayerProfile&) const = default;

private:
    std::size_t recordOffset(std::int32_t index) const;

    std::array<std::byte, kSize> m_bytes{};
};

// A profile's name: 64 wide characters, NUL-terminated.
class ProfileName {
public:
    static constexpr std::size_t kLength = 0x40;

    // wcscpy: the text and its NUL. OpenMA: cut to 63 characters.
    void assign(std::u16string_view text);
    std::u16string_view view() const;
    bool empty() const { return m_chars[0] == u'\0'; }
    std::span<char16_t, kLength> chars() { return m_chars; }
    std::span<const char16_t, kLength> chars() const { return m_chars; }
    // The buffer's bytes, little endian (StreamIO's writes of it).
    std::array<std::byte, kLength * 2> toBytes() const;
    // A read of `count` bytes into the start of the buffer (the rest kept).
    void readBytes(std::span<const std::byte> bytes);

private:
    std::array<char16_t, kLength> m_chars{};
};

namespace profiles {

// The two slots (0x00386260 player 1, 0x003849f0 player 2); any other index
// is player 2's, as the original's `slot != 0` tests choose.
PlayerProfile& slot(int index);
// The names (0x00384078 player 1, 0x00383ff8 player 2).
ProfileName& name(int index);

// OpenMA: the values setDefaults gives a new profile (the Advanced options'
// New profiles, [Game]; the original's by default).
const settings::Game& newProfileDefaults();
void setNewProfileDefaults(const settings::Game& game);

// Both slots and both names cleared (a new process's state; tests and the
// relaunch).
void reset();

} // namespace profiles

// MASave.sav: the size 0x1884 as a dword, a 20-byte signature of the block
// (XCalculateSignatureBegin(0), Update, End: the console's key, which
// OpenMA does not have; OpenMA signs with the engine CRC-32 of the block in
// the first dword and zeros, as GlobalSettings.dat), then the block.
namespace masave {

inline constexpr std::string_view kFileName = "MASave.sav"; // 0x0034aebc -> 0x002f1278
inline constexpr std::size_t kHeaderSize = 0x18;
inline constexpr std::size_t kFileSize = kHeaderSize + PlayerProfile::kSize; // 0x1884

std::array<std::byte, 20> signature(std::span<const std::byte> block);
// MA 0x00089150 MACampaignManager::SaveProfile's file: the header, then the
// block.
std::vector<std::byte> encode(const PlayerProfile& profile);
// MA 0x00088f90 MACampaignManager::LoadProfile's checks: the first dword is
// the file's size, the 0x18 and the 0x186c bytes read whole, the signature
// matches. The block, or nothing.
std::optional<PlayerProfile> decode(std::span<const std::byte> file);

} // namespace masave

} // namespace ma::game
