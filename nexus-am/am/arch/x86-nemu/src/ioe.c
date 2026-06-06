#include <am.h>
#include <x86.h>

#define RTC_PORT 0x48   // Note that this is not standard
static unsigned long boot_time;

void _ioe_init() {
  boot_time = inl(RTC_PORT);
}

unsigned long _uptime() {
  return inl(RTC_PORT) - boot_time;
}

uint32_t* const fb = (uint32_t *)0x40000;

_Screen _screen = {
  .width  = 400,
  .height = 300,
};

void _draw_rect(const uint32_t *pixels, int x, int y, int w, int h) {
  int i, j;
  for (j = 0; j < h; j++) {
    for (i = 0; i < w; i++) {
      int px = x + i;
      int py = y + j;
      if (px >= 0 && px < _screen.width && py >= 0 && py < _screen.height) {
        fb[py * _screen.width + px] = pixels[j * w + i];
      }
    }
  }
}

void _draw_sync() {
}

int _read_key() {
  if (inl(0x64) & 0x1) {
    return inl(0x60);
  }
  return _KEY_NONE;
}
