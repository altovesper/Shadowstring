// shadow_content_check <repo root>
//
// Loads content/ the way the game does, then checks what the loader cannot:
// the world graph in ability order (every room reachable, no softlock), a
// campfire per area, rooms that do not overlap on the map, and a licence line
// in assets/CREDITS.md for every asset the build ships. Exit code 1 on any
// error, so it runs as a ctest test.

#include <cstdio>
#include <exception>
#include <fstream>
#include <sstream>
#include <string>

#include "data/ContentDb.hpp"
#include "data/ContentValidator.hpp"

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: shadow_content_check <repo root>\n");
        return 2;
    }
    std::string root = argv[1];
    if (!root.empty() && root.back() != '/' && root.back() != '\\') root += '/';
    ss::ValidationReport report;
    try {
        ss::ContentDb db = ss::ContentDb::loadFromDirectory(root + "content/");
        db.validate();
        ss::checkWorldGraph(db, report);
        ss::checkRoomTraversal(db, report);
        std::ifstream creditsFile(root + "assets/CREDITS.md");
        if (!creditsFile) {
            report.errors.push_back("assets/CREDITS.md is missing");
        } else {
            std::stringstream text;
            text << creditsFile.rdbuf();
            std::vector<std::string> manifest = ss::readManifest(root + "content/gamedata.txt");
            if (manifest.empty()) report.errors.push_back("content/gamedata.txt is missing or empty");
            for (const std::string& path : manifest) {
                std::ifstream probe(root + path, std::ios::binary);
                if (!probe) report.errors.push_back("content/gamedata.txt lists '" + path + "', which does not exist");
            }
            ss::checkAssetCredits(ss::usedAssetPaths(db, manifest), ss::parseCredits(text.str()), report);
        }
    } catch (const std::exception& e) {
        report.errors.push_back(e.what());
    }
    for (const std::string& n : report.notes) std::printf("  %s\n", n.c_str());
    for (const std::string& e : report.errors) std::printf("error: %s\n", e.c_str());
    std::printf("%s: %zu error(s)\n", report.ok() ? "content ok" : "content check failed", report.errors.size());
    return report.ok() ? 0 : 1;
}
