// Unit E04: the resource cache root and the cached resource (MA 0x001ff5d0-
// 0x001ff6f0, 0x00026880-0x00026930) and the CRC registry (MA 0x000275a0-
// 0x000276c0), against the rules read from the listing
// (docs/parity/E04-textures-meshes.md).
#include "engine/render/ResourceCache.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

struct Log {
    std::vector<std::string> entries;
};

// A resource that loads when its name says so.
class TestResource : public CachedResource {
public:
    TestResource(ResourceCache* owner, Log* log) : CachedResource(owner), m_log(log) {}
    ~TestResource() override { m_log->entries.push_back("delete"); }
    bool loadResource(const char* name) override {
        m_log->entries.push_back(std::string("load ") + name);
        return std::string(name) != "bad";
    }
    bool unload() override { return true; }
    bool cloneResource(CachedResource** out) override {
        *out = nullptr;
        return false;
    }

private:
    Log* m_log;
};

class TestCache : public ResourceCache {
public:
    explicit TestCache(Log* log) : m_log(log) {}
    CachedResource* createResource(const char* name, std::int32_t type) override {
        m_log->entries.push_back("create " + std::string(name) + " " + std::to_string(type));
        return new TestResource(this, m_log);
    }
    bool forget(CachedResource* resource) override {
        m_log->entries.push_back("forget " + std::to_string(resource->crc()));
        return ResourceCache::forget(resource);
    }

private:
    Log* m_log;
};

} // namespace

// MA 0x001ff5f0: the cache makes the resource (slot 4), the resource loads
// the file (its slot 4); one that fails is deleted (which tells the cache,
// MA 0x000268b0) and null returned.
TEST(ResourceCache, LoadMakesThenLoadsAndDeletesAFailure) {
    Log log;
    TestCache cache(&log);
    CachedResource* good = cache.load("good", 7);
    ASSERT_NE(good, nullptr);
    EXPECT_EQ(good->refCount(), 0);
    EXPECT_EQ(good->owner(), &cache);
    EXPECT_EQ(cache.load("bad", 2), nullptr);
    EXPECT_EQ(log.entries, (std::vector<std::string>{"create good 7", "load good", "create bad 2", "load bad",
                                                     "delete", "forget 0"}));
    log.entries.clear();
    good->addRef();
    EXPECT_EQ(good->release(), 0); // the last reference deletes it
    EXPECT_EQ(log.entries, (std::vector<std::string>{"delete", "forget 0"}));
}

// MA 0x00026880 (no CRC, not unique), MA 0x00026910, MA 0x00026920.
TEST(ResourceCache, CachedResourceDefaultsAndTheUniqueFlag) {
    Log log;
    TestResource resource(nullptr, &log);
    EXPECT_EQ(resource.crc(), 0u);
    EXPECT_FALSE(resource.isUnique());
    resource.setUnique(true);
    EXPECT_TRUE(resource.isUnique());
    resource.setCrc(0x1234);
    EXPECT_EQ(resource.crc(), 0x1234u);
}

// MA 0x00027680 (operator[]: a missing CRC gets a null entry), MA 0x000276a0
// (true when the resource set is null), MA 0x000275a0 (true when nothing was
// erased), MA 0x001ff630 (a forgotten resource's CRC leaves the registry).
TEST(ResourceCache, TheRegistryByCrc) {
    Log log;
    TestCache cache(&log);
    const std::size_t before = resource_registry::size();
    EXPECT_EQ(resource_registry::find(0xc0ffee01), nullptr);
    EXPECT_EQ(resource_registry::size(), before + 1);
    auto* resource = new TestResource(&cache, &log);
    resource->setCrc(0xc0ffee01);
    EXPECT_FALSE(resource_registry::set(0xc0ffee01, resource));
    EXPECT_EQ(resource_registry::find(0xc0ffee01), resource);
    delete resource; // forgets 0xc0ffee01
    EXPECT_EQ(resource_registry::size(), before);
    EXPECT_TRUE(resource_registry::erase(0xc0ffee01));
    EXPECT_TRUE(resource_registry::set(0xc0ffee02, nullptr));
    EXPECT_FALSE(resource_registry::erase(0xc0ffee02));
}

// MA 0x001ff670 (unit G27) is pending: nothing is found or loaded.
TEST(ResourceCache, FindOrLoadIsPending) {
    Log log;
    TestCache cache(&log);
    bool cached = true;
    EXPECT_EQ(cache.findOrLoad("good", &cached, 0), nullptr);
    EXPECT_TRUE(log.entries.empty());
}
