// Crash reporting. On a fatal exception, writes crash_log.txt to the working
// directory (the exe's folder when launched from Explorer; the settings folder
// if that can't be written, as in the Linux AppImage) and stderr:
// - the exception and its offset in the exe (as Event Viewer reports it)
// - the recompiled game function that faulted, by N64 address
// - for memory faults, the N64 address being accessed
// - a best-effort list of game functions found on the host stack (callers)
// Release builds have no console, so a message box points testers at the log.
#include <algorithm>
#include <atomic>
#include <cinttypes>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <dlfcn.h>
#include <pthread.h>
#include <ucontext.h>
#include <unistd.h>
#endif

#include "recomp.h"
#include "librecomp/sections.h"

// Set by the runtime's ultramodern::quit() (librecomp/src/recomp.cpp) as soon as quitting starts.
extern std::atomic_bool exited;

namespace {
    // Set up front: nothing is allocated once a crash is being reported.
#if defined(_WIN32)
    wchar_t fallback_log_path[1024] = {};
#else
    char fallback_log_path[1024] = {};
#endif
    // What an uncaught C++ exception said, for the report.
    char note[512] = {};

    struct GameFunc {
        uintptr_t host;
        uint32_t vram;
        uint32_t rom_size;
    };
    std::vector<GameFunc> game_funcs;
    uint8_t* rdram_base = nullptr;

    // Debug builds link incrementally: function pointers point at `jmp rel32`
    // thunks rather than the bodies. Follow one if present.
    uintptr_t resolve_thunk(uintptr_t addr) {
#if defined(_WIN32)
        const uint8_t* p = reinterpret_cast<const uint8_t*>(addr);
        if (p[0] == 0xE9) {
            int32_t rel;
            memcpy(&rel, p + 1, sizeof(rel));
            return addr + 5 + rel;
        }
#endif
        return addr;
    }

    // The game function whose host code contains `addr`, if any: the nearest
    // function start at or below it, within a generous body size.
    const GameFunc* find_game_func(uintptr_t addr) {
        auto it = std::upper_bound(game_funcs.begin(), game_funcs.end(), addr,
            [](uintptr_t a, const GameFunc& f) { return a < f.host; });
        if (it == game_funcs.begin()) return nullptr;
        --it;
        // Host code is much larger than MIPS code; allow 64x plus slack. The
        // runtime's own replacements for libultra functions have no MIPS size
        // and are short: a wide window there names unrelated code after them.
        const uintptr_t slack = it->rom_size == 0 ? 0x800 : 0x10000;
        if (addr - it->host > (uintptr_t)it->rom_size * 64 + slack) return nullptr;
        return &*it;
    }

    bool in_rdram(uintptr_t addr) {
        return rdram_base != nullptr && addr >= (uintptr_t)rdram_base && addr - (uintptr_t)rdram_base < 0x100000000ull;
    }

    uint32_t n64_address(uintptr_t addr) {
        return (uint32_t)(addr - (uintptr_t)rdram_base) + 0x80000000u;
    }

    // On quit, librecomp frees rdram while the game's threads (never joined)
    // can still be running; their next access faults. While the game runs,
    // the whole 512 MB KSEG0 window is mapped, so a fault inside it can only
    // be that -- exit quietly instead of reporting a crash. So does anything
    // else once quitting has started: the saves are already written.
    bool is_shutdown_fault(bool has_access, uintptr_t access) {
        return exited.load() || (has_access && in_rdram(access) && (access - (uintptr_t)rdram_base) < 0x20000000ull);
    }

    void list_stack(FILE* out, const uintptr_t* stack, size_t stack_words) {
        fprintf(out, "Game functions on the stack (most recent first, best effort):\n");
        int listed = 0;
        uint32_t last = 0;
        for (size_t i = 0; i < stack_words && listed < 24; i++) {
            const GameFunc* f = find_game_func(stack[i]);
            if (f != nullptr && f->vram != last) {
                fprintf(out, "  func_%08X\n", f->vram);
                last = f->vram;
                listed++;
            }
        }
        fflush(out);
    }

    void report(FILE* out, const char* what, uintptr_t pc, uintptr_t module_base, bool has_access, uintptr_t access, bool write, const uintptr_t* stack, size_t stack_words) {
        fprintf(out, "Battlezone: Rise of the Black Dogs Recompiled crashed.\n");
        fprintf(out, "Exception: %s\n", what);
        if (note[0] != '\0') {
            fprintf(out, "Message: %s\n", note);
        }
        fprintf(out, "Fault offset: 0x%" PRIxPTR "\n", pc - module_base);
        if (const GameFunc* f = find_game_func(pc)) {
            fprintf(out, "In game function: func_%08X (+0x%" PRIxPTR " host bytes)\n", f->vram, pc - f->host);
        }
        else {
            fprintf(out, "Not in a recompiled game function.\n");
        }
        if (has_access) {
            if (in_rdram(access)) {
                fprintf(out, "%s N64 address 0x%08X\n", write ? "Writing" : "Reading", n64_address(access));
            }
            else {
                fprintf(out, "%s host address 0x%" PRIxPTR " (outside N64 memory)\n", write ? "Writing" : "Reading", access);
            }
        }
        list_stack(out, stack, stack_words);
    }

