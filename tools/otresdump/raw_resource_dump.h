#pragma once

#include <filesystem>

namespace otresdump {

// Walks every PE resource in `executable_path` and writes each entry as raw
// bytes to `<output_directory>/<rt_dir>/lang_<langid>/<id_or_name>.<ext>`.
//
// The directory layout mirrors the PE resource directory: one subdirectory per
// resource type (canonical lowercase name for the standard RT_* set, hex form
// for unknown numeric types, type_<text> for string types). Each entry
// becomes one file containing the unmodified PE resource payload.
//
// RT_BITMAP entries are raw DIBs. Recognizable bitmap, wave, MIDI and group
// icon/cursor data use their corresponding extensions. Other entries use .bin.
//
// Returns the number of resources written. Throws on I/O or PE-load failure.
int RunDumpAllRawMode(const std::filesystem::path& executable_path,
                      const std::filesystem::path& output_directory);

// Writes a readable RC index for files from RunDumpAllRawMode in the
// same directory as rc_output_path. Emits LANGUAGE whenever the LANGID
// changes. Use RunEmitResMode to preserve the original payloads since
// RC compilers reinterpret standard resource types.
//
// Returns the number of resource lines emitted. Throws on I/O or PE-load
// failure.
int RunEmitRcMode(const std::filesystem::path& executable_path,
                  const std::filesystem::path& rc_output_path);

// Emits a Microsoft .res file at `res_output_path` containing every readable
// resource entry from `executable_path` with its payload bytes verbatim. The raw
// directory preserves literal names such as "#LINE" that Win32 lookup rejects.
// The .res can be fed directly to link.exe (or cvtres.exe) without going through
// rc.exe, so standard typed resources (BITMAP, ICON, DIALOG, MENU, STRING,
// VERSION, ...) are preserved exactly as they appear in the original PE.
//
// This is the canonical re-embed path for byte-identical payload matching.
// Set `preserve_resource_order` to write .res records in ascending order of
// their original mapped PE payload addresses. VC4 link.exe uses that input
// order for the resource payload area, which is needed to reproduce the raw
// .rsrc layout. The linker sets directory timestamps and payload RVAs.
// The --emit-rc skeleton is a human-readable companion artifact only.
//
// Returns the number of resource entries written. Throws on I/O or PE-load
// failure.
int RunEmitResMode(const std::filesystem::path& executable_path,
                   const std::filesystem::path& res_output_path,
                   bool preserve_resource_order = false);

}  // namespace otresdump
