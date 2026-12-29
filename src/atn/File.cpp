#include "atn/File.h"

#include "MemoryTag.h"
#include "atn/Loader.h"
#include "atn/MemoryManager.h"
#include "atn/StringUtil.h"

#include <revolution/DVD.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace atn {

static const char* const s_langNames[] = {"_jp", "_en", "_de", "_fr", "_es", "_it", "_xx"};

static int s_lang;
static int s_subLang;

void ReplaceBackslashes(char* path) {
    unsigned int length = strlen(path);
    for (unsigned int i = 0; i < length; i++) {
        if (path[i] == '\\') {
            path[i] = '/';
        }
    }
}

void ConvertPathChar(std::string& path) {
    for (unsigned int i = 0; i < path.length(); i++) {
        if (path[i] == '\\') {
            path[i] = '/';
        }
    }
}

bool FileExist(const char* name) {
    std::string path = GetFilePath(name);
    if (Loader::sInstance != 0 && Loader::sInstance->ExistsInFileSystem(path.c_str())) {
        return true;
    }
    ConvertPathChar(path);
    return DVDConvertPathToEntrynum(path.c_str()) != -1;
}

std::string GetFilePath(const char* name) {
    return FindFilePath(name);
}

std::string FileGetExtension(const std::string& path) {
    std::string::size_type pos = path.find_last_of('.');
    if (pos != std::string::npos) {
        return path.substr(pos + 1);
    }
    return std::string("");
}

std::string& FileChangeExtension(std::string& path, const std::string& extension) {
    std::string::size_type pos = path.find_last_of('.');
    if (pos != std::string::npos) {
        path = path.substr(0, pos + 1) + extension;
    } else {
        path += "." + extension;
    }
    return path;
}

// Position of the last separator.
static inline std::string::size_type FindSeparator(const std::string& path) {
    for (unsigned int i = 0; i < path.length(); i++) {
        std::string::size_type pos = path.length() - 1 - i;
        char c = path[pos];
        if (c == '\\' || c == '/') {
            return pos;
        }
    }
    return std::string::npos;
}

std::string FileGetBranchPath(const std::string& path) {
    return path.substr(0, FindSeparator(path));
}

std::string FileGetLeaf(const std::string& path) {
    std::string::size_type pos = FindSeparator(path);
    if (pos == std::string::npos) {
        return path;
    }
    return path.substr(pos + 1);
}

std::string FileGetNameWithoutExtension(const std::string& path) {
    std::string::size_type pos = path.find_last_of('.');
    if (pos != std::string::npos) {
        return path.substr(0, pos);
    }
    return path;
}

const char* ReplaceLanguageName(char* path) {
    char* found = strstr(path, s_langNames[LANG_NUM]);
    if (found != 0) {
        strncpy(found, s_langNames[s_lang], 3);
        return path;
    }
    return path;
}

std::string GetLanguagePath(const std::string& path) {
    char buffer[0x100];
    strcpy(buffer, path.c_str());
    ReplaceLanguageName(buffer);
    return std::string(buffer);
}

std::string GetSubLanguagePath(const std::string& path) {
    int lang = s_lang;
    SetLanguage(s_subLang);
    std::string result = GetLanguagePath(path);
    SetLanguage(lang);
    return result;
}

std::string RemoveLanguageName(const std::string& path) {
    std::string result = path;
    std::string languageName = s_langNames[s_lang];
    languageName += ".";
    std::string::size_type pos = result.find(languageName);
    if (pos != std::string::npos) {
        result.replace(pos, languageName.length() - 1, "");
    }
    languageName = s_langNames[s_subLang];
    languageName += ".";
    pos = result.find(languageName);
    if (pos != std::string::npos) {
        result.replace(pos, languageName.length() - 1, "");
    }
    languageName = s_langNames[LANG_NUM];
    languageName += ".";
    pos = result.find(languageName);
    if (pos != std::string::npos) {
        result.replace(pos, languageName.length() - 1, "");
    }
    return result;
}

int GetLangType() {
    return s_lang;
}

const char* GetLangTypeStr() {
    return s_langNames[s_lang] + 1;
}

void SetLanguage(int lang) {
    if (0 <= lang && lang < LANG_NUM) {
        s_lang = lang;
    }
}

int GetSubLanguage() {
    return s_subLang;
}

void SetSubLanguage(int lang) {
    if (0 <= lang && lang < LANG_NUM) {
        s_subLang = lang;
    }
}

