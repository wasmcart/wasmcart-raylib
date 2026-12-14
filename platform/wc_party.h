// Optional, allocation-free raylib helpers. One lobby per game, up to four seats.
#ifndef WC_PARTY_H
#define WC_PARTY_H
#include "raylib.h"
#include <math.h>
typedef enum {
    WC_SOUTH,
    WC_EAST,
    WC_WEST,
    WC_NORTH,
    WC_DPAD,
    WC_HORIZONTAL,
    WC_STICK,
    WC_START,
    WC_KEY
} WcGlyph;
enum { WC_CPU = -2, WC_KEYBOARD = -1 };
typedef struct {
    int device[4];
    int capacity;
} WcParty;
static inline void wcPartyReset(WcParty *p, int capacity) {
    p->capacity = capacity < 1 ? 1 : capacity > 4 ? 4 : capacity;
    for (int i = 0; i < 4; i++)
        p->device[i] = WC_CPU;
}
static inline int wcSeat(const WcParty *p, int device) {
    for (int i = 0; i < p->capacity; i++)
        if (p->device[i] == device)
            return i;
    return -1;
}
static inline int wcHumans(const WcParty *p) {
    int n = 0;
    for (int i = 0; i < p->capacity; i++)
        n += p->device[i] != WC_CPU;
    return n;
}
static inline bool wcConnected(int d) { return d == WC_KEYBOARD || (d >= 0 && IsGamepadAvailable(d)); }
static inline bool wcPress(int d, int button, int key) {
    return d == WC_KEYBOARD ? IsKeyPressed(key) : wcConnected(d) && IsGamepadButtonPressed(d, button);
}
static inline bool wcHeld(int d, int button, int key) {
    return d == WC_KEYBOARD ? IsKeyDown(key) : wcConnected(d) && IsGamepadButtonDown(d, button);
}
static inline float wcAxis(int d, bool vertical) {
    int digital = vertical ? wcHeld(d, GAMEPAD_BUTTON_LEFT_FACE_DOWN, KEY_DOWN) -
                                 wcHeld(d, GAMEPAD_BUTTON_LEFT_FACE_UP, KEY_UP)
                           : wcHeld(d, GAMEPAD_BUTTON_LEFT_FACE_RIGHT, KEY_RIGHT) -
                                 wcHeld(d, GAMEPAD_BUTTON_LEFT_FACE_LEFT, KEY_LEFT);
    if (digital || d < 0 || !wcConnected(d))
        return (float)digital;
    float v = GetGamepadAxisMovement(d, vertical ? GAMEPAD_AXIS_LEFT_Y : GAMEPAD_AXIS_LEFT_X);
    return fabsf(v) > .18f ? v : 0;
}
static inline bool wcAnyPress(int button, int key) {
    for (int d = -1; d < 4; d++)
        if (wcPress(d, button, key))
            return true;
    return false;
}
// Vacate missing devices only before launch. In play preserve the slot for a reconnect.
static inline bool wcLobbyUpdate(WcParty *p) {
    for (int i = 0; i < p->capacity; i++) {
        int d = p->device[i];
        if (!wcConnected(d) || wcPress(d, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, KEY_X))
            p->device[i] = WC_CPU;
    }
    bool launch = false;
    for (int d = -1; d < 4; d++) {
        if (!wcConnected(d) || wcPress(d, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, KEY_X))
            continue;
        bool start = wcPress(d, GAMEPAD_BUTTON_MIDDLE_RIGHT, KEY_ENTER);
        if (start && wcSeat(p, d) >= 0)
            launch = true;
        if (wcSeat(p, d) < 0 &&
            (wcPress(d, GAMEPAD_BUTTON_RIGHT_FACE_DOWN, KEY_SPACE) || (d == -1 && start))) {
            int slot = wcSeat(p, WC_CPU);
            if (slot >= 0)
                p->device[slot] = d;
        }
    }
    return launch;
}
static inline int wcMissing(const WcParty *p) {
    for (int i = 0; i < p->capacity; i++)
        if (p->device[i] != WC_CPU && !wcConnected(p->device[i]))
            return i;
    return -1;
}
static inline Rectangle wcView(int index, int count, int width, int height) {
    if (index < 0 || index >= count || count > 4)
        return (Rectangle){0, 0, 0, 0};
    int cols = count == 1 ? 1 : 2, rows = count > 2 ? 2 : 1;
    int x = index % cols * width / cols, y = index / cols * height / rows;
    return (Rectangle){(float)x, (float)y, (float)((index % cols + 1) * width / cols - x),
                       (float)((index / cols + 1) * height / rows - y)};
}
static inline Color wcColor(int i) {
    static const Color colors[4] = {
        {92, 246, 212, 255}, {255, 100, 134, 255}, {255, 204, 78, 255}, {158, 159, 255, 255}};
    return colors[i & 3];
}
static inline void wcLabel(const char *s, int x, int y, int size, Color c) {
    DrawText(s, x - MeasureText(s, size) / 2, y - size / 2, size, c);
}
// Draw one physical control, centered at (x,y). Key names are always literal keyboard bindings.
static inline void wcGlyph(WcGlyph g, int x, int y, int h, const char *key) {
    const Color bg = {14, 19, 38, 255};
    float r = h * .5f;
    if (g == WC_KEY || g == WC_START) {
        const char *s = g == WC_START ? "Start" : key;
        int size = h * 3 / 5, w = MeasureText(s, size) + h / 2;
        Rectangle box = {(float)x - w / 2.f, y - r, (float)w, (float)h};
        DrawRectangleRounded(box, g == WC_KEY ? .24f : 1, 6, bg);
        DrawRectangleRoundedLinesEx(box, g == WC_KEY ? .24f : 1, 6, 1, WHITE);
        wcLabel(s, x, y, size, WHITE);
        return;
    }
    DrawCircle(x, y, r + 2, bg);
    if (g <= WC_NORTH) {
        const int dx[] = {0, 1, -1, 0}, dy[] = {1, 0, 0, -1};
        for (int i = 0; i < 4; i++) {
            Vector2 p = {x + dx[i] * r * .625f, y + dy[i] * r * .625f};
            DrawCircleV(p, r * .33f, WHITE);
            if ((int)g != i)
                DrawCircleV(p, r * .21f, bg);
        }
    } else if (g == WC_STICK) {
        DrawEllipse(x, y + h * .26f, r * .72f, r * .23f, WHITE);
        DrawRectangle(x - h / 10, y - h / 5, h / 5, h / 2, WHITE);
        DrawEllipse(x, y - h * .19f, r * .68f, r * .31f, WHITE);
        DrawEllipse(x, y - h * .19f, r * .48f, r * .16f, bg);
    } else {
        DrawRectangle(x - h / 6, y - h * 2 / 5, h / 3, h * 4 / 5, WHITE);
        if (g == WC_HORIZONTAL)
            DrawRectangle(x - h / 6 + 1, y - h * 2 / 5 + 1, h / 3 - 2, h * 4 / 5 - 2, bg);
        DrawRectangle(x - h * 2 / 5, y - h / 6, h * 4 / 5, h / 3, WHITE);
        DrawCircle(x, y, h * .08f, bg);
    }
}
static inline void wcHint(int x, int y, int h, WcGlyph g, const char *key, const char *action) {
    int size = h * 2 / 3;
    int w = g == WC_KEY     ? MeasureText(key, h * 3 / 5) + h / 2
            : g == WC_START ? MeasureText("Start", h * 3 / 5) + h / 2
                            : h;
    int left = x - (w + 7 + MeasureText(action, size)) / 2;
    wcGlyph(g, left + w / 2, y, h, key);
    DrawText(action, left + w + 7, y - size / 2, size, WHITE);
}
static inline void wcLobbyDraw(const WcParty *p, const char *name, const char *rule) {
    int x = GetScreenWidth() / 2, y = GetScreenHeight() / 2;
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), (Color){13, 18, 37, 228});
    wcLabel(name, x, y - 155, 38, WHITE);
    wcLabel(rule, x, y - 108, 19, WHITE);
    for (int i = 0; i < p->capacity; i++) {
        int d = p->device[i], cx = x + (2 * i + 1 - p->capacity) * 86;
        Color c = wcColor(i);
        DrawRectangleRounded((Rectangle){(float)cx - 79, (float)y - 73, 158, 120}, .26f, 8,
                             (Color){35, 42, 70, 255});
        wcLabel(TextFormat("P%d", i + 1), cx, y - 47, 24, c);
        wcLabel(d == WC_CPU        ? "CPU"
                : d == WC_KEYBOARD ? "KEYBOARD"
                                   : TextFormat("PAD %d", d + 1),
                cx, y - 12, 20, WHITE);
        wcLabel(d == WC_CPU ? "OPEN" : "READY", cx, y + 21, 16, c);
    }
    wcHint(x - 213, y + 86, 32, WC_SOUTH, "", "JOIN");
    wcHint(x, y + 86, 32, WC_EAST, "", "LEAVE");
    wcHint(x + 213, y + 86, 32, WC_START, "", "PLAY");
    wcHint(x - 213, y + 131, 25, WC_KEY, "Space", "JOIN");
    wcHint(x, y + 131, 25, WC_KEY, "X", "LEAVE");
    wcHint(x + 213, y + 131, 25, WC_KEY, "Enter", "PLAY");
}
// Call instead of advancing play when wcMissing returns a seat. Another connected
// player can opt into a permanent CPU substitution, or wait for the same port.
static inline void wcReconnect(WcParty *p) {
    int i = wcMissing(p);
    if (i < 0)
        return;
    int x = GetScreenWidth() / 2, y = GetScreenHeight() / 2;
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), (Color){13, 18, 37, 230});
    wcLabel(TextFormat("P%d    RECONNECT PAD %d", i + 1, p->device[i] + 1), x, y - 36, 30, wcColor(i));
    wcHint(x - 90, y + 26, 32, WC_EAST, "", "USE CPU");
    wcHint(x + 100, y + 26, 28, WC_KEY, "X", "USE CPU");
    if (wcAnyPress(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, KEY_X))
        p->device[i] = WC_CPU;
}
#endif
