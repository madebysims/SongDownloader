#include "CustomTypes/DownloadSongsFlowCoordinator.hpp"

#include "CustomLogger.hpp"
#include "SongPreview.hpp"

#include "bsml/shared/Helpers/creation.hpp"
#include "HMUI/NoTransitionsButton.hpp"
using namespace BSML::Helpers;
using namespace SongDownloaderPlus;

DEFINE_TYPE(SongDownloaderPlus, DownloadSongsFlowCoordinator);

void DownloadSongsFlowCoordinator::Awake(){
    fcInstance = this;

    if(!DownloadSongsOptionsViewController)
        DownloadSongsOptionsViewController = CreateViewController<SongDownloaderPlus::DownloadSongsOptionsViewController*>();
    if(!DownloadSongsSearchViewController)
        DownloadSongsSearchViewController = CreateViewController<SongDownloaderPlus::DownloadSongsSearchViewController*>();
    if(!DownloadSongsPlaylistViewController)
        DownloadSongsPlaylistViewController = CreateViewController<SongDownloaderPlus::DownloadSongsPlaylistViewController*>();
}

void DownloadSongsFlowCoordinator::DidActivate(bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling){
    if(firstActivation){
        SetTitle("Download Songs", HMUI::ViewController::AnimationType::In);
        showBackButton = true;
        ProvideInitialViewControllers(DownloadSongsSearchViewController, DownloadSongsOptionsViewController, DownloadSongsPlaylistViewController, nullptr, nullptr);
    }
}

void DownloadSongsFlowCoordinator::BackButtonWasPressed(HMUI::ViewController* topViewController){
    SongPreview::Stop();
    this->_parentFlowCoordinator->DismissFlowCoordinator(this, HMUI::ViewController::AnimationDirection::Horizontal, nullptr, false);
}

void DownloadSongsFlowCoordinator::Close(bool immediately) {
    SongPreview::Stop();
    this->_parentFlowCoordinator->DismissFlowCoordinator(this, HMUI::ViewController::AnimationDirection::Horizontal, nullptr, immediately);
}

void DownloadSongsFlowCoordinator::GoToSongSelect() {
    SafePtrUnity<UnityEngine::GameObject> songSelectButton = UnityEngine::GameObject::Find(il2cpp_utils::newcsstr("SoloButton")).unsafePtr();
    if (!songSelectButton) {
        songSelectButton = UnityEngine::GameObject::Find(il2cpp_utils::newcsstr("Wrapper/BeatmapWithModifiers/BeatmapSelection/EditButton"));
    }
    if (!songSelectButton) {
        return;
    }
    songSelectButton->GetComponent<HMUI::NoTransitionsButton *>()->Press();
}