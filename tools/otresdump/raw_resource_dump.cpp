#include "raw_resource_dump.h"
#include "pe_resources.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace otresdump {

namespace {

// Canonical lowercase folder names for the standard RT_* set. Matches the
// directory layout documented in the reorganization plan.
const char* StandardRtFolderName(std::uint16_t numeric_type) {
    switch (numeric_type) {
        case 1:  return "rt_cursor";
        case 2:  return "rt_bitmap";
        case 3:  return "rt_icon";
        case 4:  return "rt_menu";
        case 5:  return "rt_dialog";
        case 6:  return "rt_string";
        case 7:  return "rt_fontdir";
        case 8:  return "rt_font";
        case 9:  return "rt_accelerator";
        case 10: return "rt_rcdata";
        case 11: return "rt_messagetable";
        case 12: return "rt_group_cursor";
        case 14: return "rt_group_icon";
        case 16: return "rt_version";
        case 17: return "rt_dlginclude";
        case 19: return "rt_plugplay";
        case 20: return "rt_vxd";
        case 21: return "rt_anicursor";
        case 22: return "rt_aniicon";
        case 23: return "rt_html";
        case 24: return "rt_manifest";
        default: return nullptr;
    }
}

std::string AsciiFromWide(const std::wstring& wide) {
    std::string ascii;
    ascii.reserve(wide.size());
    for (wchar_t code : wide) {
        if (code <= 0x20 || code >= 0x7f || code == '/' || code == '\\' ||
            code == ':' || code == '*' || code == '?' || code == '"' ||
            code == '<' || code == '>' || code == '|') {
            ascii.push_back('_');
        } else {
            ascii.push_back(static_cast<char>(code));
        }
    }
    return ascii;
}

std::string TypeFolderName(const ResourceId& type) {
    if (type.is_numeric) {
        if (const char* canonical = StandardRtFolderName(type.numeric)) {
            return canonical;
        }
        std::ostringstream stream;
        stream << "custom_" << std::hex << std::setw(4) << std::setfill('0')
               << type.numeric;
        return stream.str();
    }
    return "type_" + AsciiFromWide(type.name);
}

std::string EntryStem(const ResourceId& name) {
    if (name.is_numeric) {
        std::ostringstream stream;
        stream << std::setw(5) << std::setfill('0') << name.numeric;
        return stream.str();
    }
    return "name_" + AsciiFromWide(name.name);
}

std::string LanguageFolder(std::uint16_t language) {
    std::ostringstream stream;
    stream << "lang_" << std::hex << std::setw(4) << std::setfill('0')
           << language;
    return stream.str();
}

const char* SniffExtension(std::uint16_t type, std::span<const std::uint8_t> bytes) {
    // RT_BITMAP is stored as a raw DIB (BITMAPINFOHEADER + pixels) without
    // the 14-byte BITMAPFILEHEADER, so it does NOT start with "BM". Tag it as
    // .dib so the extension matches its on-disk content.
    if (type == 2) {
        return ".dib";
    }
    if (bytes.size() >= 2 && bytes[0] == 'B' && bytes[1] == 'M') {
        return ".bmp";
    }
    if (bytes.size() >= 12 &&
        std::memcmp(bytes.data(), "RIFF", 4) == 0 &&
        std::memcmp(bytes.data() + 8, "WAVE", 4) == 0) {
        return ".wav";
    }
    if (bytes.size() >= 4 && std::memcmp(bytes.data(), "MThd", 4) == 0) {
        return ".mid";
    }
    if (type == 14 && bytes.size() >= 4 &&
        bytes[0] == 0 && bytes[1] == 0 &&
        bytes[2] == 1 && bytes[3] == 0) {
        return ".ico";  // RT_GROUP_ICON header is the .ico ICONDIR struct
    }
    if (type == 12 && bytes.size() >= 4 &&
        bytes[0] == 0 && bytes[1] == 0 &&
        bytes[2] == 2 && bytes[3] == 0) {
        return ".cur";  // RT_GROUP_CURSOR header is the .cur ICONDIR struct
    }
    return ".bin";
}

void WriteFile(const std::filesystem::path& path,
               std::span<const std::uint8_t> bytes) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) {
        throw std::runtime_error("failed to open output file for writing");
    }
    stream.exceptions(std::ios::failbit | std::ios::badbit);
    if (!bytes.empty()) {
        stream.write(reinterpret_cast<const char*>(bytes.data()),
                     static_cast<std::streamsize>(bytes.size()));
    }
    stream.close();
}

