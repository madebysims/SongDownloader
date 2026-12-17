#include "CustomTypes/DownloadSongsSearchViewController.hpp"

#include "bsml/shared/BSML/MainThreadScheduler.hpp"
#include "bsml/shared/BSML-Lite/Creation/Image.hpp"
#include "CustomLogger.hpp"
#include "SongPreview.hpp"

#include <algorithm>
#include <cmath>

using namespace UnityEngine;
using namespace UnityEngine::UI;
using namespace BSML::Lite;
using namespace TMPro;
using namespace SongDownloaderPlus;

SearchEntry::SearchEntry(GameObject* _gameObject, TextMeshProUGUI* _line1Component, TextMeshProUGUI* _line2Component, HMUI::ImageView* _coverImageView, Button* _downloadButton, Image* _selectionTint, TextMeshProUGUI* _ratingText) : gameObject(_gameObject), line1Component(_line1Component), line2Component(_line2Component), coverImageView(_coverImageView), downloadButton(_downloadButton), selectionTint(_selectionTint), ratingText(_ratingText) {
    if (selectionTint) backgroundColor = selectionTint->get_color();
}

// 0..1 rating -> five stars, rounded to the nearest half star (0.82 -> "★★★★☆")
static std::string RatingStars(float rating) {
    int halves = std::clamp(static_cast<int>(std::lround(rating * 10.0f)), 0, 10);
    std::string stars;
    for (int i = 0; i < halves / 2; i++) stars += "\u2605";
    bool half = halves % 2 == 1;
    if (half) stars += "\u00bd";
    for (int i = halves / 2 + (half ? 1 : 0); i < 5; i++) stars += "\u2606";
    return stars;
}

#pragma region Map/Song Getters

const BeatSaver::Beatmap& SearchEntry::GetBeatmap() {
    return map;
}

const ScoreSaber::Leaderboard& SearchEntry::GetSongScoreSaber() {
    return SSsong;
}

#pragma endregion

#pragma region SetBeatmap

void SearchEntry::SetBeatmap(const BeatSaver::Beatmap& _map) {
    map = _map;
    gameObject->SetActive(true);
    MapType = SearchEntry::MapType::BeatSaver;
    // Reset the download status
    status = SearchEntry::DownloadStatus::NotDownloaded;
    downloadProgress = -1.0f;

    line1Component->SetText(map.GetMetadata().GetSongName(), true);

    if (map.GetRanked()) {
        line1Component->set_color(UnityEngine::Color(1, 0.68f, 0, 1));
    }
    else {
        line1Component->set_color(UnityEngine::Color(1, 1, 1, 1));
    }

    std::string ModsUsed;
    std::vector<BeatSaver::BeatmapDifficulty> Difficulties = map.GetVersions().front().GetDiffs();
    for (BeatSaver::BeatmapDifficulty& elem : Difficulties) {
        if (elem.GetME() && ModsUsed.find("ME") == std::string::npos) ModsUsed += "ME, ";
        if (elem.GetNE() && ModsUsed.find("NE") == std::string::npos) ModsUsed += "NE, ";
        if (elem.GetChroma() && ModsUsed.find("Chroma") == std::string::npos) ModsUsed += "Chroma, ";
        if (elem.GetCinema() && ModsUsed.find("Cinema") == std::string::npos) ModsUsed += "<color=#ADADADFF>Cinema</color>, ";
    }
    if (ModsUsed.ends_with(", ")) ModsUsed.erase(ModsUsed.length() - 2);

    // Line 1 is the song title, line 2 the artist (the mapper is shown later in the game)
    std::stringstream line2;
    line2 << "<size=90%><noparse>" << map.GetMetadata().GetSongAuthorName() << "</noparse>";
    if (!ModsUsed.empty()) {
        line2 << " " << "[" << ModsUsed << "]";
    }

    line2Component->SetText(line2.str(), true);

    // Gold stars in the strip under the cover (hidden if nobody voted yet)
    auto const& stats = map.GetStats();
    SetRatingStars(stats.GetUpVotes() + stats.GetDownVotes() > 0 ? RatingStars(stats.GetScore()) : "");

    int currentSearchIndex = DownloadSongsSearchViewController::searchIndex;

    coverImageView->set_enabled(false);
    BeatSaver::API::GetCoverImageAsync(map, [this, currentSearchIndex](std::vector<uint8_t> bytes) {
        if (currentSearchIndex == DownloadSongsSearchViewController::searchIndex) {
            BSML::MainThreadScheduler::Schedule([this, currentSearchIndex, bytes] {
                if (currentSearchIndex == DownloadSongsSearchViewController::searchIndex) {
                    std::vector<uint8_t> data = bytes;

                    ArrayW<uint8_t> spriteArray(data);
                    Sprite* sprite = ArrayToSprite(spriteArray);
                    coverImageView->set_sprite(sprite);
                    coverImageView->set_enabled(true);
                }
                });
        }
        });
    UpdateDownloadProgress(true);
    UpdateSelection();
}

