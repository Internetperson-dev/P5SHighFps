// P5SHighFps - in-process high frame rate patch for Persona 5 Strikers (Steam v1.03).
//
// This file is built both as P5SHighFps.asi and as a dinput8.dll proxy:
//
//  * P5SHighFps.asi is loaded by an ASI loader (Ultimate ASI Loader, the dinput8.dll already shipped with many P5S
//    mods). Put it in <game>/scripts/. This is the usual Linux/Proton install and needs no launch options.
//  * dinput8.dll works without an ASI loader: game.exe imports dinput8!DirectInput8Create, so Wine maps the DLL into
//    the game process at startup. Put it next to game.exe (do not replace an existing ASI loader).
//
// Either way the patch runs inside the game process, with no external program, no ptrace, no /proc/<pid>/mem and no
// focus problem: it works the same under Proton/Flatpak as it does on Windows.
//
// The patch bytes are not written here. tools/PatchGen generates patch_data.h by running the exact same C# patch code
// as the Windows build (Addresses/CodeCave/PatchBuilder) against game.exe, so both injection methods apply identical
// patches. This file only copies those bytes into memory.
//
// Runtime controls:
//   F8  -> target FPS from P5SHighFps.ini (default 120); pressed again while active, turns the patch off
//   F9  -> alternate FPS (default 240); same on/off behaviour
//   P5SHighFps.cmd  -> fallback control that always works: write "120", "240" or "off" into it
//
// Configuration (P5SHighFps.ini next to game.exe or next to the ASI, all optional):
//   [P5SHighFps]
//   fps=120
//   fps_alt=240
//   autostart=1
//   startup_delay=4000
//   int_ticks=1

#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0600
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>

#include "patch_data.h"

#define HOTKEY_FPS 0x77 // F8
#define HOTKEY_ALT 0x78 // F9

static HINSTANCE g_self;
static char g_dir[MAX_PATH];       // game.exe directory (config, command file, log)
static char g_local_dir[MAX_PATH]; // this ASI/DLL directory (fallback for config and command file)
static char g_ini[MAX_PATH];
static char g_ini_local[MAX_PATH];
static char g_control[MAX_PATH];
static char g_control_local[MAX_PATH];
static char g_log_path[MAX_PATH];
static FILE *g_log;
static CRITICAL_SECTION g_log_lock;

static volatile LONG g_enabled;
static volatile LONG g_target = 120;
static int g_preset_fps = 120;
static int g_preset_alt = 240;
static int g_int_ticks = 1;
static int g_log_enabled = 1;

static uint8_t *g_base;
static int g_orig_divisor;
static int g_orig_fps;
static int g_orig_fps_bits;

