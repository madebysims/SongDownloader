#pragma once

#include <functional>
#include <string>

#include "HMUI/InputFieldView.hpp"
#include "UnityEngine/Transform.hpp"

// Italian-friendly keyboard for the song search, used instead of the game's keyboard:
// accented letters and apostrophe, a movable cursor (correct one letter without retyping),
// delete-word and clear keys, and results that update while typing.
namespace SearchKeyboard {
    // Puts an invisible touch area over `field` so tapping it opens this keyboard.
    // `modalParent` is the screen the keyboard pops up on.
    // `applySearch` is called with the new text a moment after typing stops, and on close.
    void Attach(HMUI::InputFieldView* field, UnityEngine::Transform* modalParent, std::function<void(std::string const&)> applySearch);
}
