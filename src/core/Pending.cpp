#include "core/Pending.h"

#include "core/Log.h"

#include <algorithm>
#include <mutex>

namespace ma::pending {
namespace {

struct Reported {
    std::mutex mutex;
    std::vector<std::uint32_t> addresses;
};

Reported& state() {
    static Reported r;
    return r;
}

} // namespace

void report(std::uint32_t address, std::string_view name) {
    {
        Reported& r = state();
        const std::lock_guard lock(r.mutex);
        if (std::ranges::find(r.addresses, address) == r.addresses.end())
            r.addresses.push_back(address);
    }
    log::warn("pending: {:#010x} {}", address, name);
}

std::vector<std::uint32_t> reported() {
    Reported& r = state();
    const std::lock_guard lock(r.mutex);
    return r.addresses;
}

bool wasReported(std::uint32_t address) {
    Reported& r = state();
    const std::lock_guard lock(r.mutex);
    return std::ranges::find(r.addresses, address) != r.addresses.end();
}

} // namespace ma::pending