bool IsValidRcIdentifier(const std::wstring& name) {
    if (name.empty()) return false;
    if (!((name[0] >= L'A' && name[0] <= L'Z') ||
          (name[0] >= L'a' && name[0] <= L'z') ||
          name[0] == L'_')) {
        return false;
    }
    for (std::size_t i = 1; i < name.size(); ++i) {
        wchar_t c = name[i];
        if (!((c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') ||
              (c >= L'0' && c <= L'9') || c == L'_')) {
            return false;
        }
    }
    return true;
}

std::string EncodeRcName(const ResourceId& id) {
    if (id.is_numeric) {
        std::ostringstream stream;
        stream << id.numeric;
        return stream.str();
    }
    if (IsValidRcIdentifier(id.name)) {
        return AsciiFromWide(id.name);
    }
    // Fall back to a quoted string for names that aren't valid C identifiers
    // (unusual; AsciiFromWide already replaces shell-unsafe chars with _).
    return "\"" + AsciiFromWide(id.name) + "\"";
}

std::string EncodeRcType(const ResourceId& type) {
    if (type.is_numeric) {
        std::ostringstream stream;
        stream << type.numeric;
        return stream.str();
    }
    if (IsValidRcIdentifier(type.name)) {
        return AsciiFromWide(type.name);
    }
    return "\"" + AsciiFromWide(type.name) + "\"";
}

// .res file format primitives. Layout per resource entry:
//   DWORD DataSize, DWORD HeaderSize,
//   variant Type, variant Name,
//   pad to DWORD,
//   DWORD DataVersion, WORD MemoryFlags, WORD LanguageId,
//   DWORD Version, DWORD Characteristics,
//   <DataSize bytes payload>,
//   pad to DWORD.
// The first entry in a 32-bit .res is a 32-byte sentinel with all-zero fields
// except HeaderSize=32, marking the file as Win32 .res.

void WriteU16Le(std::ostream& s, std::uint16_t value) {
    const char bytes[2] = {
        static_cast<char>(value & 0xff),
        static_cast<char>((value >> 8) & 0xff),
    };
    s.write(bytes, 2);
}

void WriteU32Le(std::ostream& s, std::uint32_t value) {
    const char bytes[4] = {
        static_cast<char>(value & 0xff),
        static_cast<char>((value >> 8) & 0xff),
        static_cast<char>((value >> 16) & 0xff),
        static_cast<char>((value >> 24) & 0xff),
    };
    s.write(bytes, 4);
}

void WriteResVariant(std::ostream& s, const ResourceId& id) {
    if (id.is_numeric) {
        WriteU16Le(s, 0xffffu);
        WriteU16Le(s, id.numeric);
        return;
    }
    for (wchar_t c : id.name) {
        WriteU16Le(s, static_cast<std::uint16_t>(c));
    }
    WriteU16Le(s, 0);  // null terminator
}

std::size_t VariantSize(const ResourceId& id) {
    if (id.is_numeric) return 4;  // WORD 0xffff + WORD value
    return 2 * (id.name.size() + 1);
}

// Per-type memory flags as MS RC writes them. These are present in the .res
// for compatibility with 16-bit toolchains; the modern PE linker discards
// them, so they don't affect byte-level matching of the .rsrc section, but we
// fill them in correctly to match what a hand-crafted .rc would produce.
std::uint16_t ResMemoryFlagsForType(const ResourceId& type) {
    if (!type.is_numeric) return 0x0030u;  // MOVEABLE|PURE
    switch (type.numeric) {
        case 1:  // RT_CURSOR
        case 3:  // RT_ICON
            return 0x1010u;  // MOVEABLE|DISCARDABLE
        case 2:  // RT_BITMAP
            return 0x1010u;
        case 4:  // RT_MENU
        case 5:  // RT_DIALOG
        case 6:  // RT_STRING
        case 8:  // RT_FONT
        case 9:  // RT_ACCELERATOR
        case 11: // RT_MESSAGETABLE
        case 12: // RT_GROUP_CURSOR
        case 14: // RT_GROUP_ICON
        case 16: // RT_VERSION
            return 0x1030u;  // MOVEABLE|PURE|DISCARDABLE
        case 10: // RT_RCDATA
        default:
            return 0x0030u;  // MOVEABLE|PURE
    }
}

}  // namespace

int RunDumpAllRawMode(const std::filesystem::path& executable_path,
                      const std::filesystem::path& output_directory) {
    std::filesystem::create_directories(output_directory);

    const PeResources loaded(executable_path);
    int written = 0;
    for (const auto& entry : loaded.entries) {
        const auto folder = output_directory / TypeFolderName(entry.type)
                            / LanguageFolder(entry.language);
        std::filesystem::create_directories(folder);
        const auto path = folder / (EntryStem(entry.name) +
            SniffExtension(entry.type.numeric, entry.bytes));
        WriteFile(path, entry.bytes);
        ++written;
    }
    std::cout << "Wrote " << written << " resource entries under "
              << output_directory.generic_string() << '\n';
    return written;
}

