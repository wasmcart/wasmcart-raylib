// Standard raylib main loop. Also builds natively with raylib 6.2.
#include "raylib.h"
#include <math.h>

int main(void)
{
    InitWindow(800, 450, "Orbit");
    SetTargetFPS(60);
    float angle = 0;
    while (!WindowShouldClose()) {
        float axis = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
        axis += IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT);
        angle += GetFrameTime() * (0.7f + 3*axis);
        Camera3D camera = {{7, 6, 8}, {0, 0, 0}, {0, 1, 0}, 40, CAMERA_PERSPECTIVE};
        BeginDrawing();
        ClearBackground((Color){15, 20, 38, 255});
        BeginMode3D(camera);
        DrawSphere((Vector3){0}, 1.25f, GOLD);
        for (int i=0; i<8; i++) {
            float a = angle + i*PI/4;
            Vector3 p = {3*cosf(a), 0.5f*sinf(a*3), 3*sinf(a)};
            DrawCube(p, .6f, .6f, .6f, ColorFromHSV(i*45, .7f, 1));
            DrawCubeWires(p, .6f, .6f, .6f, WHITE);
        }
        EndMode3D();
        DrawText("ORBIT", 28, 24, 36, RAYWHITE);
        DrawText("Arrows or left stick to steer", 28, 400, 20, SKYBLUE);
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
