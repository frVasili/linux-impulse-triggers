/*
 * Pulse ONE motor of a GameSir G7 Pro (USB vendor 3537), briefly, then stop.
 *
 *   g7-pulse left-grip|right-grip|left-trigger|right-trigger|none
 *
 * The dongle must be in Xbox mode (interface ff/47/d0): this uses SDL3's direct
 * GIP backend over libusb and refuses to send anything through another driver.
 * none does every check and opens the device, but sends no vibration.
 * Options: --strength 1..60 (percent, default 40), --ms 50..1000 (default 400),
 *          --repeat 1..5, --gap 1500..5000 (ms between starts, default 2000)
 *
 * Every exit path after a motor starts, including Ctrl+C, sends a stop.
 */
#define _GNU_SOURCE
#include <SDL3/SDL.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static volatile sig_atomic_t interrupted;
static void on_signal(int s) { (void)s; interrupted = 1; }

static void catch_signals(void)
{
    struct sigaction sa = { .sa_handler = on_signal };
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
}

static void wait_ms(int ms, bool pump)
{
    const Uint64 end = SDL_GetTicks() + (Uint64)ms;
    while (!interrupted && SDL_GetTicks() < end) {
        if (pump) SDL_UpdateJoysticks();
        SDL_Delay(5);
    }
}

static void stamp(void)
{
    struct timespec t;
    char b[16];
    clock_gettime(CLOCK_REALTIME, &t);
    strftime(b, sizeof b, "%H:%M:%S", localtime(&t.tv_sec));
    printf("%s.%03ld ", b, t.tv_nsec / 1000000);
}

static int stop_gip(SDL_Joystick *j)
{
    bool a = SDL_RumbleJoystick(j, 0, 0, 0);
    bool b = SDL_RumbleJoystickTriggers(j, 0, 0, 0);
    interrupted = 0; /* the stop must be flushed even after Ctrl+C */
    wait_ms(300, true);
    stamp();
    printf("STOP: grips %s, triggers %s\n", a ? "ok" : "FAILED", b ? "ok" : "FAILED");
    return a && b ? 0 : 1;
}

