#pragma once

#include <functional>

#include "UnityEngine/Transform.hpp"
#include "UnityEngine/Vector2.hpp"

// Row of page numbers under the results, to jump straight to a page:
// [1] [-5] [p-2] [p-1] [p] [p+1] [p+2] [+5] [last]
// The current page is greyed out; buttons that would go outside the results are hidden.
namespace PageButtons {
    // goToPage receives the 0-based page to open
    void Create(UnityEngine::Transform* parent, UnityEngine::Vector2 position, std::function<void(int)> goToPage);

    // Number of pages of the current search, or -1 if not known (then "last" is hidden)
    void SetTotalPages(int pages);

    // Redraws the row around this 0-based page
    void Update(int currentPage);
}
