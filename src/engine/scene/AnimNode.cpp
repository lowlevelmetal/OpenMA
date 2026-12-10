#include "engine/scene/AnimNode.h"

#include "engine/core/FrameHashTable.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/AnimationMgr.h"
#include "fmt/IniFile.h"
#include "model/LocalPose.h"
#include "model/ModelInstance.h"

#include <array>
#include <cstring>
#include <string>

namespace ma::engine {

using namespace node_flags;

namespace {

// MA 0x002ebdf4: how long (seconds of game clock) a node counts as animated
// after its last animation.
constexpr float kRecentSeconds = 1.0f;

// The game clock (MA 0x00364610).
double gameClock() {
    return gameTimer().gameTime();
}

} // namespace

// MA 0x00053150 AnimNode::AnimNode
AnimNode::AnimNode(AnimationMgr* manager) : m_manager(manager) {
    m_type = static_cast<std::int32_t>(SceneNodeType::AnimNode);
}

// MA 0x00053290 AnimNode::~AnimNode
AnimNode::~AnimNode() {
    if (m_loaded) {
        m_instance.reset(); // MA 0x000719a0 GrannyFreeModelInstance
        if (m_skeleton != nullptr)
            m_skeleton->release(); // slot 3
        m_skeleton = nullptr;
    }
    // The queue (MA 0x000529b0), the active list, the animations (MA
    // 0x00052ca0: each MA 0x00058c50) and the bone table go with their
    // members.
    m_queue.clear();
    m_active.clear();
    m_animations.clear();
}

void AnimNode::checkHandle(std::int32_t anim) {
    if (anim != 0)
        (void)animationCount(); // slot 6, the original's assertion
}

int AnimNode::skeletonBoneCount() const {
    const model::Skeleton* skeleton = m_instance != nullptr ? m_instance->sourceSkeleton() : nullptr;
    return skeleton != nullptr ? static_cast<int>(skeleton->bones.size()) : 0;
}

// --- SceneNode slots -------------------------------------------------------------------------

// MA 0x00053dd0 (named AnimNode::CloneTree)
SceneNode* AnimNode::cloneTree() {
    SceneNode* copy = SceneNode::cloneTree();
    if (copy != nullptr) // OpenMA: the original binds through the copy unchecked
        static_cast<AnimNode*>(copy)->bindBones();
    return copy;
}

// MA 0x00053370 AnimNode::Clone
SceneNode* AnimNode::clone() {
    auto* node = new AnimNode(m_manager);
    if (!node->copyFrom(*this)) {
        node->destroyTree(); // slot 4
        return nullptr;
    }
    return node;
}

// MA 0x000538e0 AnimNode::CopyFrom (the vector's assignment MA 0x00052fe0,
// the lists' MA 0x000537e0 and 0x00053860). Called only with animation
// nodes (Clone).
bool AnimNode::copyFrom(const SceneNode& other) {
    SceneNode::copyFrom(other);
    const auto& node = static_cast<const AnimNode&>(other);
    m_manager = node.m_manager;
    m_loaded = node.m_loaded;
    m_playing = node.m_playing;
    m_animations = node.m_animations;
    m_primary = node.m_primary;
    m_active = node.m_active;
    m_queue = node.m_queue;
    m_skeleton = node.m_skeleton;
    if (m_skeleton != nullptr) { // OpenMA: the original AddRefs it unchecked
        m_skeleton->addRef();    // slot 2
        // MA 0x00071990 GrannyInstantiateModel
        if (const model::Model* model = m_skeleton->model())
            m_instance = std::make_unique<model::ModelInstance>(*model);
    }
    return true;
}

// MA 0x00052100 AnimNode::GetInterface
bool AnimNode::getInterface(std::int32_t id, void** out) {
    if (id == 4) {
        *out = static_cast<AnimationControl*>(this);
        return true;
    }
    if (id == 1) {
        *out = static_cast<RenderItem*>(this);
        return true;
    }
    return false;
}

// MA 0x00053cb0 AnimNode::UpdateTransforms: the activity clock (the game
// clock less the last activity, at the x87's precision, against 1 second),
// the finished animations pruned, the queued starts run, then SceneNode's.
bool AnimNode::updateTransforms(bool force) {
    FrameHashTable::get(); // MA 0x00021f40 (the profiler's scope)
    if (hasActiveAnimation()) {
        m_lastActive = static_cast<float>(gameClock());
        m_recentlyAnimated = true;
    } else {
        m_recentlyAnimated = gameClock() - m_lastActive < kRecentSeconds;
    }
    if (!pruneFinishedControls() || !processTransitions())
        return false;
    FrameHashTable::get();
    return SceneNode::updateTransforms(force);
}

// MA 0x000526b0 AnimNode::ComputeWorldMatrix: while an animation plays, the
// model instance sampled at the game clock (GrannySetModelClock, then
// GrannySampleModelAnimations into the manager's pose) and the pose given to
// the bones; then SceneNode's.
bool AnimNode::computeWorldMatrix() {
    FrameHashTable::get();
    if (!m_active.empty() && m_instance != nullptr && m_manager != nullptr) { // OpenMA: the null checks
        m_instance->setClock(static_cast<float>(gameClock()));                // MA 0x000719c0
        const int bones = skeletonBoneCount();
        model::LocalPose* pose = m_manager->localPose(bones); // MA 0x00051190
        m_instance->sampleAnimations(0, bones, *pose);        // MA 0x000719e0
        if (!applyPoseToBones(*pose))
            return false;
    }
    FrameHashTable::get();
    return SceneNode::computeWorldMatrix();
}

// MA 0x00053c30 AnimNode::LoadExtra. A failure is reported (MA 0x00011a10,
// compiled out).
bool AnimNode::loadExtra(fmt::IniFile& ini, float version) {
    bool loaded = false;
    if (loadSkeleton(ini, version)) {
        const model::Model* model = m_skeleton != nullptr ? m_skeleton->model() : nullptr;
        if (model != nullptr)
            m_instance = std::make_unique<model::ModelInstance>(*model); // MA 0x00071990
        if (m_instance == nullptr) {
            m_loaded = false;
            return false;
        }
        if (loadAnimations(ini, version)) {
            if (!ini.findSection("[node]")) {
                m_loaded = false;
                return false;
            }
            loaded = true;
        }
    }
    m_loaded = loaded;
    return loaded;
}

// MA 0x00053df0 (named AnimNode::PostLoad), a jump to MA 0x00053d30
bool AnimNode::postLoad() {
    return bindBones();
}

// --- animation control ------------------------------------------------------------------------

// MA 0x000521f0 AnimNode::FindAnimation
std::int32_t AnimNode::findAnimation(const char* name) {
    for (const AnimControl& animation : m_animations) {
        if (std::strstr(animation.name().c_str(), name) != nullptr)
            return animation.id();
    }
    return 0;
}

// MA 0x00053a00 AnimNode::PlayAnimation
void AnimNode::playAnimation(std::int32_t anim, float weight, float speed, std::int32_t loopCount,
                             bool primary, float synchPoint) {
    Transition transition;
    transition.animation = anim;
    transition.weight = weight;
    transition.speed = speed;
    transition.loopCount = loopCount;
    transition.primary = primary;
    transition.synchPoint = synchPoint;
    queueTransition(transition);
}

// MA 0x00053990 AnimNode::PlayAnimationIdx
void AnimNode::playAnimationIndex(std::int32_t anim, float weight, float speed) {
    checkHandle(anim);
    if (anim < 1 || static_cast<std::size_t>(anim) > m_animations.size()) // OpenMA: a bad handle
        return;
    const AnimControl& animation = control(anim);
    Transition transition;
    transition.animation = anim;
    transition.weight = weight;
    transition.speed = speed;
    transition.loopCount = animation.loopCount();
    transition.primary = animation.primary();
    transition.synchPoint = animation.synchPoint();
    queueTransition(transition);
}

// MA 0x00052b80 AnimNode::StopAnimation
bool AnimNode::stopAnimation(std::int32_t anim, bool playFirst) {
    for (auto it = m_queue.begin(); it != m_queue.end(); ++it) {
        if (it->animation == anim) {
            m_queue.erase(it);
            break;
        }
    }
    checkHandle(anim);
    if (anim >= 1 && static_cast<std::size_t>(anim) <= m_animations.size()) // OpenMA: a bad handle
        control(anim).stop(true);                                           // MA 0x00058ab0
    if (playFirst)
        playAnimationIndex(1, 1.0f, 1.0f); // slot 3
    return true;
}

// MA 0x00052410 AnimNode::GetAnimationProgress
X87 AnimNode::animationProgress(std::int32_t anim) {
    checkHandle(anim);
    if (anim < 1 || static_cast<std::size_t>(anim) > m_animations.size()) // OpenMA: a bad handle
        return -1.0;
    const AnimControl& animation = control(anim);
    if (!animation.playing())
        return -1.0;             // MA 0x002e8dc4
    return animation.progress(); // MA 0x000588d0
}

// MA 0x000521d0 AnimNode::GetAnimationCount
std::int32_t AnimNode::animationCount() {
    if (!m_loaded)
        return 0;
    return static_cast<std::int32_t>(m_animations.size());
}

// MA 0x000523f0 (named AnimNode::GetAnimationName)
const char* AnimNode::animationName(std::int32_t anim) {
    checkHandle(anim);
    if (anim < 1 || static_cast<std::size_t>(anim) > m_animations.size()) // OpenMA: a bad handle
        return nullptr;
    return control(anim).name().c_str();
}

// MA 0x000525d0 AnimNode::SetAnimationWeight: the weight is set on a copy of
// the animation (MA 0x00058e90), which is then destroyed (MA 0x00058c50):
// the animation itself keeps its weight. (The copy has no control; the
// original's copy calls GrannySetControlWeight with whatever its stack held
// there.) Returns SetWeight's answer, true.
bool AnimNode::setAnimationWeight(std::int32_t anim, float weight) {
    checkHandle(anim);
    if (anim < 1 || static_cast<std::size_t>(anim) > m_animations.size()) // OpenMA: a bad handle
        return false;
    AnimControl copy(control(anim));
    return copy.setWeight(weight); // MA 0x00058820
}

// MA 0x00052450 (named AnimNode::GetAnimParam24)
float AnimNode::animationWeight(std::int32_t anim) {
    checkHandle(anim);
    if (anim < 1 || static_cast<std::size_t>(anim) > m_animations.size()) // OpenMA: a bad handle
        return 0.0f;
    return control(anim).weight();
}

// MA 0x00052650 AnimNode::SetAnimationSpeed
void AnimNode::setAnimationSpeed(std::int32_t anim, float speed) {
    checkHandle(anim);
    if (anim < 1 || static_cast<std::size_t>(anim) > m_animations.size()) // OpenMA: a bad handle
        return;
    control(anim).setSpeed(speed); // MA 0x00058850
}

// MA 0x00052470 (named AnimNode::GetAnimParam20)
float AnimNode::animationSpeed(std::int32_t anim) {
    checkHandle(anim);
    if (anim < 1 || static_cast<std::size_t>(anim) > m_animations.size()) // OpenMA: a bad handle
        return 0.0f;
    return control(anim).speed();
}

// MA 0x00052680 AnimNode::SetSynchPoint
void AnimNode::setSynchPoint(std::int32_t anim, float point) {
    checkHandle(anim);
    if (anim < 1 || static_cast<std::size_t>(anim) > m_animations.size()) // OpenMA: a bad handle
        return;
    control(anim).setSynchPoint(point); // MA 0x00058b30
}

// MA 0x00052490 (named AnimNode::GetAnimParam18)
float AnimNode::synchPoint(std::int32_t anim) {
    checkHandle(anim);
    if (anim < 1 || static_cast<std::size_t>(anim) > m_animations.size()) // OpenMA: a bad handle
        return 0.0f;
    return control(anim).synchPoint();
}

// MA 0x000524b0 (named AnimNode::ResetAnimation)
void AnimNode::resetAnimation(std::int32_t anim) {
    checkHandle(anim);
    if (anim < 1 || static_cast<std::size_t>(anim) > m_animations.size()) // OpenMA: a bad handle
        return;
    control(anim).reset(); // MA 0x00058930
}

// --- render item ---------------------------------------------------------------------------

// MA 0x00052170 AnimNode::Prepare
bool AnimNode::prepare(const Frustum& frustum, const Vec3& eye) {
    (void)frustum;
    (void)eye;
    if (m_recentlyAnimated)
        markDirty();
    return true;
}

// --- loading and bones ---------------------------------------------------------------------

// MA 0x00052230 AnimNode::LoadSkeleton
bool AnimNode::loadSkeleton(fmt::IniFile& ini, float version) {
    std::string file;
    if (ini.scan("skeleton", " \"%[^\"]", &file) == 0)
        return false;         // reported (MA 0x00011a10, compiled out)
    if (m_manager == nullptr) // OpenMA: a node without a manager (tests)
        return false;
    return m_manager->getSkeleton(file, version, &m_skeleton); // MA 0x00051010
}

// MA 0x00053610 AnimNode::LoadAnimations ("[animation%i]" through sprintf)
bool AnimNode::loadAnimations(fmt::IniFile& ini, float version) {
    std::int32_t count = 0;
    if (ini.scan("num_animations", " %i", &count) == 0)
        return false;
    for (std::int32_t i = 1; i <= count; ++i) {
        if (!ini.findSection("[animation" + std::to_string(i) + "]"))
            return false;
        AnimControl animation(i);                     // MA 0x00058c00
        if (!animation.load(ini, m_manager, version)) // MA 0x00058f00
            return false;
        m_animations.push_back(animation); // a copy (MA 0x00058e90, or MA 0x00052d70 when it grows)
    }
    return true;
}

// MA 0x00053d30
bool AnimNode::bindBones() {
    const int count = skeletonBoneCount();
    m_bones.clear();
    m_bones.resize(static_cast<std::size_t>(count), nullptr); // MA 0x00053790
    ChildIterator it = 0;
    childBegin(it, kActiveChildren);
    SceneNode* first = childNext(it, kActiveChildren);
    if (first == nullptr) // OpenMA: the original binds through it unchecked
        return false;
    return bindBonesByName(first) != 0;
}

// MA 0x000522a0 AnimNode::BindBonesByName (GrannyFindBoneByName MA
// 0x00071ca0 with the node's name, MA 0x0002fbb0)
std::int32_t AnimNode::bindBonesByName(SceneNode* node) {
    std::int32_t bound = 0;
    const model::Model* model = m_skeleton != nullptr ? m_skeleton->model() : nullptr;
    int bone = 0;
    if (model != nullptr && model::findBoneByName(model->skeleton, node->name(), bone) &&
        static_cast<std::size_t>(bone) < m_bones.size() &&
        m_bones[static_cast<std::size_t>(bone)] == nullptr) {
        m_bones[static_cast<std::size_t>(bone)] = node;
        bound = 1;
    }
    ChildIterator it = 0;
    node->childBegin(it, kAllChildren);
    for (SceneNode* child = node->childNext(it, kAllChildren); child != nullptr;
         child = node->childNext(it, kAllChildren))
        bound += bindBonesByName(child);
    return bound;
}

// MA 0x00052590 AnimNode::GetBoneIndex
std::int32_t AnimNode::boneIndex(const SceneNode* node) const {
    const int count = skeletonBoneCount();
    for (int i = 0; i < count && static_cast<std::size_t>(i) < m_bones.size(); ++i) {
        if (m_bones[static_cast<std::size_t>(i)] == node)
            return i;
    }
    return -1;
}

// MA 0x000524e0 AnimNode::ApplyPoseToBones: the rotation is a matrix-form
// Transform (MA 0x001f5560) of the bone's matrix.
bool AnimNode::applyPoseToBones(const model::LocalPose& pose) {
    for (std::size_t i = 0; i < m_bones.size(); ++i) {
        SceneNode* node = m_bones[i];
        if (node == nullptr || (node->flags() & kTransformSet) != 0)
            continue;
        model::Vec3 position{};
        std::array<float, 16> rotation{};
        model::getBoneTransformMatrix(static_cast<int>(i), pose, position, rotation); // MA 0x00052340
        node->setPosition(Vec3{position[0], position[1], position[2]});               // slot 12
        Mat44 m;
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c)
                m.m[r][c] = rotation[static_cast<std::size_t>(r * 4 + c)];
        Transform transform;
        transform.setMatrix(m);
        node->setRotation(transform); // slot 13
    }
    return true;
}

