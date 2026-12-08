// PC test of aurora_art.hpp: finds Aurora installs, fills missing or empty art, never touches a real cover or the
// icon, never refills a folder it finished, and retries until it finishes one.
#include "aurora_art.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

static std::string read(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}

static void put32(std::string& s, size_t at, uint32_t v) {
    s[at] = char(v >> 24); s[at + 1] = char(v >> 16); s[at + 2] = char(v >> 8); s[at + 3] = char(v);
}

// A minimal .asset: 2048-byte header, then `data` as the image of `slot` (none when slot < 0).
static std::string asset(int slot, const std::string& data) {
    std::string s(2048, '\0');
    put32(s, 0, 0x52584541);
    put32(s, 4, 1);
    if (slot >= 0) {
        put32(s, 8, uint32_t(data.size()));
        put32(s, 12, 1u << slot);
        put32(s, 20 + 64 * slot + 4, uint32_t(data.size()));
    }
    return s + (slot >= 0 ? data : "");
}

static void write(const fs::path& p, const std::string& s) { std::ofstream(p, std::ios::binary) << s; }

int main() {
    const fs::path root = fs::temp_directory_path() / "tube360-aurora-test";
    fs::remove_all(root);
    const fs::path hdd = root / "hdd", usb = root / "usb";
    const fs::path ours = hdd / "Aurora 0.7b.2/Data/GameData/58545542_00000090";
    const fs::path second = hdd / "Aurora 0.7b.2/Data/GameData/58545542_000000E4";
    const fs::path mine = usb / "Apps/Aurora/Data/GameData/58545542_00000003";
    fs::create_directories(ours);
    fs::create_directories(second);
    fs::create_directories(hdd / "Aurora 0.7b.2/Data/GameData/4D5307E6_00000002");
    fs::create_directories(hdd / "Content/0000000000000000");
    fs::create_directories(mine);
    // As on the console: Aurora's empty GC/BK (no image), and its GL icon.
    write(ours / "GC58545542.asset", asset(-1, ""));
    write(ours / "BK58545542.asset", asset(-1, ""));
    write(ours / "GL58545542.asset", "icon");
    write(second / "GC58545542.asset", "");                          // zero bytes
    write(mine / "GC58545542.asset", asset(2, "users-own-cover"));   // a real cover the user put

    const std::string gc = asset(2, "OUR-COVER"), bk = asset(4, "OUR-BACKGROUND");
    const aurora_art::Art art[] = {
        {"GC58545542.asset", 2, reinterpret_cast<const unsigned char*>(gc.data()), gc.size()},
        {"BK58545542.asset", 4, reinterpret_cast<const unsigned char*>(bk.data()), bk.size()}};
    const std::vector<std::string> drives = {hdd.string() + "/", usb.string() + "/", (root / "none").string() + "/"};
    const std::string marker = (root / "aurora-art2.txt").string();

    bool skipped = true;
    auto r = aurora_art::installOnce(marker, 60305, drives, art, 2, &skipped);
    std::cout << "roots=" << r.roots << " folders=" << r.folders << " written=" << r.written << " failed=" << r.failed << "\n";
    assert(!skipped && r.roots == 2 && r.folders == 3 && r.written == 5 && r.failed == 0);
    assert(read(ours / "GC58545542.asset") == gc && read(ours / "BK58545542.asset") == bk);  // empty ones replaced
    assert(read(second / "GC58545542.asset") == gc);
    assert(read(ours / "GL58545542.asset") == "icon");                                      // icon untouched
    assert(read(mine / "GC58545542.asset") == asset(2, "users-own-cover"));                 // user's cover kept
    assert(read(mine / "BK58545542.asset") == bk);
    assert(!fs::exists(hdd / "Aurora 0.7b.2/Data/GameData/4D5307E6_00000002/GC58545542.asset"));
    assert(!fs::exists(ours / "GC58545542.asset.tmp"));

    // Same build after success: nothing runs.
    r = aurora_art::installOnce(marker, 60305, drives, art, 2, &skipped);
    assert(skipped && r.written == 0);
    // New build, user deleted our cover: the folder was done, so it stays deleted.
    fs::remove(ours / "GC58545542.asset");
    r = aurora_art::installOnce(marker, 60306, drives, art, 2, &skipped);
    assert(!skipped && r.written == 0 && !fs::exists(ours / "GC58545542.asset"));
    // A new title folder (Aurora rescanned) gets the art.
    fs::create_directories(hdd / "Aurora 0.7b.2/Data/GameData/58545542_00000135");
    r = aurora_art::installOnce(marker, 60307, drives, art, 2, &skipped);
    assert(r.folders == 1 && r.written == 2);
    std::cout << read(marker);

    // No Aurora: tried once per build, not at every start.
    const std::string empty = (root / "aurora-none.txt").string();
    const std::vector<std::string> nothing = {(root / "none").string() + "/"};
    r = aurora_art::installOnce(empty, 60305, nothing, art, 2, &skipped);
    assert(!skipped && r.roots == 0 && read(empty) == "60305 none\n");
    aurora_art::installOnce(empty, 60305, nothing, art, 2, &skipped);
    assert(skipped);
    aurora_art::installOnce(empty, 60306, nothing, art, 2, &skipped);
    assert(!skipped);

    // Aurora found but nothing could be finished: retried at the next start of the same build.
    const fs::path locked = root / "ro";
    fs::create_directories(locked / "Data/GameData/58545542_00000001/GC58545542.asset.tmp");  // a folder blocks the write
    const std::string retry = (root / "aurora-retry.txt").string();
    const std::vector<std::string> roDrive = {locked.string() + "/"};
    r = aurora_art::installOnce(retry, 60305, roDrive, art, 2, &skipped);
    assert(!skipped && r.failed >= 1);
    aurora_art::installOnce(retry, 60305, roDrive, art, 2, &skipped);
    assert(!skipped);

    fs::remove_all(root);
    std::cout << "PASS aurora-art\n";
}
