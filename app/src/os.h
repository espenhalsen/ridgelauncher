/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The program's view of the operating system: the structures and numbers it
 * shares with the system, the table of system functions, and a few helpers
 * built on them. Our own declarations throughout; no platform header is used.
 * RIDGE_CE is 1 for the head unit and 0 for the PC build. */
#ifndef RIDGE_OS_H
#define RIDGE_OS_H

#include "rt.h"

typedef void *HANDLE;
#define BAD_HANDLE ((HANDLE)(iptr)-1)
#define PATH_CAP 260

typedef struct { u32 low, high; } FILETIME;
#define RIDGE_VERSION "0.10.0"
#define RIDGE_VERSION_W L"0.10.0"

typedef struct { u16 year, month, weekday, day, hour, minute, second, ms; } SYSTEMTIME;
typedef struct { HANDLE process, thread; u32 process_id, thread_id; } PROCESS_INFO; /* what starting a program gives back */
typedef struct { i32 x, y; } POINT;
typedef struct { i32 left, top, right, bottom; } RECT;
typedef struct { i32 cx, cy; } SIZE;

typedef struct {
    u32 attributes;
    FILETIME created, accessed, written;
    u32 size_high, size_low;
#if RIDGE_CE
    u32 object_id;
    wch name[PATH_CAP];
#else
    u32 reserved0, reserved1;
    wch name[PATH_CAP];
    wch short_name[14];
#endif
} FIND_DATA;

typedef struct {
    u32 oem_id;
    u32 page_size;
    void *lowest, *highest;
    uptr processor_mask;
    u32 processors, processor_type, granularity;
    u16 processor_level, processor_revision;
} SYSTEM_INFO;

typedef struct {
    u32 length, load;
    uptr total_physical, free_physical, total_page, free_page, total_virtual, free_virtual;
} MEMORY_STATUS;

typedef struct { u32 size, major, minor, build, platform; wch extra[128]; } OS_VERSION;

/* What the system says about one stretch of a program's address space. */
typedef struct {
    void *base, *allocation_base;
    u32 allocation_protection;
    uptr size;
    u32 state, protection, kind;
} MEMORY_INFO;
typedef struct { u32 store_size, free_size; } STORE_INFO;

#if RIDGE_CE
typedef struct {
    u32 size, usage, process_id, heap_id, module_id, threads, parent_id;
    i32 priority;
    u32 flags;
    wch exe[PATH_CAP];
    u32 memory_base, access_key;
} PROCESS_ENTRY;

typedef struct {
    u32 size, module_id, process_id, global_usage, process_usage;
    u8 *base;
    u32 base_size;
    HANDLE module;
    wch name[PATH_CAP];
    wch path[PATH_CAP];
    u32 flags;
} MODULE_ENTRY;
/* The unit's system fills these by its own layout. A field that moved would not show on a PC,
 * where the made-up unit fills them through these same declarations: checked here, in the one
 * build that has the unit's sizes. The numbers are the platform's documented layout. */
#if !RIDGE_HOSTED
_Static_assert(sizeof(FIND_DATA) == 560 && __builtin_offsetof(FIND_DATA, name) == 40, "the layout of a folder entry");
_Static_assert(sizeof(MEMORY_INFO) == 28, "the layout of the answer about a stretch of memory");
_Static_assert(sizeof(PROCESS_ENTRY) == 564 && __builtin_offsetof(PROCESS_ENTRY, exe) == 36 &&
               __builtin_offsetof(PROCESS_ENTRY, memory_base) == 556, "the layout of an entry in the list of programs");
_Static_assert(sizeof(MODULE_ENTRY) == 1076 && __builtin_offsetof(MODULE_ENTRY, base) == 20 &&
               __builtin_offsetof(MODULE_ENTRY, base_size) == 24 && __builtin_offsetof(MODULE_ENTRY, name) == 32 &&
               __builtin_offsetof(MODULE_ENTRY, path) == 552, "the layout of an entry in the list of libraries");
