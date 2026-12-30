/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Every operating-system function the program can call, and nothing else.
 *
 *   API(group, name, return type, parameters)
 *   APIN(group, field, name on the unit, name on the PC, return type, parameters)
 *
 * The list is the whole surface of the program towards the system. There is
 * no function in it that changes a file it did not create, a registry value
 * or a setting, so the program cannot do any of that. From version 0.5 the
 * unit's program can change words in the memory of another program, with
 * three functions that are named further down with their rules; it has no
 * function that ends or starts another program but itself.
 * The few entries inside #if RIDGE_HOSTED exist only in the builds that run on a PC.
 *
 * Everything that makes a window, draws, shows text or asks the graphics
 * library for anything is inside #if RIDGE_SCREEN, which only the PC builds
 * have. The program for the unit does not hold those names and does not load
 * the graphics libraries: its one start of graphics took the head unit down
 * (test T-0006, decision D-051).
 *
 * One function starts a program: CreateProcessW, in the unit build only. It
 * is used in one place, to start this program's own file once more
 * (app.c), and for nothing else.
 *
 * Parameters of type float are declared as u32: the unit's libraries take a
 * float in an integer register, and the program passes its bit pattern. */

/* files */
API(KERNEL, CreateFileW, HANDLE, (const wch *path, u32 access, u32 share, void *security, u32 disposition, u32 flags, HANDLE template_))
API(KERNEL, ReadFile, i32, (HANDLE file, void *buffer, u32 n, u32 *done, void *overlapped))
API(KERNEL, WriteFile, i32, (HANDLE file, const void *buffer, u32 n, u32 *done, void *overlapped))
API(KERNEL, CloseHandle, i32, (HANDLE handle))
API(KERNEL, FlushFileBuffers, i32, (HANDLE file))
API(KERNEL, CreateDirectoryW, i32, (const wch *path, void *security))
API(KERNEL, GetFileAttributesW, u32, (const wch *path))
API(KERNEL, FindFirstFileW, HANDLE, (const wch *pattern, FIND_DATA *found))
API(KERNEL, FindNextFileW, i32, (HANDLE search, FIND_DATA *found))
API(KERNEL, FindClose, i32, (HANDLE search))
API(KERNEL, GetDiskFreeSpaceExW, i32, (const wch *path, u64 *available, u64 *total, u64 *free_))
API(KERNEL, GetModuleFileNameW, u32, (HANDLE module, wch *path, u32 cap))

/* time, memory, threads, facts about the system */
API(KERNEL, GetTickCount, u32, (void))
API(KERNEL, GetLocalTime, void, (SYSTEMTIME *now))
API(KERNEL, Sleep, void, (u32 ms))
API(KERNEL, GetLastError, u32, (void))
API(KERNEL, SetLastError, void, (u32 code))
API(KERNEL, CreateThread, HANDLE, (void *security, uptr stack, u32 (*entry)(void *), void *argument, u32 flags, u32 *id))
API(KERNEL, CreateEventW, HANDLE, (void *security, i32 manual, i32 set, const wch *name))
#if RIDGE_CE
API(KERNEL, CreateProcessW, i32, (const wch *image, const wch *arguments, void *process_security, void *thread_security, i32 inherit, u32 flags, void *environment, const wch *folder, void *startup, PROCESS_INFO *made))
/* From version 0.4, for the proof of the guard (app.c): the program waits for a copy of itself
 * that it started, and asks with what code that copy ended. Neither changes anything. */
API(KERNEL, WaitForSingleObject, u32, (HANDLE handle, u32 ms))
API(KERNEL, GetExitCodeProcess, i32, (HANDLE process, u32 *code))
#endif
/* From version 0.3. The first lets the program be told of a fault of its own before the system
 * takes it, and the second is how it then ends itself: on the unit a fault that a program does
 * not deal with restarts the whole head unit (T-0008). The program ends itself and nothing else:
 * the one call is in os.c and names OWN_PROCESS. */
