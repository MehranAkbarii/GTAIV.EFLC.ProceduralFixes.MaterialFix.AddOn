// PoolFix for GTAIV.exe (the build with timestamp 1674831669): raises the Building / AnimatedBuilding
// pool sizes and logs their peak usage. A full pool makes the game dereference NULL at +0x5D77E0.
#include <windows.h>
#include <stdio.h>
#include <stdint.h>

static uint8_t* g_base;
static char g_logPath[MAX_PATH];
static void Log(const char* fmt, ...)
{
    FILE* f = fopen(g_logPath, "a"); if (!f) return;
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f); fclose(f);
}
static void Patch(const char* name, uint32_t rva, uint32_t oldSize, uint32_t newSize)
{
    uint8_t* p = g_base + rva;      // push imm32
    if (IsBadReadPtr(p, 5) || p[0] != 0x68 || *(uint32_t*)(p + 1) != oldSize) { Log("%s: unexpected bytes, NOT patched", name); return; }
    DWORD old;
    if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) { Log("%s: VirtualProtect failed", name); return; }
    *(uint32_t*)(p + 1) = newSize;
    VirtualProtect(p, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    Log("%s: %u -> %u", name, oldSize, newSize);
}
static DWORD WINAPI Watch(LPVOID)
{
    struct { const char* n; uint32_t rva; uint32_t peak; } pools[2] = { { "Building", 0xEBD0E8, 0 }, { "AnimatedBuilding", 0x12F7D60, 0 } };
    for (;;) {
        Sleep(2000);
        for (auto& s : pools) {
            uint32_t* pool = *(uint32_t**)(g_base + s.rva);
            if (!pool || IsBadReadPtr(pool, 0x18)) continue;
            uint32_t size = pool[2], used = pool[5];
            if (used > s.peak + size / 100 || (used > s.peak && used >= size - 5)) { s.peak = used; Log("%s peak: %u / %u", s.n, used, size); }
        }
    }
}
BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID)
{
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);
    g_base = (uint8_t*)GetModuleHandleA(NULL);
    GetModuleFileNameA(self, g_logPath, MAX_PATH);
    char* dot = strrchr(g_logPath, '.'); if (dot) strcpy(dot, ".log");
    DeleteFileA(g_logPath);
    if (IsBadReadPtr(g_base, 0x1000)) return TRUE;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != 1674831669u) { Log("different GTAIV.exe, nothing patched"); return TRUE; }
    Patch("Building", 0x60D385, 32000, 48000);
    Patch("AnimatedBuilding", 0x879888, 500, 1500);
    HANDLE h = CreateThread(NULL, 0, Watch, NULL, 0, NULL); if (h) CloseHandle(h);
    return TRUE;
}