    // The top (highest address) of the current thread's stack, or 0 if unknown.
    uintptr_t stack_top() {
#if defined(_WIN32)
        ULONG_PTR low = 0, high = 0;
        GetCurrentThreadStackLimits(&low, &high);
        return (uintptr_t)high;
#elif defined(__linux__)
        pthread_attr_t attr;
        void* addr = nullptr;
        size_t size = 0;
        if (pthread_getattr_np(pthread_self(), &attr) != 0) return 0;
        pthread_attr_getstack(&attr, &addr, &size);
        pthread_attr_destroy(&attr);
        return (uintptr_t)addr + size;
#else
        return 0;
#endif
    }

    FILE* open_log() {
        FILE* f = fopen("crash_log.txt", "w");
        if (f == nullptr && fallback_log_path[0] != '\0') {
#if defined(_WIN32)
            f = _wfopen(fallback_log_path, L"w");
#else
            f = fopen(fallback_log_path, "w");
#endif
        }
        return f;
    }

    // The words of the current thread's stack from `sp` up (at most 64 KB).
    size_t stack_words_from(uintptr_t sp) {
        uintptr_t top = stack_top();
        return top > sp ? std::min<uintptr_t>(top - sp, 0x10000) / sizeof(uintptr_t) : 0;
    }

    void write_reports(const char* what, uintptr_t pc, uintptr_t module_base, bool has_access, uintptr_t access, bool write, uintptr_t sp) {
        // Scan up to 64 KB of the faulting thread's stack (the handler runs on
        // that thread) for return addresses, never past its top.
        const uintptr_t* stack = reinterpret_cast<const uintptr_t*>(sp);
        uintptr_t top = stack_top();
        size_t words = 0;
        if (top > sp) {
            words = std::min<uintptr_t>(top - sp, 0x10000) / sizeof(uintptr_t);
        }
        report(stderr, what, pc, module_base, has_access, access, write, stack, words);
        FILE* f = open_log();
        if (f != nullptr) {
            report(f, what, pc, module_base, has_access, access, write, stack, words);
            fclose(f);
        }
    }

#if defined(_WIN32)
    // abort() (an uncaught C++ exception, a failed check in a library) skips
    // the exception filter: raised as this code instead, so it's reported too.
    constexpr DWORD abort_exception = 0xE0545201;

    void on_abort_signal(int) {
        RaiseException(abort_exception, EXCEPTION_NONCONTINUABLE, 0, nullptr);
    }

    const char* exception_name(DWORD code) {
        switch (code) {
        case EXCEPTION_ACCESS_VIOLATION: return "access violation";
        case EXCEPTION_ILLEGAL_INSTRUCTION: return "illegal instruction";
        case EXCEPTION_INT_DIVIDE_BY_ZERO: return "integer divide by zero";
        case EXCEPTION_STACK_OVERFLOW: return "stack overflow";
        case EXCEPTION_IN_PAGE_ERROR: return "in-page error";
        case abort_exception: return "abort() called";
        default: return "unhandled exception";
        }
    }

    LONG WINAPI unhandled_filter(EXCEPTION_POINTERS* info) {
        static volatile LONG entered = 0;
        if (InterlockedExchange(&entered, 1) != 0) {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        const EXCEPTION_RECORD* rec = info->ExceptionRecord;
        uintptr_t pc = (uintptr_t)rec->ExceptionAddress;
        HMODULE module = nullptr;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)pc, &module);
        bool has_access = (rec->ExceptionCode == EXCEPTION_ACCESS_VIOLATION || rec->ExceptionCode == EXCEPTION_IN_PAGE_ERROR) && rec->NumberParameters >= 2;
        if (is_shutdown_fault(has_access, has_access ? (uintptr_t)rec->ExceptionInformation[1] : 0)) {
            TerminateProcess(GetCurrentProcess(), 0);
        }
        write_reports(exception_name(rec->ExceptionCode), pc, (uintptr_t)module, has_access,
            has_access ? (uintptr_t)rec->ExceptionInformation[1] : 0,
            has_access && rec->ExceptionInformation[0] == 1, (uintptr_t)info->ContextRecord->Rsp);
        MessageBoxA(nullptr,
            "The game crashed. Details were saved to crash_log.txt in the game's folder -- "
            "please include that file when reporting the problem.",
            "Battlezone: Rise of the Black Dogs Recompiled", MB_OK | MB_ICONERROR);
        return EXCEPTION_CONTINUE_SEARCH;
    }
