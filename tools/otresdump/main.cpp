#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "raw_resource_dump.h"

namespace {

using DWORD = unsigned long;
using HGLOBAL = void*;
using HMODULE = void*;
using HRSRC = void*;

extern "C" __declspec(dllimport) HMODULE __stdcall LoadLibraryExW(
    const wchar_t* file_name,
    void* file_handle,
    DWORD flags);
extern "C" __declspec(dllimport) int __stdcall FreeLibrary(HMODULE module);
extern "C" __declspec(dllimport) HRSRC __stdcall FindResourceW(
    HMODULE module,
    const wchar_t* name,
    const wchar_t* type);
extern "C" __declspec(dllimport) HGLOBAL __stdcall LoadResource(
    HMODULE module,
    HRSRC resource);
extern "C" __declspec(dllimport) void* __stdcall LockResource(HGLOBAL resource);
extern "C" __declspec(dllimport) DWORD __stdcall SizeofResource(
    HMODULE module,
    HRSRC resource);

constexpr std::uint16_t kRtRsrc = 10;
constexpr std::uint16_t kPositionedBitmapType = 0x07d2;
constexpr std::uint16_t kPaletteType = 0x07d8;
constexpr std::uint16_t kDefaultPaletteId = 0x0258;
constexpr DWORD kLoadLibraryAsDataFile = 0x00000002u;

struct PaletteEntry {
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
};

struct PositionedBitmapDescriptor {
    std::int16_t x = 0;
    std::int16_t y = 0;
    std::int16_t width = 0;
    std::int16_t height = 0;
    std::int16_t bitmap_resource_id = 0;
};

enum class Mode {
    DescriptorRange,
    DumpAllRaw,
    EmitRc,
    EmitRes,
};

struct Options {
    Mode mode = Mode::DescriptorRange;
    std::filesystem::path executable_path;
    std::filesystem::path palette_module_path;
    std::filesystem::path output_directory;
    std::filesystem::path rc_output_path;
    std::filesystem::path res_output_path;
    bool preserve_resource_order = false;
    std::uint16_t palette_id = kDefaultPaletteId;
    std::uint16_t descriptor_start = 0;
    std::uint16_t descriptor_end = 0;
};

std::wstring ToWide(const std::filesystem::path& path) {
    return path.wstring();
}

const wchar_t* MakeIntResource(std::uint16_t value) {
    return reinterpret_cast<const wchar_t*>(static_cast<std::uintptr_t>(value));
}

std::uint16_t ParseResourceId(std::string_view text) {
    std::size_t parsed = 0;
    const auto value = std::stoul(std::string(text), &parsed, 0);
    if (parsed != text.size() || value > 0xffffu) {
        throw std::runtime_error("invalid resource id: " + std::string(text));
    }
    return static_cast<std::uint16_t>(value);
}

void PrintUsage() {
    std::cout
        << "otresdump - dump Oregon Trail PE resources\n\n"
        << "Usage:\n"
        << "  otresdump <exe> --out-dir <dir> --descriptor-range <start> <end>\n"
        << "  otresdump <exe> --dump-all-raw <dir>\n"
        << "  otresdump <exe> --emit-rc <out.rc>\n"
        << "  otresdump <exe> --emit-res <out.res> [--preserve-resource-order]\n\n"
        << "Modes:\n"
        << "  --descriptor-range <a> <b>   Decode positioned-bitmap descriptors in [a,b]\n"
        << "                               and emit a CSV plus one indexed BMP per entry.\n"
        << "                               Requires --out-dir.\n"
        << "  --dump-all-raw <dir>         Walk every PE resource and write raw bytes to\n"
        << "                               <dir>/<rt_kind>/<lang>/<id>.<sniffed-ext>.\n"
        << "  --emit-rc <out.rc>           Emit an RC script that cross-references the raw\n"
        << "                               dump (human-readable; partial round-trip via\n"
        << "                               rc.exe -- standard typed resources don't\n"
        << "                               raw-passthrough).\n"
        << "  --emit-res <out.res>         Emit a Microsoft .res file directly with raw\n"
        << "                               payload bytes for every readable resource. Feed\n"
        << "                               to link.exe for canonical payload-preserving\n"
        << "                               re-embedding.\n"
        << "  --preserve-resource-order   With --emit-res, write entries in original PE\n"
        << "                               payload-address order instead of canonical\n"
        << "                               type/name/language order.\n\n"
        << "Options for --descriptor-range:\n"
        << "  --out-dir <dir>              Output directory for CSV and BMP files\n"
        << "  --palette-module <path>      Module to load the palette resource from\n"
        << "  --palette-id <id>            Custom palette resource id (default: 0x258)\n"
        << "  --help                       Show this help text\n";
}

std::vector<std::uint8_t> LoadResourceBytes(HMODULE module,
                                            std::uint16_t resource_type,
                                            std::uint16_t resource_id) {
    const auto name = MakeIntResource(resource_id);
    const auto resolved_type = MakeIntResource(resource_type);
    const HRSRC resource_info = FindResourceW(module, name, resolved_type);
    if (resource_info == nullptr) {
        throw std::runtime_error("resource not found");
    }

    const HGLOBAL resource_data = LoadResource(module, resource_info);
    if (resource_data == nullptr) {
        throw std::runtime_error("LoadResource failed");
    }

    const DWORD size = SizeofResource(module, resource_info);
    const void* locked = LockResource(resource_data);
    if (locked == nullptr || size == 0) {
        throw std::runtime_error("LockResource failed");
    }

    const auto* begin = static_cast<const std::uint8_t*>(locked);
    return std::vector<std::uint8_t>(begin, begin + size);
}

std::int16_t ReadI16(const std::vector<std::uint8_t>& data, std::size_t offset) {
    if (offset + 2 > data.size()) {
        throw std::runtime_error("descriptor is truncated");
    }

    return static_cast<std::int16_t>(
        static_cast<std::uint16_t>(data[offset]) |
        (static_cast<std::uint16_t>(data[offset + 1]) << 8));
}

std::uint16_t ReadU16(const std::vector<std::uint8_t>& data, std::size_t offset) {
    if (offset + 2 > data.size()) {
        throw std::runtime_error("resource is truncated");
    }

    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(data[offset]) |
        (static_cast<std::uint16_t>(data[offset + 1]) << 8));
}

