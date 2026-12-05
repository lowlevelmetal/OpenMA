// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "TestData.h"

#include "core/Log.h"
#include "core/StringUtil.h"

#include <gtest/gtest.h>

#include <cctype>
#include <cstdlib>
#include <format>
#include <memory>
#include <system_error>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace ma::test {

const GameDataLocation* gameData() {
    static const std::unique_ptr<GameDataLocation> instance = []() -> std::unique_ptr<GameDataLocation> {
        const char* env = std::getenv("OPENMA_GAME_DATA");
        if (!env || !*env)
            return nullptr;
        auto loc = std::make_unique<GameDataLocation>();
        loc->path = str::toPath(env);
        std::error_code ec;
        if (std::filesystem::is_regular_file(loc->path, ec)) {
            loc->isImage = true;
            return loc;
        }
        // The disc's names are matched without regard to case, as the app does.
        for (const auto& e : std::filesystem::directory_iterator(loc->path, ec))
            if (str::iequals(str::fromPath(e.path().filename()), "default.xbe") && e.is_regular_file(ec))
                return loc;
        log::error("OPENMA_GAME_DATA: {} is neither a disc image nor a folder holding default.xbe", env);
        return nullptr;
    }();
    return instance.get();
}

TempDir::TempDir(std::string_view tag) {
#ifdef _WIN32
    const auto pid = static_cast<unsigned long>(_getpid());
#else
    const auto pid = static_cast<unsigned long>(getpid());
#endif
    std::string test = "test";
    if (const auto* info = ::testing::UnitTest::GetInstance()->current_test_info())
        test = std::format("{}_{}", info->test_suite_name(), info->name());
    for (char& c : test) // parameterised tests' names hold '/'
        if (!std::isalnum(static_cast<unsigned char>(c)))
            c = '_';
    m_path = std::filesystem::temp_directory_path() / std::format("openma_{}_{}_{}", tag, test, pid);
    std::error_code ec;
    std::filesystem::remove_all(m_path, ec);
    std::filesystem::create_directories(m_path);
}

TempDir::~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(m_path, ec);
}

} // namespace ma::test
