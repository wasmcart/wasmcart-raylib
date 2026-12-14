#include "raylib.h"
#include "wasmcart.h"
#include <string.h>

// Expose observations from inside the game, including locals kept across yields.
static int values[32];
__attribute__((export_name("observe"))) int observe(unsigned i) { return i<32 ? values[i] : -1; }

int main(int argc, char **argv)
{
    InitWindow(320, 180, "Probe");
    extern int storage_test(void);
    values[22] = storage_test();
    InitAudioDevice();
    SetMasterVolume(.5f);
    Sound sound = LoadSound("tone.wav");
    Music music = LoadMusicStream("tone.wav");
    Texture2D tile = LoadTexture("tile.png");
    RenderTexture2D target = LoadRenderTexture(32, 32);
    Shader shader = LoadShaderFromMemory(NULL,
        "#version 300 es\nprecision mediump float; out vec4 finalColor;"
        "void main() { finalColor = vec4(1., 0., 1., 1.); }");
    values[0] = argc == 1 && argv[0] && IsWindowReady() && IsTextureValid(tile) &&
        IsRenderTextureValid(target) && IsShaderValid(shader) && IsAudioDeviceReady() &&
        IsSoundValid(sound) && IsMusicValid(music) && GetMasterVolume() == .5f;
    char *s = LoadFileText("./message.txt");
    values[1] = s && !strcmp(s, "packed") && GetFileLength("message.txt")==6 && !FileExists("missing");
    UnloadFileText(s);
    s = LoadFileText("slot");
    values[2] = s && !strcmp(s, "second");
    UnloadFileText(s);
    unsigned char bytes[] = {1,0,2};
    values[3] = SaveFileText("slot", "first") && SaveFileData("bytes",bytes,3) &&
        SaveFileText("slot","second") && !SaveFileData("slot", bytes, 100000);
    int len = 0;
    unsigned char *copy = LoadFileData("bytes", &len);
    values[3] &= len == 3 && copy && !memcmp(copy, bytes, 3);
    UnloadFileData(copy);
    int frame = 0;
    while (!WindowShouldClose()) {
        values[4] = ++frame;
        values[5] = (int)(GetFrameTime()*1000 + .5f);
        values[6] = IsKeyPressed(KEY_A);
        values[7] = IsKeyReleased(KEY_A);
        values[8] = GetKeyPressed();
        values[9] = GetCharPressed();
        values[10] = IsGamepadButtonPressed(3, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        values[11] = IsGamepadButtonReleased(3, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        values[12] = (int)(GetGamepadAxisMovement(3,GAMEPAD_AXIS_LEFT_X)*100);
        values[13] = (int)(GetGamepadAxisMovement(3,GAMEPAD_AXIS_LEFT_TRIGGER)*100);
        values[14] = GetMouseX();
        values[15] = GetMouseY();
        values[16] = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        values[17] = (int)(GetMouseWheelMoveV().y*100);
        values[18] = GetTouchPointCount();
        values[19] = (int)GetTouchPosition(0).x;
        values[20] = (int)(GetTime()*1000 + .5);
        values[23] = IsWindowFocused();
        if (frame == 2) { PlaySound(sound); wc_text_input_begin(); }
        if (frame == 4) { StopSound(sound); PlayMusicStream(music); wc_text_input_end(); }
        if (frame >= 4 && frame < 40) UpdateMusicStream(music);
        if (frame == 40) { UnloadMusicStream(music); UnloadSound(sound); CloseAudioDevice(); }
        BeginTextureMode(target);
        ClearBackground(BLACK);
        DrawTexture(tile, 0, 0, WHITE);
        EndTextureMode();
        BeginDrawing();
        ClearBackground((Color){frame%256, 0, 42, 255});
        DrawTextureRec(target.texture, (Rectangle){0,0,32,-32}, (Vector2){0,0}, WHITE);
        BeginShaderMode(shader);
        DrawRectangle(64, 0, 32, 32, WHITE);
        EndShaderMode();
        EndDrawing();
    }
    UnloadTexture(tile);
    UnloadRenderTexture(target);
    UnloadShader(shader);
    CloseWindow();
    values[21]++;
    return 0;
}
