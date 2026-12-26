#include "framebuffer.h"

int main(void)
{
    fb_t fb;
    if (fb_open(&fb, "/dev/fb0") != 0) return 1;
    if (fb.m_bpp != 32 || fb.m_width < 480 || fb.m_height < 480) {
        fb_close(&fb);
        return 2;
    }
    const uint32_t bars[] = {WHITE, YELLOW, CYAN, GREEN, PURPLE, RED, BLUE, BLACK};
    uint8_t row[480 * 3];
    for (int x = 0; x < 480; ++x) {
        uint32_t rgb = bars[x / 60];
        row[3*x] = rgb >> 16;
        row[3*x+1] = rgb >> 8;
        row[3*x+2] = rgb;
    }
    for (int y = 0; y < 480; ++y)
        fb_display_image(&fb, 0, y, row, 480, 1);
    fb_close(&fb);
    return 0;
}