static uint32_t read_u32(const void *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static int32_t read_i32(const void *p) { int32_t v; memcpy(&v, p, 4); return v; }

static void log_write(int to_debug, int to_console, const char *fmt, va_list ap)
{
    char msg[1024];
    vsnprintf(msg, sizeof msg, fmt, ap);

    if (to_debug)
    {
        char dbg[1100];
        _snprintf(dbg, sizeof dbg, "[P5SHighFps] %s\n", msg);
        OutputDebugStringA(dbg);
    }
    if (to_console)
    {
        char con[1100];
        _snprintf(con, sizeof con, "[P5SHighFps] %s\n", msg);
        fputs(con, stdout);
        fflush(stdout);
    }
    if (g_log)
    {
        SYSTEMTIME t;
        GetLocalTime(&t);
        EnterCriticalSection(&g_log_lock);
        fprintf(g_log, "[%02u:%02u:%02u.%03u] %s\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, msg);
        fflush(g_log);
        LeaveCriticalSection(&g_log_lock);
    }
}

static void log_info(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    log_write(0, 0, fmt, ap);
    va_end(ap);
}

static void log_all(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    log_write(1, 1, fmt, ap);
    va_end(ap);
}

static int file_exists(const char *path)
{
    return path[0] && GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

static void module_dir(HMODULE module, char *out, size_t size)
{
    DWORD n = GetModuleFileNameA(module, out, (DWORD)size);
    if (n == 0 || n >= size)
    {
        out[0] = 0;
        return;
    }
    char *slash = strrchr(out, '\\');
    if (slash)
        slash[1] = 0;
    else
        out[0] = 0;
}

static void open_log(void)
{
    InitializeCriticalSection(&g_log_lock);
    if (!g_log_enabled)
        return;

    _snprintf(g_log_path, sizeof g_log_path, "%sP5SHighFps.log", g_dir);
    g_log = fopen(g_log_path, "w");
    if (!g_log && g_local_dir[0])
    {
        _snprintf(g_log_path, sizeof g_log_path, "%sP5SHighFps.log", g_local_dir);
        g_log = fopen(g_log_path, "w");
    }
    if (!g_log)
    {
        char tmp[MAX_PATH];
        DWORD n = GetTempPathA(sizeof tmp, tmp);
        if (n > 0 && n < sizeof tmp)
        {
            _snprintf(g_log_path, sizeof g_log_path, "%sP5SHighFps.log", tmp);
            g_log = fopen(g_log_path, "w");
        }
    }
}

// The ini may sit next to game.exe (preferred) or next to the .asi/.dll (e.g. in scripts/).
static int read_ini_int(const char *key, int fallback)
{
    const char *file = file_exists(g_ini) ? g_ini : (file_exists(g_ini_local) ? g_ini_local : g_ini);
    return (int)GetPrivateProfileIntA("P5SHighFps", key, fallback, file);
}

static int clamp_fps(int fps)
{
    if (fps < 30) return 30;
    if (fps > 1000) return 1000;
    return fps;
}

// ---------------------------------------------------------------------------------------------------------------
// Thread suspension. The Windows build suspends the whole game process while it writes code; in-process we suspend
// every other thread of this process instead (same guarantee, without touching another process).

#define MAX_THREADS 1024

typedef struct
{
    HANDLE handles[MAX_THREADS];
    DWORD ids[MAX_THREADS];
    DWORD count;
} thread_list;

static int already_suspended(const thread_list *list, DWORD id)
{
    for (DWORD i = 0; i < list->count; i++)
        if (list->ids[i] == id)
            return 1;
    return 0;
}

// Repeat until a pass adds no new thread: at that point every thread in the snapshot was already suspended before
// the pass, so no running thread can create another one while the bytes are written. The first pass already
// suspends everything; the extra passes only catch threads created during that first pass.
static void suspend_other_threads(thread_list *list)
{
    list->count = 0;
    DWORD pid = GetCurrentProcessId();
    DWORD self = GetCurrentThreadId();

    for (int pass = 0; pass < 8; pass++)
    {
        int added = 0;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE)
            return;

        THREADENTRY32 entry;
        entry.dwSize = sizeof entry;
        if (Thread32First(snap, &entry))
        {
            do
            {
                if (entry.th32OwnerProcessID != pid || entry.th32ThreadID == self)
                    continue;
                if (already_suspended(list, entry.th32ThreadID) || list->count >= MAX_THREADS)
                    continue;
                HANDLE h = OpenThread(THREAD_SUSPEND_RESUME, FALSE, entry.th32ThreadID);
                if (!h)
                    continue;
                if (SuspendThread(h) != (DWORD)-1)
                {
                    list->handles[list->count] = h;
                    list->ids[list->count] = entry.th32ThreadID;
                    list->count++;
                    added = 1;
                }
                else
                    CloseHandle(h);
            } while (Thread32Next(snap, &entry));
        }
        CloseHandle(snap);
        if (!added)
            break;
    }
}

static void resume_threads(thread_list *list)
{
    for (DWORD i = 0; i < list->count; i++)
    {
        ResumeThread(list->handles[i]);
        CloseHandle(list->handles[i]);
    }
    list->count = 0;
}

// ---------------------------------------------------------------------------------------------------------------
// Memory writes. In-process VirtualProtect is enough (Wine implements it for the process's own pages).

static int write_code(uint8_t *dst, const uint8_t *src, size_t len)
{
    DWORD old;
    if (!VirtualProtect(dst, len, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    memcpy(dst, src, len);
    FlushInstructionCache(GetCurrentProcess(), dst, len);
    DWORD ignored;
    VirtualProtect(dst, len, old, &ignored);
    return 1;
}

// The cave page must stay writable: the per-frame stubs update the frame counter and tick accumulator inside it.
static int write_cave(uint8_t *dst, const uint8_t *src, size_t len)
{
    uint8_t *page = (uint8_t *)((uintptr_t)dst & ~(uintptr_t)0xFFF);
    size_t size = ((uintptr_t)dst + len) - (uintptr_t)page;
    DWORD old;
    if (!VirtualProtect(page, size, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    memcpy(dst, src, len);
    FlushInstructionCache(GetCurrentProcess(), dst, len);
    return 1;
}

static void write_global(uint32_t rva, int32_t value)
{
    write_code(g_base + rva, (const uint8_t *)&value, 4);
}

// ---------------------------------------------------------------------------------------------------------------
// Patching

static const p5s_site *g_sites;
static int g_site_count;
static int g_installed;
static uint8_t g_active[256];
static int g_active_count;

// Applies or removes every patch while the other game threads are suspended.
static void apply_patch(int on, int fps)
{
    thread_list list;
    uint8_t *cave = g_base + P5S_CAVE_RVA;

    suspend_other_threads(&list);

    if (on)
    {
        if (fps != g_target)
        {
            p5s_retarget(cave, (uint32_t)fps);
            FlushInstructionCache(GetCurrentProcess(), cave, P5S_CAVE_SIZE);
            g_target = fps;
        }
        for (int i = 0; i < g_site_count; i++)
            if (g_active[i])
                write_code(g_base + g_sites[i].rva, g_sites[i].repl, g_sites[i].len);
        write_global(P5S_DIVISOR_RVA, 1);
        write_global(P5S_FPS_INT_RVA, fps);
        float cap = (float)fps;
        int32_t bits;
        memcpy(&bits, &cap, 4);
        write_global(P5S_FPS_FLOAT_RVA, bits);
    }
    else
    {
        for (int i = 0; i < g_site_count; i++)
            if (g_active[i])
                write_code(g_base + g_sites[i].rva, g_sites[i].orig, g_sites[i].len);
        write_global(P5S_DIVISOR_RVA, g_orig_divisor);
        write_global(P5S_FPS_INT_RVA, g_orig_fps);
        write_global(P5S_FPS_FLOAT_RVA, g_orig_fps_bits);
    }

    resume_threads(&list);
}

static int verify_sites(void)
{
    int ok = 1;
    g_active_count = 0;
    for (int i = 0; i < g_site_count; i++)
    {
        const p5s_site *s = &g_sites[i];
        g_active[i] = memcmp(g_base + s->rva, s->orig, s->len) == 0;
        if (g_active[i])
        {
            g_active_count++;
            continue;
        }
        log_info("site game.exe+%X does not match the expected bytes%s", s->rva, s->critical ? " (critical)" : ", skipped");
        if (s->critical)
            ok = 0;
    }
    return ok;
}

static int cave_is_empty(const uint8_t *cave)
{
    for (int i = 0; i < (int)P5S_CAVE_SIZE; i++)
        if (cave[i] != 0xCC)
            return 0;
    return 1;
}

static int install(int fps)
{
    uint8_t *cave = g_base + P5S_CAVE_RVA;

    if (!cave_is_empty(cave))
    {
        log_all("the code cave is not empty (already patched by another tool?); not patching");
        return 0;
    }
    if (!verify_sites())
    {
        log_all("the game code does not match; this is not the supported v1.03 build (TimeDateStamp %u)", P5S_EXPECTED_TIMESTAMP);
        return 0;
    }

    if (!write_cave(cave, p5s_cave, P5S_CAVE_SIZE))
    {
        log_all("VirtualProtect failed on the code cave (error %lu)", GetLastError());
        return 0;
    }
    p5s_retarget(cave, (uint32_t)fps);
    FlushInstructionCache(GetCurrentProcess(), cave, P5S_CAVE_SIZE);

    g_orig_divisor = read_i32(g_base + P5S_DIVISOR_RVA);
    g_orig_fps = read_i32(g_base + P5S_FPS_INT_RVA);
    g_orig_fps_bits = read_i32(g_base + P5S_FPS_FLOAT_RVA);
    g_target = fps;
    g_installed = 1;

    log_info("game state before patching: divisor %d, cap %d FPS", g_orig_divisor, g_orig_fps);
    if (g_orig_divisor != 1)
        log_info("WARNING: the game is set to 30 FPS; set it to 60 FPS in the options for consistent results");
    log_info("code cave ready: %d/%d sites verified, integer counters %s",
             g_active_count, g_site_count, g_int_ticks ? "on" : "off");
    return 1;
}

static void set_state(int on, int fps)
{
    if (on)
        fps = clamp_fps(fps);
    if (on && !g_installed && !install(fps))
        return; // install() logs the reason and enables nothing
    apply_patch(on, fps);
    InterlockedExchange(&g_enabled, on ? 1 : 0);
    if (on)
        log_all("patch ON (%d FPS)", fps);
    else
        log_all("patch OFF (original behaviour, 60 FPS)");
}

// F8/F9: pressing the active preset turns the patch off, the other one switches to it.
static void toggle_preset(int preset)
{
    if (InterlockedCompareExchange(&g_enabled, 0, 0) && g_target == preset)
        set_state(0, preset);
    else
        set_state(1, preset);
}

static int take_control_file(const char *path, char *line, size_t size)
{
    if (!path[0])
        return 0;
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    if (!fgets(line, size, f))
        line[0] = 0;
    fclose(f);
    DeleteFileA(path);
    return 1;
}

// Fallback that cannot be blocked by focus or keyboard layout: a command file next to game.exe or next to the ASI.
static void poll_control_file(void)
{
    char line[64] = {0};
    if (!take_control_file(g_control, line, sizeof line) &&
        !take_control_file(g_control_local, line, sizeof line))
        return;

    for (char *p = line; *p; p++)
        if (*p == '\r' || *p == '\n' || *p == ' ' || *p == '\t')
        {
            *p = 0;
            break;
        }
    if (!line[0])
        return;

    if (_stricmp(line, "off") == 0)
        set_state(0, (int)g_target);
    else
    {
        int fps = atoi(line);
        if (fps >= 30 && fps <= 1000)
            set_state(1, fps);
        else
            log_all("ignored command \"%s\" (use 30-1000 or off)", line);
    }
}

static uint32_t read_file_timestamp(void)
{
    const uint8_t *m = g_base;
    if (m[0] != 'M' || m[1] != 'Z')
        return 0;
    uint32_t pe = read_u32(m + 0x3C);
    if (pe + 0x40 > 0x1000000)
        return 0;
    if (read_u32(m + pe) != 0x00004550) // "PE\0\0"
        return 0;
    return read_u32(m + pe + 8); // IMAGE_FILE_HEADER.TimeDateStamp
}

static DWORD WINAPI worker(LPVOID unused)
{
    (void)unused;
    Sleep((DWORD)read_ini_int("startup_delay", 4000));

    g_base = (uint8_t *)GetModuleHandleA(NULL);
    g_preset_fps = clamp_fps(read_ini_int("fps", 120));
    g_preset_alt = clamp_fps(read_ini_int("fps_alt", 240));
    g_int_ticks = read_ini_int("int_ticks", 1) != 0;
    g_sites = g_int_ticks ? p5s_sites_int : p5s_sites_noint;
    g_site_count = g_int_ticks ? (int)(sizeof p5s_sites_int / sizeof p5s_sites_int[0])
                               : (int)(sizeof p5s_sites_noint / sizeof p5s_sites_noint[0]);

    uint32_t timestamp = read_file_timestamp();
    if (timestamp != P5S_EXPECTED_TIMESTAMP)
    {
        log_all("unsupported game version (TimeDateStamp %u, expected %u); not patching",
                timestamp, P5S_EXPECTED_TIMESTAMP);
        return 0;
    }
    log_all("P5SHighFps loaded: %d patches, F8 = %d FPS, F9 = %d FPS", g_site_count, g_preset_fps, g_preset_alt);

    if (read_ini_int("autostart", 1))
        set_state(1, g_preset_fps);

    int was_f8 = 0, was_f9 = 0;
    ULONGLONG last_control = 0, last_rate = GetTickCount64();
    unsigned long long last_count = 0;

    for (;;)
    {
        Sleep(30);
        ULONGLONG now = GetTickCount64();

        int f8 = (GetAsyncKeyState(HOTKEY_FPS) & 0x8000) != 0;
        int f9 = (GetAsyncKeyState(HOTKEY_ALT) & 0x8000) != 0;
        if (f8 && !was_f8)
            toggle_preset(g_preset_fps);
        if (f9 && !was_f9)
            toggle_preset(g_preset_alt);
        was_f8 = f8;
        was_f9 = f9;

        if (now - last_control >= 500)
        {
            last_control = now;
            poll_control_file();
        }

        // Sanity check: the per-frame anchor increments this counter; log the measured rate every 5 s.
        if (now - last_rate >= 5000 && InterlockedCompareExchange(&g_enabled, 0, 0))
        {
            uint64_t count = 0;
            memcpy(&count, g_base + P5S_CAVE_RVA + 0x08, 8);
            double rate = (double)(count - last_count) * 1000.0 / (double)(now - last_rate);
            last_count = count;
            last_rate = now;
            log_info("frames: %.1f/s (target %d)", rate, (int)g_target);
        }
    }
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_self = self;
        DisableThreadLibraryCalls(self);

        // Config, command file and log live next to game.exe; when the ASI is loaded from scripts/, that same folder
        // is used as a fallback so the file can also be dropped next to the mod.
        module_dir(NULL, g_dir, sizeof g_dir);
        module_dir(self, g_local_dir, sizeof g_local_dir);
        if (!g_dir[0])
            strcpy(g_dir, g_local_dir);

        _snprintf(g_ini, sizeof g_ini, "%sP5SHighFps.ini", g_dir);
        _snprintf(g_control, sizeof g_control, "%sP5SHighFps.cmd", g_dir);
        if (_stricmp(g_dir, g_local_dir) != 0)
        {
            _snprintf(g_ini_local, sizeof g_ini_local, "%sP5SHighFps.ini", g_local_dir);
            _snprintf(g_control_local, sizeof g_control_local, "%sP5SHighFps.cmd", g_local_dir);
        }

        g_log_enabled = read_ini_int("log", 1) != 0;
        open_log();

        HANDLE thread = CreateThread(NULL, 0, worker, NULL, 0, NULL);
        if (thread)
            CloseHandle(thread);
        else
            log_all("CreateThread failed (error %lu)", GetLastError());
    }
    return TRUE;
}

// The game imports exactly this function from dinput8.dll. Load the real system DLL from its absolute path so the
// application-directory proxy does not resolve to itself.
typedef HRESULT(WINAPI *DirectInput8CreateFn)(HINSTANCE, DWORD, const void *, void **, void *);

__declspec(dllexport) HRESULT WINAPI DirectInput8Create(
    HINSTANCE hinst, DWORD version, const void *riidltf, void **out, void *outer)
{
    static DirectInput8CreateFn real;
    static int tried;
    if (!real && !tried)
    {
        tried = 1;
        HMODULE module = LoadLibraryA("C:\\windows\\system32\\dinput8.dll");
        if (module)
            real = (DirectInput8CreateFn)(void *)GetProcAddress(module, "DirectInput8Create");
        if (!real)
            log_all("could not load the system dinput8.dll (error %lu)", GetLastError());
    }
    if (!real)
        return E_FAIL;
    return real(hinst, version, riidltf, out, outer);
}
