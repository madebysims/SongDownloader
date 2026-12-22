#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "Types/BeatSaver/Beatmap.hpp"

// Extra filters for the BeatSaver text search.
// Popularity (min upvotes), rating, upload date and NPS are sent to the BeatSaver API.
// Difficulty and "artist only" are not supported by the API, so they are applied to each
// page of results here; while they are active a bigger page is requested so that enough
// maps are left after filtering.
namespace SearchFilters {

    // Choices shown in the dropdowns (first entry = no filter)
    inline const std::vector<std::string_view> MinUpVotesLabels = { "Any", "10", "50", "100", "500", "1000", "5000" };
    // Stars = BeatSaver rating (from upvotes and downvotes) x 5; MinStarsRatings holds the
    // minimum rating sent to the API for each label
    inline const std::vector<std::string_view> MinStarsLabels = { "Any", "★★☆☆☆ +", "★★★☆☆ +", "★★★★☆ +", "★★★★½ +" };
    inline const std::vector<std::string_view> MinStarsRatings = { "", "0.4", "0.6", "0.8", "0.9" };
    inline const std::vector<std::string_view> UploadedLabels = { "Any time", "Last month", "Last 6 months", "Last year", "Last 2 years" };
    // Game modes ("characteristics"): labels shown, and the names BeatSaver uses
    inline const std::vector<std::string_view> ModeLabels = { "Any", "Standard", "One Saber", "No Arrows", "90 Degree", "360 Degree", "Lightshow", "Lawless", "Legacy" };
    inline const std::vector<std::string_view> ModeValues = { "", "Standard", "OneSaber", "NoArrows", "90Degree", "360Degree", "Lightshow", "Lawless", "Legacy" };
    inline const std::vector<std::string_view> DifficultyLabels = { "Any", "Easy", "Normal", "Hard", "Expert", "Expert+" };
    inline const std::vector<std::string_view> NPSLabels = { "Any", "0 - 3", "3 - 5", "5 - 7", "7 - 9", "9+" };
    inline const std::vector<std::string_view> QualityLabels = { "Any", "Curated", "Verified Mappers" };
    inline const std::vector<std::string_view> JapaneseLabels = { "Show", "Hide" };
    inline const std::vector<std::string_view> SearchInLabels = { "Everything", "Artist Only" };

    // Query string parameters to append to the search URL (each one starting with '&')
    std::string BuildExtraParams(std::string const& query);

    // BeatSaver name of the selected game mode, empty for "Any"
    std::string SelectedMode();

    // True if this map passes the filters that are applied locally
    bool Matches(BeatSaver::Beatmap const& map, std::string const& query);
}
