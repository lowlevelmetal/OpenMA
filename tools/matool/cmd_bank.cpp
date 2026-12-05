// matool bank: list and extract the game's sound banks (.d1Bank).
//
// The banks hold only the CRC-32 of each wave's path; the names come from the
// sound event databases (\Sound\*.cbx in Common.mgf). --names takes a text
// file of wave paths (one per line; with tabs, the last field), such as a
// list made from those databases, to show and use the names.
#include "Command.h"
#include "audio/D1Bank.h"
#include "audio/PcmBuffer.h"
#include "audio/Wav.h"
#include "audio/XboxAdpcm.h"
#include "core/Crc32.h"
#include "core/File.h"
#include "core/StringUtil.h"

#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <print>
#include <string>
#include <system_error>
#include <unordered_map>
#include <vector>

namespace ma::tool {
namespace {

using audio::D1Bank;
using audio::D1BankEntry;

struct Options {
    std::vector<std::string> positional;
    std::string namesFile;
    bool raw = false;
};

bool parseOptions(std::span<char* const> args, Options& opt) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view a = args[i];
        if (a == "--names" && i + 1 < args.size()) {
            opt.namesFile = args[++i];
        } else if (a == "--raw") {
            opt.raw = true;
        } else if (a.starts_with("--")) {
            std::println(stderr, "unknown option {}", a);
            return false;
        } else {
            opt.positional.emplace_back(a);
        }
    }
    return true;
}

std::unordered_map<std::uint32_t, std::string> loadNames(const std::string& path) {
    std::unordered_map<std::uint32_t, std::string> names;
    if (path.empty())
        return names;
    const auto text = file::readText(str::toPath(path));
    if (!text) {
        std::println(stderr, "cannot read {}", path);
        return names;
    }
    for (const std::string_view line : str::split(*text, '\n')) {
        std::string_view name = line;
        if (const auto tab = name.rfind('\t'); tab != std::string_view::npos)
            name = name.substr(tab + 1);
        name = str::trim(name);
        if (!name.empty())
            names.emplace(crc32::hashStringNoCase(name), std::string(name));
    }
    return names;
}

std::optional<D1Bank> openBank(const std::string& path) {
    std::shared_ptr<const RandomAccessFile> file = OsFile::open(str::toPath(path));
    if (!file) {
        std::println(stderr, "{}: cannot open", path);
        return std::nullopt;
    }
    std::string error;
    auto bank = D1Bank::open(std::move(file), &error);
    if (!bank)
        std::println(stderr, "{}: {}", path, error);
    return bank;
}

double seconds(const D1BankEntry& e) {
    return e.format.samplesPerSec ? static_cast<double>(e.format.framesIn(e.size)) / e.format.samplesPerSec
                                  : 0.0;
}

int cmdList(const Options& opt) {
    if (opt.positional.size() != 1) {
        std::println(stderr, "usage: matool bank list <file.d1Bank> [--names <list>]");
        return 2;
    }
    const auto bank = openBank(opt.positional[0]);
    if (!bank)
        return 1;
    const auto names = loadNames(opt.namesFile);
    const auto& h = bank->header();
    std::println("{}: {} entries, resident block {} bytes at {:#x}, table at {:#x}, alignment {:#x}",
                 opt.positional[0], h.entryCount, h.residentSize, h.residentDataOffset, h.entryTableOffset,
                 h.alignment);
    std::println("{:>4}  {:<10}  {:<8}  {:>10}  {:>10}  {:<20}  {:>8}  {}", "#", "hash", "source", "offset",
                 "size", "format", "seconds", "name");
    int index = 0;
    for (const D1BankEntry& e : bank->entries()) {
        const auto it = names.find(e.nameHash);
        std::println("{:>4}  {:#010x}  {:<8}  {:#10x}  {:>10}  {:<20}  {:>8.2f}  {}", index++, e.nameHash,
                     e.streamed() ? "stream" : "resident", e.offset, e.size, audio::describe(e.format),
                     seconds(e), it == names.end() ? "" : it->second);
    }
    return 0;
}

// Where an entry goes: its wave path under the folder when known, else its hash.
std::filesystem::path outputPath(const std::filesystem::path& dir, const D1BankEntry& e,
                                 const std::unordered_map<std::uint32_t, std::string>& names) {
    const auto it = names.find(e.nameHash);
    if (it == names.end())
        return dir / std::format("{:08x}.wav", e.nameHash);
    std::filesystem::path p = dir;
    for (std::string_view part : str::split(it->second, '\\')) {
        for (std::string_view piece : str::split(part, '/')) {
            // Keep the file inside the output folder ("C:" would make the
            // path absolute on Windows).
            if (piece.empty() || piece == "." || piece == ".." || piece.find(':') != std::string_view::npos)
                continue;
            p /= str::toPath(piece);
        }
    }
    return p;
}

