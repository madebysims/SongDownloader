#pragma once

#include <string>
#include <exception>
#include "./_config.h"

namespace SongDownloaderPlus {
    enum class SONGDOWNLOADER_EXPORT Exceptions {
        SiteError,
        NoMember,
        WrongType
    };

    class SONGDOWNLOADER_EXPORT JsonException : public std::exception {
    private:
        std::string error;
        std::string const message;
    public:
        explicit JsonException(SongDownloaderPlus::Exceptions key, const std::string& message);
        const char* what() const noexcept override {
            return error.c_str();
        }
    };
}
