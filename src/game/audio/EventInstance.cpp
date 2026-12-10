#include "game/audio/EventInstance.h"

#include "core/Random.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneNode.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sound/SoundStream.h"
#include "engine/sound/SoundVoice.h"
#include "game/audio/ChatterBox.h"
#include "game/audio/ChatterObjEvent.h"
#include "game/audio/ChatterObjWav.h"
#include "game/audio/ChatterSample.h"
#include "game/entity/MACorporal.h"
#include "game/player/MAPlayer.h"
#include "game/world/World.h"

#include <algorithm>

namespace ma::game {

using engine::DBNode;
using engine::SoundMgr;
using engine::SoundVoice;

// MA 0x00183cc0 EventInstance::EventInstance(event, owner)
EventInstance::EventInstance(ChatterObjEvent* event, engine::MoeEntity* owner) : m_event(event) {
    if (owner != nullptr)
        m_ownerUid = owner->uid();                                    // +0x28
    m_startTime = static_cast<float>(engine::gameTimer().gameTime()); // 0x364610
    m_maxDuration = m_event->maxDuration();
    startChildren(m_event, m_event->randomSelect());
}

// MA 0x00183c20 EventInstance::EventInstance(event, position)
EventInstance::EventInstance(ChatterObjEvent* event, const Vec3& position)
    : m_event(event), m_position(position) {
    m_startTime = static_cast<float>(engine::gameTimer().gameTime());
    m_maxDuration = m_event->maxDuration();
    startChildren(m_event, m_event->randomSelect());
}

// MA 0x001831f0 (the destructor body)
EventInstance::~EventInstance() {
    clearSamples();
}

// MA 0x00182e50 EventInstance::SetVolumeScale
void EventInstance::setVolumeScale(float scale) {
    for (ChatterSample* sample : m_samples)
        sample->setVolumeScale(scale); // MA 0x00182d30
}

// MA 0x00182e80 EventInstance::Stop
void EventInstance::stop() {
    for (ChatterSample* sample : m_samples) {
        if (sample->m_voice != nullptr)
            sample->m_voice->stop(); // MA 0x000301e0
        if (sample->m_stream != nullptr) {
            // A fade only when it is greater than 0 (a NaN stops at once).
            if (sample->m_fadeSeconds > 0.0f)
                sample->m_stream->fadeTo(0, sample->m_fadeSeconds, true); // slot 9 (+0x24)
            else
                sample->m_stream->stop(); // slot 7 (+0x1c)
        }
    }
}

// MA 0x00182f70 (OpenMA: RemoveSample)
bool EventInstance::removeSample(ChatterSample* sample) {
    const auto it = std::find(m_samples.begin(), m_samples.end(), sample);
    if (it == m_samples.end())
        return false;
    m_samples.erase(it);
    return true;
}

// MA 0x00182ff0 (OpenMA: ClearSamples)
void EventInstance::clearSamples() {
    for (ChatterSample* sample : m_samples) {
        if (sample->m_voice != nullptr)
            sample->m_voice->detachObserver(sample); // slot 2
        if (sample->m_stream != nullptr)
            sample->m_stream->detachObserver(sample);
        delete sample;
    }
    m_samples.clear();
}

// MA 0x00183240 EventInstance::AddSample
void EventInstance::addSample(ChatterSample* sample) {
    m_samples.push_back(sample);
}

// MA 0x001832a0 EventInstance::PlayWav. The voice kinds (SoundMgr): 1 2D,
// 2 3D, 3 the 3D mix voice an entity's sounds are routed into.
bool EventInstance::playWav(ChatterObjWav* wav) {
    if (wav == nullptr)
        return false;
    World& world = World::get();           // MA 0x000cb000
    SoundMgr* sound = world.soundMgr();    // +0x10 (MA 0x00071680)
    const std::string& path = wav->path(); // the C string at +0x48
    if (sound == nullptr || path.empty())
        return false;

    ChatterSample* sample = ChatterSample::create(this); // MA 0x00182c40, 0x00182e20
    sample->m_wav = wav;
    SoundVoice* mixVoice = nullptr;
    engine::MoeEntity* owner = nullptr;
    // The event the wave belongs to: its parent, or the instance's event when
    // the parent is not an event.
    ChatterObjEvent* event = nullptr;
    if (DBNode* parent = wav->parent();
        parent != nullptr && parent->isKindOf(ChatterObjEvent::staticClassId()))
        event = static_cast<ChatterObjEvent*>(parent);
    else
        event = m_event;
    // Whether the owner is a player's vehicle (its parent is exactly an
    // MAPlayer): such a sound is heard head-locked.
    bool playersVehicle = false;
    if (m_ownerUid != 0 && world.levelLibrary() != nullptr) {
        if (engine::MoeEntity* entity = world.levelLibrary()->findByUid(m_ownerUid, true);
            entity != nullptr) {
            // The original asks whether it is an MACorporal and ignores the answer.
            owner = entity;
            if (entity->parent() != nullptr)
                playersVehicle = entity->parent()->isExactly(engine::classId("MAPlayer"));
        }
    }

    if (wav->source() == ChatterObjWav::kStreamFromDisk) {
        engine::SoundStream* stream = nullptr;
        if (!sound->createStream(path, wav->volumeType(), &stream)) { // MA 0x0002ede0
            delete sample;                                            // OpenMA: the original leaks the sample
            return false;
        }
        sample->m_stream = stream;
        if (event->classId() == ChatterObjectMusicEvent::staticClassId()) // slot 2
            sample->m_fadeSeconds =
                static_cast<ChatterObjectMusicEvent*>(event)->fadeSeconds(); // MA 0x00180080
        sample->m_volume = event->volume();                                  // MA 0x00180620
        sample->m_looping = wav->looping();
        stream->fadeTo(sample->m_volume, 0.0f, false); // slot 9: at once
        stream->attachObserver(sample);                // slot 1
        addSample(sample);
        // The original returns false here although the sample plays, and the
        // wave's Start Time is not used for a stream.
        return false;
    }
    if (wav->source() != ChatterObjWav::kResidentInMemory) {
        delete sample; // OpenMA: the original leaks the sample
        return false;
    }

    // The nearest 3D Mix event from the instance's event up: with an owner,
    // the owner's mix voice (+0xc4), made the first time.
    for (DBNode* node = m_event; node != nullptr; node = node->parent()) {
        if (!node->isKindOf(ChatterObject3DMixEvent::staticClassId()))
            continue;
        auto* mixEvent = static_cast<ChatterObjEvent*>(node);
        // OpenMA: the original reads +0xc4 of the owner whatever its class; an
        // owner that is no corporal has no mix voice here (no event of the
        // retail data is a 3D Mix event).
        MACorporal* corporal = asCorporal(owner);
        if (corporal != nullptr && ChatterBox::voiceTypeForEvent(mixEvent) == SoundMgr::kVoiceMix) {
            mixVoice = corporal->mixVoice();
            if (mixVoice == nullptr &&
                sound->playSample(nullptr, SoundMgr::kVolumeSfx, ChatterBox::voiceTypeForEvent(mixEvent),
                                  ChatterObjEvent::kPriorityDedicated, &mixVoice)) {
                corporal->setMixVoice(mixVoice);
                mixVoice->setMaxDistance(mixEvent->maxDistance()); // MA 0x00030800
                mixVoice->setMinDistance(mixEvent->minDistance()); // MA 0x000307a0
                mixVoice->setVolume(mixEvent->volume());
                if (ChatterBox::voiceTypeForEvent(mixEvent) == SoundMgr::kVoiceMix && playersVehicle)
                    mixVoice->set3DMode(0); // MA 0x000302c0: off, heard head-locked
            }
        }
        break;
    }

    std::int32_t voiceType = ChatterBox::voiceTypeForEvent(m_event); // MA 0x00182de0
    // A 3D sound of a player's vehicle without a mix voice, and any LFE wave,
    // play as 2D voices.
    bool headLocked = false;
    if ((playersVehicle && mixVoice == nullptr && voiceType == SoundMgr::kVoice3D) || wav->lfe()) {
        if (!wav->lfe())
            headLocked = true;
        voiceType = SoundMgr::kVoice2D;
    }
    if (!sound->playSample(path.c_str(), wav->volumeType(), voiceType, event->priority(), &sample->m_voice) ||
        sample->m_voice == nullptr) { // MA 0x0002f610
        delete sample;
        return false;
    }
    SoundVoice* voice = sample->m_voice;
    voice->attachObserver(sample); // slot 1
    sample->m_volume = event->volume();
    // The headroom in millibels: FMUL -100.0f (0x002fca24), _ftol2.
    voice->setHeadroom(
        ftol32(static_cast<X87>(event->headroom()) * static_cast<X87>(-100.0f))); // MA 0x000304c0

    bool routed = false;
    if (mixVoice != nullptr) {
        if (voiceType == SoundMgr::kVoice2D) {
            // Routed into the owner's mix voice, which is positioned instead.
            voice->setVolume(sample->m_volume);                             // MA 0x00030610
            voice->setMasterVolume(sound->masterVolume(wav->volumeType())); // MA 0x0002e6e0, 0x00030690
            voice->setOutputMixVoice(mixVoice);                             // MA 0x00030740
            routed = true;
        }
    } else if (voiceType == SoundMgr::kVoice2D) {
        // The six speaker levels: front left, front right, centre, LFE, back
        // left, back right.
        std::int32_t fl = 0, fr = 0, c = 0, lfe = 0, bl = 0, br = 0;
        if (headLocked) {
            fl = fr = 0xffff;
            c = bl = br = 0x1999;
        } else if (wav->lfe()) {
            if (sound->digitalOutput()) { // SoundMgr +0x98
                lfe = 0xffff;
            } else {
                fl = fr = 0xcccc;
            }
            voice->enableManualAttenuation(); // MA 0x0002fff0
        } else {
            // MA 0x0017f570 GetMixLevels on the wave's event, whatever its
            // kind: the five floats at +0x64..+0x74. A 3D or 3D Mix event has
            // its cones, outside volume and factors there, read as the levels
            // as the original does. OpenMA: a generic or music event is
            // smaller (the original reads past its end) and gets the 2D
            // defaults; the retail test finds no such wave.
            ChatterObject2DEvent::MixLevels m;
            if (event->isKindOf(ChatterObject2DEvent::staticClassId())) {
                m = static_cast<ChatterObject2DEvent*>(event)->mixLevels();
            } else if (event->isKindOf(ChatterObject3DEvent::staticClassId()) ||
                       event->isKindOf(ChatterObject3DMixEvent::staticClassId())) {
                const Chatter3DParameters& p =
                    event->isKindOf(ChatterObject3DEvent::staticClassId())
                        ? static_cast<const ChatterObject3DEvent*>(event)->parameters()
                        : static_cast<const ChatterObject3DMixEvent*>(event)->parameters();
                m = ChatterObject2DEvent::mixLevelsOf(p.insideCone, p.outsideCone, p.outsideVolume,
                                                      p.distanceFactor, p.dopplerFactor);
            } else {
                m = ChatterObject2DEvent::mixLevelsOf(100.0f, 100.0f, 100.0f, 100.0f, 100.0f);
            }
            fl = m.left;
            fr = m.right;
            c = m.center;
            bl = m.rearLeft;
            br = m.rearRight;
        }
        voice->setMixBinLevels(fl, fr, c, lfe, bl, br); // MA 0x000304f0
    }
    if (!routed) {
        voice->setMasterVolume(sound->masterVolume(wav->volumeType()));
        voice->setVolume(sample->m_volume);
        voice->setMaxDistance(event->maxDistance());
        voice->setMinDistance(event->minDistance());
    }
    sample->m_looping = wav->looping();
    sample->m_startDelay = wav->startTime();
    addSample(sample);
    return true;
}

// MA 0x00183750 EventInstance::StartChildren
void EventInstance::startChildren(DBNode* node, bool randomSelect) {
    const std::uint32_t wavId = ChatterObjWav::staticClassId();
    const std::uint32_t eventId = ChatterObjEvent::staticClassId();
    while (randomSelect) {
        int count = 0;
        for (DBNode* c = node->child(); c != nullptr; c = c->sibling()) {
            if (c->isKindOf(wavId) || c->isKindOf(eventId))
                ++count;
        }
        if (count == 0)
            return;
        // The C runtime's rand() (MA 0x001d2934), the process's one stream.
        const int pick = crtRand().next() % count;
        DBNode* chosen = nullptr;
        bool isWav = false;
        bool isEvent = false;
        int index = 0;
        for (DBNode* c = node->child(); c != nullptr; c = c->sibling()) {
            isWav = c->isKindOf(wavId);
            isEvent = c->isKindOf(eventId);
            if (isEvent || isWav) {
                if (index == pick) {
                    chosen = c;
                    break;
                }
                ++index;
            }
        }
        if (chosen == nullptr)
            return;
        if (isWav) {
            playWav(static_cast<ChatterObjWav*>(chosen));
            return;
        }
        if (!isEvent)
            return;
        node = chosen;
        randomSelect = static_cast<ChatterObjEvent*>(chosen)->randomSelect();
    }
    for (DBNode* c = node->child(); c != nullptr; c = c->sibling()) {
        if (c->isKindOf(wavId))
            playWav(static_cast<ChatterObjWav*>(c));
        else if (c->isKindOf(eventId))
            startChildren(c, static_cast<ChatterObjEvent*>(c)->randomSelect());
    }
}

// MA 0x00183880 EventInstance::Update. The list is walked by index (the
// original walks a pointer into the vector, re-reading its end): a sample
// that ends is erased at its place and the walk stays there; waves started
// meanwhile are appended and visited in the same walk.
bool EventInstance::update() {
    const float now = static_cast<float>(engine::gameTimer().gameTime()); // 0x364610 as a float
    World& world = World::get();
    SoundMgr* sound = world.soundMgr();
    // OpenMA: the sample stopped last because its owner is gone. The original
    // visits it again at once; a sample that has not started yet then takes
    // the same path forever (the console hangs). The port moves on instead.
    const ChatterSample* stoppedForOwner = nullptr;
    std::size_t i = 0;
    while (i < m_samples.size()) {
        ChatterSample* sample = m_samples[i];
        SoundVoice* voice = sample->m_voice;
        engine::SoundStream* stream = sample->m_stream;
        bool startedNow = false;
        if (!sample->m_started &&
            static_cast<X87>(now) - static_cast<X87>(m_startTime) >= static_cast<X87>(sample->m_startDelay)) {
            sample->m_started = true;
            startedNow = true;
        }
        bool playing = false;
        if (voice != nullptr)
            playing = voice->isPlaying(); // MA 0x00030240
        if (stream != nullptr)
            playing = stream->isPlaying(); // slot 17 (+0x44)
        if (!playing) {
            bool paused = false;
            if (voice != nullptr)
                paused = voice->isPaused(); // MA 0x00030280
            if (stream != nullptr)
                paused = stream->isPaused(); // slot 16 (+0x40)
            if (!paused && sample->m_started && !startedNow) {
                // The sample ended: the ducking of an Auto Mute event undone,
                // the sample let go, and the wave's own waves started.
                ChatterObjWav* wav = sample->m_wav;
                DBNode* firstChild = wav->child();
                if (m_event->autoMute() && sound != nullptr)
                    sound->unduckAll(); // MA 0x0002e540
                if (voice != nullptr)
                    voice->detachObserver(sample);
                if (stream != nullptr)
                    stream->detachObserver(sample);
                delete sample;
                m_samples.erase(m_samples.begin() + static_cast<std::ptrdiff_t>(i)); // MA 0x001adff0
                stoppedForOwner = nullptr;
                if (firstChild != nullptr && firstChild->isKindOf(ChatterObjWav::staticClassId()))
                    startChildren(wav, false);
                continue;
            }
        }

        if (voice != nullptr) {
            Vec3 position;
            Vec3 velocity;
            if (m_listenerRelative) {
                sound->getListenerPosition(&position); // MA 0x0002d820
                sound->getListenerVelocity(&velocity); // MA 0x0002d850
            } else if (m_ownerUid == 0) {
                position = m_position;
            } else if (engine::MoeEntityLibrary* library = world.levelLibrary(); library != nullptr) {
                MACorporal* corporal = asCorporal(library->findByUid(m_ownerUid, true)); // MA 0x0006bf50
                if (corporal == nullptr) {
                    // The owner is gone: the sample is stopped and visited again.
                    voice->stop();
                    if (stream != nullptr) {
                        if (sample->m_fadeSeconds > 0.0f)
                            stream->fadeTo(0, sample->m_fadeSeconds, true);
                        else
                            stream->stop();
                    }
                    if (stoppedForOwner == sample)
                        ++i; // OpenMA: see above
                    stoppedForOwner = sample;
                    continue;
                }
                SoundVoice* mixVoice = corporal->mixVoice(); // +0xc4
                if (engine::SceneNode* node = corporal->sceneNode(); node == nullptr)
                    position = corporal->position(); // MA 0x000e7700
                else
                    position = node->worldPosition();                                        // MA 0x0004c900
                if (engine::MoePhysicsBody* body = corporal->physicsBody(); body != nullptr) // MA 0x000e5e30
                    velocity = body->state().velocity; // the body's current motion state (+0x48), +0x0c
                if (mixVoice != nullptr) {
                    mixVoice->setPosition(position); // MA 0x00030900
                    mixVoice->setVelocity(velocity); // MA 0x00030860
                }
            }
            // (No level library: the original's position is left unset; the
            // port's is zero.)
            voice->setPosition(position);
            voice->setVelocity(velocity);
        }
        if (startedNow) {
            if (m_event->autoMute() && sound != nullptr) {
                sound->duckAll(); // MA 0x0002e4b0
                if (voice != nullptr)
                    voice->unduck(); // MA 0x00030cd0
                if (stream != nullptr)
                    stream->duck(false); // slot 14 (+0x38)
            }
            sample->start(); // MA 0x00182ca0
        }
        m_event->onSampleUpdate(this, 0, true); // slot 12 (+0x30)
        ++i;
    }

    if (m_maxDuration == 0.0f)
        return m_samples.empty();
    // The game time as a double here.
    if (engine::gameTimer().gameTime() - static_cast<X87>(m_startTime) > static_cast<X87>(m_maxDuration))
        return true;
    return m_samples.empty();
}

} // namespace ma::game