// --- playback ----------------------------------------------------------------------------------

// MA 0x000528a0 AnimNode::HasActiveAnimation
bool AnimNode::hasActiveAnimation() {
    if (m_active.empty() && m_queue.empty())
        return false;
    if (m_active.size() == 1 && m_queue.empty()) {
        const std::int32_t anim = m_active.front();
        checkHandle(anim);
        if (!control(anim).running()) // MA 0x00058940
            return false;
    }
    return true;
}

// MA 0x00052c00 AnimNode::PruneFinishedControls
bool AnimNode::pruneFinishedControls() {
    for (auto it = m_active.begin(); it != m_active.end();) {
        const std::int32_t anim = *it;
        checkHandle(anim);
        if (control(anim).updatePlaying()) { // MA 0x00058890
            ++it;
            continue;
        }
        it = m_active.erase(it);
        if (anim == m_primary)
            m_primary = 0;
        if (m_primary == 0 && m_active.empty())
            m_playing = false;
    }
    return true;
}

// MA 0x00053460 AnimNode::QueueTransition
bool AnimNode::queueTransition(const Transition& transition) {
    for (auto it = m_queue.begin(); it != m_queue.end();) {
        if (transition.animation == it->animation)
            return true;
        if (transition.primary) {
            checkHandle(it->animation);
            if (control(it->animation).primary()) {
                it = m_queue.erase(it);
                continue;
            }
        }
        ++it;
    }
    Transition queued = transition;
    queued.lastProgress = -1.0f; // 0xbf800000
    m_queue.push_back(queued);
    checkHandle(transition.animation);
    if (transition.animation >= 1 && static_cast<std::size_t>(transition.animation) <= m_animations.size())
        control(transition.animation).setSpeed(transition.speed); // MA 0x00058850
    return true;
}

