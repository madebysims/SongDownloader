#pragma once
#include "config-utils/shared/config-utils.hpp"

DECLARE_CONFIG(ModConfig) {

    CONFIG_VALUE(Service, std::string, "Service", "BeatSaver", "Selected Service to get Information from!");
    CONFIG_VALUE(ListType_BeatSaver, std::string, "List_BeatSaver", "Search", "What Type of Information to display!");
    CONFIG_VALUE(ListType_ScoreSaber, std::string, "ListType_ScoreSaber", "Top Trending", "What Type of Information to display!");
    CONFIG_VALUE(AutoMapper, std::string, "AutoMapper", "", "Show auto-generated Beatmaps");
    CONFIG_VALUE(SortOrder, std::string, "Sort Order", "Relevance", "How results should be sorted");
    CONFIG_VALUE(NE, std::string, "NE", "", "If NoodleExtensions maps should be included in search results");
    CONFIG_VALUE(ME, std::string, "ME", "", "If MappingExtensions maps should be included in search results");
    CONFIG_VALUE(Chroma, std::string, "Chroma", "", "If Chroma maps should be included in search results");
    CONFIG_VALUE(Ranked, std::string, "Ranked_BeatSaver", "", "If Ranked maps should be included in search results");

    CONFIG_VALUE(BookmarkUsername, std::string, "BookmarkUsername", "");

    // Extra BeatSaver search filters (shown in the right-hand panel)
    CONFIG_VALUE(MinUpVotes, std::string, "Min Upvotes", "Any", "Popularity: only maps with at least this many upvotes");
    // Saved under a new name so old percentage choices ("80%") are not reused as star labels
    CONFIG_VALUE(MinStars, std::string, "Min Stars", "Any", "Rating from upvotes and downvotes: 5 stars = 100% liked");
    CONFIG_VALUE(UploadedWithin, std::string, "Uploaded", "Any time", "Only maps uploaded recently");
    CONFIG_VALUE(Quality, std::string, "Quality", "Any", "Curated: maps picked by BeatSaver curators. Verified Mappers: maps by verified mappers");
    CONFIG_VALUE(Japanese, std::string, "Japanese/Anime", "Show", "Hide: leaves out maps tagged Anime, J-Pop, J-Rock or Vocaloid, maps with Japanese writing or anime words, and known Japanese artists");
    CONFIG_VALUE(Mode, std::string, "Mode", "Any", "Only maps with this game mode (360, 90, One Saber...)");
    CONFIG_VALUE(Difficulty, std::string, "Difficulty", "Any", "Only maps that have this difficulty");
    CONFIG_VALUE(NPSRange, std::string, "NPS", "Any", "Notes per second (on the selected difficulty, if any)");
    // Favorite filter combinations (filter values joined with '|', empty = not saved yet)
    CONFIG_VALUE(Preset1, std::string, "Favorite Filters 1", "");
    CONFIG_VALUE(Preset2, std::string, "Favorite Filters 2", "");
    CONFIG_VALUE(Preset3, std::string, "Favorite Filters 3", "");
    CONFIG_VALUE(SearchIn, std::string, "Search In", "Everything", "Artist Only: keep maps whose artist contains the search text");
};
