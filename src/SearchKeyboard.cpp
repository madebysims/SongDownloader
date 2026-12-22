#include "SearchKeyboard.hpp"

#include <algorithm>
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
#include "UnityEngine/Vector3.hpp"
#include "UnityEngine/EventSystems/BaseEventData.hpp"
#include "UnityEngine/EventSystems/EventTrigger.hpp"
#include "UnityEngine/EventSystems/EventTriggerType.hpp"
#include "UnityEngine/EventSystems/PointerEventData.hpp"
#include "UnityEngine/EventSystems/RaycastResult.hpp"
#include "UnityEngine/Events/UnityAction_1.hpp"
#include "System/Collections/Generic/List_1.hpp"
#include "TMPro/TMP_TextInfo.hpp"
#include "TMPro/TMP_CharacterInfo.hpp"
#include <map>

namespace SearchKeyboard {

    namespace {
        // Wait this long after the last key before searching, so results follow the typing
        // without sending a request for every letter
        constexpr auto SEARCH_DELAY = std::chrono::milliseconds(700);

        constexpr float KEY_WIDTH = 8.8f;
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

        // Accented letters, shown by holding the plain letter (like on a phone)
        const std::map<std::string, std::vector<std::string>> ACCENTS = {
            {"a", {"\u00e0"}}, {"e", {"\u00e8", "\u00e9"}}, {"i", {"\u00ec"}}, {"o", {"\u00f2", "\u00f3"}}, {"u", {"\u00f9"}},
        };
        constexpr auto LONG_PRESS = std::chrono::milliseconds(450);

        // Row that replaces the typed text while choosing an accent
        UnityW<UnityEngine::GameObject> accentRow;
        std::vector<UnityEngine::UI::Button*> accentButtons;
        std::vector<std::string> accentChoices;
        // Key being held: increases on every press, so a late timer can tell it's outdated
        std::atomic<int> pressCount = 0;
        bool keyHeld = false;
        bool accentsShown = false;

        void Insert(std::string const& character);

        void HideAccents() {
            accentsShown = false;
            if (accentRow) accentRow->SetActive(false);
            if (display) display->get_gameObject()->SetActive(true);
        }

        void ShowAccents(std::string const& letter) {
            auto it = ACCENTS.find(letter);
            if (it == ACCENTS.end() || !accentRow) return;
            accentChoices = it->second;
            for (size_t i = 0; i < accentButtons.size(); i++) {
                bool used = i < accentChoices.size();
                accentButtons[i]->get_gameObject()->SetActive(used);
                if (used) BSML::Lite::SetButtonText(accentButtons[i], accentChoices[i]);
            }
            accentsShown = true;
            if (display) display->get_gameObject()->SetActive(false);
            accentRow->SetActive(true);
        }

        void Insert(std::string const& character) {
            HideAccents();
            characters.insert(characters.begin() + cursor, character);
            cursor++;
            Edited();
        }

        void Backspace() {
            HideAccents();
            if (cursor == 0) return;
            characters.erase(characters.begin() + (cursor - 1));
            cursor--;
            Edited();
        }

        void DeleteWord() {
            HideAccents();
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
            HideAccents();
            characters.clear();
            cursor = 0;
            Edited();
        }

        void AddPointerEvent(UnityEngine::GameObject* object, UnityEngine::EventSystems::EventTriggerType type, std::function<void(UnityEngine::EventSystems::BaseEventData*)> callback) {
            auto trigger = object->GetComponent<UnityEngine::EventSystems::EventTrigger*>();
            if (!trigger) trigger = object->AddComponent<UnityEngine::EventSystems::EventTrigger*>();
            auto entry = UnityEngine::EventSystems::EventTrigger_Entry::New_ctor();
            entry->eventID = type;
            entry->callback = UnityEngine::EventSystems::EventTrigger_TriggerEvent::New_ctor();
            entry->callback->AddListener(custom_types::MakeDelegate<UnityEngine::Events::UnityAction_1<UnityEngine::EventSystems::BaseEventData*>*>(callback));
            trigger->get_triggers()->Add(entry);
        }

