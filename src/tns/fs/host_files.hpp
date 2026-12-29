#pragma once

// Files, folders and threads of the host, without the global operator new (see host_alloc.hpp),
// which rules out std::filesystem and std::thread.
//
// Paths are UTF-8 with '/' on every host. Functions that return an int give 0 or an errno value.

#include "../sys/host_alloc.hpp"

#include <cerrno>
#include <cstring>
#include <memory>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <direct.h>
#include <io.h>
#include <process.h>
#else
#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace tns {

#ifdef _WIN32
using WideString = std::basic_string<wchar_t, std::char_traits<wchar_t>, HostAllocator<wchar_t>>;

inline WideString toWide(const HostString& text) {
    const int size = static_cast<int>(text.size());
    WideString wide(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), size,
                                                            nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), size, &wide[0], static_cast<int>(wide.size()));
    return wide;
}

inline HostString toUtf8(const wchar_t* wide) {
    const int size = static_cast<int>(wcslen(wide));
    HostString text(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, wide, size, nullptr, 0,
                                                            nullptr, nullptr)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, size, &text[0], static_cast<int>(text.size()), nullptr,
                        nullptr);
    return text;
}

inline int toErrno(DWORD error) {
    switch (error) {
    case ERROR_SUCCESS: return 0;
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND: return ENOENT;
    case ERROR_DIRECTORY: return ENOTDIR;
    case ERROR_FILE_EXISTS:
    case ERROR_ALREADY_EXISTS: return EEXIST;
    case ERROR_ACCESS_DENIED:
    case ERROR_SHARING_VIOLATION:
    case ERROR_WRITE_PROTECT: return EACCES;
    case ERROR_HANDLE_DISK_FULL:
    case ERROR_DISK_FULL: return ENOSPC;
    default: return EIO;
    }
}
#endif

// The folder named by the environment variable, or `fallback` if it is unset or empty.
inline HostString getRootDir(const char* variable, const char* fallback) {
#ifdef _WIN32
    const wchar_t* value = _wgetenv(toWide(variable).c_str());
    return value != nullptr && value[0] != L'\0' ? toUtf8(value) : HostString(fallback);
#else
    const char* value = std::getenv(variable);
    return value != nullptr && value[0] != '\0' ? value : fallback;
#endif
}

// ---- Files ----

struct FileCloser {
    void operator()(std::FILE* file) const { std::fclose(file); }
};
using FilePtr = std::unique_ptr<std::FILE, FileCloser>;

// The modes are those of fopen.
inline FilePtr openHostFile(const HostString& path, const char* mode) {
#ifdef _WIN32
    return FilePtr(_wfopen(toWide(path).c_str(), toWide(mode).c_str()));
#else
    return FilePtr(std::fopen(path.c_str(), mode));
#endif
}

enum class FileType { None, File, Folder, Link, Other };

struct FileInfo {
    FileType type;
    u64 size; // files only
};

// Never tells of a Link unless `follow` is off.
inline FileInfo getFileInfo(const HostString& path, bool follow = true) {
#ifdef _WIN32
    const WideString wide = toWide(path);
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(wide.c_str(), GetFileExInfoStandard, &data)) {
        return {FileType::None, 0};
    }
    DWORD attributes = data.dwFileAttributes;
    u64 size = static_cast<u64>(data.nFileSizeHigh) << 32 | data.nFileSizeLow;

    // Not all of these are links: files that a cloud service manages also have the attribute.
    if (attributes & FILE_ATTRIBUTE_REPARSE_POINT) {
        if (!follow) {
            WIN32_FIND_DATAW found;
            const HANDLE search = FindFirstFileW(wide.c_str(), &found);
            if (search == INVALID_HANDLE_VALUE) {
                return {FileType::Other, 0};
            }
            FindClose(search);
            if (found.dwReserved0 == IO_REPARSE_TAG_SYMLINK ||
                found.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT) {
                return {FileType::Link, 0};
            }
        } else {
            const HANDLE file = CreateFileW(
                wide.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
            if (file == INVALID_HANDLE_VALUE) {
                return {FileType::None, 0}; // leads nowhere
            }
            BY_HANDLE_FILE_INFORMATION target;
            const BOOL isKnown = GetFileInformationByHandle(file, &target);
            CloseHandle(file);
            if (!isKnown) {
                return {FileType::Other, 0};
            }
            attributes = target.dwFileAttributes;
            size = static_cast<u64>(target.nFileSizeHigh) << 32 | target.nFileSizeLow;
        }
    }
    if (attributes & FILE_ATTRIBUTE_DIRECTORY) return {FileType::Folder, 0};
    if (attributes & FILE_ATTRIBUTE_DEVICE) return {FileType::Other, 0};
    return {FileType::File, size};
#else
    struct stat data;
    if ((follow ? stat(path.c_str(), &data) : lstat(path.c_str(), &data)) != 0) {
        return {FileType::None, 0};
    }
    if (S_ISDIR(data.st_mode)) return {FileType::Folder, 0};
    if (S_ISREG(data.st_mode)) return {FileType::File, static_cast<u64>(data.st_size)};
    return {S_ISLNK(data.st_mode) ? FileType::Link : FileType::Other, 0};
#endif
}

inline bool isFolder(const HostString& path) { return getFileInfo(path).type == FileType::Folder; }

