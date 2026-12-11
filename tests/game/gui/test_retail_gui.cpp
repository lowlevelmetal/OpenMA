// Unit G34 against the retail data: every distinct GoGui form (.ggf) loads
// with the registry's factories, and every component of unit G34's classes
// is made as its own class, loads its attributes (the counts are the
// census's: units.json's data instances), initialises, updates and draws
// with the walks of its form, saves the attributes it loaded (a component
// made from what it saved saves the same), and releases. Forms load as
// MAGoGuiDispatch::LoadForm loads them; the component classes of units
// G36 and G37 are made as their nearest G34 ancestor (the registry's pending
// stand-ins, G34Pending.h) and counted as the class the data names (unit
// G35's are made as their own), other classes of later units stand in as
// plain GoGuiComponents.
#include "GuiTestSupport.h"
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/core/DBNode.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "game/gui/MAComponent.h"
#include "game/gui/MAComponentColorOverlay.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentHealth.h"
#include "game/gui/MAComponentImage.h"
#include "game/gui/MAComponentMovie.h"
#include "game/gui/MAComponentPowerupIcon.h"
#include "game/gui/MAComponentSprite.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::GoGuiComponent;

namespace {

struct RetailForm : engine::GoGuiForm {
    std::unique_ptr<engine::RuntimeObj> instantiate(std::uint32_t classId) override {
        std::unique_ptr<engine::RuntimeObj> made = GoGuiForm::instantiate(classId);
        if (!made)
            made = std::make_unique<GoGuiComponent>();
        dataClass[made.get()] = classId;
        return made;
    }
    // The class each object was made for (the stream's class id).
    std::map<const engine::RuntimeObj*, std::uint32_t> dataClass;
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

// The keys a component saves but cannot give back without its database:
// the tree links (resolved among the nodes being loaded).
bool isLinkKey(std::uint32_t hash) {
    return hash == moe::DBPropertyBag::hashKey("CompParent") ||
           hash == moe::DBPropertyBag::hashKey("CompChild") ||
           hash == moe::DBPropertyBag::hashKey("CompSibling");
}

} // namespace

TEST(RetailGui, EveryG34ComponentLoadsAndRuns) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerUnits();
    const std::vector<std::uint32_t> g34Classes = {MAComponent::staticClassId(),
                                                   MAComponentDebugText::staticClassId(),
                                                   MAComponentImage::staticClassId(),
                                                   engine::classId("MAComponentConditionalImage"),
                                                   MAComponentPowerupIcon::staticClassId(),
                                                   engine::classId("MAComponentMaskedImage"),
                                                   MAComponentColorOverlay::staticClassId(),
                                                   MAComponentHealth::staticClassId(),
                                                   MAComponentSprite::staticClassId(),
                                                   MAComponentMovie::staticClassId()};
    std::map<std::uint32_t, int> counts;
    std::map<std::uint32_t, int> menuCounts; // the forms under \Menus
    std::size_t files = 0;
    std::size_t texts = 0, textsWithFont = 0, moviesWithPath = 0, spritesWithFile = 0;
    for (const StreamFile& f : distinctForms()) {
        SCOPED_TRACE(f.name);
        RetailForm form;
        engine::SerializeObj* first = form.read(f.data);
        ASSERT_TRUE(first);
        form.setRoot(static_cast<engine::DBNode*>(first));
        ++files;
        for (engine::DBNode* n = form.firstNode(); n; n = n->nextNode()) {
            const std::uint32_t id = n->classId();
            if (std::ranges::find(g34Classes, id) == g34Classes.end())
                continue;
            if (form.dataClass[n] != id)
                continue; // a stand-in for a class of units G36 and G37
            ++counts[id];
            if (str::lower(f.name).find("\\menus\\") != std::string::npos)
                ++menuCounts[id];
            GoGuiComponent* c = GoGuiComponent::fromNode(n);
            ASSERT_TRUE(c);
            EXPECT_EQ(c->form(), &form);
            // Made as its own class, not a stand-in.
            EXPECT_TRUE(c->isKindOf(MAComponent::staticClassId())) << c->className();
            // Saved and loaded again, it saves the same attributes.
            moe::DBPropertyBag saved;
            ASSERT_TRUE(c->saveProperties(saved));
            const engine::RuntimeFactory factory = engine::registry().runtimeFactory(id);
            ASSERT_NE(factory, nullptr);
            std::unique_ptr<engine::RuntimeObj> made = factory();
            auto* copy = static_cast<GoGuiComponent*>(made.get());
            ASSERT_TRUE(copy->loadProperties(saved));
            moe::DBPropertyBag again;
            ASSERT_TRUE(copy->saveProperties(again));
            for (const auto& [hash, value] : saved.entries()) {
                if (isLinkKey(hash))
                    continue;
                const moe::Variant* other = again.find(hash);
                ASSERT_NE(other, nullptr) << c->className() << " " << hash;
                EXPECT_EQ(*other, value) << c->className() << " " << c->description() << " " << hash;
            }
            if (id == MAComponentDebugText::staticClassId()) {
                ++texts;
                const auto* t = static_cast<const MAComponentDebugText*>(c);
                if (!t->fontPath().empty()) {
                    ++textsWithFont;
                    EXPECT_TRUE(str::lower(t->fontPath()).ends_with(".mgfont")) << t->fontPath();
                }
            } else if (id == MAComponentMovie::staticClassId()) {
                const auto* m = static_cast<const MAComponentMovie*>(c);
                if (!m->moviePath().empty()) {
                    ++moviesWithPath;
                    EXPECT_TRUE(str::lower(m->moviePath()).ends_with(".mgv")) << m->moviePath();
                }
            } else if (id == MAComponentSprite::staticClassId()) {
                const auto* s = static_cast<const MAComponentSprite*>(c);
                if (!s->spriteFile().empty())
                    ++spritesWithFile;
            }
        }
        // Initialise (the results are ignored, as DBNode::initializeTree
        // does), update and draw the form, then release it.
        engine::DBNode::initializeTree(form.root());
        EXPECT_EQ(form.update(), 0u);
        form.render();
        engine::DBNode::releaseTree(form.root());
    }
    EXPECT_EQ(files, 107u);
    // The census of these classes' components in the menus (units.json's
    // data instances); Movies.mgf's \Movie\Title\legalese.ggf adds one
    // image, one colour overlay and one bar.
    EXPECT_EQ(menuCounts[MAComponentDebugText::staticClassId()], 848);
    EXPECT_EQ(menuCounts[MAComponentImage::staticClassId()], 413);
    EXPECT_EQ(menuCounts[MAComponentColorOverlay::staticClassId()], 176);
    EXPECT_EQ(menuCounts[MAComponentSprite::staticClassId()], 142);
    EXPECT_EQ(menuCounts[MAComponentPowerupIcon::staticClassId()], 5);
    EXPECT_EQ(menuCounts[MAComponentHealth::staticClassId()], 4);
    EXPECT_EQ(menuCounts[MAComponentMovie::staticClassId()], 3);
    EXPECT_EQ(counts[MAComponentDebugText::staticClassId()], 848);
    EXPECT_EQ(counts[MAComponentImage::staticClassId()], 414);
    EXPECT_EQ(counts[MAComponentColorOverlay::staticClassId()], 177);
    EXPECT_EQ(counts[MAComponentSprite::staticClassId()], 142);
    EXPECT_EQ(counts[MAComponentPowerupIcon::staticClassId()], 5);
    EXPECT_EQ(counts[MAComponentHealth::staticClassId()], 5);
    EXPECT_EQ(counts[MAComponentMovie::staticClassId()], 3);
    // No form holds a plain MAComponent, a conditional or a masked image.
    EXPECT_EQ(counts[MAComponent::staticClassId()], 0);
    EXPECT_EQ(counts[engine::classId("MAComponentConditionalImage")], 0);
    EXPECT_EQ(counts[engine::classId("MAComponentMaskedImage")], 0);
    EXPECT_GT(textsWithFont, 0u);
    EXPECT_LE(textsWithFont, texts);
    EXPECT_GT(moviesWithPath, 0u);
    EXPECT_GT(spritesWithFile, 0u);
}