API(KERNEL, AddVectoredExceptionHandler, void *, (u32 first, i32 (*handler)(FAULT_INFO *info)))
API(KERNEL, TerminateProcess, i32, (HANDLE process, u32 code))
/* From version 0.3, for decision D-063: what the program has held in its own data folder is removed
 * when it has been moved to the stick and compared. Each has one call, in os.c, behind a gate
 * that lets through only paths below that folder's "hold". */
API(KERNEL, DeleteFileW, i32, (const wch *path))
API(KERNEL, RemoveDirectoryW, i32, (const wch *path))
API(KERNEL, VirtualAlloc, void *, (void *address, uptr size, u32 kind, u32 protection))
API(KERNEL, VirtualFree, i32, (void *address, uptr size, u32 kind))
API(KERNEL, GetSystemInfo, void, (SYSTEM_INFO *info))
API(KERNEL, GlobalMemoryStatus, void, (MEMORY_STATUS *status))
API(KERNEL, GetVersionExW, i32, (OS_VERSION *version))
API(CEONLY, GetStoreInformation, i32, (STORE_INFO *info))
#if RIDGE_HOSTED
API(PCONLY, GetStdHandle, HANDLE, (u32 which))
API(PCONLY, GetCurrentProcessId, u32, (void))
#endif

/* looking at other processes: open and read */
API(KERNEL, OpenProcess, HANDLE, (u32 access, i32 inherit, u32 process_id))
API(KERNEL, ReadProcessMemory, i32, (HANDLE process, const void *address, void *buffer, uptr n, uptr *done))
API(KERNEL, VirtualQueryEx, uptr, (HANDLE process, const void *address, MEMORY_INFO *info, uptr size))
#if RIDGE_CE
/* From version 0.5, and in the unit's program only: changing words in the memory of another
 * program (change.inc, decision D-069). The first writes; the second opens a page that cannot be
 * written for a moment and closes it again; the third tells the processor that code has changed.
 * They are used in one file, under its rules, and what is changed is gone at the next start of
 * the unit: nothing on its storage is touched.
 *
 * On a PC their names are given as names no system has, so that no build that runs on a PC can
 * ever hold the real ones: the build that runs the unit's code against a made-up unit gets its
 * own made-up functions (tests/standin.c), and the builds for a PC's own screen do not hold the
 * fields at all. */
APIN(KERNEL, WriteProcessMemory, "WriteProcessMemory", "RidgeNotOnAPcWrite", i32, (HANDLE process, void *address, const void *buffer, uptr n, uptr *done))
APIN(KERNEL, VirtualProtectEx, "VirtualProtectEx", "RidgeNotOnAPcProtect", i32, (HANDLE process, void *address, uptr n, u32 protection, u32 *before))
APIN(KERNEL, FlushInstructionCache, "FlushInstructionCache", "RidgeNotOnAPcFlush", i32, (HANDLE process, const void *address, uptr n))
/* From version 0.9, and in the unit's program only: memory set aside in another program. It has one call, in second.c,
 * under that file's rule 3: one block in the car's phone program, for the piece that runs there (decision D-105). Nothing
 * of it outlasts a start of the unit. On a PC it has a name no system has, like the three above. */
APIN(KERNEL, VirtualAllocEx, "VirtualAllocEx", "RidgeNotOnAPcAside", void *, (HANDLE process, void *address, uptr size, u32 kind, u32 protection))
/* One function asks a device's driver for something. The unit's program uses it in one place,
 * with the display driver and three things to ask (planes.inc): which version it speaks, what
 * registers of the display unit hold, and to write registers of one plane, under that file's
 * rules. On a PC it has a name no system has, like the three above. */
