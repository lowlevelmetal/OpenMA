#pragma once

// The launch-data store (MA 0x00021f60-0x00022660, LaunchStore::*;
// local/re/maps/boot.md sections 4.6 and 5): named byte blobs that survive
// the original's reboot between the front end and a game session. The game
// serialises the store into the XBE's LAUNCH_DATA before XLaunchNewImage and
// reads it back at the next boot. OpenMA's soft relaunch keeps the same
// store, and the same serialised form, in memory.
//
// Keys are the case-insensitive CRC-32 of the name (crc32::hashName(name,
// true); an empty name is key 0). Entries keep their insertion order; setting
// an existing key replaces its bytes in place. Known keys: "cmd" (the command
// line), "menu_queued", "menu_start", "CampaignPortNumber", "net_xonline",
// "mretry", "net_sessionid" and the menus' and profiles' own.
//
// Serialised form: u32 magic 0x33f61720, u32 count, then per entry u32 key,
// u32 size and the bytes, little-endian, without padding.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma {

class LaunchData {
public:
    static constexpr std::uint32_t kMagic = 0x33f61720u;
    // The XDK's LAUNCH_DATA block the original serialises into (inferred
    // from the 0xc00-byte copy in LaunchStore::LoadFromLaunchData).
    static constexpr std::size_t kLaunchDataSize = 3072;

    struct Entry {
        std::uint32_t key = 0;
        std::vector<std::byte> data;
    };

    // MA 0x00022420 LaunchStore::Set, 0x00022360 LaunchStore::SetByHash: a
    // copy of `data` under the key, replacing an existing entry's bytes.
    void set(std::string_view name, std::span<const std::byte> data);
    void setByHash(std::uint32_t key, std::span<const std::byte> data);
    // OpenMA: a string stored as the original stores command lines, with its
    // terminating NUL.
    void setString(std::string_view name, std::string_view value);

    // MA 0x00022020 LaunchStore::GetData: the entry's bytes, or nullptr.
    const std::vector<std::byte>* get(std::string_view name) const;
    const std::vector<std::byte>* getByHash(std::uint32_t key) const;
    // MA 0x00022060 LaunchStore::Has.
    bool has(std::string_view name) const;
    // MA 0x000220a0 LaunchStore::GetCmdString: the "cmd" entry as a string
    // (up to its first NUL), "" when there is none.
    std::string_view cmdString() const;

    // MA 0x00022140 LaunchStore::Remove, 0x000220f0 LaunchStore::RemoveByHash:
    // drops the first entry with the key (the order of the others is kept).
    void remove(std::string_view name);
    void removeByHash(std::uint32_t key);
    // MA 0x00022160 LaunchStore::Clear.
    void clear() { m_entries.clear(); }

    // MA 0x00021f60 LaunchStore::Serialize: the blob, or nothing when the
    // entries hold no bytes at all (the original then reports failure, even
    // with empty entries present).
    std::optional<std::vector<std::byte>> serialize() const;

    // MA 0x00022450 LaunchStore::Deserialize: adds the blob's entries (the
    // store is not cleared first). A blob that does not start with the magic
    // is a command line: its text up to the first NUL becomes "cmd", NUL
    // included. OpenMA checks the blob's bounds: a truncated or inconsistent
    // blob adds nothing and fails (the original trusts its own LAUNCH_DATA).
    bool deserialize(std::span<const std::byte> blob, std::string* error = nullptr);

    const std::vector<Entry>& entries() const { return m_entries; }

private:
    std::vector<Entry> m_entries;
};

} // namespace ma
