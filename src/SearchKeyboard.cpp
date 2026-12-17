#include "SearchKeyboard.hpp"

#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

#include "bsml/shared/BSML-Lite.hpp"
#include "bsml/shared/BSML/Components/ModalView.hpp"
#include "bsml/shared/BSML/MainThreadScheduler.hpp"
#include "custom-types/shared/delegate.hpp"

#include "HMUI/CurvedTextMeshPro.hpp"
#include "TMPro/FontStyles.hpp"
#include "TMPro/TextAlignmentOptions.hpp"
#include "TMPro/TextMeshProUGUI.hpp"
#include "UnityEngine/Color.hpp"
#include "UnityEngine/Events/UnityAction.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/RectTransform.hpp"
#include "UnityEngine/TextAnchor.hpp"
#include "UnityEngine/UI/Button.hpp"
#include "UnityEngine/UI/HorizontalLayoutGroup.hpp"
#include "UnityEngine/UI/Image.hpp"
#include "UnityEngine/UI/LayoutElement.hpp"
#include "UnityEngine/UI/VerticalLayoutGroup.hpp"
#include "UnityEngine/Vector2.hpp"

namespace SearchKeyboard {

    namespace {
        // Wait this long after the last key before searching, so results follow the typing
        // without sending a request for every letter
        constexpr auto SEARCH_DELAY = std::chrono::milliseconds(700);

        constexpr float KEY_WIDTH = 8.5f;
        constexpr float KEY_HEIGHT = 8.0f;

        UnityW<HMUI::InputFieldView> field;
        UnityW<BSML::ModalView> modal;
        UnityW<HMUI::CurvedTextMeshPro> display;
        std::function<void(std::string const&)> applySearch;

        // The text as a list of characters (accented letters take more than one byte in
        // UTF-8, so the cursor counts characters, not bytes)
        std::vector<std::string> characters;
        size_t cursor = 0;
        std::string lastApplied;
        std::atomic<int> editCount = 0;

        std::vector<std::string> SplitCharacters(std::string const& text) {
            std::vector<std::string> result;
            for (size_t i = 0; i < text.size();) {
                unsigned char c = text[i];
                size_t length = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
                result.push_back(text.substr(i, length));
                i += length;
            }
            return result;
        }

        std::string Join(size_t from, size_t to) {
            std::string result;
            for (size_t i = from; i < to && i < characters.size(); i++) result += characters[i];
            return result;
        }

        std::string CurrentText() {
            return Join(0, characters.size());
        }

        void RefreshDisplay() {
            if (!display) return;
            std::string caret = "<color=#4DC3FF>|</color>";
            if (characters.empty()) {
                display->set_text(caret + "<color=#888888>Scrivi per cercare</color>");
                return;
            }
            display->set_text("<noparse>" + Join(0, cursor) + "</noparse>" + caret + "<noparse>" + Join(cursor, characters.size()) + "</noparse>");
        }

        void ApplyNow() {
            auto text = CurrentText();
            if (text == lastApplied) return;
            lastApplied = text;
            if (applySearch) applySearch(text);
        }

        // Search once the typing pauses
        void ScheduleApply() {
            int edit = ++editCount;
            std::thread([edit] {
                std::this_thread::sleep_for(SEARCH_DELAY);
                BSML::MainThreadScheduler::Schedule([edit] {
                    if (edit == editCount) ApplyNow();
                });
            }).detach();
        }

        void Edited() {
            RefreshDisplay();
            ScheduleApply();
        }

        void Insert(std::string const& character) {
            characters.insert(characters.begin() + cursor, character);
            cursor++;
            Edited();
        }

        void Backspace() {
            if (cursor == 0) return;
            characters.erase(characters.begin() + (cursor - 1));
            cursor--;
            Edited();
        }

        void DeleteWord() {
            if (cursor == 0) return;
            while (cursor > 0 && characters[cursor - 1] == " ") {
                characters.erase(characters.begin() + (--cursor));
            }
            while (cursor > 0 && characters[cursor - 1] != " ") {
                characters.erase(characters.begin() + (--cursor));
            }
            Edited();
        }

        void Clear() {
            characters.clear();
            cursor = 0;
            Edited();
        }

        void MoveCursor(int step) {
            if (step < 0 && cursor > 0) cursor--;
            if (step > 0 && cursor < characters.size()) cursor++;
            RefreshDisplay();
        }

        void Open() {
            if (!modal) return;
            std::string text = field ? static_cast<std::string>(field->get_text()) : "";
            characters = SplitCharacters(text);
            cursor = characters.size();
            lastApplied = text;
            RefreshDisplay();
            modal->Show();
        }

        void Close() {
            editCount++;  // cancel the pending delayed search, we search right away
            ApplyNow();
            if (modal) modal->Hide();
        }

        void SetLayoutSize(UnityEngine::Component* component, float width, float height) {
            auto layoutElement = component->GetComponent<UnityEngine::UI::LayoutElement*>();
            if (!layoutElement) layoutElement = component->get_gameObject()->AddComponent<UnityEngine::UI::LayoutElement*>();
            if (width > 0) layoutElement->set_preferredWidth(width);
            if (height > 0) layoutElement->set_preferredHeight(height);
        }

