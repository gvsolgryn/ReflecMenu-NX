// Windows XP compatibility for the statically linked runtime.
//
// The MSYS2 i686 toolchain links libstdc++ against winpthreads, which is built
// for Windows 7 and imports GetTickCount64 (Vista+) plus GetProcessGroupAffinity
// and GetThreadGroupAffinity (Win7+). Defining the import-table pointers here
// makes the linker use these instead of creating kernel32 imports, so the
// executable still loads on XP. On newer Windows the real functions are used.
//
// Verify with: objdump -p ReflecMenu.exe (none of the three names may appear).

#if defined(__MINGW32__) && !defined(_WIN64)

#include <windows.h>

namespace {

// No function-local statics here: their thread-safe initialization goes through
// libstdc++'s guard, which itself runs on winpthreads.
template <typename T>
T Resolve(const char* name)
{
    HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    return kernel32 ? reinterpret_cast<T>(reinterpret_cast<void*>(GetProcAddress(kernel32, name))) : nullptr;
}

ULONGLONG(WINAPI* g_native_tick64)() = nullptr;
BOOL(WINAPI* g_native_process_group)(HANDLE, PUSHORT, PUSHORT) = nullptr;
BOOL(WINAPI* g_native_thread_group)(HANDLE, void*) = nullptr;
volatile LONG g_resolved = 0;
volatile LONG g_tick_lock = 0;
DWORD g_tick_last = 0;
ULONGLONG g_tick_high = 0;

void ResolveNative()
{
    if (g_resolved) {
        return;
    }
    // Racing threads resolve the same addresses, so a duplicate store is harmless.
    g_native_tick64 = Resolve<decltype(g_native_tick64)>("GetTickCount64");
    g_native_process_group = Resolve<decltype(g_native_process_group)>("GetProcessGroupAffinity");
    g_native_thread_group = Resolve<decltype(g_native_thread_group)>("GetThreadGroupAffinity");
    InterlockedExchange(&g_resolved, 1);
}

ULONGLONG WINAPI CompatGetTickCount64()
{
    ResolveNative();
    if (g_native_tick64) {
        return g_native_tick64();
    }

    // Extend the 32-bit tick count across its 49.7-day wrap.
    while (InterlockedExchange(&g_tick_lock, 1) != 0) {
        Sleep(0);
    }
    const DWORD now = GetTickCount();
    if (now < g_tick_last) {
        g_tick_high += 0x100000000ULL;
    }
    g_tick_last = now;
    const ULONGLONG result = g_tick_high | now;
    InterlockedExchange(&g_tick_lock, 0);
    return result;
}

struct CompatGroupAffinity {   // layout of GROUP_AFFINITY
    KAFFINITY Mask;
    WORD      Group;
    WORD      Reserved[3];
};

BOOL WINAPI CompatGetProcessGroupAffinity(HANDLE process, PUSHORT group_count, PUSHORT group_array)
{
    ResolveNative();
    if (g_native_process_group) {
        return g_native_process_group(process, group_count, group_array);
    }
    // Before Windows 7 every process lives in processor group 0.
    if (!group_count || *group_count < 1) {
        if (group_count) {
            *group_count = 1;
        }
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    group_array[0] = 0;
    *group_count = 1;
    return TRUE;
}

BOOL WINAPI CompatGetThreadGroupAffinity(HANDLE thread, CompatGroupAffinity* affinity)
{
    ResolveNative();
    if (g_native_thread_group) {
        return g_native_thread_group(thread, affinity);
    }
    DWORD_PTR process_mask = 0;
    DWORD_PTR system_mask = 0;
    if (!affinity || !GetProcessAffinityMask(GetCurrentProcess(), &process_mask, &system_mask)) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    affinity->Mask = process_mask;
    affinity->Group = 0;
    affinity->Reserved[0] = affinity->Reserved[1] = affinity->Reserved[2] = 0;
    return TRUE;
}

}  // namespace

// Import address table slots referenced by winpthreads (i686 stdcall names).
extern "C" {
void* compat_imp_GetTickCount64 __asm__("__imp__GetTickCount64@0") =
    reinterpret_cast<void*>(&CompatGetTickCount64);
void* compat_imp_GetProcessGroupAffinity __asm__("__imp__GetProcessGroupAffinity@12") =
    reinterpret_cast<void*>(&CompatGetProcessGroupAffinity);
void* compat_imp_GetThreadGroupAffinity __asm__("__imp__GetThreadGroupAffinity@8") =
    reinterpret_cast<void*>(&CompatGetThreadGroupAffinity);
}

#endif
