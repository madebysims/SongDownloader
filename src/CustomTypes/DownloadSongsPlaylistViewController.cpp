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

    list = BSML::Lite::CreateScrollableCustomSourceList<PlaylistCore::CustomListSource*>(transform, {-50, -35}, {15, 70}, [this](int idx) {
        if (idx < loadedPlaylists.size())
            selectedPlaylist = loadedPlaylists[idx];
    });
    list->setType(i2c::cs_type_of<PlaylistCore::CoverTableCell*>());

    RefreshPlaylistList();

    auto toggle = BSML::Lite::CreateToggle(transform, "Download To Playlist", downloadToPlaylistEnabled, {-50, -70}, [](bool enabled) {
        downloadToPlaylistEnabled = enabled;
    });
    toggle->GetComponent<UnityEngine::UI::LayoutElement*>()->preferredWidth = 45;
    auto sizeFitter = toggle->gameObject->AddComponent<UnityEngine::UI::ContentSizeFitter*>();
    sizeFitter->horizontalFit = UnityEngine::UI::ContentSizeFitter::FitMode::PreferredSize;

    CreateFiltersPanel();
}

// Panel with the extra BeatSaver search filters, to the right of the playlist list
void DownloadSongsPlaylistViewController::CreateFiltersPanel() {
    auto panelObject = UnityEngine::GameObject::New_ctor();
    auto parent = panelObject->AddComponent<UnityEngine::RectTransform*>();
    parent->SetParent(transform, false);
    parent->set_localPosition({15, 0, 0});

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
    };

    auto& config = getModConfig();
    addFilter(config.MinUpVotes, SearchFilters::MinUpVotesLabels);
    addFilter(config.MinStars, SearchFilters::MinStarsLabels);
    addFilter(config.UploadedWithin, SearchFilters::UploadedLabels);
    addFilter(config.Mode, SearchFilters::ModeLabels);
    addFilter(config.Difficulty, SearchFilters::DifficultyLabels);
    addFilter(config.NPSRange, SearchFilters::NPSLabels);
    addFilter(config.SearchIn, SearchFilters::SearchInLabels);

    SongDetails::CreatePanel(column->get_transform());
}

PlaylistCore::Playlist* DownloadSongsPlaylistViewController::GetSelectedPlaylist() {
    if (!downloadToPlaylistEnabled)
        return nullptr;
    return selectedPlaylist;
}
