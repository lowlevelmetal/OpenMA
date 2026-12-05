// Every distinct GoGui form of the retail data (.ggf) loads into a GoGuiForm
// with its components made by class id through the registry (unit E14's
// classes; the MA component classes of later units stand in as plain
// GoGuiComponents), and the component trees match the census
// (local/re/maps/census.md 4.7: 107 files, 2,003 objects, one object of an
// unregistered class in TacticalMap.ggf). Each form's first object is its
// root component, the only one of the form; the update and draw walks and
// the searches run over every form. With OPENMA_DEBUG_GOGUI_DUMP set to a
// file path the trees (class, description, children) are written there for
// comparison with the local reference dumps.
#include "GoGuiTestSupport.h"
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "moe/ClassRegistry.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <format>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::test;

namespace {

// A form that makes the registry's object for a class E14 ports and a plain
// GoGuiComponent for any other, as a stand-in; it remembers the class ids it
// was asked for, in record order.
struct RetailForm : GoGuiForm {
    std::vector<std::uint32_t> classIds;
    std::unique_ptr<RuntimeObj> instantiate(std::uint32_t classId) override {
        classIds.push_back(classId);
        if (std::unique_ptr<RuntimeObj> made = GoGuiForm::instantiate(classId))
            return made;
        return std::make_unique<GoGuiComponent>();
    }
};

struct StreamFile {
    std::string name;
    std::vector<std::byte> data;
};

std::vector<StreamFile> distinctForms() {
    std::vector<StreamFile> out;
    const vfs::GameSource* source = ma::test::gameSource();
    if (!source || !source->files)
        return out;
    std::vector<std::string> archives;
    for (const std::string& p : vfs::packagePaths(*source->files))
        archives.push_back(p.substr(3));
    std::ranges::sort(
        archives, [](const std::string& a, const std::string& b) { return str::lower(a) < str::lower(b); });
    std::set<std::tuple<std::uint32_t, std::uint32_t>> seen;
    for (const std::string& name : archives) {
        const auto archive = ma::test::gameArchive(name);
        if (!archive)
            continue;
        for (std::size_t i = 0; i < archive->entries().size(); ++i) {
            const auto& entry = archive->entries()[i];
            const std::string path = archive->entryPath(i);
            if (!str::lower(path).ends_with(".ggf"))
                continue;
            if (!seen.emplace(entry.crc, entry.size).second)
                continue;
            const auto file = archive->openEntry(entry);
            if (!file)
                continue;
            out.push_back({name + ":" + path, file->readAll()});
        }
    }
    return out;
}

std::string classNameOf(std::uint32_t id) {
    if (const auto name = moe::className(moe::ClassFamily::Runtime, id))
        return std::string(*name);
    return std::format("{:#010x}", id);
}

void dumpTree(std::ostream& out, const DBNode* node, int depth,
              const std::map<const DBNode*, std::uint32_t>& ids) {
    out << std::string(static_cast<std::size_t>(depth) * 2, ' ') << classNameOf(ids.at(node)) << " \""
        << node->description() << "\"\n";
    for (const DBNode* child = node->child(); child; child = child->sibling())
        dumpTree(out, child, depth + 1, ids);
}

} // namespace

TEST(RetailGoGui, EveryFormLoadsIntoComponents) {
    MA_REQUIRE_GAME_DATA();
    registerGoGui();
    std::map<std::uint32_t, int> classCounts;
    std::size_t files = 0, objects = 0, buttons = 0, formsWithButtons = 0;
    std::unique_ptr<std::ofstream> dump;
    if (const char* path = std::getenv("OPENMA_DEBUG_GOGUI_DUMP"))
        dump = std::make_unique<std::ofstream>(path);
    for (const StreamFile& f : distinctForms()) {
        SCOPED_TRACE(f.name);
        RetailForm form;
        SerializeObj* first = form.read(f.data);
        ASSERT_TRUE(first);
        form.setRoot(static_cast<DBNode*>(first)); // as MAGoGuiDispatch::LoadForm does
        ++files;
        // The class each record asked for, by node.
        ASSERT_EQ(form.classIds.size(), form.records().size());
        std::map<const DBNode*, std::uint32_t> ids;
        for (std::size_t i = 0; i < form.records().size(); ++i) {
            ids[static_cast<const DBNode*>(form.records()[i].object)] = form.classIds[i];
            ++classCounts[form.classIds[i]];
        }
        for (DBNode* n = form.firstNode(); n; n = n->nextNode()) {
            GoGuiComponent* c = GoGuiComponent::fromNode(n);
            ASSERT_TRUE(c);
            EXPECT_EQ(c->form(), &form);
            ++objects;
            buttons += c->isButton();
        }
        // The first object is the root, a GoGuiRootComponent, the only one.
        GoGuiComponent* root = form.rootComponent();
        ASSERT_TRUE(root);
        EXPECT_EQ(root->className(), "GoGuiRootComponent");
        EXPECT_EQ(root->parent(), nullptr);
        std::size_t roots = 0;
        for (DBNode* n = form.firstNode(); n; n = n->nextNode())
            roots += n->classId() == GoGuiRootComponent::staticClassId();
        EXPECT_EQ(roots, 1u);
        // The walks and searches run over the whole form.
        EXPECT_EQ(form.update(), 0u);
        form.render();
        if (GoGuiComponent* button = form.findFirstButton()) {
            ++formsWithButtons;
            EXPECT_TRUE(button->isButton());
            for (const Vec3& dir : {Vec3(1, 0, 0), Vec3(-1, 0, 0), Vec3(0, 1, 0), Vec3(0, -1, 0)}) {
                if (GoGuiComponent* next = form.findComponentInDirection(button, dir)) {
                    EXPECT_NE(next, button);
                    EXPECT_TRUE(next->isButton());
                }
            }
        }
        form.setVisible(false);
        EXPECT_FALSE(form.isVisible());
        if (dump) {
            *dump << f.name << "\n";
            dumpTree(*dump, root, 1, ids);
        }
    }
    EXPECT_EQ(files, 107u);
    EXPECT_EQ(objects, 2003u);
    EXPECT_EQ(classCounts[GoGuiRootComponent::staticClassId()], 107);
    EXPECT_GT(buttons, 0u);
    EXPECT_GT(formsWithButtons, 0u);
    // Every class is a GoGui component class, but the one unregistered id
    // of TacticalMap.ggf (once).
    for (const auto& [id, count] : classCounts) {
        if (!moe::findClass(moe::ClassFamily::Runtime, id)) {
            EXPECT_EQ(id, 0x94204817u);
            EXPECT_EQ(count, 1);
            continue;
        }
        EXPECT_TRUE(moe::isKindOf(moe::ClassFamily::Runtime, id, GoGuiComponent::staticClassId()))
            << classNameOf(id);
    }
    EXPECT_EQ(classCounts.count(0x94204817u), 1u);
}