        // Tap on the typed text: put the cursor between the two letters nearest to the tap
        // dragging: use where the pointer is now (trigger held), not where it was pressed
        void PlaceCursorAt(UnityEngine::EventSystems::BaseEventData* eventData, bool dragging) {
            if (!display || characters.empty() || !eventData) return;
            auto pointer = reinterpret_cast<UnityEngine::EventSystems::PointerEventData*>(eventData);
            auto hit = dragging ? pointer->get_pointerCurrentRaycast().worldPosition : pointer->get_pointerPressRaycast().worldPosition;
            if (hit.x == 0 && hit.y == 0 && hit.z == 0) hit = pointer->get_pointerCurrentRaycast().worldPosition;
            if (hit.x == 0 && hit.y == 0 && hit.z == 0) return;
            float x = display->get_transform()->InverseTransformPoint(hit).x;

            // The text on screen is: letters before the cursor, the "|" cursor, letters after
            auto textInfo = display->get_textInfo();
            int count = textInfo->characterCount;
            int boundary = count;
            for (int i = 0; i < count; i++) {
                auto const& info = textInfo->characterInfo[i];
                if (x < (info.bottomLeft.x + info.topRight.x) / 2.0f) {
                    boundary = i;
                    break;
                }
            }
            // Don't count the "|" itself when it is before the tap
            int letters = boundary - (static_cast<int>(cursor) < boundary ? 1 : 0);
            cursor = static_cast<size_t>(std::clamp(letters, 0, static_cast<int>(characters.size())));
            HideAccents();
            RefreshDisplay();
        }

        void Open() {
            if (!modal) return;
            HideAccents();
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
            row->set_spacing(0.25f);
            row->set_childAlignment(UnityEngine::TextAnchor::MiddleCenter);
            row->set_childForceExpandWidth(false);
            row->set_childForceExpandHeight(false);
            SetLayoutSize(row, -1, KEY_HEIGHT);
            return row->get_transform();
        }

        // Letter with accented versions: a tap types the letter, holding it shows the accents
        void AddAccentKey(UnityEngine::Transform* row, std::string const& key) {
            auto button = BSML::Lite::CreateUIButton(row, key, UnityEngine::Vector2(0, 0), UnityEngine::Vector2(KEY_WIDTH, KEY_HEIGHT), nullptr);
            SetLayoutSize(button, KEY_WIDTH, KEY_HEIGHT);
            if (auto text = button->GetComponentInChildren<TMPro::TextMeshProUGUI*>()) {
                text->set_fontSize(4.0f);
                text->set_richText(false);
            }
            auto object = button->get_gameObject();
            AddPointerEvent(object, UnityEngine::EventSystems::EventTriggerType::PointerDown, [key](auto) {
                int press = ++pressCount;
                keyHeld = true;
                std::thread([press, key] {
                    std::this_thread::sleep_for(LONG_PRESS);
                    BSML::MainThreadScheduler::Schedule([press, key] {
                        if (press == pressCount && keyHeld) ShowAccents(key);
                    });
                }).detach();
            });
            AddPointerEvent(object, UnityEngine::EventSystems::EventTriggerType::PointerUp, [key](auto) {
                if (!keyHeld) return;
                keyHeld = false;
                // Short press: type the plain letter (a long press already opened the accents)
                if (!accentsShown) Insert(key);
            });
            AddPointerEvent(object, UnityEngine::EventSystems::EventTriggerType::PointerExit, [](auto) {
                keyHeld = false;
            });
        }