APIN(KERNEL, DeviceIoControl, "DeviceIoControl", "RidgeNotOnAPcDevice", i32, (HANDLE device, u32 code, const void *in, u32 in_bytes, void *out, u32 out_bytes, u32 *returned, void *overlapped))
/* From version 0.8, and in the unit's program only: what the keeper of the phone picture needs to
 * meet the car's own programs where they meet each other (phone.c, under its rules 4 and 5; ring.c).
 * A lock that the car's programs share is taken by its name and let go; an event of theirs is set;
 * memory they share is opened by its name, seen and let go. Nothing of this is ever MADE by this
 * program: each thing is found in the phone program's memory first, and an opening that turns out
 * to have made it is closed at once and never used. The last sets how urgent one of this
 * program's own threads is, for the one that has to look at the video ring before the car's player.
 * On a PC all of them have names no system has, like the ones above: no build that runs on a PC
 * can open a lock, an event or shared memory of that PC by a name. */
APIN(KERNEL, CreateMutexW, "CreateMutexW", "RidgeNotOnAPcLock", HANDLE, (void *security, i32 taken, const wch *name))
APIN(KERNEL, ReleaseMutex, "ReleaseMutex", "RidgeNotOnAPcUnlock", i32, (HANDLE lock))
APIN(KERNEL, EventModify, "EventModify", "RidgeNotOnAPcEvent", i32, (HANDLE event, u32 what))
APIN(KERNEL, CreateFileMappingW, "CreateFileMappingW", "RidgeNotOnAPcShare", HANDLE, (HANDLE file, void *security, u32 protection, u32 size_high, u32 size_low, const wch *name))
APIN(KERNEL, MapViewOfFile, "MapViewOfFile", "RidgeNotOnAPcView", void *, (HANDLE shared, u32 access, u32 offset_high, u32 offset_low, uptr bytes))
APIN(KERNEL, UnmapViewOfFile, "UnmapViewOfFile", "RidgeNotOnAPcUnview", i32, (const void *view))
APIN(KERNEL, CeSetThreadPriority, "CeSetThreadPriority", "RidgeNotOnAPcUrgency", i32, (HANDLE thread, i32 urgency))
#endif
API(TOOLHELP, CreateToolhelp32Snapshot, HANDLE, (u32 flags, u32 process_id))
APIN(TOOLHELP, Process32First, "Process32First", "Process32FirstW", i32, (HANDLE snapshot, PROCESS_ENTRY *entry))
APIN(TOOLHELP, Process32Next, "Process32Next", "Process32NextW", i32, (HANDLE snapshot, PROCESS_ENTRY *entry))
APIN(TOOLHELP, Module32First, "Module32First", "Module32FirstW", i32, (HANDLE snapshot, MODULE_ENTRY *entry))
APIN(TOOLHELP, Module32Next, "Module32Next", "Module32NextW", i32, (HANDLE snapshot, MODULE_ENTRY *entry))
APIN(TOOLHELP, CloseSnapshot, "CloseToolhelp32Snapshot", "CloseHandle", i32, (HANDLE snapshot))

/* the window system: questions only, about what is already there, and asked last of all in a
 * run, when everything else is on the stick (report.c, report_write_windows) */
API(USER, GetSystemMetrics, i32, (i32 index))
API(USER, GetForegroundWindow, HANDLE, (void))
API(USER, EnumWindows, i32, (i32 (*each)(HANDLE window, iptr argument), iptr argument))
API(USER, GetClassNameW, i32, (HANDLE window, wch *name, i32 cap))
/* Not here on purpose: the function that asks a window for its title. It sends the window a
 * message and waits for the answer, for ever if the window's program does not answer. */
API(USER, GetWindowRect, i32, (HANDLE window, RECT *rect))
API(USER, IsWindowVisible, i32, (HANDLE window))
API(USER, GetWindowThreadProcessId, u32, (HANDLE window, u32 *process_id))
API(USER, GetWindowLongW, i32, (HANDLE window, i32 index))
API(USER, GetWindow, HANDLE, (HANDLE window, u32 relation))
API(USER, SystemParametersInfoW, i32, (u32 action, u32 parameter, void *value, u32 flags))

