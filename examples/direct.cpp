// Direct mode runs one callback per host frame, without Asyncify.
#include "raylib.h"
#include <array>

static std::array<Color, 2> colors = {ORANGE, SKYBLUE};
static unsigned frame;

extern "C" void GameInit() { InitWindow(800, 450, "Direct"); }

extern "C" void GameFrame()
{
    BeginDrawing();
    if (IsKeyPressed(KEY_SPACE)) colors[0] = GREEN;
    ClearBackground(DARKBLUE);
    DrawCircle(40 + (frame*4)%720, 225, 32, colors[(frame/180)%2]);
    DrawText("C++ / DIRECT", 24, 24, 24, WHITE);
    EndDrawing();
    frame++;
}