        void AddCharacterRow(UnityEngine::Transform* parent, std::vector<std::string> const& keys) {
            auto row = AddRow(parent);
            for (auto const& key : keys) {
                if (ACCENTS.contains(key)) {
                    AddAccentKey(row, key);
                } else {
                    AddKey(row, key, KEY_WIDTH, [key] { Insert(key); });
                }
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
            layout->set_spacing(0.3f);
            layout->set_childAlignment(UnityEngine::TextAnchor::MiddleCenter);
            layout->set_childForceExpandHeight(false);
            layout->set_childForceExpandWidth(false);
            auto layoutRect = layout->GetComponent<UnityEngine::RectTransform*>();
            layoutRect->set_anchorMin(UnityEngine::Vector2(0, 0));
            layoutRect->set_anchorMax(UnityEngine::Vector2(1, 1));
            layoutRect->set_sizeDelta(UnityEngine::Vector2(-4, -4));
            layoutRect->set_anchoredPosition(UnityEngine::Vector2(0, 0));

            // Typed text with the cursor; tap it, or hold the trigger and slide, to move the cursor
            display = BSML::Lite::CreateText(layout->get_transform(), "", TMPro::FontStyles::Normal, 5.0f, UnityEngine::Vector2(0, 0), UnityEngine::Vector2(110, KEY_HEIGHT));
            display->set_alignment(TMPro::TextAlignmentOptions::Center);
            display->set_richText(true);
            display->set_enableWordWrapping(false);
            display->set_raycastTarget(true);
            SetLayoutSize(display, 110, KEY_HEIGHT);
            AddPointerEvent(display->get_gameObject(), UnityEngine::EventSystems::EventTriggerType::PointerDown, [](UnityEngine::EventSystems::BaseEventData* data) {
                PlaceCursorAt(data, false);
            });
            AddPointerEvent(display->get_gameObject(), UnityEngine::EventSystems::EventTriggerType::Drag, [](UnityEngine::EventSystems::BaseEventData* data) {
                PlaceCursorAt(data, true);
            });

            // Accent choices, shown in place of the text while a letter is held
            auto accents = AddRow(layout->get_transform());
            accentRow = accents->get_gameObject();
            for (int i = 0; i < 2; i++) {
                int index = i;
                auto button = BSML::Lite::CreateUIButton(accents, "", UnityEngine::Vector2(0, 0), UnityEngine::Vector2(KEY_WIDTH * 1.4f, KEY_HEIGHT), [index] {
                    if (index < static_cast<int>(accentChoices.size())) Insert(accentChoices[index]);
                });
                SetLayoutSize(button, KEY_WIDTH * 1.4f, KEY_HEIGHT);
                if (auto text = button->GetComponentInChildren<TMPro::TextMeshProUGUI*>()) text->set_fontSize(4.5f);
                accentButtons.push_back(button);
            }
            accentRow->SetActive(false);

            auto keys = layout->get_transform();
            {
                auto row = AddRow(keys);
                for (std::string key : {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"}) {
                    AddKey(row, key, KEY_WIDTH, [key] { Insert(key); });
                }
                AddKey(row, "Canc", KEY_WIDTH * 1.5f, [] { Backspace(); });
            }
            AddCharacterRow(keys, {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "'"});
            AddCharacterRow(keys, {"a", "s", "d", "f", "g", "h", "j", "k", "l", "&"});
            AddCharacterRow(keys, {"z", "x", "c", "v", "b", "n", "m", ",", ".", "-"});
            {
                auto row = AddRow(keys);
                AddKey(row, "Spazio", KEY_WIDTH * 5.0f, [] { Insert(" "); });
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

            // Keep the field's X (clear) button usable: move it on top of the touch area,
            // so tapping it clears the search instead of opening the keyboard
            if (auto clearButton = inputField->_clearSearchButton) {
                clearButton->get_transform()->SetParent(touchArea->get_transform(), true);
                clearButton->get_transform()->SetAsLastSibling();
                // After clearing, open the keyboard right away to type the new search
                clearButton->get_onClick()->AddListener(custom_types::MakeDelegate<UnityEngine::Events::UnityAction*>(
                    std::function<void()>([] { BSML::MainThreadScheduler::Schedule([] { Open(); }); })));
            }
        }
    }

    void Attach(HMUI::InputFieldView* inputField, UnityEngine::Transform* modalParent, std::function<void(std::string const&)> onSearch) {
        field = inputField;
        applySearch = std::move(onSearch);
        CreateKeyboard(modalParent);
        CoverField(inputField);
    }
}