#if RIDGE_SCREEN
/* a window of our own and its messages: only where the program has a screen */
API(USER, RegisterClassW, u32, (const WINDOW_CLASS *class_))
API(USER, CreateWindowExW, HANDLE, (u32 ex_style, const wch *class_, const wch *title, u32 style, i32 x, i32 y, i32 w, i32 h, HANDLE parent, HANDLE menu, HANDLE instance, void *argument))
API(USER, DefWindowProcW, iptr, (HANDLE window, u32 message, uptr wparam, iptr lparam))
API(USER, DestroyWindow, i32, (HANDLE window))
API(USER, FindWindowW, HANDLE, (const wch *class_, const wch *title))
API(USER, PeekMessageW, i32, (MSG *message, HANDLE window, u32 first, u32 last, u32 remove))
API(USER, TranslateMessage, i32, (const MSG *message))
API(USER, DispatchMessageW, iptr, (const MSG *message))
API(USER, PostQuitMessage, void, (i32 code))
API(USER, SetForegroundWindow, i32, (HANDLE window))
API(USER, SetTimer, uptr, (HANDLE window, uptr id, u32 ms, void *callback))
API(USER, BeginPaint, HANDLE, (HANDLE window, PAINT *paint))
API(USER, EndPaint, i32, (HANDLE window, const PAINT *paint))
API(USER, GetDC, HANDLE, (HANDLE window))
API(USER, ReleaseDC, i32, (HANDLE window, HANDLE dc))

/* text is drawn with the system's own fonts into memory, never onto the screen */
API(GDI, CreateCompatibleDC, HANDLE, (HANDLE dc))
API(GDI, DeleteDC, i32, (HANDLE dc))
API(GDI, CreateDIBSection, HANDLE, (HANDLE dc, const void *header, u32 usage, void **bits, HANDLE section, u32 offset))
API(GDI, SelectObject, HANDLE, (HANDLE dc, HANDLE object))
API(GDI, DeleteObject, i32, (HANDLE object))
API(GDI, CreateFontIndirectW, HANDLE, (const LOG_FONT *font))
API(GDI, SetTextColor, u32, (HANDLE dc, u32 color))
API(GDI, SetBkMode, i32, (HANDLE dc, i32 mode))
API(GDI, ExtTextOutW, i32, (HANDLE dc, i32 x, i32 y, u32 options, const RECT *clip, const wch *text, u32 n, const i32 *advances))
API(GDI, GetTextExtentExPointW, i32, (HANDLE dc, const wch *text, i32 n, i32 max_extent, i32 *fit, i32 *extents, SIZE *size))
API(GDI, GetTextFaceW, i32, (HANDLE dc, i32 cap, wch *name))
API(GDI, EnumFontFamiliesW, i32, (HANDLE dc, const wch *family, i32 (*each)(const LOG_FONT *font, const void *metrics, u32 kind, iptr argument), iptr argument))
API(GDI, GetDeviceCaps, i32, (HANDLE dc, i32 index))
API(PCGDI, SetDIBitsToDevice, i32, (HANDLE dc, i32 x, i32 y, u32 w, u32 h, i32 sx, i32 sy, u32 first, u32 lines, const void *bits, const void *header, u32 usage))
#endif

/* registry: open, list, close */
API(REG, RegOpenKeyExW, i32, (HANDLE key, const wch *path, u32 options, u32 access, HANDLE *opened))
API(REG, RegEnumKeyExW, i32, (HANDLE key, u32 index, wch *name, u32 *name_len, u32 *reserved, wch *class_, u32 *class_len, FILETIME *written))
API(REG, RegEnumValueW, i32, (HANDLE key, u32 index, wch *name, u32 *name_len, u32 *reserved, u32 *kind, u8 *data, u32 *data_len))
API(REG, RegCloseKey, i32, (HANDLE key))

#if RIDGE_SCREEN
/* drawing through EGL and OpenGL ES 2.0: on a PC only, over a stand-in for that library (see
 * the head of this file for why the unit build has none of it) */
