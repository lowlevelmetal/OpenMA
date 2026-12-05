// The entity and DBNode stream readers on hand-built streams: framing, the
// size rules, the bag rules and the rejection of malformed input.
#include "StreamBuilder.h"
#include "moe/ClassRegistry.h"
#include "moe/DBNodeStream.h"
#include "moe/EntityStream.h"

#include <gtest/gtest.h>

#include <format>
#include <string>

using namespace ma;
using namespace ma::moe;
using namespace ma::moe::test;

namespace {

constexpr std::uint32_t kMARoot = 0x0feabf6eu;

Bytes smallStream() {
    Bytes b;
    entityHeader(b, 2, 1);
    entity(b, kMARoot, 4);
    propU32(b, "UID", 1);
    propString(b, "Description", "Root Node");
    prop(b, 1, key("OverrideTemplate"), 1).u8(1);
    prop(b, 11, key("ObjPosition"), 12).f32(1).f32(2).f32(3);
    entity(b, kMoeEntityClassId, 2);
    propU32(b, "UID", 2);
    propU32(b, "parent", 1);
    return b;
}

} // namespace

// MA 0x00070270 MoeEntityStream::Read: header, entities, typed properties.
TEST(EntityStream, ReadsRecordsInOrder) {
    const Bytes b = smallStream();
    std::string error;
    const auto s = readEntityStream(b.data(), &error);
    ASSERT_TRUE(s) << error;
    EXPECT_EQ(s->header.version, 1u);
    EXPECT_EQ(s->header.entityCount, 2u);
    EXPECT_EQ(s->header.rootUid, 1u);
    EXPECT_EQ(s->bytesRead, b.size());
    ASSERT_EQ(s->entities.size(), 2u);
    const auto& root = s->entities[0];
    EXPECT_EQ(root.classId, kMARoot);
    ASSERT_EQ(root.properties.size(), 4u);
    EXPECT_EQ(root.properties[1].value.string(), "Root Node"); // without the NUL
    EXPECT_EQ(root.properties[2].value.type(), VariantType::Int8);
    EXPECT_EQ(root.properties[3].value.vec3(), (Vec3{1, 2, 3}));
    const PropertyBag bag = root.makeBag();
    EXPECT_EQ(bag.get("UID", Variant()).asUInt32(), 1u);
    EXPECT_EQ(bag.get("Description", Variant()).asString(), "Root Node");
    EXPECT_EQ(bag.get("Missing", Variant::makeInt32(7)).asInt32(), 7);
}

TEST(EntityStream, FirstEntityOnlyStopsAfterTheRoot) {
    Bytes b = smallStream();
    // Damage the second entity: the mission-header read never gets there.
    Bytes truncated;
    truncated.bytes(std::vector<std::byte>(b.data().begin(), b.data().end() - 8));
    EXPECT_FALSE(readEntityStream(truncated.data()));
    const auto s = readEntityStream(truncated.data(), nullptr, {.firstEntityOnly = true});
    ASSERT_TRUE(s);
    EXPECT_EQ(s->entities.size(), 1u);
}

// Type 0 must have size 0 and is not stored; the first of equal keys wins.
TEST(EntityStream, BagSkipsTypeZeroAndKeepsTheFirstDuplicate) {
    Bytes b;
    entityHeader(b, 1, 5);
    entity(b, kMoeEntityClassId, 4);
    prop(b, 0, key("Nothing"), 0);
    propU32(b, "UID", 5);
    propU32(b, "Value", 1, 3);
    propU32(b, "Value", 2, 3);
    const auto s = readEntityStream(b.data());
    ASSERT_TRUE(s);
    const auto& props = s->entities[0].properties;
    EXPECT_FALSE(props[0].inBag);
    EXPECT_TRUE(props[2].inBag);
    EXPECT_FALSE(props[3].inBag);
    const PropertyBag bag = s->entities[0].makeBag();
    EXPECT_EQ(bag.size(), 2u);
    EXPECT_EQ(bag.find(key("Nothing")), nullptr);
    EXPECT_EQ(bag.get("Value", Variant()).asInt32(), 1);
}

