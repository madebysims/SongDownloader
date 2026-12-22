#include "CustomTypes/DownloadSongsPlaylistViewController.hpp"

#include "CustomLogger.hpp"
#include "HMUI/Touchable.hpp"
#include "HMUI/TableView.hpp"
#include "UnityEngine/UI/ContentSizeFitter.hpp"
#include "UnityEngine/UI/LayoutElement.hpp"

#include "playlistcore/shared/CustomTypes/CoverTableCell.hpp"
#include "bsml/shared/BSML-Lite.hpp"
#include "bsml/shared/BSML/Components/Backgroundable.hpp"
#include "UnityEngine/RectOffset.hpp"
#include "UnityEngine/RectTransform.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/UI/VerticalLayoutGroup.hpp"

#include "CustomTypes/DownloadSongsSearchViewController.hpp"
#include "ModConfig.hpp"
#include "SearchFilters.hpp"
#include "SongDetails.hpp"
#include <algorithm>
#include "System/Object.hpp"
#include "TMPro/FontStyles.hpp"
#include "TMPro/TextMeshProUGUI.hpp"
#include "UnityEngine/TextAnchor.hpp"
#include "UnityEngine/UI/HorizontalLayoutGroup.hpp"
#include "UnityEngine/UI/Button.hpp"

DEFINE_TYPE(SongDownloaderPlus, DownloadSongsPlaylistViewController);

using namespace SongDownloaderPlus;

bool DownloadSongsPlaylistViewController::downloadToPlaylistEnabled = true;
PlaylistCore::Playlist* DownloadSongsPlaylistViewController::selectedPlaylist = nullptr;

void DownloadSongsPlaylistViewController::RefreshPlaylistList() {
    if(!list) return;

    loadedPlaylists = PlaylistCore::GetLoadedPlaylists();
    std::vector<UnityEngine::Sprite*> newCovers;
    std::vector<std::string> newHovers;
    for(auto& playlist : loadedPlaylists) {
        newCovers.emplace_back(PlaylistCore::GetCoverImage(playlist));
        newHovers.emplace_back(playlist->name);
    }
    list->replaceSprites(newCovers);
    list->replaceTexts(newHovers);
    list->tableView->ReloadDataKeepingPosition();
}

void DownloadSongsPlaylistViewController::DidActivate(bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling) {

    RefreshPlaylistList();
    if(!firstActivation) return;

    gameObject->AddComponent<HMUI::Touchable*>();

    // Playlist list and "Download To Playlist" removed for now: songs are only downloaded
    // (no list means no selected playlist, so downloads go to no playlist)

    CreateFiltersPanel();
}

namespace {
    // One filter dropdown: read its current value, or set it (config and dropdown together)
    struct FilterControl {
        std::function<std::string()> get;
        std::function<void(std::string const&)> set;
    };
    std::vector<FilterControl> filterControls;

    // Favorite filters: 3 slots; "Salva" then a number saves, a number alone loads
    constexpr int PRESET_COUNT = 3;
    bool saveMode = false;
    UnityW<TMPro::TextMeshProUGUI> presetLabel;
    UnityEngine::UI::Button* saveButton = nullptr;

    std::string GetPreset(int slot) {
        auto& config = getModConfig();
        if (slot == 0) return config.Preset1.GetValue();
        if (slot == 1) return config.Preset2.GetValue();
        return config.Preset3.GetValue();
    }

    void SetPreset(int slot, std::string const& value) {
        auto& config = getModConfig();
        if (slot == 0) config.Preset1.SetValue(value);
        else if (slot == 1) config.Preset2.SetValue(value);
        else config.Preset3.SetValue(value);
    }

    void SetSaveMode(bool enabled, std::string const& saveLabel = "Salva") {
        saveMode = enabled;
        if (presetLabel) presetLabel->set_text(enabled ? "Salva in:" : "Preferiti");
        if (saveButton) BSML::Lite::SetButtonText(saveButton, enabled ? "Annulla" : saveLabel);
    }

    void PresetPressed(int slot) {
        if (saveMode) {
            std::string value;
            for (size_t i = 0; i < filterControls.size(); i++) {
                if (i > 0) value += "|";
                value += filterControls[i].get();
            }
            SetPreset(slot, value);
            SetSaveMode(false, "Salvato");
            return;
        }
        auto value = GetPreset(slot);
        if (value.empty()) {
            SetSaveMode(false, "Vuoto");
            return;
        }
        // Apply each saved value to its dropdown, then search once
        size_t start = 0;
        for (auto& control : filterControls) {
            auto end = value.find('|', start);
            control.set(value.substr(start, end == std::string::npos ? std::string::npos : end - start));
            if (end == std::string::npos) break;
            start = end + 1;
        }
        SetSaveMode(false);
        SongDownloaderPlus::DownloadSongsSearchViewController::SetPage(0);
        SongDownloaderPlus::DownloadSongsSearchViewController::Search();
    }
}

