// Diagnostic: logs every C++ exception thrown by libraries loaded after this one (type, where its
// type_info lives, and a short call stack) to stderr, which main.cpp shows in the console.
// It works by providing __cxa_throw itself; it is linked with -z global so that the Android
// linker picks this definition before libc++_shared's. Enabled when FC_TRACE_THROW is set.
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cxxabi.h>
#include <dlfcn.h>
#include <typeinfo>
#include <unwind.h>
#include <unistd.h>

namespace {
using ThrowFn = void (*)(void *, std::type_info *, void (*)(void *));

ThrowFn realThrow() {
    static ThrowFn fn = [] {
        void *h = dlopen("libc++_shared.so", RTLD_NOW | RTLD_NOLOAD);
        void *f = h ? dlsym(h, "__cxa_throw") : nullptr;
        if (!f || f == reinterpret_cast<void *>(&abi::__cxa_throw)) f = dlsym(RTLD_NEXT, "__cxa_throw");
        return reinterpret_cast<ThrowFn>(f);
    }();
    return fn;
}

struct Stack { uintptr_t pc[10]; int n = 0; };
_Unwind_Reason_Code collect(_Unwind_Context *ctx, void *arg) {
    auto *s = static_cast<Stack *>(arg);
    if (uintptr_t pc = _Unwind_GetIP(ctx)) s->pc[s->n++] = pc;
    return s->n < 10 ? _URC_NO_REASON : _URC_END_OF_STACK;
}

const char *base(const char *path) {
    const char *slash = path ? strrchr(path, '/') : nullptr;
    return slash ? slash + 1 : (path ? path : "?");
}

std::atomic<int> g_count{0};
}  // namespace

extern "C" void __cxa_throw(void *obj, std::type_info *type, void (*dtor)(void *)) {
    if (getenv("FC_TRACE_THROW") && g_count++ < 40) {
        int st = 0;
        char *name = abi::__cxa_demangle(type->name(), nullptr, nullptr, &st);
        Dl_info ti{};
        dladdr(type, &ti);
        // Written straight to the crash log (FC_TRACE_FD) as well as stderr: stderr goes through a
        // pipe that is lost if the app dies right after.
        const char *fdenv = getenv("FC_TRACE_FD");
        const int logfd = fdenv ? atoi(fdenv) : -1;
        char line[400];
        snprintf(line, sizeof line, "throw %s (type_info %p in %s)\n", name ? name : type->name(), (void *)type,
                 base(ti.dli_fname));
        fputs(line, stderr);
        if (logfd >= 0) { ssize_t r = write(logfd, line, strlen(line)); (void)r; }
        free(name);
        Stack s;
        _Unwind_Backtrace(collect, &s);
        for (int i = 1; i < s.n && i < 7; ++i) {
            Dl_info di{};
            if (!dladdr(reinterpret_cast<void *>(s.pc[i]), &di)) continue;
            char *fn = di.dli_sname ? abi::__cxa_demangle(di.dli_sname, nullptr, nullptr, &st) : nullptr;
            const char *f = fn ? fn : (di.dli_sname ? di.dli_sname : "?");
            snprintf(line, sizeof line, "   at %s: %.110s\n", base(di.dli_fname), f);
            fputs(line, stderr);
            if (logfd >= 0) { ssize_t r = write(logfd, line, strlen(line)); (void)r; }
            free(fn);
        }
        fflush(stderr);
    }
    if (ThrowFn fn = realThrow()) fn(obj, type, dtor);
    fputs("throwtrace: real __cxa_throw not found\n", stderr);
    abort();
}
