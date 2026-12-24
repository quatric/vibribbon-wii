/* The little of SDL2 the PSX runtime sources call, on pthreads (desktop test
 * host and Switch). */
#ifndef VIB_SDL_SHIM_H
#define VIB_SDL_SHIM_H

#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#define SDL_MUTEX_TIMEDOUT 1
#define SDL_THREAD_PRIORITY_LOW 0

typedef struct { pthread_mutex_t m; } SDL_mutex;
typedef struct { pthread_cond_t c; } SDL_cond;
typedef struct { pthread_t t; int (*fn)(void *); void *data; int status; } SDL_Thread;
typedef struct { volatile int value; } SDL_atomic_t;
typedef int (*SDL_ThreadFunction)(void *);

static inline SDL_mutex *SDL_CreateMutex(void)
{
    SDL_mutex *m = (SDL_mutex *)calloc(1, sizeof(*m));
    if (!m) return NULL;
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&m->m, &a);
    pthread_mutexattr_destroy(&a);
    return m;
}
static inline int SDL_LockMutex(SDL_mutex *m) { return pthread_mutex_lock(&m->m); }
static inline int SDL_UnlockMutex(SDL_mutex *m) { return pthread_mutex_unlock(&m->m); }

static inline SDL_cond *SDL_CreateCond(void)
{
    SDL_cond *c = (SDL_cond *)calloc(1, sizeof(*c));
    if (c) pthread_cond_init(&c->c, NULL);
    return c;
}
static inline int SDL_CondSignal(SDL_cond *c) { return pthread_cond_signal(&c->c); }
static inline int SDL_CondWait(SDL_cond *c, SDL_mutex *m) { return pthread_cond_wait(&c->c, &m->m); }
static inline int SDL_CondWaitTimeout(SDL_cond *c, SDL_mutex *m, uint32_t ms)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += ms / 1000;
    ts.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) { ts.tv_sec++; ts.tv_nsec -= 1000000000L; }
    return pthread_cond_timedwait(&c->c, &m->m, &ts) == 0 ? 0 : SDL_MUTEX_TIMEDOUT;
}

static inline void *vib_thread_tramp(void *p)
{
    SDL_Thread *t = (SDL_Thread *)p;
    t->status = t->fn(t->data);
    return NULL;
}
static inline SDL_Thread *SDL_CreateThread(SDL_ThreadFunction fn, const char *name, void *data)
{
    (void)name;
    SDL_Thread *t = (SDL_Thread *)calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->fn = fn; t->data = data;
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setstacksize(&a, 128 * 1024);
    int err = pthread_create(&t->t, &a, vib_thread_tramp, t);
    pthread_attr_destroy(&a);
    if (err) { free(t); return NULL; }
    return t;
}
static inline void SDL_WaitThread(SDL_Thread *t, int *status)
{
    if (!t) return;
    pthread_join(t->t, NULL);
    if (status) *status = t->status;
    free(t);
}
static inline int SDL_SetThreadPriority(int p) { (void)p; return 0; }

static inline void SDL_AtomicSet(SDL_atomic_t *a, int v) { __atomic_store_n(&a->value, v, __ATOMIC_SEQ_CST); }
static inline int SDL_AtomicGet(SDL_atomic_t *a) { return __atomic_load_n(&a->value, __ATOMIC_SEQ_CST); }
static inline int SDL_AtomicAdd(SDL_atomic_t *a, int v) { return __atomic_fetch_add(&a->value, v, __ATOMIC_SEQ_CST); }

static inline uint64_t SDL_GetPerformanceCounter(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
static inline uint64_t SDL_GetPerformanceFrequency(void) { return 1000000000ull; }
static inline uint64_t SDL_GetTicks64(void) { return SDL_GetPerformanceCounter() / 1000000ull; }
static inline uint32_t SDL_GetTicks(void) { return (uint32_t)SDL_GetTicks64(); }
static inline void SDL_Delay(uint32_t ms) { usleep(ms * 1000u); }

#endif
