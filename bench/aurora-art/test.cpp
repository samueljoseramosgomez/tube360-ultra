// PC test of aurora_art.hpp: finds Aurora installs, fills only missing files, never refills a folder.
#include "aurora_art.hpp"

#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

static std::string read(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
    const fs::path root = fs::temp_directory_path() / "tube360-aurora-test";
    fs::remove_all(root);
    const fs::path hdd = root / "hdd", usb = root / "usb";
    // Aurora at Hdd:/Apps/Aurora with our folder and another game's; a second Aurora on USB root.
    fs::create_directories(hdd / "Apps/Aurora/Data/GameData/58545542_0000001E");
    fs::create_directories(hdd / "Apps/Aurora/Data/GameData/4D5307E6_00000002");
    fs::create_directories(hdd / "Content/0000000000000000");
    fs::create_directories(usb / "Data/GameData/58545542_00000003");
    std::ofstream(usb / "Data/GameData/58545542_00000003/GC58545542.asset") << "mine";  // user's own cover
    std::ofstream(hdd / "Apps/Aurora/Data/GameData/58545542_0000001E/GL58545542.asset") << "icon";

    const unsigned char gc[] = {'G', 'C'}, bk[] = {'B', 'K', '!'};
    const aurora_art::Art art[] = {{"GC58545542.asset", gc, 2}, {"BK58545542.asset", bk, 3}};
    const std::vector<std::string> drives = {hdd.string() + "/", usb.string() + "/", (root / "none").string() + "/"};
    const std::string marker = (root / "aurora-art.txt").string();

    bool skipped = true;
    auto r = aurora_art::installOnce(marker, 60304, drives, art, 2, &skipped);
    std::cout << "roots=" << r.roots << " folders=" << r.folders << " written=" << r.written << " failed=" << r.failed << "\n";
    assert(!skipped && r.roots == 2 && r.folders == 2 && r.written == 3 && r.failed == 0);
    const fs::path ours = hdd / "Apps/Aurora/Data/GameData/58545542_0000001E";
    assert(read(ours / "GC58545542.asset") == "GC" && read(ours / "BK58545542.asset") == "BK!");
    assert(read(ours / "GL58545542.asset") == "icon");                                    // icon untouched
    assert(read(usb / "Data/GameData/58545542_00000003/GC58545542.asset") == "mine");     // user's cover kept
    assert(!fs::exists(hdd / "Apps/Aurora/Data/GameData/4D5307E6_00000002/GC58545542.asset"));
    assert(!fs::exists(ours / "GC58545542.asset.tmp"));

    // Same build: nothing runs.
    r = aurora_art::installOnce(marker, 60304, drives, art, 2, &skipped);
    assert(skipped && r.written == 0);
    // New build, user deleted the cover: the folder was done, so it stays deleted.
    fs::remove(ours / "GC58545542.asset");
    r = aurora_art::installOnce(marker, 60305, drives, art, 2, &skipped);
    assert(!skipped && r.folders == 0 && r.written == 0 && !fs::exists(ours / "GC58545542.asset"));
    // A new title folder (Aurora rescanned) gets the art.
    fs::create_directories(hdd / "Apps/Aurora/Data/GameData/58545542_00000040");
    r = aurora_art::installOnce(marker, 60306, drives, art, 2, &skipped);
    assert(r.folders == 1 && r.written == 2);
    std::cout << read(marker);
    fs::remove_all(root);
    std::cout << "PASS aurora-art\n";
}
