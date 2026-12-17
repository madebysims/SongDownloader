#pragma once

#include <functional>
#include <string>

// Plays the BeatSaver preview (the short mp3 BeatSaver makes for every map) through the
// game's own SongPreviewPlayer, the same way BetterSongSearch does.
namespace SongPreview {
    // Selects this map and plays its preview, like selecting a song in the game.
    // Selecting the map that is already playing does nothing; if its preview has
    // finished, it plays again.
    void Select(std::string const& hash, std::string const& previewUrl);

    // Clears the selection, stops any preview and goes back to the menu music
    void Stop();

    // Hash of the selected map, empty if none
    std::string const& CurrentHash();

    // Called whenever the selection changes, so the rows can update their highlight
    void SetOnChanged(std::function<void()> callback);
}