#endif
#else
typedef struct {
    u32 size, usage, process_id;
    uptr heap_id;
    u32 module_id, threads, parent_id;
    i32 priority;
    u32 flags;
    wch exe[PATH_CAP];
} PROCESS_ENTRY;

typedef struct {
    u32 size, module_id, process_id, global_usage, process_usage;
    u8 *base;
    u32 base_size;
    HANDLE module;
    wch name[256];
    wch path[PATH_CAP];
} MODULE_ENTRY;
#endif

typedef struct { HANDLE window; u32 message; uptr wparam; iptr lparam; u32 time; POINT point; } MSG;
typedef iptr (*WINDOW_PROC)(HANDLE window, u32 message, uptr wparam, iptr lparam);
typedef struct {
    u32 style;
    WINDOW_PROC proc;
    i32 class_extra, window_extra;
    HANDLE instance, icon, cursor, background;
    const wch *menu, *name;
} WINDOW_CLASS;
typedef struct { HANDLE dc; i32 erase; RECT area; i32 restore, update; u8 reserved[32]; } PAINT;

typedef struct {
    i32 height, width, escapement, orientation, weight;
    u8 italic, underline, strikeout, charset, out_precision, clip_precision, quality, pitch_and_family;
    wch face[32];
} LOG_FONT;

typedef struct {
    u32 size;
    i32 width, height;
    u16 planes, bits;
    u32 compression, image_size;
    i32 x_per_meter, y_per_meter;
    u32 colors_used, colors_important;
} BITMAP_HEADER;

/* numbers shared with the system */
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define SHARE_READ 1u
#define SHARE_WRITE 2u
#define CREATE_ALWAYS 2u
#define OPEN_EXISTING 3u
#define ATTR_DIRECTORY 0x10u
#define ATTR_IN_ROM 0x40u
#define ATTR_NORMAL 0x80u
#define ATTR_MOUNTED 0x100u         /* on the unit: a storage card or other mounted volume */
#define ATTR_ROM_MODULE 0x2000u     /* on the unit: a program inside the system image, not readable as a file */
#define ATTR_NONE 0xFFFFFFFFu
#define MEM_COMMIT_RESERVE 0x3000u
#define MEM_RELEASE 0x8000u
#define PAGE_READWRITE 4u

#define SNAP_PROCESSES 0x2u
#define SNAP_MODULES 0x8u
#define SNAP_NO_HEAPS 0x40000000u   /* unit only */

#define WS_POPUP 0x80000000u
#define WS_VISIBLE 0x10000000u
#define WS_EX_TOPMOST 0x8u
#define WM_DESTROY 0x0002u
#define WM_PAINT 0x000Fu
#define WM_CLOSE 0x0010u
#define WM_QUIT 0x0012u
#define WM_ERASEBKGND 0x0014u
#define WM_TIMER 0x0113u
#define WM_LBUTTONDOWN 0x0201u
#define WM_LBUTTONUP 0x0202u
#define PM_REMOVE 1u
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define SWP_NOSIZE 0x1u
#define SWP_NOMOVE 0x2u
#define SWP_SHOWWINDOW 0x40u
#define GW_HWNDNEXT 2u
#define GW_OWNER 4u
#define GW_CHILD 5u
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define SPI_GETPLATFORMTYPE 257u
#define SPI_GETOEMINFO 258u

#define KEY_READ 0x20019u
#define REG_END 259
#define HKEY_ROOT ((HANDLE)(iptr)(i32)0x80000000)
#define HKEY_USER ((HANDLE)(iptr)(i32)0x80000001)
#define HKEY_MACHINE ((HANDLE)(iptr)(i32)0x80000002)

