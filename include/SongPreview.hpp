#pragma once

#include <functional>
#include <string>

// Plays the BeatSaver preview (the short mp3 BeatSaver makes for every map) through the
// game's own SongPreviewPlayer, the same way BetterSongSearch does.
namespace SongPreview {
    // Selects this map and plays its preview once. Selecting it again while it plays does
    // nothing; after it has ended, it plays again.
    void Select(std::string const& hash, std::string const& previewUrl);

    // Clears the selection, stops any preview and goes back to the menu music
    void Stop();

    // Hash of the selected map, empty if none
    std::string const& CurrentHash();

    // Called whenever the selection changes, so the rows can update their highlight
    void SetOnChanged(std::function<void()> callback);
}
