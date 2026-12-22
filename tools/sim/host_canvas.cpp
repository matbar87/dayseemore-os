#include "host_canvas.h"
#include <stdio.h>

void HostCanvas::rect(int x, int y, int w, int h, uint16_t c) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) put(i, j, c);
}

void HostCanvas::pushLayer(Canvas* layer, int x, int y) {
  HostCanvas* l = static_cast<HostCanvas*>(layer);
  for (int j = 0; j < l->h_; j++)
    for (int i = 0; i < l->w_; i++) put(x + i, y + j, l->px_[j * l->w_ + i]);
}

bool HostCanvas::writePpm(const char* path, int scale) const {
  FILE* f = fopen(path, "wb");
  if (!f) return false;
  fprintf(f, "P6\n%d %d\n255\n", w_ * scale, h_ * scale);
  for (int y = 0; y < h_ * scale; y++)
    for (int x = 0; x < w_ * scale; x++) {
      const uint16_t c = px_[(y / scale) * w_ + x / scale];
      const uint8_t rgb[3] = {(uint8_t)(((c >> 11) & 0x1F) * 255 / 31), (uint8_t)(((c >> 5) & 0x3F) * 255 / 63),
                              (uint8_t)((c & 0x1F) * 255 / 31)};
      fwrite(rgb, 1, 3, f);
    }
  fclose(f);
  return true;
}
