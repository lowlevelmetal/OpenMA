#pragma once

// The engine's subject/observer pair (local/re/maps/scene.md 2.1).
//
// A Subject keeps a list of observers and tells each of them about an event.
// Every SceneNode is one (at +0x14): the scene manager observes the root's
// children to keep its spatial database and camera list in step with the
// tree. The sound voices and streams of unit E02 derive from it as well.

#include <cstdint>
#include <list>

namespace ma::engine {

class Subject;

// The events a SceneNode reports to its observers.
enum class SceneEvent : std::int32_t {
    Added = 0,     // attached to the root (RootNode::InsertChildRaw)
    Removed = 1,   // detached from the root (RootNode::RemoveChildRaw)
    Destroyed = 2, // SceneNode::~SceneNode
    Moved = 3,     // a dynamic root child moved (SceneNode::UpdateTransforms)
};

// The observer interface, vtable 0x2ebde4 (also the scene-node observer of
// MACorporal at +0x98 and MAModSubObject at +0xc4).
class SceneObserver {
public:
    // slot 0 MA 0x00051ff0 SceneObserver::`scalar deleting dtor' (the body,
    // MA 0x0018d8c0, only restores the vtable)
    virtual ~SceneObserver() = default;
    // slot 1 (_purecall in the base)
    virtual bool notify(Subject* subject, std::int32_t event) = 0;

protected:
    SceneObserver() = default;
    SceneObserver(const SceneObserver&) = default;
    SceneObserver& operator=(const SceneObserver&) = default;
};

// vtable 0x31a9f4 (4 slots).
class Subject {
public:
    // MA 0x00203180 Subject::Subject
    Subject() = default;
    // slot 0 MA 0x002031e0 (deleting), MA 0x002031b0 Subject::~Subject
    virtual ~Subject() = default;
    Subject(const Subject&) = delete;
    Subject& operator=(const Subject&) = delete;

    // slot 1 MA 0x00035d90 (an /OPT:ICF body shared with other list
    // owners): appends the observer, also when it is already listed.
    virtual bool attachObserver(SceneObserver* observer);
    // slot 2 MA 0x002031c0 Subject::Detach: removes every entry of the
    // observer (std::list::remove).
    virtual bool detachObserver(SceneObserver* observer);
    // slot 3 MA 0x00203110 Subject::NotifyAll: observer->notify(this, event)
    // for each observer in list order (the next entry is read before the
    // call, so an observer may detach itself).
    virtual bool notifyObservers(std::int32_t event);

    // OpenMA
    const std::list<SceneObserver*>& observers() const { return m_observers; }

private:
    std::list<SceneObserver*> m_observers; // +0x04
};

} // namespace ma::engine