TEST(EntityStream, PayloadTypes) {
    Bytes b;
    entityHeader(b, 1, 0x200);
    entity(b, kMoeEntityClassId, 6);
    prop(b, 12, key("GroupColor"), 4).u32(0xff463c1cu);
    prop(b, 13, key("Blob"), 3).u8(1).u8(2).u8(3);
    prop(b, 14, key("RoadRotation"), 12).f32(0.5f).f32(1.5f).f32(2.5f);
    prop(b, 10, key("V2"), 8).f32(4).f32(5);
    prop(b, 8, key("D"), 8).u32(0).u32(0x3FF00000u);
    prop(b, 16, key("B"), 1).u8(1);
    const auto s = readEntityStream(b.data());
    ASSERT_TRUE(s);
    const auto& p = s->entities[0].properties;
    EXPECT_EQ(p[0].value.colour(), 0xff463c1cu);
    EXPECT_EQ(p[1].value.blob().size(), 3u);
    EXPECT_EQ(p[2].value.rotation().tag, VariantRotation::kEulerTag);
    EXPECT_EQ(p[2].value.rotation().value(1), 1.5f);
    EXPECT_EQ(p[3].value.vec2(), (Vec2{4, 5}));
    EXPECT_EQ(p[4].value.scalar<double>(), 1.0);
    EXPECT_TRUE(p[5].value.asBool());
}

// Every malformation rejects the whole stream, without throwing.
TEST(EntityStream, RejectsMalformedStreams) {
    const auto rejects = [](const Bytes& b, std::string_view what) {
        std::string error;
        EXPECT_FALSE(readEntityStream(b.data(), &error)) << what;
        EXPECT_FALSE(error.empty()) << what;
    };
    {
        Bytes b;
        b.u32(kEntityStreamMagic).u32(1);
        rejects(b, "truncated header");
    }
    {
        Bytes b;
        entityHeader(b, 0, 0, 2);
        rejects(b, "version 2");
    }
    {
        Bytes b;
        b.u32(0x12345678).u32(1).u32(0).u32(0).u32(0);
        rejects(b, "bad magic");
    }
    {
        Bytes b;
        entityHeader(b, 1, 0);
        b.u32(kEntityPropertyMagic).u32(0).u32(0);
        rejects(b, "bad entity magic");
    }
    for (std::uint32_t type : {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 10u, 11u, 12u, 14u, 16u}) {
        Bytes b;
        entityHeader(b, 1, 0);
        entity(b, kMoeEntityClassId, 1);
        prop(b, type, key("K"), 3).u8(0).u8(0).u8(0);
        rejects(b, std::format("type {} with size 3", type));
    }
    for (std::uint32_t type : {15u, 17u, 0xFFFFFFFFu}) {
        Bytes b;
        entityHeader(b, 1, 0);
        entity(b, kMoeEntityClassId, 1);
        prop(b, type, key("K"), 16).u32(0).u32(0).u32(0).u32(0);
        rejects(b, std::format("type {}", type));
    }
    {
        Bytes b;
        entityHeader(b, 1, 0);
        entity(b, kMoeEntityClassId, 1);
        prop(b, 0, key("K"), 1).u8(0);
        rejects(b, "type 0 with a payload");
    }
    {
        Bytes b;
        entityHeader(b, 1, 0);
        entity(b, kMoeEntityClassId, 1);
        prop(b, 9, key("K"), 0x7FFFFFFFu).raw("abc");
        rejects(b, "string past the end");
    }
    {
        Bytes b;
        entityHeader(b, 0xFFFFFFFFu, 0);
        rejects(b, "count past the end");
    }
}

TEST(EntityStream, EveryPrefixIsRejectedOrComplete) {
    const Bytes b = smallStream();
    for (std::size_t n = 0; n < b.size(); ++n) {
        const std::span<const std::byte> prefix(b.data().data(), n);
        EXPECT_FALSE(readEntityStream(prefix)) << n;
    }
}

