#include "SongPreview.hpp"

#include "CustomLogger.hpp"

#include "bsml/shared/BSML/SharedCoroutineStarter.hpp"
#include "bsml/shared/BSML/MainThreadScheduler.hpp"
#include "bsml/shared/Helpers/delegates.hpp"
#include "bsml/shared/Helpers/getters.hpp"
#include "custom-types/shared/coroutine.hpp"

#include "GlobalNamespace/SongPreviewPlayer.hpp"
#include "System/Action.hpp"
#include "System/Collections/IEnumerator.hpp"
#include "UnityEngine/AudioClip.hpp"
#include "UnityEngine/AudioType.hpp"
#include "UnityEngine/Networking/DownloadHandlerAudioClip.hpp"
#include "UnityEngine/Networking/UnityWebRequest.hpp"
#include "UnityEngine/Networking/UnityWebRequestAsyncOperation.hpp"
#include "UnityEngine/Networking/UnityWebRequestMultimedia.hpp"
#include "UnityEngine/Object.hpp"
#include "Zenject/DiContainer.hpp"

namespace SongPreview {

    namespace {
        std::string currentHash;
        // True while the selected map's preview is loading or playing
        bool playing = false;
        // Increased on every Select/Stop, so a preview that finishes loading late is ignored
        int requestId = 0;
        std::function<void()> onChanged;

        void NotifyChanged() {
            if (onChanged) onChanged();
        }

        GlobalNamespace::SongPreviewPlayer* GetPlayer() {
            auto container = BSML::Helpers::GetDiContainer();
            if (!container) return nullptr;
            return container->Resolve<GlobalNamespace::SongPreviewPlayer*>();
        }

        // Plays the clip and starts it again each time it ends, like the game's previews, until
        // another song is selected or the screen is closed; then the clip is freed
        void PlayLooped(UnityEngine::AudioClip* clip, int id) {
            auto player = GetPlayer();
            if (!clip || !player || id != requestId) {
                if (clip) UnityEngine::Object::Destroy(clip);
                return;
            }
            std::function<void()> onFadeOut = [clip, id]() {
                if (id != requestId) {
                    UnityEngine::Object::Destroy(clip);
                    return;
                }
                // Ended by itself: start again on the next frame
                BSML::MainThreadScheduler::Schedule([clip, id] { PlayLooped(clip, id); });
            };
            player->CrossfadeTo(clip, -5, 0, clip->get_length(), BSML::MakeDelegate<System::Action*>(onFadeOut));
        }

        custom_types::Helpers::Coroutine LoadAndPlay(std::string url, std::string hash, int id) {
            auto request = UnityEngine::Networking::UnityWebRequestMultimedia::GetAudioClip(url, UnityEngine::AudioType::MPEG);
            co_yield reinterpret_cast<System::Collections::IEnumerator*>(request->SendWebRequest());

            if (request->GetError() != UnityEngine::Networking::UnityWebRequest::UnityWebRequestError::OK) {
                LOG_ERROR("Preview download failed: {}", url);
                request->Dispose();
                if (id == requestId) playing = false;
                co_return;
            }

            UnityW<UnityEngine::AudioClip> clip = UnityEngine::Networking::DownloadHandlerAudioClip::GetContent(request);
            request->Dispose();
            if (!clip) co_return;

            // Another preview was chosen (or Stop was pressed) while this one was loading
            auto player = GetPlayer();
            if (id != requestId || !player) {
                UnityEngine::Object::Destroy(clip);
                co_return;
            }

            PlayLooped(clip.unsafePtr(), id);
            co_return;
        }
    }

    void Select(std::string const& hash, std::string const& previewUrl) {
        if (hash.empty() || previewUrl.empty()) return;
        if (hash == currentHash && playing) return;  // already looping
        requestId++;
        playing = true;
        bool changed = hash != currentHash;
        currentHash = hash;
        if (changed) NotifyChanged();
        BSML::SharedCoroutineStarter::get_instance()->StartCoroutine(
            custom_types::Helpers::CoroutineHelper::New(LoadAndPlay(previewUrl, hash, requestId)));
    }

    void Stop() {
        requestId++;
        bool wasPlaying = playing;
        playing = false;
        currentHash.clear();
        if (wasPlaying) {
            if (auto player = GetPlayer()) player->CrossfadeToDefault();
        }
        NotifyChanged();
    }

    std::string const& CurrentHash() {
        return currentHash;
    }

    void SetOnChanged(std::function<void()> callback) {
        onChanged = std::move(callback);
    }
}
