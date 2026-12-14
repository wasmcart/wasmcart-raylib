// Included by rcore.c, alongside the other raylib platform backends.
#include "cart.h"
#include "files.h"

static char clipboard[4096];
static double epoch, lastPoll;
static unsigned lastFrame;
static bool polled;
static int pending[MAX_CHAR_PRESSED_QUEUE], pendingCount;

__attribute__((export_name("wc_on_focus_lost")))
void cart_blur(void) { FLAG_SET(CORE.Window.flags, FLAG_WINDOW_UNFOCUSED); }
__attribute__((export_name("wc_on_focus_gained")))
void cart_focus(void) { FLAG_CLEAR(CORE.Window.flags, FLAG_WINDOW_UNFOCUSED); }

bool WindowShouldClose(void) { return CORE.Window.shouldClose; }
void ToggleFullscreen(void) {}
void ToggleBorderlessWindowed(void) {}
void MaximizeWindow(void) {}
void MinimizeWindow(void) {}
void RestoreWindow(void) {}
void SetWindowState(unsigned flags) { CORE.Window.flags |= flags & FLAG_WINDOW_ALWAYS_RUN; }
void ClearWindowState(unsigned flags) { CORE.Window.flags &= ~(flags & FLAG_WINDOW_ALWAYS_RUN); }
void SetWindowIcon(Image image) {}
void SetWindowIcons(Image *images, int count) {}
void SetWindowTitle(const char *title) { CORE.Window.title = title; }
void SetWindowPosition(int x, int y) {}
void SetWindowMonitor(int monitor) {}
void SetWindowMinSize(int width, int height) {}
void SetWindowMaxSize(int width, int height) {}
void SetWindowSize(int width, int height) {}
void SetWindowOpacity(float opacity) {}
void SetWindowFocused(void) {}
void *GetWindowHandle(void) { return NULL; }
int GetMonitorCount(void) { return 1; }
int GetCurrentMonitor(void) { return 0; }
Vector2 GetMonitorPosition(int monitor) { return (Vector2){0}; }
int GetMonitorWidth(int monitor) { return info.width; }
int GetMonitorHeight(int monitor) { return info.height; }
int GetMonitorPhysicalWidth(int monitor) { return 0; }
int GetMonitorPhysicalHeight(int monitor) { return 0; }
int GetMonitorRefreshRate(int monitor) { return 60; }
const char *GetMonitorName(int monitor) { return "WasmCart"; }
Vector2 GetWindowPosition(void) { return (Vector2){0}; }
Vector2 GetWindowScaleDPI(void) { return (Vector2){1, 1}; }
void SetClipboardText(const char *text) { snprintf(clipboard, sizeof clipboard, "%s", text ? text : ""); }
const char *GetClipboardText(void) { return clipboard; }
Image GetClipboardImage(void) { return (Image){0}; }
void ShowCursor(void) { CORE.Input.Mouse.cursorHidden = false; }
void HideCursor(void) { CORE.Input.Mouse.cursorHidden = true; }
void EnableCursor(void) { ShowCursor(); CORE.Input.Mouse.cursorLocked = false; }
void DisableCursor(void) { HideCursor(); CORE.Input.Mouse.cursorLocked = true; }
void SwapScreenBuffer(void) { cart_present(CORE.Time.target); }
double GetTime(void) { return clockInfo.time_ms * .001 - epoch; }
void OpenURL(const char *url) {}
int SetGamepadMappings(const char *mappings) { return 0; }
void SetGamepadVibration(int pad, float low, float high, float seconds)
{
    if ((unsigned)pad >= 4) return;
    if (seconds > 0) wc_pad_rumble(pad, Clamp(low,0,1), Clamp(high,0,1), Clamp(seconds*1000, 1, WC_RUMBLE_MAX_MS));
    else wc_pad_rumble_stop(pad);
}
void SetMousePosition(int x, int y) { CORE.Input.Mouse.currentPosition = (Vector2){x,y}; }
void SetMouseCursor(int cursor) { CORE.Input.Mouse.cursor = cursor; }