        void AddKey(UnityEngine::Transform* row, std::string const& label, float width, std::function<void()> onPress) {
            auto button = BSML::Lite::CreateUIButton(row, label, UnityEngine::Vector2(0, 0), UnityEngine::Vector2(width, KEY_HEIGHT), onPress);
            SetLayoutSize(button, width, KEY_HEIGHT);
            if (auto text = button->GetComponentInChildren<TMPro::TextMeshProUGUI*>()) {
                text->set_fontSize(4.0f);
                text->set_richText(false);
            }
        }

        UnityEngine::Transform* AddRow(UnityEngine::Transform* parent) {
            auto row = BSML::Lite::CreateHorizontalLayoutGroup(parent);
            row->set_spacing(0.6f);
            row->set_childAlignment(UnityEngine::TextAnchor::MiddleCenter);
            row->set_childForceExpandWidth(false);
            row->set_childForceExpandHeight(false);
            SetLayoutSize(row, -1, KEY_HEIGHT);
            return row->get_transform();
        }

        void AddCharacterRow(UnityEngine::Transform* parent, std::vector<std::string> const& keys) {
            auto row = AddRow(parent);
            for (auto const& key : keys) {
                AddKey(row, key, KEY_WIDTH, [key] { Insert(key); });
            }
        }

        void CreateKeyboard(UnityEngine::Transform* parent) {
            // Pops up below the search screen, like the game's keyboard
            modal = BSML::Lite::CreateModal(parent, UnityEngine::Vector2(0, -62), UnityEngine::Vector2(122, 62), [] {
                editCount++;
                ApplyNow();
            }, true);
            modal->moveToCenter = false;

            auto layout = BSML::Lite::CreateVerticalLayoutGroup(modal->get_transform());
            layout->set_spacing(0.8f);
            layout->set_childAlignment(UnityEngine::TextAnchor::MiddleCenter);
            layout->set_childForceExpandHeight(false);
            layout->set_childForceExpandWidth(false);
            auto layoutRect = layout->GetComponent<UnityEngine::RectTransform*>();
            layoutRect->set_anchorMin(UnityEngine::Vector2(0, 0));
            layoutRect->set_anchorMax(UnityEngine::Vector2(1, 1));
            layoutRect->set_sizeDelta(UnityEngine::Vector2(-4, -4));
            layoutRect->set_anchoredPosition(UnityEngine::Vector2(0, 0));

            // Typed text with the cursor
            display = BSML::Lite::CreateText(layout->get_transform(), "", TMPro::FontStyles::Normal, 5.0f, UnityEngine::Vector2(0, 0), UnityEngine::Vector2(110, 7));
            display->set_alignment(TMPro::TextAlignmentOptions::Center);
            display->set_richText(true);
            SetLayoutSize(display, 110, 7);

            auto keys = layout->get_transform();
            {
                auto row = AddRow(keys);
                for (std::string key : {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "'"}) {
                    AddKey(row, key, KEY_WIDTH, [key] { Insert(key); });
                }
                AddKey(row, "Canc", KEY_WIDTH * 1.5f, [] { Backspace(); });
            }
            AddCharacterRow(keys, {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "è", "é"});
            AddCharacterRow(keys, {"a", "s", "d", "f", "g", "h", "j", "k", "l", "ò", "à", "ù"});
            AddCharacterRow(keys, {"z", "x", "c", "v", "b", "n", "m", ",", ".", "-", "&", "ì"});
            {
                auto row = AddRow(keys);
                AddKey(row, "<", KEY_WIDTH * 1.3f, [] { MoveCursor(-1); });
                AddKey(row, ">", KEY_WIDTH * 1.3f, [] { MoveCursor(1); });
                AddKey(row, "Spazio", KEY_WIDTH * 3.6f, [] { Insert(" "); });
                AddKey(row, "Parola", KEY_WIDTH * 1.8f, [] { DeleteWord(); });
                AddKey(row, "Svuota", KEY_WIDTH * 1.8f, [] { Clear(); });
                AddKey(row, "Fatto", KEY_WIDTH * 1.8f, [] { Close(); });
            }
        }

        // Invisible button covering the search field: catches the tap before the field
        // can open the game's keyboard
        void CoverField(HMUI::InputFieldView* inputField) {
            auto touchArea = UnityEngine::GameObject::New_ctor("SongDownloaderKeyboardTouchArea");
            auto rect = touchArea->AddComponent<UnityEngine::RectTransform*>();
            rect->SetParent(inputField->get_transform(), false);
            rect->set_anchorMin(UnityEngine::Vector2(0, 0));
            rect->set_anchorMax(UnityEngine::Vector2(1, 1));
            rect->set_sizeDelta(UnityEngine::Vector2(0, 0));
            rect->set_anchoredPosition(UnityEngine::Vector2(0, 0));

            auto image = touchArea->AddComponent<UnityEngine::UI::Image*>();
            image->set_color(UnityEngine::Color(0, 0, 0, 0));

            auto button = touchArea->AddComponent<UnityEngine::UI::Button*>();
            button->get_onClick()->AddListener(custom_types::MakeDelegate<UnityEngine::Events::UnityAction*>(
                std::function<void()>([] { Open(); })));
        }
    }

    void Attach(HMUI::InputFieldView* inputField, UnityEngine::Transform* modalParent, std::function<void(std::string const&)> onSearch) {
        field = inputField;
        applySearch = std::move(onSearch);
        CreateKeyboard(modalParent);
        CoverField(inputField);
    }
}
