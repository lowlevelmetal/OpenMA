#pragma once

// The two interfaces every Moe entity carries beside its primary vtable
// (local/re/maps/vtables.md 5.3, objects.md 6.1): the property interface at
// +0x20 and the message receiver at +0x24. MoeSystem derives from the
// message receiver too (it is its first base), so messages can be addressed
// to the system as well as to entities.
//
// The original's interfaces have no destructor slot; the port gives them a
// protected non-virtual destructor (objects are destroyed through the class
// that derives from them).

namespace ma::moe {
class PropertyBag;
} // namespace ma::moe

namespace ma::engine {

class MoeMsg;

// MA vtable 0x002eda14 (Class_2eda14, 2 slots): the property interface. Its
// own two slots are the shared "return true" stub 0x00071750, so a class that
// overrides neither saves and loads nothing.
class MoePropertyInterface {
public:
    MoePropertyInterface(const MoePropertyInterface&) = delete;
    MoePropertyInterface& operator=(const MoePropertyInterface&) = delete;

    // slot 0 (+0x00) SaveProperties(bag): MA 0x00071750 (returns true)
    virtual bool saveProperties(moe::PropertyBag& bag);
    // slot 1 (+0x04) LoadProperties(bag): MA 0x00071750 (returns true). Every
    // class's LoadProperties reads each key with the field's current value as
    // the default, so a missing key keeps the constructor's value.
    virtual bool loadProperties(const moe::PropertyBag& bag);

protected:
    // MA 0x00071730 (stores the vtable 0x2eda14), MA 0x00071740 (the same, as
    // the destructor of the sub-object).
    MoePropertyInterface() = default;
    ~MoePropertyInterface() = default;
};

// MA vtable 0x002ed8d4 (Class_2ed8d4, 2 slots, both _purecall): the message
// receiver. MoeMsg +0x10 points at it; MoeMsgQueue::DispatchOne (0x0006f2f0)
// delivers a message only when slot 1 answers true.
class MoeMsgReceiver {
public:
    MoeMsgReceiver(const MoeMsgReceiver&) = delete;
    MoeMsgReceiver& operator=(const MoeMsgReceiver&) = delete;

    // slot 0 (+0x00) HandleMessage(msg)
    virtual void handleMessage(MoeMsg& msg) = 0;
    // slot 1 (+0x04) IsExecuteEnabled()
    virtual bool isExecuteEnabled() const = 0;

protected:
    // MA 0x0006ef90 (stores the vtable 0x2ed8d4), MA 0x0006efa0 (the same, as
    // the destructor of the sub-object).
    MoeMsgReceiver() = default;
    ~MoeMsgReceiver() = default;
};

} // namespace ma::engine
