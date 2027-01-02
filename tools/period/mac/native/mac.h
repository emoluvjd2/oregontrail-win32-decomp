// A small Macintosh for Windows: a 68020 processor, its memory and the parts
// of the Toolbox and operating system that Apple's MPW tools call.
//
// Based on mps, copyright (c) 2021 Elliot Nunn. See LICENSE.mps.
#ifndef MAC_H
#define MAC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Print a message, remove the temporary System Folder and stop.
_Noreturn void fail(const char *format, ...) __attribute__((format(gnu_printf, 1, 2)));
_Noreturn void finish(int status);

// Host memory. The program runs one tool and exits, so small items such as
// paths are never released.
void *allocate(size_t size);
char *text(const char *format, ...) __attribute__((format(gnu_printf, 1, 2)));
char *environment(const char *name); // 0 when unset or empty

typedef struct {
    uint8_t *data;
    uint32_t size, capacity;
} Buffer;

void resize(Buffer *buffer, uint32_t size); // new bytes are zero
void append(Buffer *buffer, const void *data, uint32_t size);
void append_text(Buffer *buffer, const char *format, ...) __attribute__((format(gnu_printf, 2, 3)));

// ---------------------------------------------------------------- Memory map

enum {
    OS_TRAPS = 0x400,
    TOOLBOX_TRAPS = 0xe00,
    A5_WORLD = 0x58000,
    LOW_MEMORY_END = 0x60000,
    REGISTERS = 0x80000,
    HEAP_HEADER = 0x90000,
    SCREEN_PORT = 0x98000,
    FILE_TABLE = 0xb0000,
    DRIVE_ELEMENT = 0xb9000,
    VOLUME_BLOCK = 0xba000,
    MENU_LIST = 0xbb000,
    EXPANDED_MEMORY = 0xbc000,
    TRAP_CODE = 0xf0000,
    HEAP = 0x100000,
    HEAP_LIMIT = 0x3f000000,
    STACK_LIMIT = 0x3f000000,
    STACK_BASE = 0x3fffffe0,
    RETURN_ADDRESS = 0x3fffffea, // reaching it returns to C
    MEMORY_SIZE = 0x40000000
};

// The registers live in memory, so every addressing mode works the same way.
enum { D0 = REGISTERS, D1 = D0 + 4, D2 = D0 + 8, A0 = D0 + 32, A1 = A0 + 4, A2 = A0 + 8, A5 = A0 + 20, SP = A0 + 28 };

// Low-memory variables used by more than one file
enum {
    LM_THE_ZONE = 0x118,
    LM_SYS_ZONE = 0x2a6,
    LM_APPL_ZONE = 0x2aa,
    LM_SYS_VERSION = 0x15a,
    LM_TICKS = 0x16a,
    LM_TIME = 0x20c,
    LM_MEM_ERR = 0x220,
    LM_FCBS_PTR = 0x34e,
    LM_FCB_SIZE = 0x3f6,
    LM_CUR_APP_REF = 0x900,
    LM_CUR_APP_NAME = 0x910,
    LM_GRAY_RGN = 0x9ee,
    LM_SANE_STATE = 0xa4a,
    LM_SANE_HALT = 0xa4c,
    LM_TOP_MAP = 0xa50,
    LM_SYS_MAP_HANDLE = 0xa54,
    LM_SYS_MAP = 0xa58,
    LM_CUR_MAP = 0xa5a,
    LM_RES_LOAD = 0xa5e,
    LM_RES_ERR = 0xa60,
    LM_APP_PARMS = 0xaec
};

// Mac OS error codes
enum {
    BAD_NAME = -37,
    FILE_NOT_OPEN = -38,
    END_OF_FILE = -39,
    BAD_POSITION = -40,
    FILE_NOT_FOUND = -43,
    FILE_BUSY = -47,
    DUPLICATE_FILE = -48,
    BAD_PARAMETER = -50,
    PERMISSION = -54,
    WRITE_PERMISSION = -61,
    NO_MEMORY = -108,
    NIL_HANDLE = -109,
    WRONG_ZONE = -111,
    LOCKED_BLOCK = -112,
    NO_FOLDER = -120,
    NO_RESOURCE = -192,
    NO_RESOURCE_FILE = -193,
    ADD_FAILED = -194,
    REMOVE_FAILED = -196,
    RESOURCE_PROTECTED = -198,
    MAP_LOCKED = -199
};