PositionedBitmapDescriptor ParseDescriptor(const std::vector<std::uint8_t>& data) {
    if (data.size() < 10) {
        throw std::runtime_error("descriptor resource is too small");
    }

    PositionedBitmapDescriptor descriptor;
    descriptor.x = ReadI16(data, 0);
    descriptor.y = ReadI16(data, 2);
    descriptor.width = ReadI16(data, 4);
    descriptor.height = ReadI16(data, 6);
    descriptor.bitmap_resource_id = ReadI16(data, 8);
    return descriptor;
}

std::vector<PaletteEntry> ParsePalette(const std::vector<std::uint8_t>& data) {
    if (data.size() < 0x18) {
        throw std::runtime_error("palette resource is too small");
    }

    const std::uint16_t count = ReadU16(data, 0x16);
    const std::size_t bytes_needed = 0x18ull + static_cast<std::size_t>(count) * 4ull;
    if (data.size() < bytes_needed) {
        throw std::runtime_error("palette resource is truncated");
    }

    std::vector<PaletteEntry> entries;
    entries.reserve(count);

    std::size_t offset = 0x18;
    for (std::uint16_t index = 0; index < count; ++index) {
        entries.push_back(PaletteEntry{
            .red = data[offset],
            .green = data[offset + 1],
            .blue = data[offset + 2],
        });
        offset += 4;
    }

    return entries;
}

std::uint32_t Align4(std::uint32_t value) {
    return (value + 3u) & ~3u;
}

std::filesystem::path MakeBitmapPath(const std::filesystem::path& directory,
                                     std::uint16_t descriptor_id,
                                     std::uint16_t bitmap_id) {
    std::ostringstream name;
    name << "descriptor_" << std::hex << std::setw(4) << std::setfill('0') << descriptor_id
         << "_bitmap_" << std::setw(4) << bitmap_id << ".bmp";
    return directory / name.str();
}

