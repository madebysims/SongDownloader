#include "SearchFilters.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <optional>
#include <utility>

#include "ModConfig.hpp"

namespace SearchFilters {

    namespace {
        // Page size used while a local filter is active (the API allows up to 100)
        constexpr int FILTERED_PAGE_SIZE = 100;

        std::string ToLower(std::string_view text) {
            std::string result(text);
            std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) { return std::tolower(c); });
            return result;
        }

        std::string Trim(std::string_view text) {
            auto start = text.find_first_not_of(" \t");
            if (start == std::string_view::npos) return "";
            auto end = text.find_last_not_of(" \t");
            return std::string(text.substr(start, end - start + 1));
        }

        // "Expert+" in the dropdown is called "ExpertPlus" by BeatSaver
        std::string SelectedDifficulty() {
            auto value = getModConfig().Difficulty.GetValue();
            if (value == "Any") return "";
            if (value == "Expert+") return "ExpertPlus";
            return value;
        }

        // NPS range of the dropdown; nullopt for "Any"
        std::optional<std::pair<float, float>> SelectedNPSRange() {
            auto value = getModConfig().NPSRange.GetValue();
            if (value == "0 - 3") return std::make_pair(0.0f, 3.0f);
            if (value == "3 - 5") return std::make_pair(3.0f, 5.0f);
            if (value == "5 - 7") return std::make_pair(5.0f, 7.0f);
            if (value == "7 - 9") return std::make_pair(7.0f, 9.0f);
            if (value == "9+") return std::make_pair(9.0f, 1000.0f);
            return std::nullopt;
        }

    }

    std::string SelectedMode() {
        auto value = getModConfig().Mode.GetValue();
        for (size_t i = 1; i < ModeLabels.size(); i++) {
            if (value == ModeLabels[i]) return std::string(ModeValues[i]);
        }
        return "";
    }

    namespace {
        bool ArtistOnly(std::string const& query) {
            return getModConfig().SearchIn.GetValue() == "Artist Only" && !Trim(query).empty();
        }

        bool HasLocalFilter(std::string const& query) {
            return !SelectedDifficulty().empty() || ArtistOnly(query);
        }

        // Date N months ago, in the ISO format the API expects
        std::string MonthsAgo(int months) {
            auto now = std::chrono::system_clock::now();
            auto then = now - std::chrono::hours(24 * 30 * months);
            std::time_t time = std::chrono::system_clock::to_time_t(then);
            std::tm tm{};
            gmtime_r(&time, &tm);
            char buffer[32];
            std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT00:00:00Z", &tm);
            return buffer;
        }
    }

    std::string BuildExtraParams(std::string const& query) {
        std::string params;
        auto& config = getModConfig();

        // Popularity
        auto upvotes = config.MinUpVotes.GetValue();
        if (upvotes != "Any") params += "&minUpVotes=" + upvotes;

        // Stars -> minimum rating (4 stars = 0.8)
        auto stars = config.MinStars.GetValue();
        for (size_t i = 1; i < MinStarsLabels.size(); i++) {
            if (stars == MinStarsLabels[i]) params += "&minRating=" + std::string(MinStarsRatings[i]);
        }

        // Upload date
        auto uploaded = config.UploadedWithin.GetValue();
        if (uploaded == "Last month") params += "&from=" + MonthsAgo(1);
        else if (uploaded == "Last 6 months") params += "&from=" + MonthsAgo(6);
        else if (uploaded == "Last year") params += "&from=" + MonthsAgo(12);
        else if (uploaded == "Last 2 years") params += "&from=" + MonthsAgo(24);

        // NPS: the API checks it on any difficulty; Matches() re-checks it on the selected one
        if (auto nps = SelectedNPSRange()) {
            params += "&minNps=" + std::to_string(nps->first);
            if (nps->second < 1000.0f) params += "&maxNps=" + std::to_string(nps->second);
        }

        auto mode = SelectedMode();
        if (!mode.empty()) params += "&characteristics=" + mode;

        // Japanese / anime: leave out maps with these BeatSaver tags ("!" excludes a tag)
        if (config.Japanese.GetValue() == "Hide") params += "&tags=!anime,!j-pop,!j-rock,!vocaloid";

        // Quality: curated maps (picked by BeatSaver curators) or maps by verified mappers
        auto quality = config.Quality.GetValue();
        if (quality == "Curated") params += "&curated=true";
        else if (quality == "Verified Mappers") params += "&verified=true";

        if (HasLocalFilter(query)) params += "&pageSize=" + std::to_string(FILTERED_PAGE_SIZE);

        return params;
    }

    namespace {
        // True if the text has Japanese kana (hiragana U+3040-309F, katakana U+30A0-30FF,
        // half-width katakana U+FF66-FF9F); these are 3-byte UTF-8 sequences
        bool HasJapaneseLetters(std::string const& text) {
            for (size_t i = 0; i + 2 < text.size(); i++) {
                unsigned char a = text[i], b = text[i + 1], c = text[i + 2];
                if ((a & 0xF0) != 0xE0 || (b & 0xC0) != 0x80 || (c & 0xC0) != 0x80) continue;
                unsigned int code = ((a & 0x0F) << 12) | ((b & 0x3F) << 6) | (c & 0x3F);
                if ((code >= 0x3040 && code <= 0x30FF) || (code >= 0xFF66 && code <= 0xFF9F)) return true;
            }
            return false;
        }
    }

    bool Matches(BeatSaver::Beatmap const& map, std::string const& query) {
        // Also catch Japanese songs that have no tag
        if (getModConfig().Japanese.GetValue() == "Hide") {
            auto const& metadata = map.GetMetadata();
            if (HasJapaneseLetters(metadata.GetSongName()) || HasJapaneseLetters(metadata.GetSongSubName()) || HasJapaneseLetters(metadata.GetSongAuthorName())) return false;
        }

        if (ArtistOnly(query)) {
            auto artist = ToLower(map.GetMetadata().GetSongAuthorName());
            if (artist.find(ToLower(Trim(query))) == std::string::npos) return false;
        }

        // Difficulty and NPS are checked on the selected game mode, if any
        auto difficulty = SelectedDifficulty();
        auto nps = SelectedNPSRange();
        auto mode = SelectedMode();
        if (difficulty.empty() && !nps && mode.empty()) return true;
        if (map.GetVersions().empty()) return false;

        for (auto const& diff : map.GetVersions().front().GetDiffs()) {
            if (!mode.empty() && diff.GetCharacteristic() != mode) continue;
            if (!difficulty.empty() && diff.GetDifficulty() != difficulty) continue;
            if (nps && (diff.GetNPS() < nps->first || diff.GetNPS() > nps->second)) continue;
            return true;
        }
        return false;
    }
}
