/*
 * Trigger-rumble booster for Wine/Proton: a stand-in for libSDL2-2.0.so.0.
 *
 * Wine's controller process (winedevice.exe) does dlopen("libSDL2-2.0.so.0") and looks functions
 * up in that handle. LD_LIBRARY_PATH makes it find this file first. It defines one function,
 * SDL_JoystickRumbleTriggers, which scales the two trigger values and calls the real SDL2. All
 * other functions, including the grips' SDL_JoystickRumble, come straight from the real library,
 * which is this file's only extra dependency (/usr/lib/libSDL2-2.0.so.0, by absolute path).
 *
 * Nothing is preloaded and nothing is hooked, so the game process itself never loads this.
 *
 *   G7_TRIGGER_GAIN     1..20, default 1 (off: values pass through unchanged)
 *   G7_TRIGGER_LOG      file to write (replaced at each game start); unset = no log
 *   G7_TRIGGER_LOG_KB   log size limit, 1..65536, default 4096
 *
 * An invalid value falls back to its default. Plain multiplication: everything above
 * 100 / gain percent is sent as 100% and feels the same.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <locale.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifndef REAL_SDL2
#define REAL_SDL2 "/usr/lib/libSDL2-2.0.so.0"
#endif

typedef int (*rumble_fn)(void *joystick, uint16_t left, uint16_t right, uint32_t ms);

static rumble_fn real_rumble;
static double gain = 1.0;

static pthread_mutex_t log_lock = PTHREAD_MUTEX_INITIALIZER;
static int log_fd = -1;
static size_t log_left;
static double log_start;

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static double setting(const char *name, double low, double high, double fallback)
{
    const char *text = getenv(name);
    char *end;
    if (!text || !*text) return fallback;
    /* The game may run in a locale with decimal commas. */
    locale_t c = newlocale(LC_ALL_MASK, "C", (locale_t)0);
    double v = c ? strtod_l(text, &end, c) : strtod(text, &end);
    if (c) freelocale(c);
    return !*end && v >= low && v <= high ? v : fallback; /* NaN fails both comparisons */
}

/* Caller holds log_lock. Lines go out whole; the last one says the limit was reached. */
static void log_line(const char *line, size_t n)
{
    static const char full[] = "# size limit reached, logging stopped\n";
    if (log_fd < 0) return;
    if (n + sizeof full > log_left) {
        if (write(log_fd, full, sizeof full - 1) < 0) { /* nothing useful to do */ }
        close(log_fd);
        log_fd = -1;
        return;
    }
    ssize_t done = write(log_fd, line, n);
    if (done > 0) log_left -= (size_t)done;
}

static __attribute__((constructor)) void setup(void)
{
    char line[160];
    const char *path = getenv("G7_TRIGGER_LOG");

    gain = setting("G7_TRIGGER_GAIN", 1, 20, 1.0);
    void *sdl = dlopen(REAL_SDL2, RTLD_NOW | RTLD_LOCAL);
    if (sdl) real_rumble = (rumble_fn)dlsym(sdl, "SDL_JoystickRumbleTriggers");
    if (!path || !*path) return;
    log_left = (size_t)setting("G7_TRIGGER_LOG_KB", 1, 65536, 4096) * 1024;
    log_start = now();
    log_fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    int n = snprintf(line, sizeof line,
                     "# gain %d%%; seconds, game L R -> sent L R (percent); changes only\n",
                     (int)(gain * 100 + 0.5));
    pthread_mutex_lock(&log_lock);
    log_line(line, (size_t)n);
    pthread_mutex_unlock(&log_lock);
}

static uint16_t boost(uint16_t value)
{
    double v = value * gain;
    return v >= 65535.0 ? 65535 : (uint16_t)v;
}

static void log_change(uint16_t l, uint16_t r, uint16_t bl, uint16_t br)
{
    static int last_l = -1, last_r = -1;
    char line[96];

    pthread_mutex_lock(&log_lock);
    if (log_fd >= 0 && (l != last_l || r != last_r)) {
        /* Tenths of a percent in integers: no locale, and tiny values stay visible. */
#define T(x) (unsigned)((x) * 1000u / 65535u / 10u), (unsigned)((x) * 1000u / 65535u % 10u)
        unsigned ms = (unsigned)((now() - log_start) * 1000);
        int n = snprintf(line, sizeof line, "%u.%03u %u.%u %u.%u -> %u.%u %u.%u\n",
                         ms / 1000, ms % 1000, T(l), T(r), T(bl), T(br));
#undef T
        last_l = l;
        last_r = r;
        log_line(line, (size_t)n);
    }
    pthread_mutex_unlock(&log_lock);
}

__attribute__((visibility("default")))
int SDL_JoystickRumbleTriggers(void *joystick, uint16_t left, uint16_t right, uint32_t ms)
{
    uint16_t l = boost(left), r = boost(right);
    if (!real_rumble) return -1;
    int result = real_rumble(joystick, l, r, ms);
    log_change(left, right, l, r);
    return result;
}
