#pragma once
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_set>

namespace rtvui {
namespace fs = std::filesystem;
inline fs::path ConfigPath(const fs::path& root) {
    const auto modern = root / "cfg/rtv_ui/core.cfg";
    std::error_code ec;
    auto status = fs::symlink_status(modern, ec);
    // Only a missing path selects the legacy config. Never mask a bad new file.
    if (status.type() == fs::file_type::not_found)
        return root / "cfg/cs2rtv/core.cfg";
    return modern;
}
class MapAdmins {
    std::unordered_set<uint64_t> ids;
public:
    void Clear() { ids.clear(); }
    size_t Count() const { return ids.size(); }
    bool Contains(uint64_t id) const { return ids.count(id) != 0; }
    bool Load(const fs::path& path) {
        Clear();
        std::error_code ec;
        if (!fs::is_regular_file(path, ec) || ec || fs::file_size(path, ec) > 65536 || ec) return false;
        std::ifstream in(path, std::ios::binary);
        if (!in) return false;
        std::unordered_set<uint64_t> next;
        std::string line;
        bool first = true;
        while (std::getline(in, line)) {
            if (first && line.compare(0, 3, "\xef\xbb\xbf") == 0) line.erase(0,3);
            first = false;
            const auto a = line.find_first_not_of(" \t\r");
            if (a == std::string::npos || line[a] == '#' || line.compare(a, 2, "//") == 0) continue;
            auto end = line.find_last_not_of(" \t\r") + 1;
            if (end - a != 17) return false;
            uint64_t id = 0;
            auto result = std::from_chars(line.data()+a, line.data()+end, id);
            if (result.ec != std::errc{} || result.ptr != line.data()+end ||
                (id >> 32) != 0x01100001 || (id & 0xffffffffu) == 0) return false;
            next.insert(id);
        }
        if (!in.eof() || in.bad()) return false;
        ids.swap(next);
        return true;
    }
};
enum class MapRoute { External, Local, Denied };
inline MapRoute RouteMap(bool cs2admin, bool externalAllowed, bool localAllowed) {
    if (cs2admin && externalAllowed) return MapRoute::External;
    if (localAllowed) return MapRoute::Local;
    return cs2admin ? MapRoute::External : MapRoute::Denied;
}
}
