// OpenMA debugging aid: see FrameLog.h.
#include "game/app/FrameLog.h"

#include "core/Log.h"
#include "core/Random.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/Blend.h"
#include "engine/scene/RootNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneRenderer.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACamera.h"
#include "game/camera/MACameraNode.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MAEntity.h"
#include "game/mech/MAMech.h"
#include "game/player/MAPlayer.h"
#include "game/world/Game.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "moe/ClassTables.h"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <memory>

namespace ma::game::frame_log {
namespace {

class Fnv {
public:
    void add(const void* data, std::size_t size) {
        const auto* p = static_cast<const unsigned char*>(data);
        for (std::size_t i = 0; i < size; ++i) {
            m_hash ^= p[i];
            m_hash *= 0x100000001b3ull;
        }
    }
    template <class T>
    void add(const T& value) {
        add(&value, sizeof value);
    }
    void addFloats(const float* f, std::size_t n) {
        for (std::size_t i = 0; i < n; ++i)
            add(std::bit_cast<std::uint32_t>(f[i]));
    }
    std::uint64_t value() const { return m_hash; }

private:
    std::uint64_t m_hash = 0xcbf29ce484222325ull;
};

std::string vec(const Vec3& v) {
    return std::format("{:.5f} {:.5f} {:.5f}", v.x, v.y, v.z);
}

void hashEntities(const engine::MoeEntity& e, Fnv& h, std::size_t& count) {
    ++count;
    h.add(e.uid());
    h.add(e.flags());
    if (const moe::ClassInfo* info = e.classInfo())
        h.add(info->id);
    auto* entity = const_cast<engine::MoeEntity*>(&e);
    if (const MAEntity* m = asMAEntity(entity))
        h.add(m->hitPoints());
    if (const MACorporal* c = asCorporal(entity)) {
        const Vec3 p = c->position();
        h.addFloats(&p.x, 3);
        h.add(std::bit_cast<std::uint64_t>(static_cast<double>(c->heading())));
    }
    for (const engine::MoeEntity* c = e.child(); c != nullptr; c = c->sibling())
        hashEntities(*c, h, count);
}

void hashNodes(const engine::SceneNode& n, Fnv& h, std::size_t& count) {
    ++count;
    h.add(n.type());
    h.add(n.nameHash());
    h.add(n.flags());
    h.addFloats(&n.world().m[0][0], 16);
    for (const engine::SceneNode* c : n.children())
        if (c != nullptr)
            hashNodes(*c, h, count);
}

// The nodes that moved in the last game frame: how many, how many of them
// drawn unblended (a move over the jump limits), the longest such move.
struct Moves {
    std::size_t moved = 0;
    std::size_t jumps = 0;
    float longestJump = 0.0f;
    std::string details; // a J line per jump
};

void countMoves(const engine::SceneNode& n, Moves& m) {
    if (n.movedLastGameFrame()) {
        ++m.moved;
        if (!n.drawsBlended()) {
            ++m.jumps;
            const Vec3 d = n.world().row(3) - n.previousWorld().row(3);
            m.longestJump = std::max(m.longestJump, d.length());
            const Mat44& a = n.previousWorld();
            const Mat44& b = n.world();
            m.details +=
                std::format(" J type={} name={} parent={} move={:.3f} from={} to={} rows={:.3f}/{:.3f}\n",
                            static_cast<int>(n.type()), n.name().empty() ? "-" : n.name(),
                            n.parent() != nullptr && !n.parent()->name().empty() ? n.parent()->name() : "-",
                            d.length(), vec(a.row(3)), vec(b.row(3)), a.row(0).length(), b.row(0).length());
        }
    }
    for (const engine::SceneNode* c : n.children())
        if (c != nullptr)
            countMoves(*c, m);
}

void hashRandom(const MTRandom& r, Fnv& h) {
    h.add(r.index());
    h.add(r.calls());
    h.add(r.seedCount());
    h.add(r.lastOutput());
}

// The player's 'Mech (or other vehicle) and the camera node it is seen by.
MACorporal* playerVehicle() {
    engine::MoeEntity* player = PlayerList::getPlayer(0, nullptr);
    const MAPlayer* p = asMAPlayer(player);
    return p != nullptr ? asCorporal(p->vehicle()) : nullptr;
}

engine::SceneNode* defaultCameraNode() {
    const MACamera* camera = CameraManager::get().findDefaultCamera();
    return camera != nullptr ? camera->renderNode() : nullptr;
}

struct LogFile {
    std::FILE* file = nullptr;
    LogFile() {
        const char* path = std::getenv("OPENMA_DEBUG_FRAME_LOG");
        if (path == nullptr || *path == '\0')
            return;
        file = std::fopen(path, "w");
        if (file == nullptr)
            log::warn("frame log: cannot write {}", path);
        else
            std::setvbuf(file, nullptr, _IOFBF, 1 << 20);
    }
    ~LogFile() {
        if (file != nullptr)
            std::fclose(file);
    }
    LogFile(const LogFile&) = delete;
    LogFile& operator=(const LogFile&) = delete;
};

LogFile& logFile() {
    static LogFile f;
    return f;
}

void write(const std::string& line) {
    if (std::FILE* f = logFile().file)
        std::fwrite(line.data(), 1, line.size(), f);
}

} // namespace

std::string GameFrameState::describe() const {
    return std::format("t={} dt={} ent={:016x}/{} scene={:016x}/{} rnd={:016x}", gameTimeMs, frameDtMs,
                       entities, entityCount, scene, nodeCount, random);
}

GameFrameState captureGameFrame() {
    GameFrameState s;
    s.gameTimeMs = engine::gameTimer().gameTimeMs();
    s.frameDtMs = engine::gameTimer().frameDtMs();
    Fnv entities;
    if (const Game* game = Game::instance(); game != nullptr && game->library() != nullptr)
        if (const engine::MoeEntity* root = game->library()->root())
            hashEntities(*root, entities, s.entityCount);
    s.entities = entities.value();
    Fnv scene;
    if (const engine::SceneMgr* mgr = World::get().sceneMgr(); mgr != nullptr && mgr->root() != nullptr)
        hashNodes(*mgr->root(), scene, s.nodeCount);
    s.scene = scene.value();
    Fnv random;
    random.add(crtRand().state());
    hashRandom(engine::statics::randomA(), random);
    hashRandom(engine::statics::randomB(), random);
    if (const GameRandom* g = GameRandom::instance())
        hashRandom(*g, random);
    s.random = random.value();
    return s;
}

bool enabled() {
    static const bool on = logFile().file != nullptr;
    return on;
}

void gameFrame(std::uint64_t index) {
    if (!enabled())
        return;
    const GameFrameState s = captureGameFrame();
    std::string line = std::format("G {} {}", index, s.describe());
    std::string jumps;
    if (const engine::SceneMgr* mgr = World::get().sceneMgr(); mgr != nullptr && mgr->root() != nullptr) {
        Moves m;
        countMoves(*mgr->root(), m);
        line += std::format(" moved={} jumps={} longest={:.2f}", m.moved, m.jumps, m.longestJump);
        jumps = std::move(m.details);
    }
    if (const engine::SceneNode* camera = defaultCameraNode())
        line += " cam=" + vec(camera->world().row(3));
    if (const MACorporal* vehicle = playerVehicle(); vehicle != nullptr && vehicle->sceneNode() != nullptr)
        line += " mech=" + vec(vehicle->sceneNode()->world().row(3));
    line += '\n';
    write(line + jumps);
}

void drawnFrame(std::uint64_t index, double wall, double sim, std::uint64_t gameFrames, double alpha) {
    if (!enabled())
        return;
    std::string line =
        std::format("D {} wall={:.6f} sim={:.6f} gf={} a={:.5f}", index, wall, sim, gameFrames, alpha);
    const engine::SceneRenderer::DrawnView& view = engine::SceneRenderer::lastDrawnView();
    // The view matrix's third column is the camera's forward axis.
    line += std::format(" views={} va={:.5f} cam={} fwd={:.6f} {:.6f} {:.6f}", view.count, view.alpha,
                        vec(view.position), view.view.m[0][2], view.view.m[1][2], view.view.m[2][2]);
    const auto a = static_cast<float>(alpha);
    if (MACorporal* vehicle = playerVehicle(); vehicle != nullptr && vehicle->sceneNode() != nullptr) {
        const Mat44 m = a < 1.0f ? vehicle->sceneNode()->drawWorld(a) : vehicle->sceneNode()->world();
        line += " mech=" + vec(m.row(3)) + " mfwd=" + vec(m.row(2));
        // Where the 'Mech is in the drawn view (x right, y up, z ahead).
        line += " mview=" + vec(view.view.transformPoint(m.row(3)));
        if (const MAMech* mech = asMech(vehicle); mech != nullptr && mech->torsoNode() != nullptr) {
            const engine::SceneNode* torso = mech->torsoNode();
            const Mat44 t = a < 1.0f ? torso->drawWorld(a) : torso->world();
            line += " torso=" + vec(t.row(3)) + " tfwd=" + vec(t.row(2));
        }
    }
    line += '\n';
    write(line);
}

} // namespace ma::game::frame_log