/* What the system hands a program that asked to be told of its own faults. */
typedef struct { u32 code, flags; void *chained; void *address; u32 count; uptr information[15]; } FAULT_RECORD;
typedef struct { FAULT_RECORD *record; void *context; } FAULT_INFO;
/* How a program names itself to the system. On the unit it is this number; the unit's own C
 * library uses the same (seen in its code, 2026-12-27). */
#if !RIDGE_HOSTED
#define OWN_PROCESS ((HANDLE)(iptr)66)
#else
#define OWN_PROCESS ((HANDLE)(iptr)-1)
#endif
/* How a thread names itself, by the same scheme (one below the number for the program). To be seen
 * in the unit's own library before it is used on a unit, as the number above was. */
#if !RIDGE_HOSTED
#define OWN_THREAD ((HANDLE)(iptr)65)
#else
#define OWN_THREAD ((HANDLE)(iptr)-2)
#endif

/* What a wait for a lock or an event answers, what an event can be told, and how shared memory is
 * asked for (from version 0.8: phone.c, ring.c). */
#define WAIT_GOT 0u                /* the lock is ours, or the event was set */
#define WAIT_GOT_FROM_THE_DEAD 0x80u /* the lock is ours: the thread that had it ended without letting go */
#define WAIT_TIMED_OUT 0x102u
#define WAIT_FOR_EVER 0xFFFFFFFFu
#define EVENT_RESET 2u
#define EVENT_SET 3u
#define ERROR_WAS_THERE 183u       /* what the system's last error says when a thing asked for by name existed already */
#define SHARED_TO_WRITE 2u         /* a view of shared memory that can be read and written */
#define SHARED_TO_READ 4u          /* one that can only be read */

/* ---- the function table ---- */

struct os_api {
#define API(group, name, ret, params) ret (*name) params;
#define APIN(group, name, unit_name, pc_name, ret, params) ret (*name) params;
#include "os_api.inc"
#undef API
#undef APIN
};
extern struct os_api os;

/* Look every function up. Returns how many that this platform should have are
 * missing; their names are written to the log. Nothing is treated as fatal
 * here: each part of the program checks for what it needs. */
i32 os_init(void);
i32 os_missing_names(char *out, i32 cap);

/* ---- faults ---- */

/* Ask to be told first when something in this program faults. From then on a fault writes one
 * line to the log, calls before_leaving (which must be short and must not wait for anything), and
 * ends the program with code FAULT_CODE. 1 when the system took the request. */
int os_guard(void (*before_leaving)(void));
i32 ridge_fault(FAULT_INFO *info); /* what the system calls; never called from the program itself */
#define FAULT_CODE 3u
extern volatile u32 os_fault; /* the kind of the fault this program is ending for, or 0 */

/* ---- log ---- */

/* One line, UTF-8. Kept in memory until log_attach_file hands over a file, then written
 * there and flushed after every line so that a sudden stop loses nothing. */
void log_line(const char *format, ...);
void log_attach_file(HANDLE file);
void log_close(void);
int log_has_file(void);              /* a file is attached and the last line went into it */
/* From here on, while the log has no file and the run's folder on the stick cannot be reached,
 * the lines that wait in memory are also kept in a file of the run's own in the hold (os.c). */
void log_keeps_a_copy(void);
/* Everything logged so far is the start of the run. A log file opened later begins with
 * those lines, so that each output folder tells the whole story on its own. */
void log_keep_start(void);
/* From version 0.10: the file the log has, or gets next, takes so many bytes of lines and no more (nought: as many as come). A program that runs at
 * every drive without a stick writes its log into the unit's own storage, and must not be able to fill it. The line about
 * a fault of this program's own is written whatever the file has taken. */
void log_bound(u32 bytes);

/* ---- memory ---- */

void *mem_get(uptr size);       /* zeroed, or NULL */
void mem_drop(void *block);

/* ---- paths and output ---- */

