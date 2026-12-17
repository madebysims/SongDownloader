#pragma once

#include <functional>
#include <string>

// Plays the BeatSaver preview (the short mp3 BeatSaver makes for every map) through the
// game's own SongPreviewPlayer, the same way BetterSongSearch does.
namespace SongPreview {
    // Starts the preview of this map, or stops it if it is the one already playing
    void Toggle(std::string const& hash, std::string const& previewUrl);

    // Stops any preview and goes back to the menu music
    void Stop();

    // Hash of the map being previewed (or loading), empty if none
    std::string const& CurrentHash();

    // Called whenever the playing preview changes, so the rows can update their buttons
    void SetOnChanged(std::function<void()> callback);
}
