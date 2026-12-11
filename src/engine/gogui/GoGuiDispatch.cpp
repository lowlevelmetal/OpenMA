#include "engine/gogui/GoGuiDispatch.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"

#include <algorithm>

namespace ma::engine {

namespace {

// The background form (0x003684f0).
GoGuiForm*& backgroundFormSlot() {
    static GoGuiForm* form = nullptr;
    return form;
}

// The distance between the centres `a` and `b` as MA 0x00068ee0 computes it
// (`b` minus `a`, the z square first, the sum rounded to float for
// Math::SqrtClamped). The caller passes what the two GetCenter calls
// returned, which is one shared vector.
X87 centreDistance(const Vec3& a, const Vec3& b) {
    const X87 dx = static_cast<X87>(b.x) - a.x;
    const X87 dy = static_cast<X87>(b.y) - a.y;
    const X87 dz = static_cast<X87>(b.z) - a.z;
    return math::sqrtClamped(static_cast<float>((dz * dz + dy * dy) + dx * dx));
}

} // namespace

// MA 0x00069240 GoGuiDispatch::ctor
GoGuiDispatch::GoGuiDispatch() = default;

// MA 0x00069280 GoGuiDispatch::dtor, MA 0x00069310 GoGuiDispatch::ScalarDeletingDtor
GoGuiDispatch::~GoGuiDispatch() {
    m_forms.clear();
    m_focus = nullptr;
    m_pressed = nullptr;
}

// MA 0x000692d0 GoGuiDispatch::Create
std::unique_ptr<RuntimeObj> GoGuiDispatch::create() {
    return std::make_unique<GoGuiDispatch>();
}

std::uint32_t GoGuiDispatch::staticClassId() {
    static const std::uint32_t id = engine::classId("GoGuiDispatch");
    return id;
}

// MA 0x00068cb0 GoGuiDispatch::GetRuntimeClass
const moe::ClassInfo& GoGuiDispatch::runtimeClass() const {
    static const moe::ClassInfo& info = runtimeClassNamed("GoGuiDispatch");
    return info;
}

// MA 0x00068cd0 GoGuiDispatch::Process
std::uint32_t GoGuiDispatch::process() {
    return update();
}

// MA 0x00068e30 GoGuiDispatch::Update
std::uint32_t GoGuiDispatch::update() {
    if (m_showBackground && backgroundForm())
        updateForm(backgroundForm());
    // The original walks begin..end with end read each time.
    for (std::size_t i = 0; i < m_forms.size(); ++i) {
        if (const std::uint32_t command = updateForm(m_forms[i]); command != kCommandNone)
            return command;
    }
    return kCommandNone;
}

// MA 0x00068cc0 GoGuiDispatch::Render
void GoGuiDispatch::render() {
    renderUnderlay();
}

// MA 0x00068df0 GoGuiDispatch::RenderUnderlay
void GoGuiDispatch::renderUnderlay() {
    if (m_showBackground && backgroundForm())
        renderForm(backgroundForm());
    for (std::size_t i = 0; i < m_forms.size(); ++i)
        renderForm(m_forms[i]);
}

// MA 0x00068ce0 GoGuiDispatch::SetFocus (assembly read)
void GoGuiDispatch::setFocus(GoGuiComponent* component, int arg) {
    if (component == m_focus) {
        if (component && component->state() != GoGuiComponent::kStateFocused)
            component->setState(GoGuiComponent::kStateFocused);
        return;
    }
    if (m_focus) {
        m_focus->setState(GoGuiComponent::kStateNormal);
        m_focus->onUnfocus(arg);
    }
    if (component) {
        component->setState(GoGuiComponent::kStateFocused);
        component->onFocus(arg);
    }
    // The old focus is read again here.
    onFocusChanged(m_focus, component);
    m_focus = component;
}

// MA 0x00068d50 GoGuiDispatch::ClearPressed
void GoGuiDispatch::clearPressed() {
    if (!m_pressed)
        return;
    if (m_focus == m_pressed)
        m_pressed->setState(GoGuiComponent::kStateFocused);
    else
        m_pressed->setState(GoGuiComponent::kStateNormal);
    m_pressed = nullptr;
}

// MA 0x00068d80 GoGuiDispatch::SetPressed
bool GoGuiDispatch::setPressed(GoGuiComponent* component) {
    if (m_pressed)
        return false;
    if (!component)
        return false; // OpenMA: the original makes a null component pressed and faults
    setFocus(component, 0);
    component->setState(GoGuiComponent::kStatePressed);
    m_pressed = component;
    return true;
}

// MA 0x00068e70 GoGuiDispatch::FocusFirstComponent
bool GoGuiDispatch::focusFirstComponent() {
    for (std::size_t i = 0; i < m_forms.size(); ++i) {
        GoGuiForm* form = m_forms[i];
        if (!form->isEnabled() || !form->isVisible())
            continue;
        GoGuiComponent* first = form->findFirstButton();
        if (first && first->isVisible() && first->isButton() &&
            first->state() != GoGuiComponent::kStateDisabled) {
            setFocus(first, 0);
            return true;
        }
    }
    return false;
}

namespace {

// OpenMA: the components of `node`'s subtree under `point` as the form's draw walk reaches them (a
// component's children only while it is visible), appended in drawing order.
void collectHits(DBNode* node, const Vec2& point, std::vector<GoGuiComponent*>& out) {
    for (; node != nullptr; node = node->sibling()) {
        GoGuiComponent* c = GoGuiComponent::fromNode(node);
        if (c == nullptr || !c->isVisible())
            continue;
        if (c->hitTest(point, false) == GoGuiComponent::kHitInside)
            out.push_back(c);
        collectHits(node->child(), point, out);
    }
}

void collectFormHits(const GoGuiForm* form, const Vec2& point, std::vector<GoGuiComponent*>& out) {
    if (form == nullptr || !form->isVisible() || form->root() == nullptr)
        return;
    DBNode* root = form->root();
    GoGuiComponent* c = GoGuiComponent::fromNode(root);
    if (c != nullptr && !c->isVisible())
        return;
    if (c != nullptr && c->hitTest(point, false) == GoGuiComponent::kHitInside)
        out.push_back(c);
    collectHits(root->child(), point, out);
}

} // namespace

std::vector<GoGuiComponent*> GoGuiDispatch::componentsAt(const Vec2& point) const {
    std::vector<GoGuiComponent*> out;
    if (m_showBackground)
        collectFormHits(backgroundForm(), point, out);
    for (const GoGuiForm* form : m_forms)
        collectFormHits(form, point, out);
    return out;
}

GoGuiComponent* GoGuiDispatch::buttonAt(const Vec2& point) const {
    std::vector<GoGuiComponent*> hits;
    for (const GoGuiForm* form : m_forms)
        if (form->isEnabled())
            collectFormHits(form, point, hits);
    for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
        GoGuiComponent* c = *it;
        if (c->isButton() && c->isEnabled() && c->state() != GoGuiComponent::kStateDisabled)
            return c;
    }
    return nullptr;
}

