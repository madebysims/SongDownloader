#pragma once

#include "Types/BeatSaver/Beatmap.hpp"

// Decides whether a map is a Japanese / anime song, for the "Japanese/Anime: Hide" filter.
// BeatSaver tags (anime, j-pop, j-rock, vocaloid) are excluded by the search itself; this
// catches the many maps without those tags.
namespace JapaneseFilter {
    bool LooksJapanese(BeatSaver::Beatmap const& map);
}