// MA 0x0002c1f0 DBNodeStream::Read: {key, size, type} order, strings without
// NUL, the last of equal keys wins, rotations are read but not stored.
TEST(DBNodeStream, ReadsObjectsAndBuildsTheBag) {
    Bytes b;
    dbHeader(b, 1, 0x45d754beu);
    dbObject(b, 0x1bcdf2d9u, 6); // ChatterObjWav
    dbProp(b, key("Description"), 5, 9).raw("hello");
    dbProp(b, key("Value"), 4, 3).u32(1);
    dbProp(b, key("Value"), 4, 3).u32(2);
    dbProp(b, key("Rot"), 12, 14).u32(1).u32(2).u32(3);
    dbProp(b, key("Source Rect"), 16, 15).u32(0).u32(0).u32(32).u32(32);
    dbProp(b, key("Empty"), 0, 13);
    std::string error;
    const auto s = readDBNodeStream(b.data(), 0x45d754beu, &error);
    ASSERT_TRUE(s) << error;
    EXPECT_EQ(s->header.objectCount, 1u);
    EXPECT_EQ(s->bytesRead, b.size());
    const auto& o = s->objects[0];
    EXPECT_EQ(o.classId, 0x1bcdf2d9u);
    const DBPropertyBag bag = o.makeBag();
    EXPECT_EQ(bag.get("Description", Variant()).asString(), "hello");
    EXPECT_EQ(bag.get("Value", Variant()).asInt32(), 2);
    EXPECT_EQ(bag.find(key("Rot")), nullptr);
    EXPECT_FALSE(o.properties[3].inBag);
    EXPECT_EQ(bag.get("Source Rect", Variant()).rect()[2], 32u);
    EXPECT_EQ(bag.get("", Variant::makeInt32(3)).asInt32(), 3); // "" hashes to 0
}

TEST(DBNodeStream, RejectsMalformedStreams) {
    const auto rejects = [](const Bytes& b, std::optional<std::uint32_t> type, std::string_view what) {
        std::string error;
        EXPECT_FALSE(readDBNodeStream(b.data(), type, &error)) << what;
        EXPECT_FALSE(error.empty()) << what;
    };
    {
        Bytes b;
        dbHeader(b, 0, 5);
        rejects(b, 6, "stream type");
    }
    {
        Bytes b;
        dbHeader(b, 1, 0);
        dbObject(b, 1, 1);
        dbProp(b, key("Blob"), 4, 13).u32(0);
        rejects(b, std::nullopt, "a non-empty blob");
    }
    {
        Bytes b;
        dbHeader(b, 1, 0);
        dbObject(b, 1, 1);
        dbProp(b, key("R"), 8, 14).u32(0).u32(0);
        rejects(b, std::nullopt, "rotation of 8 bytes");
    }
    {
        Bytes b;
        dbHeader(b, 1, 0);
        dbObject(b, 1, 1);
        dbProp(b, key("X"), 4, 17).u32(0);
        rejects(b, std::nullopt, "type 17");
    }
    {
        Bytes b;
        dbHeader(b, 1, 0);
        dbObject(b, 1, 1);
        dbProp(b, key("X"), 2, 3).u8(0).u8(0);
        rejects(b, std::nullopt, "int32 of 2 bytes");
    }
    {
        Bytes b;
        b.u32(kEntityStreamMagic).u32(0).u32(0).u32(0);
        rejects(b, std::nullopt, "an entity stream");
    }
}

TEST(DBNodeStream, EveryPrefixIsRejectedOrComplete) {
    Bytes b;
    dbHeader(b, 2, 0);
    dbObject(b, 1, 3);
    dbProp(b, key("Description"), 3, 9).raw("abc");
    dbProp(b, key("Rot"), 12, 14).u32(1).u32(2).u32(3);
    dbProp(b, key("Source Rect"), 16, 15).u32(0).u32(0).u32(32).u32(32);
    dbObject(b, 2, 1);
    dbProp(b, key("Empty"), 0, 0);
    ASSERT_TRUE(readDBNodeStream(b.data(), 0u));
    for (std::size_t n = 0; n < b.size(); ++n) {
        const std::span<const std::byte> prefix(b.data().data(), n);
        EXPECT_FALSE(readDBNodeStream(prefix, std::nullopt)) << n;
    }
}

TEST(PropertyBag, MoeSetKeepsAndDBSetReplaces) {
    PropertyBag moe;
    EXPECT_TRUE(moe.set("A", Variant::makeInt32(1)));
    EXPECT_FALSE(moe.set("A", Variant::makeInt32(2)));
    EXPECT_EQ(moe.get("A", Variant()).asInt32(), 1);
    EXPECT_EQ(PropertyBag::hashKey(""), 0xFFFFFFFFu);

    DBPropertyBag db;
    db.set("A", Variant::makeInt32(1));
    db.set("A", Variant::makeInt32(2));
    EXPECT_EQ(db.get("A", Variant()).asInt32(), 2);
    db.set("A", Variant()); // Variant::Assign ignores a None value
    EXPECT_EQ(db.get("A", Variant()).asInt32(), 2);
    EXPECT_EQ(DBPropertyBag::hashKey(""), 0u);
}
