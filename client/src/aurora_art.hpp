#pragma once
// Puts Tube360 Ultra's box cover (GC) and background (BK) in Aurora, so the dashboard shows them like a game's.
// Aurora keeps a title's art in <Aurora>/Data/GameData/<TitleID>_<n>/, a folder it makes when it scans the title;
// <n> is its own database id, so every title folder of ours ("58545542_*") gets the files. Only missing files are
// written, the icon/banner file (GL, made by Aurora from the XEX) is never touched, and a folder done once is never
// filled again: a cover the user changed or removed stays as they left it. Aurora makes GC/BK files with no image in
// them for a title without art (5.3.4 found them in every folder on a console and left them, so no cover showed):
// those count as missing. The search runs at each start until a folder is done, then once per app build.
#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace aurora_art {

struct Art {
    const char* name;  // file name inside the title folder, e.g. "GC58545542.asset"
    int slot;          // the image it holds: 2 box cover, 4 background
    const unsigned char* data;
    size_t size;
};

inline constexpr const char* kTitlePrefix = "58545542_";

inline bool isDir(const std::string& path) {
    struct stat info;
    return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

inline bool exists(const std::string& path) {
    struct stat info;
    return stat(path.c_str(), &info) == 0;
}

inline std::vector<std::string> subdirs(const std::string& dir) {
    std::vector<std::string> out;
    DIR* handle = opendir(dir.c_str());
    if (!handle) return out;
    while (dirent* entry = readdir(handle)) {
        const char* name = entry->d_name;
        if (!std::strcmp(name, ".") || !std::strcmp(name, "..")) continue;
        if (isDir(dir + name)) out.push_back(name);
    }
    closedir(handle);
    std::sort(out.begin(), out.end());
    return out;
}

inline bool startsWithNoCase(const std::string& text, const char* prefix) {
    for (size_t i = 0; prefix[i]; i++) {
        if (i >= text.size()) return false;
        char a = text[i], b = prefix[i];
        if (a >= 'a' && a <= 'z') a = char(a - 32);
        if (b >= 'a' && b <= 'z') b = char(b - 32);
        if (a != b) return false;
    }
    return true;
}

// Aurora installs: folders with Data/GameData, at a drive's root or up to two folders down (Hdd1:\Aurora,
// Hdd1:\Apps\Aurora...). Each drive is given with its closing '/', e.g. "hdd:/".
inline std::vector<std::string> findRoots(const std::vector<std::string>& drives) {
    std::vector<std::string> roots;
    auto check = [&](const std::string& dir) { if (isDir(dir + "Data/GameData")) roots.push_back(dir); };
    for (const std::string& drive : drives) {
        if (!isDir(drive)) continue;
        check(drive);
        for (const std::string& first : subdirs(drive)) {
            // Xbox content and caches hold thousands of folders and never an Aurora.
            if (first == "Content" || first == "Cache" || first[0] == '$') continue;
            const std::string level1 = drive + first + "/";
            check(level1);
            for (const std::string& second : subdirs(level1)) check(level1 + second + "/");
        }
    }
    return roots;
}

// True when the .asset at path holds an image in `slot`: "RXEA" header, the slot's flag bit and image data present.
inline bool hasImage(const std::string& path, int slot) {
    unsigned char head[20 + 64 * 25];
    FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) return false;
    const size_t got = std::fread(head, 1, sizeof head, file);
    std::fclose(file);
    if (got < sizeof head) return false;
    auto be32 = [&](size_t at) { return uint32_t(head[at]) << 24 | uint32_t(head[at + 1]) << 16 | uint32_t(head[at + 2]) << 8 | head[at + 3]; };
    if (be32(0) != 0x52584541 || be32(8) == 0 || !(be32(12) >> slot & 1)) return false;
    return be32(20 + 64 * size_t(slot) + 4) > 0;  // the entry's data size
}

inline bool writeFile(const std::string& path, const unsigned char* data, size_t size) {
    const std::string tmp = path + ".tmp";
    FILE* file = std::fopen(tmp.c_str(), "wb");
    if (!file) return false;
    bool ok = std::fwrite(data, 1, size, file) == size;
    ok = std::fclose(file) == 0 && ok;
    // The console's rename doesn't replace a file (progress.hpp does the same): remove Aurora's empty one first.
    if (ok && std::rename(tmp.c_str(), path.c_str()) != 0) { std::remove(path.c_str()); ok = std::rename(tmp.c_str(), path.c_str()) == 0; }
    if (!ok) std::remove(tmp.c_str());
    return ok;
}

struct Result {
    int roots = 0, folders = 0, written = 0, failed = 0;
};

// Fills the title folders not in `done` (one folder path per line), and adds them to it.
inline Result install(const std::vector<std::string>& drives, const Art* art, size_t count, std::string& done) {
    Result result;
    for (const std::string& root : findRoots(drives)) {
        result.roots++;
        const std::string gameData = root + "Data/GameData/";
        for (const std::string& name : subdirs(gameData)) {
            if (!startsWithNoCase(name, kTitlePrefix)) continue;
            const std::string folder = gameData + name + "/";
            if (done.find(folder + "\n") != std::string::npos) continue;
            result.folders++;
            bool ok = true;
            for (size_t i = 0; i < count; i++) {
                const std::string path = folder + art[i].name;
                if (hasImage(path, art[i].slot)) continue;  // a real cover, ours or the user's
                if (writeFile(path, art[i].data, art[i].size)) result.written++;
                else { result.failed++; ok = false; }
            }
            if (ok) done += folder + "\n";
        }
    }
    return result;
}

// Runs install() at each start until a folder is done (or no Aurora is found), then once per build: `marker` holds the
// build on its first line, then the folders done.
inline Result installOnce(const std::string& marker, int build, const std::vector<std::string>& drives,
                          const Art* art, size_t count, bool* skipped = nullptr) {
    std::string text;
    if (FILE* file = std::fopen(marker.c_str(), "rb")) {
        char buffer[4096];
        size_t got;
        while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0) text.append(buffer, got);
        std::fclose(file);
    }
    // First line "<build> found" or "<build> none" (no Aurora: wait for the next build, not every start).
    const size_t line = text.find('\n');
    const std::string first = line == std::string::npos ? text : text.substr(0, line);
    std::string done = line == std::string::npos ? "" : text.substr(line + 1);
    const std::string id = std::to_string(build);
    const bool skip = (first == id + " none") || (first == id + " found" && !done.empty());
    if (skipped) *skipped = skip;
    if (skip) return {};
    Result result = install(drives, art, count, done);
    const std::string out = id + (result.roots ? " found\n" : " none\n") + done;
    writeFile(marker, reinterpret_cast<const unsigned char*>(out.data()), out.size());
    return result;
}

}  // namespace aurora_art