#define TAG(a, b, c, d) ((uint32_t)(a) << 24 | (b) << 16 | (c) << 8 | (d))

// ----------------------------------------------------------- cpu.c

extern uint8_t *mem;
extern uint32_t pc;
extern bool flag_x, flag_n, flag_z, flag_v, flag_c;

uint8_t read8(uint32_t address);
uint16_t read16(uint32_t address);
uint32_t read32(uint32_t address);
uint64_t read64(uint32_t address);
void write8(uint32_t address, uint8_t value);
void write16(uint32_t address, uint16_t value);
void write32(uint32_t address, uint32_t value);
void write64(uint32_t address, uint64_t value);

uint8_t *range(uint32_t address, uint32_t size); // checked host pointer

void push8(uint8_t value);
void push16(uint16_t value);
void push32(uint32_t value);
uint8_t pop8(void);
uint16_t pop16(void);
uint32_t pop32(void);
void drop(uint32_t size);           // discard arguments
uint32_t push_zeros(uint32_t size); // returns the new stack pointer
void result16(uint16_t value);      // fill the space left for a result
void result32(uint32_t value);

void set_flags(uint16_t ccr);
void run(uint32_t address);

// Big-endian values in host memory
uint16_t get16(const uint8_t *p);
uint32_t get32(const uint8_t *p);
uint64_t get64(const uint8_t *p);
void put16(uint8_t *p, uint16_t value);
void put32(uint8_t *p, uint32_t value);
void put64(uint8_t *p, uint64_t value);

// ----------------------------------------------------------- text.c

// Mac Roman text with a length, as Pascal stores it
typedef struct {
    uint8_t size, data[255];
} MacString;

MacString read_string(uint32_t address);
void write_string(uint32_t address, MacString string); // ignores address 0
MacString mac_string(const char *ascii);
bool to_mac(const char *utf8, size_t size, Buffer *out); // LF becomes CR
MacString to_mac_string(const char *utf8);
char *from_mac(const uint8_t *data, uint32_t size); // CR becomes LF
bool convert_text(const Buffer *file, Buffer *out); // false unless plain text
int compare_strings(MacString a, MacString b, bool cases, bool accents);
void append_quoted(Buffer *out, const uint8_t *data, uint32_t size); // for an MPW script
void install_text_traps(void);

// ----------------------------------------------------------- traps.c

typedef void Trap(void);
typedef struct {
    uint16_t trap;
    Trap *routine;
} TrapEntry;

// 0xa000 to 0xa0ff belong to the operating system, 0xa800 up to the Toolbox.
void install_traps(const TrapEntry *entries, size_t count);
void call_trap(uint16_t instruction);   // an A-line instruction
void call_native(uint16_t instruction); // our own F-line instruction
void install_standard_traps(void);
void do_nothing(void);
void drop4(void);
void drop8(void);

// ----------------------------------------------------------- memory.c

void install_memory_traps(void);
uint32_t block_size(uint32_t address);
uint32_t owner_of(uint32_t address); // the handle of a block
void replace_owner(uint32_t address, uint32_t handle);
uint32_t next_free_address(void);
uint32_t new_handle(const void *data, uint32_t size); // data may be 0
uint32_t new_empty_handle(void);
void dispose_handle(uint32_t handle);
void set_handle(uint32_t handle, const void *data, uint32_t size);
void use_slot(uint32_t address); // a handle at a chosen address
void forget_slot(uint32_t address);
bool is_used(uint32_t address);
uint32_t flags_of(uint32_t handle); // where a handle's flags are kept

// ----------------------------------------------------------- slots.c

bool zone_owns(uint32_t handle);
bool zone_exists(void);
bool take_slot(uint32_t *handle);
void free_slot(uint32_t handle);
void more_masters(void);
void start_editor_slots(void);
void fixed_block(uint32_t size);
void open_other_files(void);
void place_application(void);
void preload_resources(void);
extern uint32_t scrap;

// ----------------------------------------------------------- settings.c

const char *setting(const char *name);
uint32_t number_setting(const char *name, uint32_t standard);
bool is_tool_server(void);
const char *application_name(void);

