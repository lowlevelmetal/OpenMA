#pragma once

// Synthetic sound data for unit E02's tests: .d1Bank files (docs/formats/
// d1bank.md), loose RIFF/WAVE files as the game's WaveFile reads them, and a
// file manager over a synthetic disc that holds them.

#include "TestData.h"
#include "audio/WaveFormat.h"
#include "core/Crc32.h"
#include "core/File.h"
#include "vfs/FileManager.h"
#include "vfs/XdvdfsImage.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace ma::test::sound {

inline void putU32(std::vector<std::byte>& out, std::size_t at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out[at + static_cast<std::size_t>(i)] = static_cast<std::byte>((v >> (8 * i)) & 0xff);
}

inline void appendU32(std::vector<std::byte>& out, std::uint32_t v) {
    const std::size_t at = out.size();
    out.resize(at + 4);
    putU32(out, at, v);
}

inline void appendBytes(std::vector<std::byte>& out, const std::vector<std::byte>& data) {
    out.insert(out.end(), data.begin(), data.end());
}

struct BankEntry {
    std::string path; // the wave path whose CRC names the entry
    bool streamed = false;
    audio::WaveFormat format;
    std::vector<std::byte> data;
    std::uint32_t loopStart = 0;
    std::uint32_t loopLength = 0;
};

// A .d1Bank: the 0x20-byte header, the 48-byte entries at 0x20, the resident
// block (the resident entries packed) at the next 0x800 boundary, then each
// streamed entry at its own 0x800 boundary.
inline std::vector<std::byte> makeD1Bank(const std::vector<BankEntry>& entries) {
    const auto align = [](std::size_t v) { return (v + 0x7ff) & ~static_cast<std::size_t>(0x7ff); };
    const std::size_t tableSize = entries.size() * 48;
    const std::size_t residentOffset = align(0x20 + tableSize);
    std::vector<std::uint32_t> offsets(entries.size());
    std::vector<std::byte> resident;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (!entries[i].streamed) {
            offsets[i] = static_cast<std::uint32_t>(resident.size());
            appendBytes(resident, entries[i].data);
        }
    }
    std::vector<std::byte> out(residentOffset, std::byte{0});
    appendBytes(out, resident);
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].streamed) {
            out.resize(align(out.size()), std::byte{0});
            offsets[i] = static_cast<std::uint32_t>(out.size());
            appendBytes(out, entries[i].data);
        }
    }
    out.resize(align(out.size()), std::byte{0});
    putU32(out, 0x00, 0x64310201);
    putU32(out, 0x04, static_cast<std::uint32_t>(resident.size()));
    putU32(out, 0x08, static_cast<std::uint32_t>(entries.size()));
    putU32(out, 0x0c, static_cast<std::uint32_t>(tableSize));
    putU32(out, 0x10, 0x800);
    putU32(out, 0x14, 0x20);
    putU32(out, 0x18, static_cast<std::uint32_t>(residentOffset));
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const BankEntry& e = entries[i];
        const std::size_t at = 0x20 + i * 48;
        putU32(out, at + 0x00, crc32::hashStringNoCase(e.path));
        putU32(out, at + 0x04, offsets[i]);
        putU32(out, at + 0x08, e.streamed ? 1u : 0u);
        putU32(out, at + 0x0c, 0xdeadbeef); // tool garbage
        putU32(out, at + 0x10, static_cast<std::uint32_t>(e.data.size()));
        putU32(out, at + 0x14, e.loopStart);
        putU32(out, at + 0x18, e.loopLength);
        e.format.write(out.data() + at + 0x1c);
    }
    return out;
}

// A RIFF/WAVE file: an 18-byte fmt chunk, an optional smpl chunk with one
// loop, the data chunk.
inline std::vector<std::byte> makeWave(const audio::WaveFormat& format, const std::vector<std::byte>& data,
                                       bool withLoop = false, std::uint32_t loopStart = 0,
                                       std::uint32_t loopEnd = 0, std::uint32_t playCount = 0) {
    std::vector<std::byte> out;
    appendU32(out, 0x46464952); // RIFF
    appendU32(out, 0);          // size, filled below
    appendU32(out, 0x45564157); // WAVE
    appendU32(out, 0x20746d66); // fmt
    appendU32(out, audio::WaveFormat::kSize);
    const std::size_t fmtAt = out.size();
    out.resize(fmtAt + audio::WaveFormat::kSize);
    format.write(out.data() + fmtAt);
    if (withLoop) {
        appendU32(out, 0x6c706d73); // smpl
        appendU32(out, 0x24 + 0x18);
        for (int i = 0; i < 7; ++i)
            appendU32(out, 0);
        appendU32(out, 1); // one loop
        appendU32(out, 0);
        appendU32(out, 0); // cue point id
        appendU32(out, 0); // type
        appendU32(out, loopStart);
        appendU32(out, loopEnd);
        appendU32(out, 0); // fraction
        appendU32(out, playCount);
    }
    appendU32(out, 0x61746164); // data
    appendU32(out, static_cast<std::uint32_t>(data.size()));
    appendBytes(out, data);
    putU32(out, 4, static_cast<std::uint32_t>(out.size() - 8));
    return out;
}

// 16-bit PCM frames of a constant value.
inline std::vector<std::byte> constantPcm16(std::size_t samples, std::int16_t value) {
    std::vector<std::byte> out(samples * 2);
    for (std::size_t i = 0; i < samples; ++i) {
        const auto v = static_cast<std::uint16_t>(value);
        out[2 * i] = static_cast<std::byte>(v & 0xff);
        out[2 * i + 1] = static_cast<std::byte>(v >> 8);
    }
    return out;
}

// Xbox ADPCM blocks (36 bytes per channel) of silence: sample 0, step 0.
inline std::vector<std::byte> silentAdpcm(std::size_t blocks, int channels = 1) {
    return std::vector<std::byte>(blocks * 36 * static_cast<std::size_t>(channels), std::byte{0});
}

// A file manager whose D: is a synthetic disc holding `disc` and the package
// D:\test.mgf (mounted) holding `package`.
inline std::unique_ptr<vfs::FileManager> filesWith(const std::vector<test::MgfFile>& package,
                                                   std::vector<test::DiscFile> disc) {
    auto manager = std::make_unique<vfs::FileManager>();
    disc.push_back({"test.mgf", test::makeMgfArchive(package)});
    auto image = vfs::XdvdfsImage::openImage(std::make_shared<MemoryFile>(test::makeXdvdfsImage(disc)), "test");
    if (!image)
        return nullptr;
    manager->mapDrive('D', image);
    if (!manager->addPackage("D:\\test.mgf"))
        return nullptr;
    return manager;
}

// The DSP image SoundMgr::Init loads (any bytes do: the port sets it aside).
inline test::MgfFile effectsImage() {
    return {"\\Sound\\Images\\DsMinFX.bin", test::bytesOf("DSP image")};
}

} // namespace ma::test::sound