// MA 0x00068ee0 GoGuiDispatch::FindComponentInDirection (assembly read)
GoGuiComponent* GoGuiDispatch::findComponentInDirection(GoGuiComponent* from, const Vec3& direction) {
    GoGuiComponent* best = nullptr;
    float bestDistance = 0.0f;
    for (std::size_t i = 0; i < m_forms.size(); ++i) {
        GoGuiForm* form = m_forms[i];
        if (!form->isEnabled() || !form->isVisible())
            continue;
        if (!best) {
            best = form->findComponentInDirection(from, direction);
            if (best) {
                // Both references are the one shared centre (slot 16).
                const Vec3& a = from->center();
                const Vec3& b = best->center();
                bestDistance = static_cast<float>(centreDistance(a, b));
            }
        } else if (GoGuiComponent* hit = form->findComponentInDirection(from, direction)) {
            const Vec3& a = best->center();
            const Vec3& b = hit->center();
            // FCOM and `test ah, 5 / jp`: replaced only when ordered less.
            if (const X87 distance = centreDistance(a, b); distance < bestDistance) {
                bestDistance = static_cast<float>(distance);
                best = hit;
            }
        }
    }
    return best;
}

// MA 0x00069330 GoGuiDispatch::AddForm (named AttachForm before)
GoGuiForm* GoGuiDispatch::addForm(GoGuiForm* form) {
    if (!form)
        return nullptr;
    form->setDispatch(this);
    m_forms.push_back(form);
    return form;
}

// MA 0x00069020 GoGuiDispatch::RemoveForm (named AddForm before)
void GoGuiDispatch::removeForm(GoGuiForm* form) {
    if (!form)
        return;
    const auto it = std::find(m_forms.begin(), m_forms.end(), form);
    if (it != m_forms.end())
        m_forms.erase(it);
}

// MA 0x00069070 GoGuiDispatch::RemoveAllForms
void GoGuiDispatch::removeAllForms() {
    m_forms.clear();
    m_focus = nullptr;
    m_pressed = nullptr;
}

// MA 0x000693c0 GoGuiDispatch::EnumSystemCommands
void GoGuiDispatch::enumSystemCommands(const ChoiceFn& choice) {
    choice("(None)", kCommandNone);
    choice("<Accept>", kCommandAccept);
    choice("<Reject>", kCommandReject);
    choice("<Select>", kCommandSelect);
    choice("<Game>", kCommandGame);
    choice("<Front End>", kCommandFrontEnd);
    choice("<Close Form>", kCommandCloseForm);
}

// MA 0x00069440 GoGuiDispatch::EnumDispatchClasses
void GoGuiDispatch::enumDispatchClasses(const ChoiceFn& choice) {
    // MA 0x0001d100 ClassRegistry::First walks the list newest first.
    for (const RegisteredClass& cls : registry().newestFirst(moe::ClassFamily::Runtime)) {
        const RuntimeFactory factory = registry().runtimeFactory(cls.info->id);
        if (!factory)
            continue; // OpenMA: a class not ported yet
        const std::unique_ptr<RuntimeObj> object = factory();
        if (!object)
            continue;
        // RuntimeObj::IsKindOf, and MA 0x0001cfd0 RuntimeObj::IsClass for the
        // exact class.
        if (object->isKindOf(staticClassId()) && object->classId() != staticClassId())
            choice(static_cast<const GoGuiDispatch*>(object.get())->description(), cls.info->id);
    }
}

GoGuiForm* GoGuiDispatch::backgroundForm() {
    return backgroundFormSlot();
}

void GoGuiDispatch::setBackgroundForm(GoGuiForm* form) {
    backgroundFormSlot() = form;
}

// MA 0x00068dd0
void GoGuiDispatch::destroyBackgroundForm() {
    GoGuiForm*& form = backgroundFormSlot();
    if (form) {
        delete form;
        form = nullptr;
    }
}

} // namespace ma::engine
