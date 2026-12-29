#pragma once
#ifndef ATN_FILE_H
#define ATN_FILE_H

#include "std/basic_string.h"
#include "std/vector.h"

// File name and file access helpers of namespace atn. The function names without an address are in LastWorld_tools.rso;
// the name of the header is descriptive.
namespace atn {

// Language of the text and texture files: _jp, _en, _de, _fr, _es, _it.
enum { LANG_NUM = 6 };

int GetLangType();              // 0x8006BA30, name descriptive: language number
void SetLanguage(int lang);     // 0x8006BA54, name descriptive: sets it, ignores numbers out of range
int GetSubLanguage();           // 0x8006BA6C, name descriptive: language number of the voices and of the sound archive
void SetSubLanguage(int lang);  // 0x8006BA74, name descriptive
const char* GetLangTypeStr();   // 0x8006BA38: "jp", "en", ...

void ReplaceBackslashes(char* path);  // 0x8006A950, name descriptive: turns \ into /
void ConvertPathChar(std::string& path);  // 0x8006A9A4: turns \ into /

bool FileExist(const char* name);                                  // 0x8006AA20
// 0x8006AB54, name descriptive: path in the file system
std::string GetFilePath(const char* name);
// 0x8046CC90, name descriptive: adds the directory of the file type
std::string FindFilePath(const std::string& name);
std::string FileGetExtension(const std::string& path);             // 0x8006AC08: "a/b.csv" -> "csv"
std::string& FileChangeExtension(std::string& path, const std::string& extension);  // 0x8006AD24
std::string FileGetBranchPath(const std::string& path);            // 0x8006B0C8: "a/b.csv" -> "a"
std::string FileGetLeaf(const std::string& path);                  // 0x8006B174: "a/b.csv" -> "b.csv"
std::string FileGetNameWithoutExtension(const std::string& path);  // 0x8006B2D8: "a/b.csv" -> "a/b"

// Replaces the "_xx" of a file name by the current language, "_jp" and so on.
const char* ReplaceLanguageName(char* path);        // 0x8006B404, name descriptive: in place
std::string GetLanguagePath(const std::string& path);  // 0x8006B46C, name descriptive
std::string GetSubLanguagePath(const std::string& path);  // 0x8006B53C, name descriptive: with the second language
// 0x8006B594, name descriptive: removes the "_jp", "_xx" and so on in front of the extension
std::string RemoveLanguageName(const std::string& path);

char* FileReadBuffer(const char* name, unsigned int& size, bool direct);  // 0x8006BA8C: direct bypasses the Loader
void FileFreeBuffer(char* buffer, bool direct);                           // 0x8006BB6C

// List of file names, sizeof 0x14 (constructor 0x8006BBCC). Vtable 0x80777BC0.
class FileList {
public:
    // Bits of the flags of GetFileList and PackFile::ListFiles. Names descriptive.
    enum {
        LIST_RECURSIVE = 1,       // also the files of the directories
        LIST_FULL_PATH = 0x10000  // the names begin with the path
    };
    struct WorkStr {
        // Values of mType. Names descriptive.
        enum { TYPE_DIRECTORY = 1, TYPE_FILE = 2 };
        int mType;          // +0x00: TYPE_
        std::string mName;  // +0x04
    };

    FileList();           // 0x8006BBCC
    virtual ~FileList();  // slot 0 0x8006BC64

    // Inlined in the constructor and the destructor, name in LastWorld_tools.rso.
    void Clear() {
        mCount = 0;
        mStrings.clear();
    }
    int Add(const char* format, ...);  // 0x8006BD78, name descriptive: adds a name, returns the count
    // 0x8006C300, name descriptive: index of the first name that contains it, or -1
    int Find(const char* name, int ignoreCase);

    int GetCount() const { return mCount; }  // inlined, name in LastWorld_tools.rso
    // 0x8046D19C, name in LastWorld_tools.rso
    const char* GetStrings(int index) const { return mStrings[index].mName.c_str(); }

    int mCount;                       // +0x04
    std::vector<WorkStr> mStrings;    // +0x08
};

int GetFileList(FileList& list, const char* path, const char* extension, unsigned int flags);  // 0x8006C3F0

}  // namespace atn

#endif  // ATN_FILE_H
