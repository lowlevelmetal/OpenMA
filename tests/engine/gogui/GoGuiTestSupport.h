#pragma once

// Shared set-up of the GoGui tests: the process registry with unit E14's
// factories, a log of events the test classes record, and .ggf-shaped
// DBNode streams built from records.

#include "core/Crc32.h"
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "moe/StreamBuilder.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ma::engine {
void registerE14(Registry& registry);
} // namespace ma::engine

namespace ma::engine::test {

// The process registry with E14's factories (what game::registerAll gives the
// engine; the engine's tests cannot call the game module).
inline void registerGoGui() {
    static const bool registered = [] {
        registerE14(registry());
        return true;
    }();
    (void)registered;
}

inline std::vector<std::string>& events() {
    static std::vector<std::string> log;
    return log;
}

// A component that records its updates, draws, focus and state changes by
// description.
struct RecordingComponent : GoGuiComponent {
    bool update() override {
        events().push_back("update " + description());
        return true;
    }
    bool render() override {
        events().push_back("render " + description());
        return true;
    }
    void onFocus(int arg) override {
        events().push_back("focus " + description() + " " + std::to_string(arg));
        GoGuiComponent::onFocus(arg);
    }
    void onUnfocus(int arg) override {
        events().push_back("unfocus " + description() + " " + std::to_string(arg));
        GoGuiComponent::onUnfocus(arg);
    }
    void onStateChanged(std::int32_t oldState, std::int32_t newState) override {
        events().push_back("state " + description() + " " + std::to_string(oldState) + "->" +
                           std::to_string(newState));
        GoGuiComponent::onStateChanged(oldState, newState);
    }
};

// One record of a test form: a component (or the root) with its stream id,
// links and a few attributes.
struct CompSpec {
    std::string name;
    std::uint32_t id;
    std::uint32_t parent = 0;
    std::uint32_t child = 0;
    std::uint32_t sibling = 0;
    bool root = false;
    std::int32_t x = 0, y = 0, width = 10, height = 10;
    bool button = false;
    std::uint32_t tabId = 0;
    std::uint32_t refId = 0;
};

inline moe::test::Bytes& u32Prop(moe::test::Bytes& b, std::string_view name, std::uint32_t v) {
    return moe::test::dbProp(b, moe::test::key(name), 4, 6).u32(v);
}
inline moe::test::Bytes& i32Prop(moe::test::Bytes& b, std::string_view name, std::int32_t v) {
    return moe::test::dbProp(b, moe::test::key(name), 4, 3).u32(static_cast<std::uint32_t>(v));
}

// A stream of type 0 (the .ggf files'), records in order.
inline std::vector<std::byte> makeForm(const std::vector<CompSpec>& specs) {
    using namespace moe::test;
    Bytes b;
    dbHeader(b, static_cast<std::uint32_t>(specs.size()), 0);
    for (const CompSpec& s : specs) {
        dbObject(b, crc32::hashString(s.root ? "GoGuiRootComponent" : "GoGuiComponent"), 13);
        dbProp(b, key("Description"), static_cast<std::uint32_t>(s.name.size()), 9).raw(s.name);
        u32Prop(b, "SerializeObj::ID", s.id);
        u32Prop(b, "CompParent", s.parent);
        u32Prop(b, "CompChild", s.child);
        u32Prop(b, "CompSibling", s.sibling);
        i32Prop(b, "ViewportX", s.x);
        i32Prop(b, "ViewportY", s.y);
        i32Prop(b, "ViewportWidth", s.width);
        i32Prop(b, "ViewportHeight", s.height);
        i32Prop(b, "IsButton", s.button ? 1 : 0);
        u32Prop(b, "tab_id", s.tabId);
        u32Prop(b, "ref_id", s.refId);
        dbProp(b, key("position"), 12, 11).f32(0).f32(0).f32(0);
    }
    return b.data();
}

// A form whose components (not its root) are RecordingComponents.
struct RecordingForm : GoGuiForm {
    std::unique_ptr<RuntimeObj> instantiate(std::uint32_t classId) override {
        if (classId == GoGuiComponent::staticClassId())
            return std::make_unique<RecordingComponent>();
        return GoGuiForm::instantiate(classId);
    }
    void onComponentRendered(GoGuiComponent* c) override { events().push_back("drawn " + c->description()); }
};

// A screen standing in for one of the game's (their classes are later
// units'): it takes the class of an MA screen and records Open, Close and its
// destruction.
struct TestScreen : GoGuiDispatch {
    explicit TestScreen(std::string_view name) : m_info(runtimeClassNamed(name)) {}
    ~TestScreen() override { events().push_back("delete " + std::string(m_info.name)); }
    const moe::ClassInfo& runtimeClass() const override { return m_info; }
    const char* description() const override { return m_info.name.data(); }
    void open() override { events().push_back("open " + std::string(m_info.name)); }
    void close() override { events().push_back("close " + std::string(m_info.name)); }
    const moe::ClassInfo& m_info;
};

// The screens the tests switch between, with factories in the process
// registry: MAMenuTitle, MAMenuMain and MAMenuOptions (MAMenuOptions is not
// kept on the back stack).
inline constexpr const char* kTestScreens[] = {"MAMenuTitle", "MAMenuMain", "MAMenuOptions"};
inline void registerTestScreens() {
    static const bool registered = [] {
        registerGoGui();
        registry().setFactory(
            classId("MAMenuTitle"),
            +[]() -> std::unique_ptr<RuntimeObj> { return std::make_unique<TestScreen>("MAMenuTitle"); });
        registry().setFactory(
            classId("MAMenuMain"),
            +[]() -> std::unique_ptr<RuntimeObj> { return std::make_unique<TestScreen>("MAMenuMain"); });
        registry().setFactory(
            classId("MAMenuOptions"), +[]() -> std::unique_ptr<RuntimeObj> {
                auto screen = std::make_unique<TestScreen>("MAMenuOptions");
                screen->setKeepOnBackStack(false);
                return screen;
            });
        return true;
    }();
    (void)registered;
}

// The component of a form by description.
inline GoGuiComponent* named(const GoGuiForm& form, std::string_view name) {
    for (DBNode* n = form.firstNode(); n; n = n->nextNode())
        if (n->description() == name)
            return GoGuiComponent::fromNode(n);
    return nullptr;
}

// Loads a form (its root set from the first object, as
// MAGoGuiDispatch::LoadForm does).
inline bool loadForm(GoGuiForm& form, const std::vector<CompSpec>& specs) {
    registerGoGui();
    SerializeObj* first = form.read(makeForm(specs));
    if (!first)
        return false;
    form.setRoot(static_cast<DBNode*>(first));
    return true;
}

} // namespace ma::engine::test