//void SearchEntry::SetBeatmap(const ScoreSaber::Song& _song) {
//    SSsong = _song;
//    gameObject->SetActive(true);
//    MapType = SearchEntry::MapType::ScoreSaber;
//
//    line1Component->SetText(SSsong.GetName());
//
//    if (SSsong.GetRanked() > 0) {
//        line1Component->set_color(UnityEngine::Color(1, 0.68f, 0, 1));
//    }
//    else {
//        line1Component->set_color(UnityEngine::Color(1, 1, 1, 1));
//    }
//
//    line2Component->SetText("<size=80%><noparse>" + SSsong.GetSongAuthorName() + "</noparse>" + " <size=90%>[<color=#67c16f><noparse>" + SSsong.GetLevelAuthorName() + "</noparse></color>]");
//
//    int currentSearchIndex = DownloadSongsSearchViewController::searchIndex;
//
//    coverImageView->set_enabled(false);
//    ScoreSaber::API::GetCoverImageAsync(SSsong, [this, currentSearchIndex](std::vector<uint8_t> bytes) {
//        if (currentSearchIndex == DownloadSongsSearchViewController::searchIndex) {
//            MainThreadScheduler::Schedule([this, currentSearchIndex, bytes] {
//                if (currentSearchIndex == DownloadSongsSearchViewController::searchIndex) {
//                    std::vector<uint8_t> data = bytes;
//
//                    Array<uint8_t>* spriteArray = il2cpp_utils::vectorToArray(data);
//                    Sprite* sprite = BeatSaberUI::ArrayToSprite(spriteArray);
//                    coverImageView->set_sprite(sprite);
//                    coverImageView->set_enabled(true);
//                }
//                });
//        }
//        });
//    UpdateDownloadProgress(true);
//}

void SearchEntry::SetBeatmap(const ScoreSaber::Leaderboard& _song) {
    SSsong = _song;
    gameObject->SetActive(true);
    MapType = SearchEntry::MapType::ScoreSaber;
    // Reset the download status
    status = SearchEntry::DownloadStatus::NotDownloaded;
    downloadProgress = -1.0f;

    line1Component->SetText(SSsong.GetSongName(), true);

    if (SSsong.GetRanked() > 0) {
        line1Component->set_color(UnityEngine::Color(1, 0.68f, 0, 1));
    }
    else {
        line1Component->set_color(UnityEngine::Color(1, 1, 1, 1));
    }

    line2Component->SetText("<size=90%><noparse>" + SSsong.GetSongAuthorName() + "</noparse>", true);
    SetRatingStars("");

    int currentSearchIndex = DownloadSongsSearchViewController::searchIndex;

    coverImageView->set_enabled(false);
    ScoreSaber::API::GetCoverImageAsync(SSsong, [this, currentSearchIndex](std::vector<uint8_t> bytes) {
        if (currentSearchIndex == DownloadSongsSearchViewController::searchIndex) {
            BSML::MainThreadScheduler::Schedule([this, currentSearchIndex, bytes] {
                if (currentSearchIndex == DownloadSongsSearchViewController::searchIndex) {
                    std::vector<uint8_t> data = bytes;

                    ArrayW<uint8_t> spriteArray(data);
                    Sprite* sprite = ArrayToSprite(spriteArray);
                    coverImageView->set_sprite(sprite);
                    coverImageView->set_enabled(true);
                }
                });
        }
        });
    UpdateDownloadProgress(true);
    UpdateSelection();
}

