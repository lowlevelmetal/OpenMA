#pragma once

// Test helpers of unit E08: a scene node that is its own render item and
// writes what the scene renderer and the render queue ask of it into a log.

#include "core/Math.h"
#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ma::engine::test {

struct DrawLog {
    std::vector<std::string> entries;
    void add(std::string entry) { entries.push_back(std::move(entry)); }
};

class ItemNode : public SceneNode, public RenderItem {
public:
    ItemNode(std::string_view name, DrawLog* log) : m_log(log) { setName(name); }

    void setNodeType(SceneNodeType type) { m_type = static_cast<std::int32_t>(type); }

    bool getInterface(std::int32_t id, void** out) override {
        if (id != 1)
            return false;
        *out = static_cast<RenderItem*>(this);
        return true;
    }
    std::int32_t shadowType() override { return shadow; }

    bool render() override {
        add("render " + name());
        return true;
    }
    bool prepare(const Frustum& frustum, const Vec3& eye) override {
        (void)frustum;
        ++prepared;
        lastEye = eye;
        return true;
    }
    bool renderShadowVolume(const Vec3& lightDir, bool transparentToo, bool visible) override {
        (void)lightDir;
        add("volume " + name() + (transparentToo ? " transparent" : "") + (visible ? " visible" : ""));
        return true;
    }
    bool renderProjectedShadow(const Mat44& projection) override {
        lastProjection = projection;
        add("projected " + name());
        return true;
    }
    bool renderLightmapPass() override {
        add("lightmap " + name());
        return true;
    }
    bool isTransparent() override { return transparent; }

    bool transparent = false;
    std::int32_t shadow = 0;
    int prepared = 0;
    Vec3 lastEye;
    Mat44 lastProjection;

private:
    void add(std::string entry) {
        if (m_log != nullptr)
            m_log->add(std::move(entry));
    }

    DrawLog* m_log = nullptr;
};

} // namespace ma::engine::test