char* FileReadBuffer(const char* name, unsigned int& size, bool direct) {
    if (Loader::sInstance != 0 && !direct) {
        return Loader::sInstance->ReadFile(name, (int*)&size, 0x20);
    }
    char* buffer = 0;
    DVDFileInfo info;
    if (DVDOpen(name, &info)) {
        size = info.length;
        buffer = (char*)MemoryManager::Instance()->AllocFromMem2(ROUND_UP(size, 32), 0x20, MEMORY_TAG_1, "", "", 0, 0);
        DVDReadPrio(&info, buffer, ROUND_UP(size, 32), 0, 2);
        DVDClose(&info);
    }
    return buffer;
}

void FileFreeBuffer(char* buffer, bool direct) {
    if (Loader::sInstance != 0 && !direct) {
        Loader::sInstance->FreeFile(buffer);
    } else if (buffer != 0) {
        MemoryManager::Instance()->Free(buffer);
    }
}

FileList::FileList() {
    Clear();
}

FileList::~FileList() {
    Clear();
}

int FileList::Add(const char* format, ...) {
    char buffer[0x100];
    va_list args;
    va_start(args, format);
    vsprintf(buffer, format, args);
    va_end(args);
    WorkStr work;
    work.mName = buffer;
    mStrings.push_back(work);
    return ++mCount;
}

int FileList::Find(const char* name, int ignoreCase) {
    char upperEntry[0x100];
    char upperName[0x100];
    const char* text;
    int result = -1;
    if (ignoreCase != 0) {
        strcpy(upperName, name);
        strupr(upperName);
        text = upperName;
    } else {
        text = name;
    }
    for (int i = 0; i < mCount; i++) {
        const char* entry;
        if (ignoreCase != 0) {
            strcpy(upperEntry, GetStrings(i));
            strupr(upperEntry);
            entry = upperEntry;
        } else {
            entry = GetStrings(i);
        }
        if (strstr(entry, text) != 0) {
            result = i;
            break;
        }
    }
    return result;
}

// Directory that is read after the entries of the current one, sizeof 0x10. The names are descriptive.
struct DirectoryNode {
    DirectoryNode* mNext;  // +0x00
    DVDDirEntry mEntry;    // +0x04
};

int GetFileList(FileList& list, const char* path, const char* extension, unsigned int flags) {
    int count = 0;
    DirectoryNode* directories = 0;
    DirectoryNode** last = &directories;
    int entryNum = DVDConvertPathToEntrynum(path);
    if (entryNum >= 0) {
        DVDDir dir;
        if (DVDFastOpenDir(entryNum, &dir)) {
            const char* name;
            while (true) {
                DVDDirEntry entry;
                if (!DVDReadDir(&dir, &entry)) {
                    if (flags & FileList::LIST_RECURSIVE) {
                        DirectoryNode* node = directories;
                        while (node != 0) {
                            char directory[0x100];
                            if (path[0] != '/') {
                                strcpy(directory, "/");
                            } else {
                                strcpy(directory, "");
                            }
                            strcat(directory, path);
                            if (path[strlen(path) - 1] != '/') {
                                strcat(directory, "/");
                            }
                            strcat(directory, node->mEntry.name);
                            count += GetFileList(list, directory, extension, flags);
                            DirectoryNode* previous = node;
                            node = node->mNext;
                            delete previous;
                        }
                    }
                    break;
                }
                name = entry.name;
                if (strcmp(name, ".svn") == 0) {
                    continue;
                }
                if (entry.isDir) {
                    if (flags & FileList::LIST_FULL_PATH) {
                        list.Add("%s/%s", path, name);
                    } else {
                        list.Add(name);
                    }
                    list.mStrings[list.GetCount() - 1].mType = FileList::WorkStr::TYPE_DIRECTORY;
                    count++;
                    if (flags & FileList::LIST_RECURSIVE) {
                        if ((*last = new (MEMORY_TAG_1, "", "", 0) DirectoryNode) == 0) {
                            break;
                        }
                        DirectoryNode* directory = *last;
                        directory->mNext = 0;
                        memcpy(&directory->mEntry, &entry, sizeof(entry));
                        last = &directory->mNext;
                    }
                } else if (extension == 0 || strcmp(extension, "*") == 0 ||
                           strcmp(name + strlen(name) - strlen(extension), extension) == 0) {
                    if (flags & FileList::LIST_FULL_PATH) {
                        list.Add("%s/%s", path, name);
                    } else {
                        list.Add(name);
                    }
                    list.mStrings[list.GetCount() - 1].mType = FileList::WorkStr::TYPE_FILE;
                    count++;
                }
            }
        }
    }
    if (Loader::sInstance != 0) {
        count += Loader::sInstance->ListFileSystem(&list, path, extension, flags);
    }
    return count;
}

}  // namespace atn