// MA 0x00053540 AnimNode::StartQueued
bool AnimNode::startQueued(const Transition& transition) {
    checkHandle(transition.animation);
    if (transition.animation < 1 || static_cast<std::size_t>(transition.animation) > m_animations.size())
        return true; // OpenMA: a bad handle
    AnimControl& animation = control(transition.animation);
    if (transition.primary) {
        if (m_primary != 0) {
            checkHandle(m_primary);
            control(m_primary).stop(true); // MA 0x00058ab0
        }
        m_primary = animation.id();
    }
    // The animation's own speed (QueueTransition set it).
    if (animation.play(m_instance.get(), transition.weight, animation.speed(), transition.loopCount))
        m_active.push_back(animation.id());
    m_playing = true;
    return true;
}

// MA 0x00053a50 AnimNode::ProcessTransitions. The comparisons are the
// original's ordered ones on floats (a NaN starts nothing).
bool AnimNode::processTransitions() {
    bool startedPrimary = false;
    for (auto it = m_queue.begin(); it != m_queue.end();) {
        Transition& transition = *it;
        if (transition.primary && startedPrimary) {
            ++it;
            continue;
        }
        bool start = m_primary == 0 || transition.synchPoint < 0.0f;
        if (!start) {
            checkHandle(m_primary);
            const float progress = static_cast<float>(control(m_primary).progress()); // MA 0x000588d0
            const float last = transition.lastProgress;
            const float point = transition.synchPoint;
            if (!(last < 0.0f)) {
                if (last < progress && last < point && point <= progress)
                    start = true; // passed forward
                else if (progress < last && (point > last || point <= progress))
                    start = true; // passed through the wrap
                else if (last == 0.0f && progress == 0.0f)
                    start = true; // standing at the start
            }
            if (!start) {
                transition.lastProgress = progress;
                ++it;
                continue;
            }
        }
        const Transition started = transition;
        startQueued(started);
        startedPrimary = startedPrimary || started.primary;
        it = m_queue.erase(it);
    }
    if (startedPrimary) {
        for (auto it = m_queue.begin(); it != m_queue.end();) {
            if (it->primary)
                it = m_queue.erase(it);
            else
                ++it;
        }
    }
    return true;
}

// --- OpenMA ---------------------------------------------------------------------------------

bool AnimNode::setSkeleton(GrannyModelResource* skeleton) {
    if (skeleton == nullptr || skeleton->model() == nullptr)
        return false;
    skeleton->addRef();
    if (m_loaded && m_skeleton != nullptr)
        m_skeleton->release();
    m_skeleton = skeleton;
    m_instance = std::make_unique<model::ModelInstance>(*skeleton->model());
    m_loaded = true;
    return true;
}

} // namespace ma::engine
