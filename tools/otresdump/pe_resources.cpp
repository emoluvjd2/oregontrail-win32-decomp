#include "pe_resources.h"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <unordered_set>

namespace otresdump {
namespace {

using Bytes = std::span<const std::uint8_t>;

Bytes Slice(Bytes bytes, std::size_t offset, std::size_t length) {
    if (offset > bytes.size() || length > bytes.size() - offset) {
        throw std::runtime_error("PE resource range is out of bounds");
    }
    return bytes.subspan(offset, length);
}

std::uint16_t Word(Bytes bytes, std::size_t offset) {
    const auto b = Slice(bytes, offset, 2);
    return static_cast<std::uint16_t>(b[0] | (b[1] << 8));
}

std::uint32_t Dword(Bytes bytes, std::size_t offset) {
    return Word(bytes, offset) |
           (static_cast<std::uint32_t>(Word(bytes, offset + 2)) << 16);
}

class ResourceReader {
public:
    ResourceReader(Bytes image, std::vector<ResourceEntry>& entries)
        : image_(image), entries_(entries) {}

    void Read() {
        const auto pe = Dword(image_, 0x3c);
        const auto header = Slice(image_, pe, 24);
        if (Word(image_, 0) != 0x5a4d || Dword(header, 0) != 0x4550) {
            throw std::runtime_error("expected a PE image");
        }
        const auto optional = Slice(image_, pe + 24, Word(header, 20));
        const auto magic = Word(optional, 0);
        if (magic != 0x10b && magic != 0x20b) {
            throw std::runtime_error("unsupported PE optional header");
        }
        // IMAGE_DIRECTORY_ENTRY_RESOURCE is the third data directory.
        const std::size_t directories = magic == 0x10b ? 96 : 112;
        if (Dword(optional, directories - 4) < 3) return;
        const auto rva = Dword(optional, directories + 16);
        const auto size = Dword(optional, directories + 20);
        if (!rva && !size) return;
        sections_ = Slice(image_, pe + 24 + optional.size(), Word(header, 6) * 40);
        root_ = Rva(rva, size);
        Directory(0, 0, {}, {});
    }

private:
    Bytes Rva(std::uint32_t rva, std::uint32_t size) const {
        for (std::size_t i = 0; i < sections_.size(); i += 40) {
            const auto start = Dword(sections_, i + 12);
            const auto length = Dword(sections_, i + 16);
            if (rva >= start && rva - start < length) {
                const auto raw = Slice(image_, Dword(sections_, i + 20), length);
                return Slice(raw, rva - start, size);
            }
        }
        throw std::runtime_error("PE resource RVA is outside file sections");
    }

    ResourceId Identifier(std::uint32_t value) const {
        if ((value & kHighBit) == 0) {
            if (value > 0xffff) throw std::runtime_error("invalid resource ID");
            return {true, static_cast<std::uint16_t>(value), {}};
        }
        const auto offset = value & ~kHighBit;
        const auto count = Word(root_, offset);
        const auto text = Slice(root_, offset + 2, 2 * count);
        ResourceId id;
        id.name.reserve(count);
        for (std::size_t i = 0; i < text.size(); i += 2) {
            const auto ch = Word(text, i);
            if (ch == 0) throw std::runtime_error("embedded null in resource name");
            id.name.push_back(static_cast<wchar_t>(ch));
        }
        return id;
    }

    // Child directories and names use offsets from the directory root.
    // Only the final IMAGE_RESOURCE_DATA_ENTRY contains a payload RVA.
    void Directory(std::uint32_t offset, int depth,
                   const ResourceId& type, const ResourceId& name) {
        if (!visited_.insert(offset).second) {
            throw std::runtime_error("repeated PE resource directory");
        }
        const auto header = Slice(root_, offset, 16);
        const int count = Word(header, 12) + Word(header, 14);
        const auto list = Slice(root_, offset + 16, 8 * count);
        for (std::size_t i = 0; i < list.size(); i += 8) {
            const auto id = Identifier(Dword(list, i));
            const auto child = Dword(list, i + 4);
            if (depth < 2) {
                if (!(child & kHighBit)) {
                    throw std::runtime_error("missing resource subdirectory");
                }
                if (depth == 0) Directory(child & ~kHighBit, 1, id, {});
                else Directory(child & ~kHighBit, 2, type, id);
                continue;
            }
            if (!id.is_numeric || (child & kHighBit)) {
                throw std::runtime_error("invalid resource language entry");
            }
            const auto leaf = Slice(root_, child, 16);
            const auto rva = Dword(leaf, 0);
            const auto size = Dword(leaf, 4);
            entries_.push_back({type, name, id.numeric, rva,
                                size ? Rva(rva, size) : Bytes{}});
        }
    }

    static constexpr std::uint32_t kHighBit = 0x80000000u;
    Bytes image_, sections_, root_;
    std::vector<ResourceEntry>& entries_;
    std::unordered_set<std::uint32_t> visited_;
};

}  // namespace

PeResources::PeResources(const std::filesystem::path& path, bool preserve_resource_order) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const auto length = static_cast<std::streamoff>(file.tellg());
    if (length < 64 || length > 0xffffffffLL) {
        throw std::runtime_error("cannot read PE file or invalid size");
    }
    image_.resize(static_cast<std::size_t>(length));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(image_.data()), length)) {
        throw std::runtime_error("could not read complete PE file");
    }
    ResourceReader(image_, entries).Read();
    std::sort(entries.begin(), entries.end(), [preserve_resource_order](
                  const ResourceEntry& a, const ResourceEntry& b) {
        if (preserve_resource_order && a.data_rva != b.data_rva) {
            return a.data_rva < b.data_rva;
        }
        const auto rank = [](const ResourceId& id) {
            return std::tuple(!id.is_numeric, id.numeric, std::wstring_view(id.name));
        };
        return std::tuple(rank(a.type), rank(a.name), a.language)
             < std::tuple(rank(b.type), rank(b.name), b.language);
    });
}

}  // namespace otresdump