API(EGL, eglGetDisplay, void *, (void *native))
API(EGL, eglInitialize, i32, (void *display, i32 *major, i32 *minor))
API(EGL, eglChooseConfig, i32, (void *display, const i32 *wanted, void **configs, i32 cap, i32 *count))
API(EGL, eglGetConfigAttrib, i32, (void *display, void *config, i32 attribute, i32 *value))
API(EGL, eglBindAPI, i32, (u32 api))
API(EGL, eglCreateWindowSurface, void *, (void *display, void *config, HANDLE window, const i32 *attributes))
API(EGL, eglCreateContext, void *, (void *display, void *config, void *share, const i32 *attributes))
API(EGL, eglMakeCurrent, i32, (void *display, void *draw, void *read, void *context))
API(EGL, eglQuerySurface, i32, (void *display, void *surface, i32 attribute, i32 *value))
API(EGL, eglSwapBuffers, i32, (void *display, void *surface))
API(EGL, eglGetError, i32, (void))
API(EGL, eglQueryString, const char *, (void *display, i32 name))
API(EGL, eglDestroyContext, i32, (void *display, void *context))
API(EGL, eglDestroySurface, i32, (void *display, void *surface))
API(EGL, eglTerminate, i32, (void *display))

API(GLES, glCreateShader, u32, (u32 kind))
API(GLES, glShaderSource, void, (u32 shader, i32 count, const char *const *text, const i32 *lengths))
API(GLES, glCompileShader, void, (u32 shader))
API(GLES, glGetShaderiv, void, (u32 shader, u32 name, i32 *value))
API(GLES, glGetShaderInfoLog, void, (u32 shader, i32 cap, i32 *length, char *log))
API(GLES, glCreateProgram, u32, (void))
API(GLES, glAttachShader, void, (u32 program, u32 shader))
API(GLES, glBindAttribLocation, void, (u32 program, u32 index, const char *name))
API(GLES, glLinkProgram, void, (u32 program))
API(GLES, glGetProgramiv, void, (u32 program, u32 name, i32 *value))
API(GLES, glUseProgram, void, (u32 program))
API(GLES, glGetUniformLocation, i32, (u32 program, const char *name))
API(GLES, glUniform1i, void, (i32 location, i32 value))
API(GLES, glUniform2f, void, (i32 location, u32 x, u32 y))
API(GLES, glUniform4f, void, (i32 location, u32 x, u32 y, u32 z, u32 w))
API(GLES, glViewport, void, (i32 x, i32 y, i32 w, i32 h))
API(GLES, glEnable, void, (u32 capability))
API(GLES, glDisable, void, (u32 capability))
API(GLES, glBlendFunc, void, (u32 source, u32 destination))
API(GLES, glClearColor, void, (u32 r, u32 g, u32 b, u32 a))
API(GLES, glClear, void, (u32 mask))
API(GLES, glGenTextures, void, (i32 n, u32 *names))
API(GLES, glDeleteTextures, void, (i32 n, const u32 *names))
API(GLES, glBindTexture, void, (u32 target, u32 name))
API(GLES, glActiveTexture, void, (u32 unit))
API(GLES, glPixelStorei, void, (u32 name, i32 value))
API(GLES, glTexImage2D, void, (u32 target, i32 level, i32 internal, i32 w, i32 h, i32 border, u32 format, u32 kind, const void *pixels))
API(GLES, glTexParameteri, void, (u32 target, u32 name, i32 value))
API(GLES, glVertexAttribPointer, void, (u32 index, i32 size, u32 kind, u32 normalized, i32 stride, const void *data))
API(GLES, glEnableVertexAttribArray, void, (u32 index))
API(GLES, glDrawArrays, void, (u32 mode, i32 first, i32 count))
API(GLES, glGetString, const char *, (u32 name))
API(GLES, glGetError, u32, (void))
#endif
