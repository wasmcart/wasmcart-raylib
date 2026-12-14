#include "wc_party.h"
#include <assert.h>
static bool online[4] = {true, true, true, true};
static int button[4], key;
bool IsGamepadAvailable(int i) {
  assert(i >= 0 && i < 4);
  return online[i];
}
bool IsGamepadButtonPressed(int d, int b) { return button[d] == b; }
bool IsKeyPressed(int k) { return key == k; }
int main(void) {
  WcParty p;
  wcPartyReset(&p, 4);
  assert(!wcHumans(&p));
  button[3] = GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
  assert(!wcLobbyUpdate(&p) && p.device[0] == 3);
  button[3] = 0;
  for (int i = 0; i < 3; i++)
    button[i] = GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
  assert(!wcLobbyUpdate(&p) && wcHumans(&p) == 4);
  for (int i = 0; i < 3; i++)
    assert(p.device[i + 1] == i);
  button[0] = GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
  key = KEY_SPACE;
  assert(!wcLobbyUpdate(&p) && p.device[1] == WC_KEYBOARD);
  key = KEY_ENTER;
  assert(wcLobbyUpdate(&p));
  online[3] = false;
  assert(wcMissing(&p) == 0);
  online[3] = true;
  assert(wcMissing(&p) == -1 && p.device[0] == 3);
  online[1] = false;
  key = 0;
  assert(!wcLobbyUpdate(&p) && wcHumans(&p) == 3);
  for (int n = 1; n <= 4; n++) {
    int area = 0;
    for (int i = 0; i < n; i++) {
      Rectangle r = wcView(i, n, 801, 451);
      area += r.width * r.height;
      for (int j = 0; j < i; j++) {
        Rectangle t = wcView(j, n, 801, 451);
        assert(t.x + t.width <= r.x || t.y + t.height <= r.y);
      }
    }
    if (n != 3)
      assert(area == 801 * 451);
  }
}
