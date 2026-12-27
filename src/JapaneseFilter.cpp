#include "JapaneseFilter.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace JapaneseFilter {

    namespace {
        // Words and phrases that point to anime / Japanese music, looked for (as whole words,
        // any case) in the map name, description, song title, subtitle and artist
        const std::vector<std::string_view> KEYWORDS = {
            "anime", "anisong", "tv size", "tv-size", "tvsize", "tv ver", "tv version",
            "vocaloid", "utau", "hatsune miku", "miku", "kagamine", "megurine", "kaai yuki",
            "touhou", "j-pop", "jpop", "j-rock", "jrock", "love live", "hololive", "vtuber",
        };

        // Words too common in descriptions ("the opening of the song"), so only looked for in
        // the map name, song title and subtitle
        const std::vector<std::string_view> TITLE_KEYWORDS = {
            "opening", "ending theme", "japanese", "japan",
        };

        // Japanese artists, matched as whole words (any case) in the artist name
        const std::vector<std::string_view> ARTISTS = {
            "yoasobi", "kenshi yonezu", "aimer", "reol", "zutomayo", "zutto mayonaka de iinoni",
            "king gnu", "radwimps", "official hige dandism", "mrs. green apple", "mrs green apple",
            "one ok rock", "babymetal", "kana-boon", "linked horizon", "fripside", "claris",
            "sayuri", "milet", "yorushika", "ayase", "ikura", "lilas ikuta", "tuyu", "deco*27",
            "pinocchiop", "kairiki bear", "mafumafu", "spyair", "aqours", "camellia",
            "kobasolo", "nanahira", "kz", "livetune", "supercell", "ryo", "hiroyuki sawano",
            "yuki kajiura", "kalafina", "eir aoi", "nano", "kana nishino", "perfume",
            "kyary pamyu pamyu", "hoshimachi suisei", "houshou marine", "mori calliope",
            "kizuna ai",
        };

        // Short names that are only Japanese artists with this exact spelling and case
        // ("LiSA", not "Lisa" of BLACKPINK)
        const std::vector<std::string_view> ARTISTS_EXACT_CASE = {
            "LiSA", "Ado", "Eve", "Uru", "GIGA", "Hanatan", "Kanaria",
        };

        std::string ToLower(std::string_view text) {
            std::string result(text);
            std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) { return std::tolower(c); });
            return result;
        }

        bool IsWordCharacter(unsigned char c) {
            return std::isalnum(c) || c >= 0x80;  // letters of other alphabets count as letters
        }

        // True if `phrase` appears in `text` with no letter or digit right before or after it
        bool ContainsWord(std::string const& text, std::string_view phrase) {
            for (size_t pos = text.find(phrase); pos != std::string::npos; pos = text.find(phrase, pos + 1)) {
                bool startOk = pos == 0 || !IsWordCharacter(text[pos - 1]);
                size_t end = pos + phrase.size();
                bool endOk = end >= text.size() || !IsWordCharacter(text[end]);
                if (startOk && endOk) return true;
            }
            return false;
        }

        // True if the text has Japanese kana (hiragana, katakana, half-width katakana),
        // CJK ideographs (kanji), or Japanese punctuation and full-width letters
        bool HasJapaneseCharacters(std::string const& text) {
            for (size_t i = 0; i + 2 < text.size(); i++) {
                unsigned char a = text[i], b = text[i + 1], c = text[i + 2];
                if ((a & 0xF0) != 0xE0 || (b & 0xC0) != 0x80 || (c & 0xC0) != 0x80) continue;
                unsigned int code = ((a & 0x0F) << 12) | ((b & 0x3F) << 6) | (c & 0x3F);
                if ((code >= 0x3000 && code <= 0x30FF)      // Japanese punctuation, hiragana, katakana
                    || (code >= 0x3400 && code <= 0x4DBF)   // CJK ideographs extension A
                    || (code >= 0x4E00 && code <= 0x9FFF)   // CJK ideographs (kanji)
                    || (code >= 0xFF01 && code <= 0xFF9F))  // full-width letters, half-width katakana
                    return true;
            }
            return false;
        }
    }

    bool LooksJapanese(BeatSaver::Beatmap const& map) {
        auto const& metadata = map.GetMetadata();
        std::vector<std::string> texts = {
            metadata.GetSongName(), metadata.GetSongSubName(), metadata.GetSongAuthorName(), map.GetName(), map.GetDescription(),
        };

        for (auto const& text : texts) {
            if (HasJapaneseCharacters(text)) return true;
        }

        std::vector<std::string> lowered;
        for (auto const& text : texts) lowered.push_back(ToLower(text));
        for (auto const& text : lowered) {
            for (auto keyword : KEYWORDS) {
                if (ContainsWord(text, keyword)) return true;
            }
        }
        // Title-only words: song title, subtitle and map name (the first, second and fourth texts)
        for (size_t i : {0u, 1u, 3u}) {
            for (auto keyword : TITLE_KEYWORDS) {
                if (ContainsWord(lowered[i], keyword)) return true;
            }
        }

        // Artists: the song's artist, and the map name, which often is "Title - Artist"
        auto artist = ToLower(metadata.GetSongAuthorName());
        auto mapName = ToLower(map.GetName());
        for (auto name : ARTISTS) {
            if (ContainsWord(artist, name) || ContainsWord(mapName, name)) return true;
        }
        for (auto name : ARTISTS_EXACT_CASE) {
            if (ContainsWord(metadata.GetSongAuthorName(), name) || ContainsWord(map.GetName(), name)) return true;
        }
        return false;
    }
}