// Lists the names in a folder, in the order of the host.
inline int listFolder(const HostString& path, HostVector<HostString>& names) {
    names.clear();
#ifdef _WIN32
    WIN32_FIND_DATAW found;
    const HANDLE search = FindFirstFileW(toWide(path + "/*").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) {
        return toErrno(GetLastError());
    }
    do {
        if (wcscmp(found.cFileName, L".") != 0 && wcscmp(found.cFileName, L"..") != 0) {
            names.push_back(toUtf8(found.cFileName));
        }
    } while (FindNextFileW(search, &found));
    const DWORD error = GetLastError();
    FindClose(search);
    return error == ERROR_NO_MORE_FILES ? 0 : toErrno(error);
#else
    DIR* dir = opendir(path.c_str());
    if (dir == nullptr) {
        return errno;
    }
    errno = 0;
    while (const dirent* entry = readdir(dir)) {
        if (std::strcmp(entry->d_name, ".") != 0 && std::strcmp(entry->d_name, "..") != 0) {
            names.push_back(entry->d_name);
        }
        errno = 0;
    }
    const int error = errno;
    closedir(dir);
    return error;
#endif
}

// EEXIST if there is anything with this name.
inline int createFolder(const HostString& path) {
#ifdef _WIN32
    return _wmkdir(toWide(path).c_str()) == 0 ? 0 : errno;
#else
    return mkdir(path.c_str(), 0777) == 0 ? 0 : errno;
#endif
}

// Also creates the folders above it. No error if it is there already.
inline int createFolders(const HostString& path) {
    if (isFolder(path)) {
        return 0;
    }
#ifdef _WIN32
    const size_t slash = path.find_last_of("/\\");
#else
    const size_t slash = path.rfind('/');
#endif
    if (slash != HostString::npos && slash > 0) {
        const int error = createFolders(path.substr(0, slash));
        if (error != 0) {
            return error;
        }
    }
    const int error = createFolder(path);
    return error == EEXIST && isFolder(path) ? 0 : error;
}

// Deletes a file, a link or an empty folder.
inline int removePath(const HostString& path) {
#ifdef _WIN32
    const WideString wide = toWide(path);
    const DWORD attributes = GetFileAttributesW(wide.c_str());
    const bool isDir =
        attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    return (isDir ? _wrmdir(wide.c_str()) : _wunlink(wide.c_str())) == 0 ? 0 : errno;
#else
    return std::remove(path.c_str()) == 0 ? 0 : errno;
#endif
}

// Deletes a folder with everything in it. Links are deleted, not followed.
inline int removeAll(const HostString& path) {
    if (getFileInfo(path, false).type == FileType::Folder) {
        HostVector<HostString> names;
        int error = listFolder(path, names);
        for (size_t i = 0; error == 0 && i < names.size(); i++) {
            error = removeAll(path + "/" + names[i]);
        }
        if (error != 0) {
            return error;
        }
    }
    return removePath(path);
}

// Replaces a file at `to`.
inline int renamePath(const HostString& from, const HostString& to) {
#ifdef _WIN32
    return MoveFileExW(toWide(from).c_str(), toWide(to).c_str(), MOVEFILE_REPLACE_EXISTING)
               ? 0
               : toErrno(GetLastError());
#else
    return std::rename(from.c_str(), to.c_str()) == 0 ? 0 : errno;
#endif
}

// Replaces a file at `to`.
inline int copyFile(const HostString& from, const HostString& to) {
    const FilePtr source = openHostFile(from, "rb");
    if (source == nullptr) {
        return errno;
    }
    FilePtr target = openHostFile(to, "wb");
    if (target == nullptr) {
        return errno;
    }

    char buffer[0x4000];
    size_t count;
    while ((count = std::fread(buffer, 1, sizeof(buffer), source.get())) > 0) {
        if (std::fwrite(buffer, 1, count, target.get()) != count) {
            return errno;
        }
    }
    if (std::ferror(source.get())) {
        return EIO;
    }
    return std::fclose(target.release()) == 0 ? 0 : errno;
}

// Whether the path is the top of a file system, "/" or "C:\". Also if that cannot be found out.
inline bool isFileSystemRoot(const HostString& path) {
#ifdef _WIN32
    wchar_t full[MAX_PATH];
    const DWORD length = GetFullPathNameW(toWide(path).c_str(), MAX_PATH, full, nullptr);
    return length <= 3 && (length == 0 || full[1] == L':');
#else
    char* full = realpath(path.c_str(), nullptr);
    const bool isRoot = full == nullptr || std::strcmp(full, "/") == 0;
    std::free(full);
    return isRoot;
#endif
}

// ---- Threads ----

// Starts a thread that runs `Run`, which never returns. False if the host has no more threads.
template <void (*Run)()>
bool startThread() {
    const size_t STACK_SIZE = 1024 * 1024; // the default of macOS is half of that
#ifdef _WIN32
    const uintptr_t thread = _beginthreadex(
        nullptr, static_cast<unsigned>(STACK_SIZE),
        [](void*) -> unsigned {
            Run();
            return 0;
        },
        nullptr, 0, nullptr);
    if (thread == 0) {
        return false;
    }
    CloseHandle(reinterpret_cast<HANDLE>(thread));
    return true;
#else
    pthread_attr_t attributes;
    if (pthread_attr_init(&attributes) != 0) {
        return false;
    }
    pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&attributes, STACK_SIZE);
    pthread_t thread;
    const int error = pthread_create(
        &thread, &attributes,
        [](void*) -> void* {
            Run();
            return nullptr;
        },
        nullptr);
    pthread_attr_destroy(&attributes);
    return error == 0;
#endif
}

} // namespace tns