static int hidKey(int code)
{
    static const int table[256] = {
        [30]='1','2','3','4','5','6','7','8','9','0',
        KEY_ENTER,KEY_ESCAPE,KEY_BACKSPACE,KEY_TAB,' ','-','=','[',']',92,'#',';',39,96,',','.','/',KEY_CAPS_LOCK,
        [70]=KEY_PRINT_SCREEN,KEY_SCROLL_LOCK,KEY_PAUSE,KEY_INSERT,KEY_HOME,KEY_PAGE_UP,
        KEY_DELETE,KEY_END,KEY_PAGE_DOWN,KEY_RIGHT,KEY_LEFT,KEY_DOWN,KEY_UP,KEY_NUM_LOCK,
        KEY_KP_DIVIDE,KEY_KP_MULTIPLY,KEY_KP_SUBTRACT,KEY_KP_ADD,KEY_KP_ENTER,
        KEY_KP_1,KEY_KP_2,KEY_KP_3,KEY_KP_4,KEY_KP_5,KEY_KP_6,KEY_KP_7,KEY_KP_8,KEY_KP_9,
        KEY_KP_0,KEY_KP_DECIMAL,92,KEY_KB_MENU,0,KEY_KP_EQUAL,
        [224]=KEY_LEFT_CONTROL,KEY_LEFT_SHIFT,KEY_LEFT_ALT,KEY_LEFT_SUPER,
        KEY_RIGHT_CONTROL,KEY_RIGHT_SHIFT,KEY_RIGHT_ALT,KEY_RIGHT_SUPER
    };
    if (code >= 4 && code <= 29) return KEY_A + code - 4;
    if (code >= 58 && code <= 69) return KEY_F1 + code - 58;
    return table[code];
}

const char *GetKeyName(int key)
{
    static char names[128][2];
    if (key < 32 || key >= 127) return "";
    names[key][0] = (key >= 'A' && key <= 'Z') ? key + 32 : key;
    return names[key];
}

__attribute__((export_name("wc_on_text")))
void cart_text(const char *bytes, unsigned length)
{
    while (length && pendingCount < MAX_CHAR_PRESSED_QUEUE) {
        char s[5] = {0};
        memcpy(s, bytes, length < 4 ? length : 4);
        int n = 0;
        int ch = GetCodepointNext(s, &n);
        if (n <= 0 || (unsigned)n > length) break;
        pending[pendingCount++] = ch;
        bytes += n;
        length -= n;
    }
}

static void readKeys(void)
{
    __typeof__(CORE.Input.Keyboard) *k = &CORE.Input.Keyboard;
    static double repeat[MAX_KEYBOARD_KEYS];
    memcpy(k->previousKeyState, k->currentKeyState, sizeof k->currentKeyState);
    memset(k->currentKeyState, 0, sizeof k->currentKeyState);
    memset(k->keyRepeatInFrame, 0, sizeof k->keyRepeatInFrame);
    k->keyPressedQueueCount = 0;
    memcpy(k->charPressedQueue, pending, pendingCount*sizeof(int));
    k->charPressedQueueCount = pendingCount;
    pendingCount = 0;
    bool text = wc_text_input_active();
    bool shift = keys[28] & 0x22;
    for (int i=0; i<256; i++) {
        int key = hidKey(i);
        if (!key || !(keys[i/8] & (1 << (i%8)))) continue;
        k->currentKeyState[key] = 1;
        if (!k->previousKeyState[key]) {
            if (key == k->exitKey) CORE.Window.shouldClose = true;
            if (k->keyPressedQueueCount < MAX_KEY_PRESSED_QUEUE) k->keyPressedQueue[k->keyPressedQueueCount++] = key;
            repeat[key] = GetTime() + .45;
        } else if (GetTime() >= repeat[key]) {
            k->keyRepeatInFrame[key] = 1;
            repeat[key] = GetTime() + .04;
        } else continue;
        if (!text && key >= 32 && key <= 126 && !(keys[28] & 0xdd) && k->charPressedQueueCount < MAX_CHAR_PRESSED_QUEUE) {
            int ch = GetKeyName(key)[0];
            const char *plain = "1234567890-=[]\\;',./`";
            const char *upper = "!@#$%^&*()_+{}|:\"<>?~";
            const char *pos = strchr(plain, ch);
            if (shift) ch = pos ? upper[pos-plain] : key;
            k->charPressedQueue[k->charPressedQueueCount++] = ch;
        }
    }
}

