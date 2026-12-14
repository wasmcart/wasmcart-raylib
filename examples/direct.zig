const rl = @cImport({
    @cInclude("raylib.h");
});

var frame: i32 = 0;
export fn GameInit() void {
    rl.InitWindow(800, 450, "Zig");
}

export fn GameFrame() void {
    rl.BeginDrawing();
    rl.ClearBackground(.{ .r = 32, .g = 20, .b = 48, .a = 255 });
    rl.DrawRectangle(20 + @mod(frame, 680), 175, 80, 100, .{ .r = 255, .g = 100, .b = 24, .a = 255 });
    rl.EndDrawing();
    frame = @mod(frame + 3, 680);
}
