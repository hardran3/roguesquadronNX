//
// RT64
//

#include "rt64_mapped_file.h"

#if !defined(_WIN32) && !defined(__SWITCH__)
#   include <cstring>
#   include <cstdio>
#   include <fcntl.h>
#   include <unistd.h>
#elif defined(__SWITCH__)
#   include <cstdlib>
#   include <cstdio>
#endif

namespace RT64 {
    MappedFile::MappedFile() {
        // Default constructor.
    }

    MappedFile::MappedFile(const std::filesystem::path &path) {
        open(path);
    }

    MappedFile::~MappedFile() {
#   if defined(_WIN32)
        if (fileView != nullptr) {
            UnmapViewOfFile(fileView);
        }
        
        if (fileMappingHandle != nullptr) {
            CloseHandle(fileMappingHandle);
        }

        if (fileHandle != nullptr) {
            CloseHandle(fileHandle);
        }
#   elif defined(__SWITCH__)
        if (fileView != nullptr) {
            std::free(fileView);
            fileView = nullptr;
        }

        if (fileHandle != nullptr) {
            std::fclose(static_cast<FILE *>(fileHandle));
            fileHandle = nullptr;
        }
#   else
        if (fileView != MAP_FAILED) {
            munmap(fileView, fileSize);
        }

        if (fileHandle != -1) {
            close(fileHandle);
        }
#   endif
    }

    bool MappedFile::open(const std::filesystem::path &path) {
#   if defined(_WIN32)
        fileHandle = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (fileHandle == INVALID_HANDLE_VALUE) {
            std::string pathStr = path.u8string();
            fprintf(stderr, "CreateFileW for %s failed with error %lu.\n", pathStr.c_str(), GetLastError());
            fileHandle = nullptr;
            return false;
        }

        if (!GetFileSizeEx(fileHandle, &fileSize)) {
            fprintf(stderr, "GetFileSizeEx failed with error %lu.\n", GetLastError());
            CloseHandle(fileHandle);
            fileHandle = nullptr;
            return false;
        }

        fileMappingHandle = CreateFileMappingW(fileHandle, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (fileMappingHandle == nullptr) {
            fprintf(stderr, "CreateFileMappingW failed with error %lu.\n", GetLastError());
            CloseHandle(fileHandle);
            fileHandle = nullptr;
            return false;
        }

        fileView = MapViewOfFile(fileMappingHandle, FILE_MAP_READ, 0, 0, 0);
        if (fileView == nullptr) {
            fprintf(stderr, "MapViewOfFile failed with error %lu.\n", GetLastError());
            CloseHandle(fileMappingHandle);
            CloseHandle(fileHandle);
            fileMappingHandle = nullptr;
            fileHandle = nullptr;
            return false;
        }

        return true;
#   elif defined(__SWITCH__)
        // No mmap on the Switch: read the whole file into memory.
        FILE *fp = std::fopen(path.c_str(), "rb");
        if (fp == nullptr) {
            fprintf(stderr, "fopen for %s failed.\n", path.c_str());
            return false;
        }

        std::fseek(fp, 0, SEEK_END);
        const long endPos = std::ftell(fp);
        if (endPos < 0) {
            fprintf(stderr, "ftell for %s failed.\n", path.c_str());
            std::fclose(fp);
            return false;
        }

        std::fseek(fp, 0, SEEK_SET);
        fileSize = static_cast<size_t>(endPos);
        fileView = std::malloc(fileSize > 0 ? fileSize : 1);
        if (fileView == nullptr) {
            std::fclose(fp);
            return false;
        }

        if (fileSize > 0 && std::fread(fileView, 1, fileSize, fp) != fileSize) {
            fprintf(stderr, "fread for %s failed.\n", path.c_str());
            std::free(fileView);
            fileView = nullptr;
            std::fclose(fp);
            return false;
        }

        fileHandle = fp;
        return true;
#   else
        fileHandle = ::open(path.c_str(), O_RDONLY);
        if (fileHandle == -1) {
            fprintf(stderr, "open for %s failed with error %s.\n", path.c_str(), strerror(errno));
            return false;
        }

        fileSize = lseek(fileHandle, 0, SEEK_END);
        if (fileSize == (off_t)(-1)) {
            fprintf(stderr, "lseek failed with error %s.\n", strerror(errno));
            close(fileHandle);
            fileHandle = -1;
            return false;
        }

        fileView = mmap(nullptr, fileSize, PROT_READ, MAP_PRIVATE, fileHandle, 0);
        if (fileView == MAP_FAILED) {
            fprintf(stderr, "mmap failed with error %s.\n", strerror(errno));
            close(fileHandle);
            fileHandle = -1;
            return false;
        }

        return true;
#   endif
    }

    bool MappedFile::isOpen() const {
#   if defined(_WIN32) || defined(__SWITCH__)
        return (fileView != nullptr);
#   else
        return (fileView != MAP_FAILED);
#   endif
    }

    uint8_t *MappedFile::data() const {
        return reinterpret_cast<uint8_t *>(fileView);
    }

    size_t MappedFile::size() const {
#   if defined(_WIN32)
        return fileSize.QuadPart;
#   elif defined(__SWITCH__)
        return fileSize;
#   else
        return static_cast<size_t>(fileSize);
#   endif
    }
};