#elif defined(__linux__)
    void signal_handler(int sig, siginfo_t* info, void* uctx_void) {
        ucontext_t* uctx = static_cast<ucontext_t*>(uctx_void);
#if defined(__x86_64__)
        uintptr_t pc = (uintptr_t)uctx->uc_mcontext.gregs[REG_RIP];
        uintptr_t sp = (uintptr_t)uctx->uc_mcontext.gregs[REG_RSP];
#elif defined(__aarch64__)
        // Android phones, and arm64 Linux.
        uintptr_t pc = (uintptr_t)uctx->uc_mcontext.pc;
        uintptr_t sp = (uintptr_t)uctx->uc_mcontext.sp;
#else
        uintptr_t pc = 0, sp = (uintptr_t)&uctx;
#endif
        const char* what = sig == SIGSEGV ? "segmentation fault" : sig == SIGBUS ? "bus error" : sig == SIGILL ? "illegal instruction" : sig == SIGABRT ? "abort() called" : "floating point exception";
        if (is_shutdown_fault(sig == SIGSEGV || sig == SIGBUS, (uintptr_t)info->si_addr)) {
            _exit(0);
        }
        Dl_info dl{};
        uintptr_t module_base = dladdr((void*)pc, &dl) != 0 ? (uintptr_t)dl.dli_fbase : 0;
        write_reports(what, pc, module_base, sig == SIGSEGV || sig == SIGBUS, (uintptr_t)info->si_addr, false, sp);
        signal(sig, SIG_DFL);
        raise(sig);
    }
#endif
}

// Records where N64 memory starts, to translate faulting addresses (called
// from the game entry's on_init_callback in src/main/main.cpp).
extern "C" void bz_crash_note_rdram(uint8_t* rdram) {
    rdram_base = rdram;
}

// The game jumped through a pointer to an address the runtime has no
// recompiled function for (librecomp's get_function, lib-patches/
// N64ModernRuntime/0002). Reported like a crash, then the process ends at
// once: a normal exit would run static destructors while the other threads
// still use them, and a crash there would hide this report.
extern "C" [[noreturn]] void recomp_report_missing_function(int32_t addr) {
    uintptr_t marker = 0;
    const uintptr_t sp = (uintptr_t)&marker;
    const uintptr_t* stack = reinterpret_cast<const uintptr_t*>(sp);
    const size_t words = stack_words_from(sp);
    for (FILE* out : { stderr, open_log() }) {
        if (out == nullptr) {
            continue;
        }
        fprintf(out, "Battlezone: Rise of the Black Dogs Recompiled crashed.\n");
        fprintf(out, "The game called a function the port doesn't have: 0x%08X\n", (uint32_t)addr);
        list_stack(out, stack, words);
        if (out != stderr) {
            fclose(out);
        }
    }
#if defined(_WIN32)
    MessageBoxA(nullptr,
        "The game crashed. Details were saved to crash_log.txt in the game's folder -- "
        "please include that file when reporting the problem.",
        "Battlezone: Rise of the Black Dogs Recompiled", MB_OK | MB_ICONERROR);
    TerminateProcess(GetCurrentProcess(), 1);
#endif
    _Exit(1);
}

// Where crash_log.txt goes when the working directory can't be written
// (called from src/main/main.cpp once the settings folder is known).
void bz_crash_set_fallback_folder(const std::filesystem::path& folder) {
    const auto path = (folder / "crash_log.txt").native();
    if (path.size() < std::size(fallback_log_path)) {
        std::copy(path.begin(), path.end(), fallback_log_path);
    }
}

// What the uncaught exception about to end the game said (main.cpp).
void bz_crash_set_note(const char* text) {
    snprintf(note, sizeof(note), "%s", text);
}

// Room for the crash filter to run on the calling thread after a stack
// overflow (Windows; without it the game closes with no report). Called on
// each game thread as it starts, and the main one.
void bz_crash_handler_thread_start() {
#if defined(_WIN32)
    ULONG guarantee = 64 * 1024;
    SetThreadStackGuarantee(&guarantee);
#endif
}

void bz_install_crash_handler(const SectionTableEntry* sections, size_t num_sections) {
    for (size_t s = 0; s < num_sections; s++) {
        for (size_t i = 0; i < sections[s].num_funcs; i++) {
            const FuncEntry& f = sections[s].funcs[i];
            game_funcs.push_back({ resolve_thunk((uintptr_t)f.func), sections[s].ram_addr + f.offset, f.rom_size });
        }
    }
    std::sort(game_funcs.begin(), game_funcs.end(), [](const GameFunc& a, const GameFunc& b) { return a.host < b.host; });

#if defined(_WIN32)
    SetUnhandledExceptionFilter(unhandled_filter);
    std::signal(SIGABRT, on_abort_signal);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT); // no Windows Error Reporting first
    bz_crash_handler_thread_start();
#elif defined(__linux__)
    struct sigaction sa {};
    sa.sa_sigaction = signal_handler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    for (int sig : { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT }) {
        sigaction(sig, &sa, nullptr);
    }
#endif
}