// ----------------------------------------------------------- disk.c
// Files on the Windows disk. Paths are UTF-8 with backslashes. An empty path
// is the Mac disk itself, which holds the drive letters as folders.

char *full_path(const char *path); // the true long name, in full
char *path_folder(const char *path);
char *path_name(const char *path);
char *path_join(const char *folder, const char *name);
char *mac_path(const char *path);              // FS:C:folder:file
bool true_name(const char *path, char **name); // false if there is no such item
bool is_file(const char *path);
bool is_folder(const char *path);
bool read_file(const char *path, Buffer *out);
void write_file(const char *path, const void *data, uint32_t size);
bool remove_file(const char *path, bool *refused);
void make_folder(const char *path);
void remove_folder(const char *path); // and everything in it
char *make_temporary_folder(void);
typedef void EachFile(const char *name, void *context);
void list_folder(const char *path, EachFile *each, void *context);

// A Mac file has a data fork, a resource fork and Finder information. Windows
// keeps the last two in RESOURCE.FRK and FINDER.DAT folders beside the file,
// or as text and type files named .rdump and .idump.

void finder_info(const char *path, uint8_t info[32]);
void set_finder_info(const char *path, const uint8_t info[16]);
void file_type(const char *path, uint32_t *size, uint8_t info[16]);
Buffer data_fork(const char *path);
Buffer resource_fork(const char *path);
void write_data_fork(const char *path, const Buffer *fork);
void write_resource_fork(const char *path, const Buffer *fork);
bool delete_forks(const char *path, bool *refused);
uint32_t file_time(const char *path); // in Mac seconds
uint32_t folder_time(const char *path);
void set_file_time(const char *path, uint32_t seconds);

// ----------------------------------------------------------- hfs.c

void copy_resource_fork(const char *image, const char *path, const char *output);
void copy_folder(const char *image, const char *path, const char *output);

// ----------------------------------------------------------- volume.c

void write_volume(const char *folder, const char *output, const char *name, uint32_t sectors);

// ----------------------------------------------------------- compare.c

int compare_resource_forks(const char *original, const char *rebuilt);

// ----------------------------------------------------------- files.c

enum { CURRENT_FOLDER = 0, ABOVE_DISK = 1, DISK = 2 };
enum { MUST_EXIST, MUST_NOT_EXIST, MAY_EXIST };
extern char *system_folder, *mpw_folder;

typedef struct {
    char *path;
    bool resources;
    Buffer *fork; // shared when a fork is open twice
} MacFile;

void install_file_traps(void);
void set_current_folder(const char *path);
uint16_t folder_id(const char *path);
uint32_t file_entry(uint16_t reference); // 0 if invalid
MacFile *open_file(uint16_t reference);
int open_data_fork(uint32_t block);
int find_path(uint16_t folder, MacString name, int need, char **path);
void parameter_call(int routine(uint32_t block)); // result in the block and D0
int create_resource_fork(uint16_t folder, MacString name);
void mark_changed(uint16_t reference);

// ----------------------------------------------------------- resources.c

enum { RES_LOCKED = 0x10, RES_PROTECTED = 0x08, RES_PRELOAD = 0x04, RES_CHANGED = 0x02 };

void install_resource_traps(void);
int16_t resource_error(void);
uint32_t get_resource(uint32_t type, uint16_t id);
uint32_t load_entry(uint32_t map, uint32_t type_entry, uint32_t entry, bool load);

// Visit each resource in a map until the visitor returns true.
typedef bool EachResource(uint32_t map, uint32_t type_entry, uint32_t entry, void *context);
bool each_resource(uint32_t map, EachResource *visit, void *context);

Buffer empty_resource_fork(bool reuse); // or leave the unused bytes clear

// ----------------------------------------------------------- rez.c

bool read_rez(const Buffer *source, Buffer *fork, char **error);
void write_rez(const Buffer *fork, Buffer *source);

// ----------------------------------------------------------- Programs

void install_sane_trap(void);     // sane.c, Apple's floating point
void install_console_traps(void); // toolserver.c
void patch_console(uint8_t *code, uint32_t size);
void start_script(int count, char **arguments);
void start_application(uint32_t jump_table);                                      // register.c
void remove_resources(const char *file, const char *type, int count, char **ids); // edit.c
void save_again(const char *file, const char *type, const char *id);

#endif
