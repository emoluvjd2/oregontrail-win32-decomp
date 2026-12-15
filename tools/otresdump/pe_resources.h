#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace otresdump {

struct ResourceId {
    bool is_numeric = false;
    std::uint16_t numeric = 0;
    std::wstring name;
};

struct ResourceEntry {
    ResourceId type;
    ResourceId name;
    std::uint16_t language;
    std::uint32_t data_rva;
    std::span<const std::uint8_t> bytes;
};

// Read the directory on disk. FindResourceExW interprets names beginning
// with '#' as ordinals and cannot look up Oregon32's literal "#LINE".
class PeResources {
public:
    explicit PeResources(const std::filesystem::path& path,
                         bool preserve_resource_order = false);
    PeResources(const PeResources&) = delete;
    PeResources& operator=(const PeResources&) = delete;

    std::vector<ResourceEntry> entries;

private:
    // Own the storage referenced by the spans in entries.
    std::vector<std::uint8_t> image_;
};

}  // namespace otresdump