bool extractEntry(const D1Bank& bank, const D1BankEntry& e, const std::filesystem::path& path, bool raw,
                  std::string& error) {
    const auto& fmt = e.format;
    if (!audio::isPlayableFormat(fmt, &error))
        return false;
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "cannot create the file";
        return false;
    }
    const bool decode = fmt.isXboxAdpcm() && !raw;
    // Whole blocks (or frames) only, as the game plays them.
    const std::uint64_t usable = e.size - e.size % fmt.blockAlign;
    const std::uint64_t dataBytes = decode ? fmt.framesIn(usable) * fmt.channels * 2
                                           : (fmt.bitsPerSample == 8 && !raw ? usable * 2 : usable);
    const audio::WaveFormat outFormat =
        raw ? fmt : audio::WaveFormat::pcm(fmt.channels, fmt.samplesPerSec, 16);
    const auto header = audio::wavHeader(outFormat, static_cast<std::uint32_t>(dataBytes));
    out.write(reinterpret_cast<const char*>(header.data()), static_cast<std::streamsize>(header.size()));

    const std::size_t chunk = static_cast<std::size_t>(fmt.blockAlign) * 16384;
    std::vector<std::byte> buffer(chunk);
    std::vector<std::int16_t> pcm;
    std::vector<char> bytes;
    for (std::uint64_t pos = 0; pos < usable;) {
        const std::size_t want = static_cast<std::size_t>(std::min<std::uint64_t>(chunk, usable - pos));
        const std::size_t got = bank.read(e, pos, std::span<std::byte>(buffer.data(), want));
        if (got != want) {
            error = std::format("short read at {}", pos);
            return false;
        }
        if (raw || (fmt.isPcm() && fmt.bitsPerSample == 16)) {
            out.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(got));
        } else {
            pcm.clear();
            audio::decodeAppend(fmt, std::span<const std::byte>(buffer.data(), got), pcm);
            bytes.resize(pcm.size() * 2);
            for (std::size_t i = 0; i < pcm.size(); ++i) {
                const auto s = static_cast<std::uint16_t>(pcm[i]);
                bytes[2 * i] = static_cast<char>(s & 0xFF);
                bytes[2 * i + 1] = static_cast<char>(s >> 8);
            }
            out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        }
        pos += got;
    }
    if (dataBytes & 1)
        out.put('\0');
    if (!out) {
        error = "write failed";
        return false;
    }
    return true;
}

int cmdExtract(const Options& opt) {
    if (opt.positional.size() != 2) {
        std::println(stderr, "usage: matool bank extract <file.d1Bank> <outdir> [--names <list>] [--raw]");
        return 2;
    }
    const auto bank = openBank(opt.positional[0]);
    if (!bank)
        return 1;
    const auto names = loadNames(opt.namesFile);
    const std::filesystem::path dir = str::toPath(opt.positional[1]);
    int failed = 0;
    for (const D1BankEntry& e : bank->entries()) {
        const auto path = outputPath(dir, e, names);
        std::string error;
        if (!extractEntry(*bank, e, path, opt.raw, error)) {
            std::println(stderr, "{:#010x}: {}", e.nameHash, error);
            ++failed;
            continue;
        }
        std::println("{}", str::fromPath(path));
    }
    std::println(stderr, "{} of {} entries extracted", bank->entries().size() - failed,
                 bank->entries().size());
    return failed ? 1 : 0;
}

int cmdBank(std::span<char* const> args) {
    if (args.empty()) {
        std::println(stderr, "usage: matool bank list|extract ...");
        return 2;
    }
    const std::string_view sub = args[0];
    Options opt;
    if (!parseOptions(args.subspan(1), opt))
        return 2;
    if (sub == "list")
        return cmdList(opt);
    if (sub == "extract")
        return cmdExtract(opt);
    std::println(stderr, "unknown bank command '{}' (list, extract)", sub);
    return 2;
}

const Registrar reg(
    {"bank", "list <file.d1Bank> | extract <file.d1Bank> <outdir> [--names <list>] [--raw]",
     "list a sound bank's entries, or extract them as WAV (decoded to 16-bit PCM unless --raw)", &cmdBank});

} // namespace
} // namespace ma::tool
