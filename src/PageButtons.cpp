#include "PageButtons.hpp"

#include <array>
#include <string>

#include "bsml/shared/BSML-Lite.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/RectTransform.hpp"
#include "UnityEngine/TextAnchor.hpp"
#include "UnityEngine/UI/Button.hpp"
#include "UnityEngine/UI/HorizontalLayoutGroup.hpp"
#include "UnityEngine/UI/LayoutElement.hpp"
#include "TMPro/TextMeshProUGUI.hpp"

namespace PageButtons {

    namespace {
        constexpr int BUTTON_COUNT = 9;
        constexpr float BUTTON_WIDTH = 8.0f;
        constexpr float BUTTON_HEIGHT = 7.0f;

        std::array<UnityEngine::UI::Button*, BUTTON_COUNT> buttons{};
        std::array<int, BUTTON_COUNT> targets{};
        std::function<void(int)> onPage;
        int totalPages = -1;
        int lastPage = 0;

        void SetButton(int index, int target, std::string const& label, bool visible) {
            auto button = buttons[index];
            if (!button) return;
            targets[index] = target;
            button->get_gameObject()->SetActive(visible);
            if (!visible) return;
            BSML::Lite::SetButtonText(button, label);
            button->set_interactable(target != lastPage);
        }
    }

    void Create(UnityEngine::Transform* parent, UnityEngine::Vector2 position, std::function<void(int)> goToPage) {
        onPage = std::move(goToPage);
        auto row = BSML::Lite::CreateHorizontalLayoutGroup(parent);
        row->set_spacing(0.5f);
        row->set_childAlignment(UnityEngine::TextAnchor::MiddleCenter);
        row->set_childForceExpandWidth(false);
        row->set_childForceExpandHeight(false);
        auto rect = row->GetComponent<UnityEngine::RectTransform*>();
        rect->set_anchorMin(UnityEngine::Vector2(0.5f, 0.5f));
        rect->set_anchorMax(UnityEngine::Vector2(0.5f, 0.5f));
        rect->set_sizeDelta(UnityEngine::Vector2(BUTTON_COUNT * (BUTTON_WIDTH + 0.5f), BUTTON_HEIGHT));
        rect->set_anchoredPosition(position);

        for (int i = 0; i < BUTTON_COUNT; i++) {
            int index = i;
            auto button = BSML::Lite::CreateUIButton(row->get_transform(), "", UnityEngine::Vector2(0, 0), UnityEngine::Vector2(BUTTON_WIDTH, BUTTON_HEIGHT), [index] {
                if (onPage) onPage(targets[index]);
            });
            auto element = button->GetComponent<UnityEngine::UI::LayoutElement*>();
            if (!element) element = button->get_gameObject()->AddComponent<UnityEngine::UI::LayoutElement*>();
            element->set_preferredWidth(BUTTON_WIDTH);
            element->set_preferredHeight(BUTTON_HEIGHT);
            if (auto text = button->GetComponentInChildren<TMPro::TextMeshProUGUI*>()) text->set_fontSize(3.4f);
            buttons[i] = button;
        }
        Update(0);
    }

    void SetTotalPages(int pages) {
        totalPages = pages;
    }

    void Update(int page) {
        lastPage = page;
        auto exists = [](int p) { return p >= 0 && (totalPages < 0 || p < totalPages); };

        SetButton(0, 0, "1", page > 2);
        SetButton(1, page - 5, "-5", page - 5 >= 0);
        for (int offset = -2; offset <= 2; offset++) {
            int target = page + offset;
            SetButton(4 + offset, target, std::to_string(target + 1), exists(target));
        }
        SetButton(7, page + 5, "+5", exists(page + 5));
        SetButton(8, totalPages - 1, std::to_string(totalPages), totalPages > 0 && page + 2 < totalPages - 1);
    }
}