int RunEmitRcMode(const std::filesystem::path& executable_path,
                  const std::filesystem::path& rc_output_path) {
    const PeResources loaded(executable_path);

    int emitted = 0;
    const std::filesystem::path rc_dir = rc_output_path.parent_path();
    if (!rc_dir.empty()) {
        std::filesystem::create_directories(rc_dir);
    }

    std::ofstream rc(rc_output_path, std::ios::binary | std::ios::trunc);
    if (!rc) {
        throw std::runtime_error("failed to open .rc output for writing");
    }

    rc.exceptions(std::ios::failbit | std::ios::badbit);
    rc << "// Auto-generated by otresdump --emit-rc.\n"
       << "// Source PE: " << executable_path.filename().generic_string() << "\n"
       << "//\n"
       << "// Resource index for the files from --dump-all-raw.\n"
       << "// Use --emit-res to preserve the original payloads for linking.\n\n";

    int current_language = -1;  // sentinel: no LANGUAGE block emitted yet
    for (const auto& entry : loaded.entries) {
        if (entry.language != current_language) {
            const auto primary = entry.language & 0x3ffu;
            const auto sublang = (entry.language >> 10) & 0x3fu;
            rc << "\nLANGUAGE 0x" << std::hex << primary
               << ", 0x" << sublang << std::dec
               << "  // LANGID 0x" << std::hex << std::setw(4)
               << std::setfill('0') << entry.language << std::dec << "\n\n";
            current_language = entry.language;
        }

        const std::uint16_t type_numeric = entry.type.is_numeric ? entry.type.numeric : 0;
        const std::string folder = TypeFolderName(entry.type);
        const std::string lang_folder = LanguageFolder(entry.language);
        const std::string stem = EntryStem(entry.name);
        const std::string extension = SniffExtension(type_numeric, entry.bytes);
        const std::string relative_path =
            folder + "/" + lang_folder + "/" + stem + extension;

        rc << EncodeRcName(entry.name) << " "
           << EncodeRcType(entry.type) << " \""
           << relative_path << "\"\n";
        ++emitted;
    }

    rc.close();
    std::cout << "Wrote " << emitted << " resource references to "
              << rc_output_path.generic_string() << '\n';
    return emitted;
}

int RunEmitResMode(const std::filesystem::path& executable_path,
                   const std::filesystem::path& res_output_path,
                   bool preserve_resource_order) {
    const PeResources loaded(executable_path, preserve_resource_order);

    int written = 0;
    const std::filesystem::path parent = res_output_path.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent);
    }

    std::ofstream res(res_output_path, std::ios::binary | std::ios::trunc);
    if (!res) {
        throw std::runtime_error("failed to open .res output for writing");
    }

    res.exceptions(std::ios::failbit | std::ios::badbit);
    // 32-byte sentinel marks the file as Win32 .res.
    WriteU32Le(res, 0);          // DataSize
    WriteU32Le(res, 32);         // HeaderSize
    WriteU16Le(res, 0xffffu); WriteU16Le(res, 0);  // Type ord 0
    WriteU16Le(res, 0xffffu); WriteU16Le(res, 0);  // Name ord 0
    WriteU32Le(res, 0);          // DataVersion
    WriteU16Le(res, 0);          // MemoryFlags
    WriteU16Le(res, 0);          // LanguageId
    WriteU32Le(res, 0);          // Version
    WriteU32Le(res, 0);          // Characteristics

    for (const auto& entry : loaded.entries) {
        const auto bytes = entry.bytes;
        const std::size_t type_size = VariantSize(entry.type);
        const std::size_t name_size = VariantSize(entry.name);
        const std::size_t pre_pad_offset = 8 + type_size + name_size;
        const std::size_t pad_to_dword = (4 - (pre_pad_offset & 3)) & 3;
        const std::size_t header_size = pre_pad_offset + pad_to_dword + 16;
        // 16 = DataVersion(4) + MemoryFlags(2) + LanguageId(2)
        //    + Version(4) + Characteristics(4)

        WriteU32Le(res, static_cast<std::uint32_t>(bytes.size()));
        WriteU32Le(res, static_cast<std::uint32_t>(header_size));
        WriteResVariant(res, entry.type);
        WriteResVariant(res, entry.name);
        for (std::size_t i = 0; i < pad_to_dword; ++i) res.put('\0');
        WriteU32Le(res, 0);                                  // DataVersion
        WriteU16Le(res, ResMemoryFlagsForType(entry.type));  // MemoryFlags
        WriteU16Le(res, entry.language);                     // LanguageId
        WriteU32Le(res, 0);                                  // Version
        WriteU32Le(res, 0);                                  // Characteristics

        if (!bytes.empty()) {
            res.write(reinterpret_cast<const char*>(bytes.data()),
                      static_cast<std::streamsize>(bytes.size()));
        }
        const std::size_t payload_pad = (4 - (bytes.size() & 3)) & 3;
        for (std::size_t i = 0; i < payload_pad; ++i) res.put('\0');

        ++written;
    }

    res.close();
    std::cout << "Wrote " << written << " resource entries to "
              << res_output_path.generic_string();
    if (preserve_resource_order) {
        std::cout << " in original payload-address order";
    }
    std::cout << '\n';
    return written;
}

}  // namespace otresdump