void WriteIndexedBmp(const std::filesystem::path& output_path,
                     const PositionedBitmapDescriptor& descriptor,
                     const std::vector<PaletteEntry>& palette,
                     const std::vector<std::uint8_t>& pixels) {
    if (descriptor.width <= 0 || descriptor.height <= 0) {
        throw std::runtime_error("descriptor has invalid bitmap dimensions");
    }

    const std::uint32_t width = static_cast<std::uint32_t>(descriptor.width);
    const std::uint32_t height = static_cast<std::uint32_t>(descriptor.height);
    const std::uint32_t stride = Align4(width);
    const std::uint32_t pixel_bytes = stride * height;
    const std::uint32_t palette_entries = static_cast<std::uint32_t>(palette.size());
    const std::uint32_t palette_bytes = palette_entries * 4u;
    const std::uint32_t header_bytes = 14u + 40u + palette_bytes;
    const std::uint32_t file_bytes = header_bytes + pixel_bytes;

    std::vector<std::uint8_t> output(file_bytes, 0);

    auto write_u16 = [&output](std::size_t offset, std::uint16_t value) {
        output[offset] = static_cast<std::uint8_t>(value & 0xffu);
        output[offset + 1] = static_cast<std::uint8_t>((value >> 8) & 0xffu);
    };
    auto write_u32 = [&output](std::size_t offset, std::uint32_t value) {
        output[offset] = static_cast<std::uint8_t>(value & 0xffu);
        output[offset + 1] = static_cast<std::uint8_t>((value >> 8) & 0xffu);
        output[offset + 2] = static_cast<std::uint8_t>((value >> 16) & 0xffu);
        output[offset + 3] = static_cast<std::uint8_t>((value >> 24) & 0xffu);
    };

    output[0] = 'B';
    output[1] = 'M';
    write_u32(2, file_bytes);
    write_u32(10, header_bytes);

    write_u32(14, 40u);
    write_u32(18, width);
    write_u32(22, height);
    write_u16(26, 1u);
    write_u16(28, 8u);
    write_u32(34, pixel_bytes);
    write_u32(46, palette_entries);
    write_u32(50, palette_entries);

    std::size_t palette_offset = 54;
    for (const auto& entry : palette) {
        output[palette_offset] = entry.blue;
        output[palette_offset + 1] = entry.green;
        output[palette_offset + 2] = entry.red;
        output[palette_offset + 3] = 0;
        palette_offset += 4;
    }

    const std::size_t copy_bytes = (std::min)(pixels.size(), static_cast<std::size_t>(pixel_bytes));
    std::copy_n(pixels.begin(), copy_bytes, output.begin() + header_bytes);

    std::ofstream stream(output_path, std::ios::binary);
    if (!stream) {
        throw std::runtime_error("failed to open output bmp for writing");
    }

    stream.write(reinterpret_cast<const char*>(output.data()),
                 static_cast<std::streamsize>(output.size()));
}

