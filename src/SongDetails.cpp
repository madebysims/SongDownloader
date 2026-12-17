#include "SongDetails.hpp"

#include <algorithm>
#include <string>

#include "SearchFilters.hpp"

#include "bsml/shared/BSML-Lite.hpp"
#include "bsml/shared/BSML/Components/Backgroundable.hpp"
#include "fmt/format.h"

#include "HMUI/CurvedTextMeshPro.hpp"
#include "TMPro/FontStyles.hpp"
#include "TMPro/TextAlignmentOptions.hpp"
#include "UnityEngine/RectOffset.hpp"
#include "UnityEngine/UI/LayoutElement.hpp"
#include "UnityEngine/UI/VerticalLayoutGroup.hpp"
#include "UnityEngine/Vector2.hpp"

namespace SongDetails {

    namespace {
        constexpr float PANEL_WIDTH = 66.0f;
        constexpr float TEXT_HEIGHT = 24.0f;

        UnityW<HMUI::CurvedTextMeshPro> text;

        // Italian decimal comma: 6.1 -> "6,1"
        std::string Decimal(double value, int digits = 1) {
            auto result = fmt::format("{:.{}f}", value, digits);
            std::replace(result.begin(), result.end(), '.', ',');
            return result;
        }

        std::string Duration(int seconds) {
            return fmt::format("{}:{:02}", seconds / 60, seconds % 60);
        }

        std::string DifficultyName(std::string const& difficulty) {
            return difficulty == "ExpertPlus" ? "Expert+" : difficulty;
        }

        std::string ModeName(std::string const& mode) {
            for (size_t i = 1; i < SearchFilters::ModeValues.size(); i++) {
                if (mode == SearchFilters::ModeValues[i]) return std::string(SearchFilters::ModeLabels[i]);
            }
            return mode;
        }

        // Jump distance in meters, computed the way the game does from NJS, BPM and offset
        float JumpDistance(float njs, float bpm, float offset) {
            if (njs <= 0 || bpm <= 0) return 0;
            float beatSeconds = 60.0f / bpm;
            float halfJump = 4.0f;
            while (njs * beatSeconds * halfJump > 17.999f) halfJump /= 2.0f;
            halfJump = std::max(halfJump + offset, 0.25f);
            return njs * beatSeconds * halfJump * 2.0f;
        }

        // Mode to show: the one in the filter, else Standard, else the first the map has
        std::string ModeToShow(std::vector<BeatSaver::BeatmapDifficulty> const& diffs) {
            auto has = [&diffs](std::string const& mode) {
                return std::any_of(diffs.begin(), diffs.end(), [&mode](auto const& d) { return d.GetCharacteristic() == mode; });
            };
            auto selected = SearchFilters::SelectedMode();
            if (!selected.empty() && has(selected)) return selected;
            if (has("Standard")) return "Standard";
            return diffs.empty() ? "" : diffs.front().GetCharacteristic();
        }

        void SetText(std::string const& value) {
            if (text) text->set_text(value);
        }
    }

    void CreatePanel(UnityEngine::Transform* parent) {
        auto layout = BSML::Lite::CreateVerticalLayoutGroup(parent);
        static ConstString backgroundName("round-rect-panel");
        layout->get_gameObject()->AddComponent<BSML::Backgroundable*>()->ApplyBackground(backgroundName);
        layout->set_padding(UnityEngine::RectOffset::New_ctor(3, 3, 2, 2));

        text = BSML::Lite::CreateText(layout->get_transform(), "", TMPro::FontStyles::Normal, 2.6f, UnityEngine::Vector2(0, 0), UnityEngine::Vector2(PANEL_WIDTH, TEXT_HEIGHT));
        text->set_alignment(TMPro::TextAlignmentOptions::TopLeft);
        text->set_richText(true);
        auto layoutElement = text->get_gameObject()->AddComponent<UnityEngine::UI::LayoutElement*>();
        layoutElement->set_preferredWidth(PANEL_WIDTH);
        layoutElement->set_preferredHeight(TEXT_HEIGHT);
        Clear();
    }

    void Show(BeatSaver::Beatmap const& map) {
        auto const& metadata = map.GetMetadata();
        std::string result = fmt::format("<size=120%><noparse>{}</noparse></size>\n", metadata.GetSongName());
        result += fmt::format("Durata {}  ·  {} BPM\n", Duration(metadata.GetDuration()), Decimal(metadata.GetBPM(), metadata.GetBPM() == static_cast<int>(metadata.GetBPM()) ? 0 : 1));

        if (map.GetVersions().empty()) {
            SetText(result);
            return;
        }
        auto const& diffs = map.GetVersions().front().GetDiffs();
        auto mode = ModeToShow(diffs);
        result += fmt::format("<color=#AAAAAA>{}</color>\n", ModeName(mode));

        for (auto const& diff : diffs) {
            if (diff.GetCharacteristic() != mode) continue;
            float jd = JumpDistance(diff.GetNJS(), metadata.GetBPM(), diff.GetOffset());
            result += fmt::format("<color=#FFC83D>{}</color>  {} NPS · {} cubi · NJS {}{}\n",
                DifficultyName(diff.GetDifficulty()),
                Decimal(diff.GetNPS()),
                diff.GetNotes(),
                Decimal(diff.GetNJS()),
                jd > 0 ? " · JD " + Decimal(jd) + " m" : "");
        }
        SetText(result);
    }

    void Clear() {
        SetText("<color=#888888>Tocca una canzone per vedere durata, BPM, NPS, cubi e distanza di salto.</color>");
    }
}