static int run_gip(const char *motor, int percent, int ms, int repeat, int gap)
{
    const bool lg = !strcmp(motor, "left-grip"), rg = !strcmp(motor, "right-grip");
    const bool lt = !strcmp(motor, "left-trigger"), rt = !strcmp(motor, "right-trigger");
    const bool none = !strcmp(motor, "none");
    const Uint16 v = (Uint16)(percent * 655);
    SDL_Joystick *pad = NULL;
    int count = 0, rc = 1;

    if (!(lg || rg || lt || rt || none)) {
        fprintf(stderr, "unknown motor '%s'\n", motor);
        return 2;
    }
    SDL_SetHint("SDL_HIDAPI_LIBUSB", "1");
    SDL_SetHint("SDL_HIDAPI_LIBUSB_WHITELIST", "0");
    SDL_SetHint("SDL_JOYSTICK_HIDAPI", "1");
    SDL_SetHint("SDL_JOYSTICK_HIDAPI_XBOX", "1");
    SDL_SetHint("SDL_JOYSTICK_HIDAPI_XBOX_ONE", "1");
    SDL_SetHint("SDL_JOYSTICK_HIDAPI_GIP", "1");
    SDL_SetHint("SDL_JOYSTICK_HIDAPI_GIP_RESET_FOR_METADATA", "0");
    SDL_SetHint("SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS", "1");
    SDL_SetHint("SDL_NO_SIGNAL_HANDLERS", "1");
    if (!SDL_Init(SDL_INIT_JOYSTICK)) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    wait_ms(2500, true); /* GIP connects asynchronously */

    SDL_JoystickID *ids = SDL_GetJoysticks(&count);
    for (int i = 0; ids && i < count; i++) {
        if (SDL_GetJoystickVendorForID(ids[i]) != 0x3537) continue;
        const char *path = SDL_GetJoystickPathForID(ids[i]);
        printf("found 3537:%04x at %s\n", SDL_GetJoystickProductForID(ids[i]), path ? path : "(null)");
        if (pad || !path || path[0] == '/') continue; /* /dev/... = kernel driver, not libusb */
        pad = SDL_OpenJoystick(ids[i]);
        if (!pad) fprintf(stderr, "open: %s\n", SDL_GetError());
    }
    SDL_free(ids);
    if (!pad) {
        fprintf(stderr, "No GameSir pad on SDL's direct USB backend: wrong mode, no USB access, or the "
                        "interface is held by another program. Nothing sent.\n");
        goto out;
    }
    SDL_PropertiesID p = SDL_GetJoystickProperties(pad);
    bool grips = SDL_GetBooleanProperty(p, SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false);
    bool trig = SDL_GetBooleanProperty(p, SDL_PROP_JOYSTICK_CAP_TRIGGER_RUMBLE_BOOLEAN, false);
    printf("capabilities: grips=%d triggers=%d\n", grips, trig);
    if (none) { rc = grips && trig ? 0 : 1; goto out; }
    if (!grips || !trig) {
        fprintf(stderr, "Four-motor capability missing. Nothing sent.\n");
        goto out;
    }
    rc = 0;
    /* Pulses start gap ms apart. Ctrl+C or any failure ends the series. */
    for (int n = 1; n <= repeat && !rc && !interrupted; n++) {
        const Uint64 start = SDL_GetTicks();
        stamp();
        printf("PULSE %d/%d: %s, %d%%, %d ms\n", n, repeat, motor, percent, ms);
        fflush(stdout);
        /* SDL's own timeout is a second safety net behind the explicit stop. */
        bool ok = lg || rg ? SDL_RumbleJoystick(pad, lg ? v : 0, rg ? v : 0, (Uint32)ms + 200)
                           : SDL_RumbleJoystickTriggers(pad, lt ? v : 0, rt ? v : 0, (Uint32)ms + 200);
        if (!ok) fprintf(stderr, "rumble: %s\n", SDL_GetError());
        wait_ms(ms, true);
        const bool cancelled = interrupted;
        rc = stop_gip(pad) || !ok || cancelled || !SDL_JoystickConnected(pad);
        printf("pulse %d rc=%d connected=%d\n", n, rc, SDL_JoystickConnected(pad));
        fflush(stdout);
        if (n < repeat && !rc) wait_ms((int)(start + (Uint64)gap - SDL_GetTicks()), true);
    }
out:
    if (pad) SDL_CloseJoystick(pad);
    SDL_Quit();
    return rc;
}

static bool number(const char *s, int lo, int hi, int *out)
{
    char *end;
    long v = strtol(s, &end, 10);
    if (!*s || *end || v < lo || v > hi) return false;
    *out = (int)v;
    return true;
}

int main(int argc, char **argv)
{
    int percent = 40, ms = 400, repeat = 1, gap = 2000;
    bool ok = argc >= 2 && argc % 2 == 0;

    for (int i = 2; ok && i < argc; i += 2) {
        if (!strcmp(argv[i], "--strength")) ok = number(argv[i + 1], 1, 60, &percent);
        else if (!strcmp(argv[i], "--ms")) ok = number(argv[i + 1], 50, 1000, &ms);
        else if (!strcmp(argv[i], "--repeat")) ok = number(argv[i + 1], 1, 5, &repeat);
        else if (!strcmp(argv[i], "--gap")) ok = number(argv[i + 1], 1500, 5000, &gap);
        else ok = false;
    }
    if (ok) {
        catch_signals();
        return run_gip(argv[1], percent, ms, repeat, gap);
    }
    fprintf(stderr, "usage: %s left-grip|right-grip|left-trigger|right-trigger|none [--strength 1..60]\n"
                    "       [--ms 50..1000] [--repeat 1..5] [--gap 1500..5000]\n", argv[0]);
    return 2;
}
