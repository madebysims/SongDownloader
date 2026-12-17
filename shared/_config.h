#pragma once

// This copy runs next to the original SongDownloader, which exports the same functions:
// keep ours private so the two mods never call into each other.
#define SONGDOWNLOADER_EXPORT
#ifdef __cplusplus
#define SONGDOWNLOADER_EXPORT_FUNC extern "C" __attribute__((visibility("default")))
#else
#define SONGDOWNLOADER_EXPORT_FUNC __attribute__((visibility("default")))
#endif
