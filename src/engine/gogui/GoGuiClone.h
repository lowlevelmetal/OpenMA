#pragma once

// OpenMA: copies of GoGui components, for the screens OpenMA adds to the
// game's menus (game/frontend/OpenMAMenus.h). They are built from the
// original's own forms, loaded from the disc: a row of a list is a copy of
// a row of the Volume or Controller Options form, with its font, colours,
// sprites, highlight and sound as the data has them, placed and given its
// text by OpenMA. A copy is a new node of the target form, of the
// prototype's class (made through the class registry, as a form's load
// makes it), whose properties are the prototype's as its SaveProperties
// writes them and its LoadProperties reads them back; the tree links and
// the stream id are its own. Nothing in the original copies components.

#include "core/Vector.h"
#include "moe/PropertyBag.h"

#include <cstdint>
#include <functional>
#include <string_view>

namespace ma::engine {

class DBNode;
class GoGuiComponent;
class GoGuiForm;

// A copy of `prototype` (and, with `children`, of its subtree) made in
// `form` and appended to `parent`'s children (the form's root when null);
// `edit` may change each copy's properties before they are loaded (its
// argument is the prototype the bag came from); a descendant for which
// `skip` answers true is not copied (nor its subtree). Null when the class
// cannot be made.
using CloneEdit = std::function<void(GoGuiComponent& from, moe::DBPropertyBag& bag)>;
using CloneSkip = std::function<bool(GoGuiComponent& from)>;
GoGuiComponent* cloneComponent(GoGuiForm& form, GoGuiComponent& prototype, DBNode* parent,
                               bool children = true, const CloneEdit& edit = {}, const CloneSkip& skip = {});

// Every component of `component`'s subtree moved by (dx, dy) in the 640x480
// screen.
void offsetComponentTree(GoGuiComponent& component, int dx, int dy);

// The first component of the subtree under `node` (pre-order, itself
// included) whose name (its "Description") is `name` (the case as given)
// and, when `classId` is not 0, of that class or one derived from it; null
// when none.
GoGuiComponent* findComponentNamed(DBNode* node, std::string_view name, std::uint32_t classId = 0);

} // namespace ma::engine
