#pragma once

#include "Types/BeatSaver/Beatmap.hpp"
#include "UnityEngine/Transform.hpp"

// Small panel with the details of the selected song: length, BPM and, for each difficulty
// of the shown game mode, NPS, number of cubes, NJS and jump distance (JD).
namespace SongDetails {
    // Creates the panel (inside a layout group)
    void CreatePanel(UnityEngine::Transform* parent);

    // Shows the details of this map
    void Show(BeatSaver::Beatmap const& map);

    // Back to the "select a song" hint
    void Clear();
}