extern wch path_self[PATH_CAP];      /* the program's own file */
extern wch path_program[PATH_CAP];   /* the folder the program was started from */
extern wch path_data[PATH_CAP];      /* its own writable folder */
extern wch path_stick[PATH_CAP];     /* the prepared USB stick, or empty */
extern wch path_out[PATH_CAP];       /* where this run writes, or empty until out_begin */

void path_join(wch *dst, i32 cap, const wch *folder, const wch *name);
int path_exists(const wch *path);
int path_is_folder(const wch *path);
void paths_init(const wch *stick_override);
int os_unknown_place(const wch *name); /* a top folder that may stand for something that is not there: never asked about */
int paths_find_stick(void);          /* looks again; 1 when a stick with a RIDGE folder is there */

/* Every file this program writes is created through these. A path that is not
 * inside the output folder is refused, so nothing else can be written to.
 *
 * out_begin chooses the folder anew each time it is called: a fresh one on the
 * stick when the stick is there, otherwise one fixed folder in the program's
 * own data folder, so that runs without a stick replace each other and the
 * unit's storage is not filled a little more by every run. */
int out_begin(int stick_only);                       /* looks for the stick, makes the folder; 0 when there is none.
                                                        stick_only: make nothing at all unless the stick is there */
int out_on_stick(void);                              /* the folder in use is on the stick */
int out_plain(const wch *relative);                  /* a name the gate lets through */
int out_fits(const wch *relative);                   /* and that is not too long to be written whole */
HANDLE out_create(const wch *relative);              /* BAD_HANDLE on failure */
int out_make_folders(const wch *relative_file);      /* the folders a relative file path needs */
int out_contains(const wch *path);
int out_room(u32 bytes);                             /* that much is free where the folder is; 1 when the system will not say */
extern int out_no_room;                              /* out_begin made nothing because the unit did not say there is room */
#define UNIT_ROOM 0x00800000u                        /* the unit's own storage is written to only while this much is free in it */
int out_room_known(u32 bytes);                       /* the system says that much is free; 0 when it will not say */
int out_size_of(const wch *relative, u32 *size);     /* 1 and the size when that file is already there */

/* The hold: the program's own folder in the unit for what is read while no stick can be reached
 * (os.c, decisions D-059 and D-063). */
#define HOLD_CAP 0x40000000u                         /* the hold never takes more than this: 1 GB */
#define HOLD_DEPTH 6                                 /* folders below it are looked at this deep and no deeper */
extern wch path_hold[PATH_CAP];                      /* <data folder>\hold; set by the functions below */
int out_begin_hold(void);                            /* a new folder in the hold becomes the output folder; 0 when it cannot be */
int out_in_hold(void);                               /* the folder in use is in the hold */
void out_spent(u32 bytes);                           /* so much more was written to the folder in use */
int hold_contains(const wch *path);                  /* strictly below the hold, plainly written */
void hold_measure(u64 *bytes, u32 *files);           /* what lies in the hold now */
int hold_remove_file(const wch *path);               /* only below the hold; 1 when it is gone */
int hold_remove_folder(const wch *path);             /* the same for a folder, which must be empty */
/* From version 0.10: the logs of runs without a stick are the one thing in the hold that is removed without having been
 * brought out to a stick. Only folders that hold the file `marker` are counted and removed: the newest `folders_most` are
 * kept, and of those as many of the newest as hold `bytes_most` in all; the oldest go first. The number removed. */
u32 hold_trim(const wch *marker, u32 folders_most, u32 bytes_most);

/* From version 0.10: small records of the program's own in its data folder, for a program that runs without a stick
 * (home.c). Each is one small file of text, made anew, whole, at every writing. */
HANDLE data_create(const wch *name);                 /* <data folder>\NAME made anew, the folder with it; BAD_HANDLE when it cannot be */
i32 data_load(const wch *name, char *buffer, i32 cap); /* its content, zero terminated; -1 when it is not there */
int data_there(const wch *name);
u32 os_clock(void);                                  /* the unit's own clock, in seconds since the year 2000 began; nought when it cannot be asked or is not set */

