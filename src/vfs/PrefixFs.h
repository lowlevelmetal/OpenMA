// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "core/StringUtil.h"
#include "vfs/FileSystem.h"

#include <memory>
#include <string>
#include <utility>

namespace ma::vfs {

// Serves another file system's files under a directory prefix ("disc/"), so
// two trees can be mounted side by side without either's paths shadowing the
// other's.
class PrefixFs final : public FileSystem {
public:
    // `prefix` is normalized and gets a trailing '/'.
    PrefixFs(std::shared_ptr<const FileSystem> inner, std::string_view prefix)
        : m_inner(std::move(inner)), m_prefix(str::normalizeVirtualPath(prefix)) {
        if (!m_prefix.empty() && m_prefix.back() != '/')
            m_prefix += '/';
    }

    std::string describe() const override { return m_inner->describe() + " as " + m_prefix; }

    std::shared_ptr<RandomAccessFile> open(std::string_view path) const override {
        const auto inner = strip(path);
        return inner ? m_inner->open(*inner) : nullptr;
    }
    bool exists(std::string_view path) const override {
        const auto inner = strip(path);
        return inner && m_inner->exists(*inner);
    }
    std::optional<EntryInfo> stat(std::string_view path) const override {
        const auto inner = strip(path);
        if (!inner)
            return std::nullopt;
        auto e = m_inner->stat(*inner);
        if (e)
            e->path = str::normalizeVirtualPath(path);
        return e;
    }
    void forEachFile(const std::function<void(const EntryInfo&)>& fn) const override {
        m_inner->forEachFile([&](const EntryInfo& e) {
            EntryInfo out = e;
            out.path = m_prefix + e.path;
            fn(out);
        });
    }

private:
    // The path inside the inner file system, or std::nullopt when outside the
    // prefix (the prefix folder itself is the inner root, "").
    std::optional<std::string> strip(std::string_view path) const {
        std::string p = str::normalizeVirtualPath(path);
        if (m_prefix.empty())
            return p;
        if (p + '/' == m_prefix)
            return std::string();
        if (!p.starts_with(m_prefix))
            return std::nullopt;
        return p.substr(m_prefix.size());
    }

    std::shared_ptr<const FileSystem> m_inner;
    std::string m_prefix;
};

} // namespace ma::vfs