static void readPads(void)
{
    static const unsigned buttons[] = {
        0, WC_BTN_UP, WC_BTN_RIGHT, WC_BTN_DOWN, WC_BTN_LEFT,
        WC_BTN_Y, WC_BTN_B, WC_BTN_A, WC_BTN_X, WC_BTN_L, 0, WC_BTN_R, 0,
        WC_BTN_SELECT, WC_BTN_GUIDE, WC_BTN_START, WC_BTN_L3, WC_BTN_R3
    };
    __typeof__(CORE.Input.Gamepad) *g = &CORE.Input.Gamepad;
    memcpy(g->previousButtonState, g->currentButtonState, sizeof g->currentButtonState);
    memset(g->currentButtonState, 0, sizeof g->currentButtonState);
    g->lastButtonPressed = 0;
    for (int i=0; i<4; i++) {
        wc_pad_t p = pads[i];
        if (p.connected && !g->ready[i] && wc_pad_name(i, g->name[i], sizeof g->name[i]) <= 0)
            snprintf(g->name[i], sizeof g->name[i], "WasmCart %d", i+1);
        g->ready[i] = p.connected;
        g->axisCount[i] = p.connected ? 6 : 0;
        if (!p.connected) continue;
        float axes[] = {p.left_x, p.left_y, p.right_x, p.right_y, p.left_trigger, p.right_trigger};
        for (int j=0; j<6; j++) g->axisState[i][j] = j<4 ? fmaxf(-1,axes[j]/32767) : axes[j]*2/32767 - 1;
        for (int j=1; j<sizeof buttons/sizeof *buttons; j++) {
            bool down = (p.buttons & buttons[j]) != 0;
            if (j == GAMEPAD_BUTTON_LEFT_TRIGGER_2) down = p.left_trigger > 16383;
            if (j == GAMEPAD_BUTTON_RIGHT_TRIGGER_2) down = p.right_trigger > 16383;
            g->currentButtonState[i][j] = down;
            if (down && !g->previousButtonState[i][j]) g->lastButtonPressed = j;
        }
    }
}

static void readPointers(void)
{
    __typeof__(CORE.Input.Mouse) *m = &CORE.Input.Mouse;
    __typeof__(CORE.Input.Touch) *t = &CORE.Input.Touch;
    memcpy(t->previousTouchState, t->currentTouchState, sizeof t->currentTouchState);
    memcpy(t->previousPosition, t->position, sizeof t->position);
    memset(t->currentTouchState, 0, sizeof t->currentTouchState);
    int oldCount = t->pointCount;
    t->pointCount = 0;
    for (int i=1; i<10; i++) if (pointers[i].active) {
        int j = t->pointCount++;
        t->currentTouchState[j] = 1;
        t->pointId[j] = i;
        t->position[j] = (Vector2){pointers[i].x, pointers[i].y};
    }
    wc_pointer_t p = pointers[0];
    m->previousPosition = m->currentPosition;
    m->cursorOnScreen = p.active;
    if (p.active) m->currentPosition = (Vector2){p.x,p.y};
    else if (t->pointCount) m->currentPosition = t->position[0];
    memcpy(m->previousButtonState, m->currentButtonState, sizeof m->currentButtonState);
    for (int j=0; j<3; j++) m->currentButtonState[j] = p.active && (p.buttons & (1<<j));
    m->previousWheelMove = m->currentWheelMove;
    m->currentWheelMove = (Vector2){wheel.dx/120.f, wheel.dy/120.f};
#if SUPPORT_GESTURES_SYSTEM
    UpdateGestures();
    bool was = oldCount || m->previousButtonState[0], down = t->pointCount || m->currentButtonState[0];
    if (was || down) {
        GestureEvent e = {0};
        e.touchAction = !down ? TOUCH_ACTION_UP : !was ? TOUCH_ACTION_DOWN : TOUCH_ACTION_MOVE;
        e.pointCount = t->pointCount ? t->pointCount : 1;
        if (e.pointCount > MAX_TOUCH_POINTS) e.pointCount = MAX_TOUCH_POINTS;
        for (int j=0; j<e.pointCount; j++) {
            Vector2 v = t->pointCount ? t->position[j] : m->currentPosition;
            e.pointId[j] = t->pointCount ? t->pointId[j] : 0;
            e.position[j] = (Vector2){v.x/info.width, v.y/info.height};
        }
        ProcessGestureEvent(e);
    }
#endif
}

void PollInputEvents(void)
{
    if (polled && lastFrame == clockInfo.frame) return;
    CORE.Time.frame = polled ? GetTime() - lastPoll : clockInfo.delta_ms*.001;
    lastPoll = GetTime();
    lastFrame = clockInfo.frame;
    polled = true;
    readKeys();
    readPads();
    readPointers();
}

int InitPlatform(void)
{
    CORE.Window.display = (Size){info.width,info.height};
    CORE.Window.screen = CORE.Window.render = CORE.Window.currentFbo = CORE.Window.display;
    CORE.Window.ready = true;
    CORE.Storage.basePath = ".";
    epoch = clockInfo.time_ms*.001;
    polled = false;
    rlLoadExtensions(NULL);
    InitTimer();
    // Direct games initialize before the host writes input for frame zero.
    if (!cart_initializing) PollInputEvents();
    return 0;
}
void ClosePlatform(void) { CORE.Window.shouldClose = true; }