// Panel with the extra BeatSaver search filters and the song details
void DownloadSongsPlaylistViewController::CreateFiltersPanel() {
    auto panelObject = UnityEngine::GameObject::New_ctor();
    auto parent = panelObject->AddComponent<UnityEngine::RectTransform*>();
    parent->SetParent(transform, false);
    // Lower than the centre: at the top the first dropdown could not be selected
    parent->set_localPosition({0, -10, 0});

    // Column with the filters panel on top and the song details panel below
    auto column = BSML::Lite::CreateVerticalLayoutGroup(parent);
    column->set_spacing(2.0f);
    column->set_childForceExpandHeight(false);
    column->set_childForceExpandWidth(false);
    auto columnFitter = column->get_gameObject()->AddComponent<UnityEngine::UI::ContentSizeFitter*>();
    columnFitter->set_horizontalFit(UnityEngine::UI::ContentSizeFitter::FitMode::PreferredSize);
    columnFitter->set_verticalFit(UnityEngine::UI::ContentSizeFitter::FitMode::PreferredSize);

    auto layout = BSML::Lite::CreateVerticalLayoutGroup(column->get_transform());
    auto layoutTransform = layout->GetComponent<UnityEngine::RectTransform*>();
    static ConstString backgroundName("round-rect-panel");
    layout->get_gameObject()->AddComponent<BSML::Backgroundable*>()->ApplyBackground(backgroundName);
    layout->set_spacing(0.6f);
    layout->set_padding(UnityEngine::RectOffset::New_ctor(3, 3, 2, 2));

    // Each dropdown saves its choice and runs the search again from page 1
    auto addFilter = [layoutTransform](auto& configValue, std::vector<std::string_view> const& labels) {
        // CreateDropdown takes a mutable span, so pass a local copy of the choices
        std::vector<std::string_view> values(labels.begin(), labels.end());
        auto dropdown = BSML::Lite::CreateDropdown(layoutTransform, configValue.GetName(), configValue.GetValue(), values,
            [&configValue](StringW value) {
                configValue.SetValue(std::string(value));
                DownloadSongsSearchViewController::SetPage(0);
                DownloadSongsSearchViewController::Search();
            }
        );
        BSML::Lite::AddHoverHint(dropdown->get_gameObject(), configValue.GetHoverHint());
        dropdown->get_transform()->GetParent()->template GetComponent<UnityEngine::UI::LayoutElement*>()->set_preferredWidth(50.0f);

        // Remember how to read and set this filter, for the favorites
        filterControls.push_back({
            [&configValue] { return configValue.GetValue(); },
            [&configValue, dropdown, labels](std::string const& value) {
                // Skip values that are no longer among the choices
                if (std::find(labels.begin(), labels.end(), value) == labels.end()) return;
                configValue.SetValue(value);
                StringW text(value);
                dropdown->set_Value(reinterpret_cast<System::Object*>(text.convert()));
            }
        });
    };

    auto& config = getModConfig();
    addFilter(config.MinUpVotes, SearchFilters::MinUpVotesLabels);
    addFilter(config.MinStars, SearchFilters::MinStarsLabels);
    addFilter(config.UploadedWithin, SearchFilters::UploadedLabels);
    addFilter(config.Mode, SearchFilters::ModeLabels);
    addFilter(config.Difficulty, SearchFilters::DifficultyLabels);
    addFilter(config.NPSRange, SearchFilters::NPSLabels);
    addFilter(config.SearchIn, SearchFilters::SearchInLabels);
    addFilter(config.Quality, SearchFilters::QualityLabels);
    addFilter(config.Japanese, SearchFilters::JapaneseLabels);

    // Favorites row: "Preferiti  [1] [2] [3]  [Salva]"
    auto presetRow = BSML::Lite::CreateHorizontalLayoutGroup(layoutTransform);
    presetRow->set_spacing(1.0f);
    presetRow->set_childForceExpandWidth(false);
    presetRow->set_childForceExpandHeight(false);
    presetRow->set_childAlignment(UnityEngine::TextAnchor::MiddleCenter);
    auto label = BSML::Lite::CreateText(presetRow->get_transform(), "Preferiti", TMPro::FontStyles::Normal, 3.6f, UnityEngine::Vector2(0, 0), UnityEngine::Vector2(15, 7));
    label->get_gameObject()->AddComponent<UnityEngine::UI::LayoutElement*>()->set_preferredWidth(15.0f);
    presetLabel = label;
    for (int slot = 0; slot < PRESET_COUNT; slot++) {
        auto button = BSML::Lite::CreateUIButton(presetRow->get_transform(), std::to_string(slot + 1), UnityEngine::Vector2(0, 0), UnityEngine::Vector2(9, 7), [slot] { PresetPressed(slot); });
        auto element = button->GetComponent<UnityEngine::UI::LayoutElement*>();
        if (!element) element = button->get_gameObject()->AddComponent<UnityEngine::UI::LayoutElement*>();
        element->set_preferredWidth(9.0f);
        element->set_preferredHeight(7.0f);
    }
    saveButton = BSML::Lite::CreateUIButton(presetRow->get_transform(), "Salva", UnityEngine::Vector2(0, 0), UnityEngine::Vector2(15, 7), [] { SetSaveMode(!saveMode); });
    {
        auto element = saveButton->GetComponent<UnityEngine::UI::LayoutElement*>();
        if (!element) element = saveButton->get_gameObject()->AddComponent<UnityEngine::UI::LayoutElement*>();
        element->set_preferredWidth(15.0f);
        element->set_preferredHeight(7.0f);
    }
    BSML::Lite::AddHoverHint(saveButton->get_gameObject(), "Salva i filtri attuali in 1, 2 o 3; tocca un numero per ricaricarli");

    SongDetails::CreatePanel(column->get_transform());
}

PlaylistCore::Playlist* DownloadSongsPlaylistViewController::GetSelectedPlaylist() {
    if (!downloadToPlaylistEnabled)
        return nullptr;
    return selectedPlaylist;
}
