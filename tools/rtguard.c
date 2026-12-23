// What the audio thread must not do: ask for memory, give it back, wait for a lock, sleep, touch files. Loaded in front of
// a program (LD_PRELOAD); the program says rt_guard (1) before a block and rt_guard (0) after it. Every place that does one
// of these things is written down once, with where it was called from.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <execinfo.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static __thread int on __attribute__ ((tls_model ("initial-exec"))) = 0, inside __attribute__ ((tls_model ("initial-exec"))) = 0;
static uint64_t seen[4096]; static int counts[4096]; static int out = -1; static pthread_mutex_t* none = 0;
static int (*real_lock) (pthread_mutex_t*);
void rt_guard (int x) { on = x; }
static void note (const char* what)
{
    if (! on || inside) return; inside = 1; (void) none;
    void* s[32]; const int n = backtrace (s, 32); uint64_t h = 1469598103934665603ull; for (int i = 2; i < n && i < 9; ++i) { h ^= (uint64_t) (uintptr_t) s[i]; h *= 1099511628211ull; } h ^= (uint64_t) what[0] * 31 + (uint64_t) what[1];
    const int at = (int) (h & 4095); if (__atomic_load_n (&seen[at], __ATOMIC_RELAXED) != h)
    {
        __atomic_store_n (&seen[at], h, __ATOMIC_RELAXED); char line[4096]; int k = snprintf (line, sizeof line, "%s", what);
        for (int i = 2; i < n && k < 3900; ++i) { Dl_info d; if (dladdr (s[i], &d) && d.dli_fname) { const char* f = strrchr (d.dli_fname, '/'); k += snprintf (line + k, sizeof line - (size_t) k, " %s+0x%lx", f ? f + 1 : d.dli_fname, (unsigned long) ((char*) s[i] - (char*) d.dli_fbase)); } }
        line[k++] = '\n'; if (out < 0) out = open (getenv ("RT_OUT") ? getenv ("RT_OUT") : "/tmp/rtguard.txt", O_CREAT | O_TRUNC | O_WRONLY, 0644); if (out >= 0) { ssize_t w = write (out, line, (size_t) k); (void) w; }
    }
    __atomic_fetch_add (&counts[at], 1, __ATOMIC_RELAXED); inside = 0;
}
#define NEXT(name) dlsym (RTLD_NEXT, name)
static char early[65536]; static size_t used = 0;
static void* (*real_malloc) (size_t); static void* (*real_calloc) (size_t, size_t); static void* (*real_realloc) (void*, size_t); static void (*real_free) (void*); static int (*real_memalign) (void**, size_t, size_t); static void* (*real_aligned) (size_t, size_t);
static int starting = 0;
static void setup (void) { if (real_malloc || starting) return; starting = 1; void* (*m) (size_t) = NEXT ("malloc"); real_calloc = NEXT ("calloc"); real_realloc = NEXT ("realloc"); real_free = NEXT ("free"); real_memalign = NEXT ("posix_memalign"); real_aligned = NEXT ("aligned_alloc"); real_malloc = m; starting = 0; }
static void* fromEarly (size_t n) { n = (n + 15) & ~(size_t) 15; if (used + n > sizeof early) return 0; void* p = early + used; used += n; return p; }
__attribute__ ((constructor)) static void begin (void) { setup(); void* s[4]; backtrace (s, 4); real_lock = NEXT ("pthread_mutex_lock"); }
void* malloc (size_t n) { setup(); if (! real_malloc) return fromEarly (n); note ("malloc"); return real_malloc (n); }
void* calloc (size_t a, size_t b) { setup(); if (! real_calloc) return fromEarly (a * b); note ("calloc"); return real_calloc (a, b); }
void* realloc (void* p, size_t n) { setup(); if ((char*) p >= early && (char*) p < early + sizeof early) { void* q = real_malloc (n); if (q) memcpy (q, p, n); return q; } note ("realloc"); return real_realloc (p, n); }
void free (void* p) { setup(); if (p == 0 || ((char*) p >= early && (char*) p < early + sizeof early)) return; note ("free"); real_free (p); }
int posix_memalign (void** p, size_t a, size_t n) { setup(); note ("memalign"); return real_memalign (p, a, n); }
void* aligned_alloc (size_t a, size_t n) { setup(); note ("memalign"); return real_aligned (a, n); }
int pthread_mutex_lock (pthread_mutex_t* m) { if (! real_lock) real_lock = NEXT ("pthread_mutex_lock"); note ("lock"); return real_lock (m); }
int pthread_cond_wait (pthread_cond_t* c, pthread_mutex_t* m) { static int (*r) (pthread_cond_t*, pthread_mutex_t*); if (! r) r = dlvsym (RTLD_NEXT, "pthread_cond_wait", "GLIBC_2.3.2"); note ("wait"); return r (c, m); }
int pthread_cond_signal (pthread_cond_t* c) { static int (*r) (pthread_cond_t*); if (! r) r = dlvsym (RTLD_NEXT, "pthread_cond_signal", "GLIBC_2.3.2"); note ("signal"); return r (c); }
int nanosleep (const struct timespec* a, struct timespec* b) { static int (*r) (const struct timespec*, struct timespec*); if (! r) r = NEXT ("nanosleep"); note ("sleep"); return r (a, b); }
int clock_nanosleep (clockid_t c, int f, const struct timespec* a, struct timespec* b) { static int (*r) (clockid_t, int, const struct timespec*, struct timespec*); if (! r) r = NEXT ("clock_nanosleep"); note ("sleep"); return r (c, f, a, b); }
FILE* fopen (const char* p, const char* m) { static FILE* (*r) (const char*, const char*); if (! r) r = NEXT ("fopen"); note ("fopen"); return r (p, m); }
