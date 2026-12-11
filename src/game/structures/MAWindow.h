#pragma once

// MAWindow (MoeClassInfo 0x0034c898, 0x90 bytes, vtables 0x00303b48 /
// 0x00303b3c at +0x20 / 0x00303b34 at +0x24; unit G20): a "Window
// Definition", a named window type and the mesh it shows. No retail level
// stores one; the World's constructor makes one (and deletes it at once) to
// warm its class up.
//
// Slots kept: 0, 5, 6, 12, 15, 19 MoeEntity's; 2 MA 0x00070e90, 3 MA
// 0x00070d30, 7 MA 0x00127c00 and 11 MA 0x00011690 (MoeEntity's behaviour);
// the receiver's slot 0 MA 0x00127bf0 (MoeEntity's HandleMessage) and slot 1
// MA 0x0006dcc0. Slots 16-18 (MA 0x00123270, 0x00123550, 0x00123340) are
// the editor's.

#include "engine/moe/MoeEntity.h"

#include <memory>
#include <string>

namespace ma::engine {
class mgMesh;
}

namespace ma::game {

class MAWindow : public engine::MoeEntity {
public:
    // MA 0x00123390 MAWindow::MAWindow: two empty strings, no mesh.
    MAWindow();
    // MA 0x00123480 MAWindow::Create (0x90 bytes from the "Moe\MoeEntity" heap
    // in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00123530 (the scalar deleting destructor), MA
    // 0x00123410 (the destructor: the strings, then MoeEntity's; the mesh is
    // released by OnRemove only).
    ~MAWindow() override;
    // slot 4 (+0x10) MA 0x00123260: "Window Definition".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x001232f0 (unnamed; OpenMA: MAWindow::Activate):
    // MoeEntity's; then, with a mesh name, the mesh found through the World's
    // renderer (slot 9, FindMesh). False when either fails (the mesh pointer
    // cleared).
    bool activate() override;
    // slot 10 (+0x28) MA 0x00123230 (unnamed; OpenMA: MAWindow::OnRemove):
    // the mesh released, then MoeEntity's (a no-op).
    void onRemove() override;
    // slot 14 (+0x38) MA 0x001235f0 (unnamed; OpenMA: MAWindow::CopyFrom):
    // without keepIdentity the two strings, then MoeEntity's. (The original
    // asks IsKindOf(MAWindow), ignores the answer and reads the strings
    // whatever src is; OpenMA copies them from an MAWindow only.)
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00123220 MAWindow::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0 MA 0x00123660 MAWindow::SaveProperties: WindowDefine and
    // MeshName (strings), then MoeEntity's (true).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1 MA 0x00123790 MAWindow::LoadProperties: both strings, each
    // with "" as its default, then MoeEntity's (true).
    bool loadProperties(const moe::PropertyBag& bag) override;

    const std::string& windowDefine() const { return m_windowDefine; }
    const std::string& meshName() const { return m_meshName; }
    engine::mgMesh* mesh() const { return m_mesh; }

private:
    std::string m_windowDefine;       // +0x74 WindowDefine
    std::string m_meshName;           // +0x80 MeshName
    engine::mgMesh* m_mesh = nullptr; // +0x8c (a reference held)
};

} // namespace ma::game