Options ParseOptions(int argc, char** argv) {
    if (argc < 2) {
        throw std::runtime_error("missing executable path");
    }

    Options options;
    bool mode_set = false;

    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--help" || argument == "-h") {
            PrintUsage();
            std::exit(0);
        }

        if (argument == "--out-dir") {
            if (index + 1 >= argc) {
                throw std::runtime_error("missing value for --out-dir");
            }
            options.output_directory = argv[++index];
            continue;
        }

        if (argument == "--palette-id") {
            if (index + 1 >= argc) {
                throw std::runtime_error("missing value for --palette-id");
            }
            options.palette_id = ParseResourceId(argv[++index]);
            continue;
        }

        if (argument == "--palette-module") {
            if (index + 1 >= argc) {
                throw std::runtime_error("missing value for --palette-module");
            }
            options.palette_module_path = argv[++index];
            continue;
        }

        if (argument == "--descriptor-range") {
            if (index + 2 >= argc) {
                throw std::runtime_error("missing values for --descriptor-range");
            }
            if (mode_set && options.mode != Mode::DescriptorRange) {
                throw std::runtime_error("--descriptor-range conflicts with another mode flag");
            }
            options.mode = Mode::DescriptorRange;
            mode_set = true;
            options.descriptor_start = ParseResourceId(argv[++index]);
            options.descriptor_end = ParseResourceId(argv[++index]);
            continue;
        }

        if (argument == "--dump-all-raw") {
            if (index + 1 >= argc) {
                throw std::runtime_error("missing value for --dump-all-raw");
            }
            if (mode_set && options.mode != Mode::DumpAllRaw) {
                throw std::runtime_error("--dump-all-raw conflicts with another mode flag");
            }
            options.mode = Mode::DumpAllRaw;
            mode_set = true;
            options.output_directory = argv[++index];
            continue;
        }

        if (argument == "--emit-rc") {
            if (index + 1 >= argc) {
                throw std::runtime_error("missing value for --emit-rc");
            }
            if (mode_set && options.mode != Mode::EmitRc) {
                throw std::runtime_error("--emit-rc conflicts with another mode flag");
            }
            options.mode = Mode::EmitRc;
            mode_set = true;
            options.rc_output_path = argv[++index];
            continue;
        }

        if (argument == "--emit-res") {
            if (index + 1 >= argc) {
                throw std::runtime_error("missing value for --emit-res");
            }
            if (mode_set && options.mode != Mode::EmitRes) {
                throw std::runtime_error("--emit-res conflicts with another mode flag");
            }
            options.mode = Mode::EmitRes;
            mode_set = true;
            options.res_output_path = argv[++index];
            continue;
        }

        if (argument == "--preserve-resource-order") {
            options.preserve_resource_order = true;
            continue;
        }

        if (!options.executable_path.empty()) {
            throw std::runtime_error("only one executable path may be provided");
        }

        options.executable_path = argument;
    }

    if (options.executable_path.empty()) {
        throw std::runtime_error("missing executable path");
    }

    if (!mode_set) {
        throw std::runtime_error(
            "missing mode flag (--descriptor-range, --dump-all-raw, --emit-rc, or --emit-res)");
    }

    if (options.mode == Mode::DescriptorRange) {
        if (options.output_directory.empty()) {
            throw std::runtime_error("missing --out-dir");
        }
        if (options.descriptor_start == 0 || options.descriptor_end == 0) {
            throw std::runtime_error("missing --descriptor-range");
        }
        if (options.descriptor_end < options.descriptor_start) {
            throw std::runtime_error("descriptor range end must be >= start");
        }
        if (options.palette_module_path.empty()) {
            options.palette_module_path = options.executable_path;
        }
    }

    if (options.preserve_resource_order && options.mode != Mode::EmitRes) {
        throw std::runtime_error(
            "--preserve-resource-order is only valid with --emit-res");
    }

    return options;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const Options options = ParseOptions(argc, argv);

        std::error_code error;
        if (!std::filesystem::exists(options.executable_path, error) || error) {
            throw std::runtime_error("executable path does not exist");
        }

        if (options.mode == Mode::DumpAllRaw) {
            otresdump::RunDumpAllRawMode(options.executable_path,
                                         options.output_directory);
            return 0;
        }

        if (options.mode == Mode::EmitRc) {
            otresdump::RunEmitRcMode(options.executable_path,
                                     options.rc_output_path);
            return 0;
        }

        if (options.mode == Mode::EmitRes) {
            otresdump::RunEmitResMode(options.executable_path,
                                      options.res_output_path,
                                      options.preserve_resource_order);
            return 0;
        }

        std::filesystem::create_directories(options.output_directory);
        const auto bitmap_directory = options.output_directory / "bitmaps";
        std::filesystem::create_directories(bitmap_directory);

        const std::wstring executable_wide = ToWide(options.executable_path);
        const HMODULE module =
            LoadLibraryExW(executable_wide.c_str(), nullptr, kLoadLibraryAsDataFile);
        if (module == nullptr) {
            throw std::runtime_error("LoadLibraryExW failed for asset module");
        }

        const std::wstring palette_module_wide = ToWide(options.palette_module_path);
        const HMODULE palette_module =
            LoadLibraryExW(palette_module_wide.c_str(), nullptr, kLoadLibraryAsDataFile);
        if (palette_module == nullptr) {
            FreeLibrary(module);
            throw std::runtime_error("LoadLibraryExW failed for palette module");
        }

        try {
            const auto palette_bytes =
                LoadResourceBytes(palette_module, kPaletteType, options.palette_id);
            const auto palette = ParsePalette(palette_bytes);

            std::ofstream csv(options.output_directory / "descriptors.csv");
            if (!csv) {
                throw std::runtime_error("failed to open descriptors.csv");
            }

            csv << "descriptor_id,x,y,width,height,bitmap_resource_id,pixel_bytes,bmp_path\n";

            for (std::uint32_t descriptor_id = options.descriptor_start;
                 descriptor_id <= options.descriptor_end;
                 ++descriptor_id) {
                const auto descriptor_bytes = LoadResourceBytes(
                    module, kPositionedBitmapType, static_cast<std::uint16_t>(descriptor_id));
                const auto descriptor = ParseDescriptor(descriptor_bytes);

                std::filesystem::path bitmap_path;
                std::size_t pixel_bytes = 0;

                if (descriptor.bitmap_resource_id > 0) {
                    const auto bitmap_id =
                        static_cast<std::uint16_t>(descriptor.bitmap_resource_id);
                    const auto pixels = LoadResourceBytes(module, kRtRsrc, bitmap_id);
                    pixel_bytes = pixels.size();
                    bitmap_path = MakeBitmapPath(
                        bitmap_directory, static_cast<std::uint16_t>(descriptor_id), bitmap_id);
                    WriteIndexedBmp(bitmap_path, descriptor, palette, pixels);
                }

                csv << "0x" << std::hex << std::setw(4) << std::setfill('0') << descriptor_id
                    << std::dec << ','
                    << descriptor.x << ','
                    << descriptor.y << ','
                    << descriptor.width << ','
                    << descriptor.height << ','
                    << descriptor.bitmap_resource_id << ','
                    << pixel_bytes << ','
                    << bitmap_path.generic_string() << '\n';
            }
        } catch (...) {
            FreeLibrary(palette_module);
            FreeLibrary(module);
            throw;
        }

        FreeLibrary(palette_module);
        FreeLibrary(module);
        std::cout << "Wrote descriptor report to "
                  << (options.output_directory / "descriptors.csv").generic_string() << '\n';
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "otresdump: " << exception.what() << '\n';
        return 1;
    }
}