#pragma endregion

std::string SearchEntry::GetSongHash() {
    std::string hash;
    if (MapType == SearchEntry::MapType::BeatSaver) {
        hash = map.GetVersions().front().GetHash();
    }
    else {
        hash = SSsong.GetSongHash();
    }
    std::transform(hash.begin(), hash.end(), hash.begin(), toupper);

    return hash;
} 

void SearchEntry::UpdateDownloadProgress(bool checkLoaded) {
    if (checkLoaded) {
        downloadProgress = -1.0f;
        std::string hash = GetSongHash();
        for (auto& song : SongCore::API::Loading::GetAllLevels()) {
            if (song->levelID.ends_with(hash)) {
                this->status = SearchEntry::DownloadStatus::Loaded;
                downloadProgress = 100.0f;
                break;
            }
        }
    }
    
    BSML::MainThreadScheduler::Schedule(
        [this] {
            // Update the download button text based on the current status
            switch (status)
            {
                case SearchEntry::DownloadStatus::NotDownloaded:
                    SetButtonText(downloadButton, "Download");
                    downloadButton->set_interactable(true);
                    break;
                case SearchEntry::DownloadStatus::Downloading:
                    SetButtonText(downloadButton, fmt::format("{}%", (int) downloadProgress));
                    downloadButton->set_interactable(false);
                    break;
                case SearchEntry::DownloadStatus::Downloaded:
                    SetButtonText(downloadButton, "Loading");
                    downloadButton->set_interactable(false);
                    break;
                case SearchEntry::DownloadStatus::Loaded:
                    SetButtonText(downloadButton, "Play");
                    downloadButton->set_interactable(true);
                    break;
                case SearchEntry::DownloadStatus::Failed:
                    SetButtonText(downloadButton, "Failed");
                    downloadButton->set_interactable(true);
                    break;
            }
        }
    );
}

std::string SearchEntry::GetPreviewURL() {
    if (MapType == SearchEntry::MapType::BeatSaver && !map.GetVersions().empty()) {
        return map.GetVersions().front().GetPreviewURL();
    }
    // ScoreSaber lists: BeatSaver keeps the preview under the map hash
    std::string hash = GetSongHash();
    if (hash.empty()) return {};
    std::transform(hash.begin(), hash.end(), hash.begin(), tolower);
    return "https://cdn.beatsaver.com/" + hash + ".mp3";
}

void SearchEntry::UpdateSelection() {
    if (!selectionTint) return;
    bool selected = !SongPreview::CurrentHash().empty() && SongPreview::CurrentHash() == GetSongHash();
    // Selected row: its usual background, just a little lighter and more visible
    auto c = backgroundColor;
    selectionTint->set_color(selected
        ? UnityEngine::Color(std::min(1.0f, c.r + 0.10f), std::min(1.0f, c.g + 0.12f), std::min(1.0f, c.b + 0.16f), std::min(1.0f, c.a + 0.2f))
        : c);
}

void SearchEntry::SetRatingStars(std::string const& stars) {
    if (!ratingText) return;
    ratingText->set_text(stars);
    // The dark strip is the text's parent: hide it too when there are no stars
    ratingText->get_transform()->get_parent()->get_gameObject()->SetActive(!stars.empty());
}

void SearchEntry::Disable() {
    gameObject->SetActive(false);
}

bool SearchEntry::IsEnabled() {
    return gameObject->get_activeSelf();
}
