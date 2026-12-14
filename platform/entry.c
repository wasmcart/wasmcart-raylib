#include "cart.h"
#include "raylib.h"
#include <stdio.h>
#include <string.h>
#define EXPORT(name) __attribute__((export_name(#name)))
#define CAP 16384
#define PTR(x) ((uint32_t)(uintptr_t)(x))

int cart_initializing;
wc_pad_t pads[4];
wc_pointer_t pointers[10];
wc_wheel_t wheel;
wc_time_t clockInfo;
unsigned char keys[32], saveData[CART_SAVE];
static wc_host_info_t host;
static float ring[CAP*2];
static unsigned cursor;
static double fraction;
wc_info_t info = {
    .version = WC_ABI_VERSION, .width = CART_WIDTH, .height = CART_HEIGHT,
    .input_ptr = PTR(pads), .pointer_ptr = PTR(pointers), .keys_ptr = PTR(keys),
    .wheel_ptr = PTR(&wheel), .time_ptr = PTR(&clockInfo), .host_info_ptr = PTR(&host),
    .flags = WC_FLAG_AUDIO_F32 | WC_FLAG_KEYBOARD | WC_FLAG_POINTER,
    .audio_ptr = PTR(ring), .audio_cap = CAP, .audio_write_ptr = PTR(&cursor),
    .audio_sample_rate = 48000, .gpu_api = 1,
    .save_ptr = PTR(saveData), .save_size = CART_SAVE
};

EXPORT(wc_get_info) wc_info_t *wc_get_info(void) { return &info; }

static void log_message(int level, const char *format, va_list args)
{
    char buf[1024];
    int n = vsnprintf(buf, sizeof buf, format, args);
    if (n > 0) wc_log(buf, n < sizeof buf ? n : sizeof buf - 1);
}

static void pump(void)
{
    fraction += clockInfo.delta_ms * 48.0;
    unsigned count = (unsigned)fraction;
    fraction -= count;
    while (count) {
        unsigned chunk = count < CAP - cursor ? count : CAP - cursor;
        cart_mix(ring + 2*cursor, chunk);
        cursor = (cursor + chunk) % CAP;
        count -= chunk;
    }
}

#ifdef CART_DIRECT
extern void GameInit(void), GameFrame(void);
void cart_present(double target) {}
void cart_wait(double seconds) {}
#else
// Binaryen replaces these four imports with internal functions. Keeping the
// scheduler in the cart works even on hosts with no loop-inversion protocol.
#define ASYNC(name) __attribute__((import_module("asyncify"), import_name(#name)))
ASYNC(start_unwind) extern void start_unwind(void *);
ASYNC(stop_unwind) extern void stop_unwind(void);
ASYNC(start_rewind) extern void start_rewind(void *);
ASYNC(stop_rewind) extern void stop_rewind(void);
static struct { unsigned cur, end; unsigned char stack[262144]; } unwind;
static volatile int suspended;

// This must stay a separate function. Asyncify leaves the two ends of
// the stack alone and instruments everything in between.
__attribute__((noinline)) static void yield_frame(void)
{
    if (suspended) {
        stop_rewind();
        suspended = 0;
    } else {
        unwind.cur = PTR(unwind.stack);
        unwind.end = unwind.cur + sizeof unwind.stack;
        suspended = 1;
        start_unwind(&unwind);
    }
}

void cart_wait(double seconds)
{
    if (!(seconds>0)) return;
    double until = GetTime() + seconds;
    do {
        pump();
        yield_frame();
    } while (GetTime() + 0.00001 < until);
}
// Accumulate deadlines instead of rounding every interval up. In particular
// a 16.5 ms host frame must not halve the rate of a 60 FPS game.
void cart_present(double target)
{
    static double deadline, previousTarget;
    double now = GetTime();
    if (previousTarget != target || now-deadline > target || now < deadline-target)
        deadline = now;
    previousTarget = target;
    deadline += target;
    do {
        pump();
        yield_frame();
    } while (GetTime() + clockInfo.delta_ms*.0005 < deadline);
}
#ifdef CART_ARGS
extern int __main_argc_argv(int, char **);
#else
extern int __main_void(void);
#endif
#endif

EXPORT(wc_init) void wc_init(void)
{
    SetTraceLogCallback(log_message);
    SetTraceLogLevel(LOG_WARNING);
    cart_files_init();
#ifdef CART_DIRECT
    cart_initializing = 1;
    GameInit();
    cart_initializing = 0;
#endif
}

EXPORT(wc_render) void wc_render(void)
{
#ifdef CART_DIRECT
    PollInputEvents();
    GameFrame();
    pump();
#else
    static int done;
    if (done) return;
    if (suspended) start_rewind(&unwind);
#ifdef CART_ARGS
    static char *args[] = {"cart", NULL};
    __main_argc_argv(1, args);
#else
    __main_void();
#endif
    if (suspended) stop_unwind();
    else done = 1;
#endif
}