/* The word about the work: one small file, status.txt, in the program's data folder. It is the one
 * thing besides the hold that the program writes in the unit, and it is how the program that does
 * the work tells the program that shows its face where the work stands (status.c). */
HANDLE status_create(void);                          /* made anew, for writing; BAD_HANDLE when it cannot be */
HANDLE changes_create(int which);                    /* <data folder>\changed.txt (0) or changed.2.txt (1), made anew: the record of what was changed in memory; planes.txt (2): the plane that was moved; phone.txt and phone.2.txt (3, 4); faceleft.txt (5); second.txt and second.2.txt (6, 7) */
i32 changes_load(int which, char *buffer, i32 cap);  /* the whole of one of them as text; -1 when it cannot be opened */
int changes_there(int which);                        /* is that file there at all */
i32 status_load(char *buffer, i32 cap);              /* its content, zero terminated; -1 when it is not there */
HANDLE front_create(void);                           /* <data folder>\front.txt, made anew: the word a face leaves for the work about where it stands */
i32 front_load(char *buffer, i32 cap);               /* its content, zero terminated; -1 when it is not there */
int part_marked(const char *part);                   /* <data folder>\trying-PART.txt says "began": the part ended the program the last time */
void part_mark(const char *part, int on);            /* set by the fault handler for the part that faulted; taken away when a plan begins the keeper anew */
enum { PART_DECODE = 1, PART_DECODE_OUT = 2, PART_DRAW = 4, PART_TOUCH = 8, /* the parts that call into a library of the car's */
       PART_SECOND = 16, PART_SECOND_OUT = 32, PART_SECOND_SHOW = 64 };   /* and, from version 0.9, the second picture's: its decoder and its pictures of memory */
void part_enter(u32 part);                           /* a call into that part's library is being made, on this thread */
void part_leave(u32 part);
void part_opened(u32 part, int open);                /* that part's library has threads or state of its own in this program, or no longer */
void part_fault_marks(void);                         /* on the way out after a fault: the marks of the parts it is laid to */
u32 part_blamed(void);                               /* parts.c: which parts those are, asked on the thread that faulted */

typedef struct {
    HANDLE file;
    i32 used;
    u32 failed;
    u32 bytes;      /* written so far */
    char buffer[4096];
} Writer;

int writer_open(Writer *w, const wch *relative);
void writer_put(Writer *w, const char *format, ...);
void writer_bytes(Writer *w, const void *data, i32 n);
void writer_sync(Writer *w);                         /* hand everything so far to the storage, in case of a sudden stop */
void writer_close(Writer *w);

/* reading */
HANDLE file_open(const wch *path);                   /* read only, shared */
i32 file_read(HANDLE file, void *buffer, u32 n);     /* bytes read, -1 on error */
int file_write(HANDLE file, const void *buffer, u32 n);
void file_close(HANDLE file);
int out_close(HANDLE file);                          /* close a file this program wrote: flushed to the storage first.
                                                      * 0 when the system refused the flush */
i32 file_load(const wch *path, char *buffer, i32 cap); /* whole small text file, zero terminated; -1 if absent */

u32 os_ticks(void);
void os_sleep(u32 ms);

/* Start a thread. The structure must stay valid for as long as the thread runs. */
typedef struct {
    u32 (*run)(void *argument);
    void *argument;
} ThreadStart;
int os_thread(ThreadStart *start);

/* Run code that leans on the processor's conditional execution for so many
 * milliseconds and count the rounds whose result was wrong. The result of
 * the last run is kept for the report. */
u32 os_selfcheck(u32 ms);
extern u32 os_selfcheck_rounds, os_selfcheck_wrong;
void os_selfcheck_logged(u32 ms); /* the same, with a line in the log before it starts and one with its result */

#endif
