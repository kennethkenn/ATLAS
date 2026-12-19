// Utility Kernels Demo (64-bit) - NotableAtlasOS Example
// Showcases a few utility functions on the framebuffer:
//   1) A software clock / tick counter
//   2) A color palette ramp
//   3) Pixel / rectangle drawing primitives (drawing a bouncing ball)

#include <stdint.h>

struct boot_info
{
    uint64_t fb_base;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
};

#define COLOR_BG 0x00101018
#define COLOR_PANEL 0x00202038
#define COLOR_LABEL 0x0000FFAA
#define COLOR_VALUE 0x00FFFFFF
#define COLOR_BALL 0x00FF5555

static inline void put_px(volatile uint32_t *fb, uint32_t pitch, int x, int y,
                          uint32_t w, uint32_t h, uint32_t color)
{
    if (x < 0 || y < 0 || x >= (int)w || y >= (int)h)
        return;
    fb[y * pitch + x] = color;
}

static void fill(volatile uint32_t *fb, uint32_t pitch, int x0, int y0, int x1, int y1,
                 uint32_t w, uint32_t h, uint32_t color)
{
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
            put_px(fb, pitch, x, y, w, h, color);
}

// Utility: draw circle
static void draw_circle(volatile uint32_t *fb, uint32_t pitch, int cx, int cy, int radius,
                        uint32_t w, uint32_t h, uint32_t color)
{
    for (int y = -radius; y <= radius; y++)
    {
        for (int x = -radius; x <= radius; x++)
        {
            if (x * x + y * y <= radius * radius)
                put_px(fb, pitch, cx + x, cy + y, w, h, color);
        }
    }
}

static const uint8_t font[16][7] = {
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, // 0
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, // 1
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, // 2
    {0x0E, 0x11, 0x01, 0x0E, 0x01, 0x11, 0x0E}, // 3
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, // 4
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, // 5
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, // 6
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, // 7
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, // 8
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E}, // 9
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, // A
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, // B
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, // C
    {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}, // D
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, // E
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}  // F
};

static const uint8_t alpha[26][7] = {
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, // A
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, // B
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, // C
    {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}, // D
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, // E
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, // F
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, // G
    {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, // H
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, // I
    {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}, // J
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, // K
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, // L
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, // M
    {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}, // N
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, // O
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, // P
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, // Q
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, // R
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, // S
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, // T
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, // U
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}, // V
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}, // W
    {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}, // X
    {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}, // Y
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}  // Z
};

static void draw_glyph(volatile uint32_t *fb, uint32_t pitch, int x, int y, const uint8_t *glyph,
                       uint32_t w, uint32_t h, uint32_t color, int scale)
{
    for (int row = 0; row < 7; row++)
    {
        uint8_t bits = glyph[row];
        for (int col = 0; col < 5; col++)
        {
            if (bits & (1 << (4 - col)))
            {
                for (int sy = 0; sy < scale; sy++)
                    for (int sx = 0; sx < scale; sx++)
                        put_px(fb, pitch, x + col * scale + sx, y + row * scale + sy, w, h, color);
            }
        }
    }
}

static void draw_char(volatile uint32_t *fb, uint32_t pitch, int x, int y, char c,
                      uint32_t w, uint32_t h, uint32_t color, int scale)
{
    if (c == ' ')
        return;
    if (c >= '0' && c <= '9')
    {
        draw_glyph(fb, pitch, x, y, font[c - '0'], w, h, color, scale);
        return;
    }
    if (c >= 'A' && c <= 'Z')
    {
        draw_glyph(fb, pitch, x, y, alpha[c - 'A'], w, h, color, scale);
        return;
    }
    if (c >= 'a' && c <= 'z')
    {
        draw_glyph(fb, pitch, x, y, alpha[c - 'a'], w, h, color, scale);
        return;
    }
    for (int sy = 0; sy < 7 * scale; sy++)
        for (int sx = 0; sx < 5 * scale; sx++)
            put_px(fb, pitch, x + sx, y + sy, w, h, color);
}

static int text_x;
static void draw_text(volatile uint32_t *fb, uint32_t pitch, int x, int y, const char *s,
                      uint32_t w, uint32_t h, uint32_t color, int scale)
{
    text_x = x;
    while (*s)
    {
        draw_char(fb, pitch, text_x, y, *s, w, h, color, scale);
        text_x += 6 * scale;
        s++;
    }
}

static void draw_u64(volatile uint32_t *fb, uint32_t pitch, int x, int y, uint64_t val,
                     uint32_t w, uint32_t h, uint32_t color, int scale)
{
    char buf[20];
    int n = 0;
    if (val == 0)
    {
        draw_text(fb, pitch, x, y, "0", w, h, color, scale);
        return;
    }
    while (val > 0 && n < 19)
    {
        buf[n++] = (char)('0' + (val % 10));
        val /= 10;
    }
    int cx = x;
    for (int i = n - 1; i >= 0; i--)
    {
        draw_char(fb, pitch, cx, y, buf[i], w, h, color, scale);
        cx += 6 * scale;
    }
}

__attribute__((noreturn)) void _start(uint64_t fb_base_arg)
{
    struct boot_info *info = (struct boot_info *)0x1F0000;
    volatile uint32_t *fb = (volatile uint32_t *)info->fb_base;
    uint32_t width = info->width;
    uint32_t height = info->height;
    uint32_t pitch = info->pitch;

    if (width == 0 || width > 10000 || height == 0 || height > 10000 || pitch == 0)
    {
        fb = (volatile uint32_t *)fb_base_arg;
        width = 1280;
        height = 800;
        pitch = 1280;
    }

    fill((volatile uint32_t *)fb, pitch, 0, 0, (int)width, (int)height, width, height, COLOR_BG);
    fill((volatile uint32_t *)fb, pitch, 0, 0, (int)width, 70, width, height, COLOR_PANEL);
    draw_text((volatile uint32_t *)fb, pitch, 40, 20, "UTILITIES DEMO", width, height, 0x00FFFFFF, 3);
    fill((volatile uint32_t *)fb, pitch, 0, 70, (int)width, 76, width, height, 0x0000AAAA);

    int lx = 40;
    int vx = 360;
    int scale = 2;
    int y = 120;
    uint64_t ticks = 0;

    // Bouncing ball state (utility 3)
    int bx = 200, by = 400, vx_b = 6, vy_b = 5, radius = 40;
    int area_x1 = 700, area_y1 = 110, area_w = (int)width - 760, area_h = (int)height - 180;

    for (;;)
    {
        // Utility 1: clock
        draw_text(fb, pitch, lx, y, "CLOCK", width, height, COLOR_LABEL, scale);
        y += 26;

        draw_text(fb, pitch, lx, y, "TICKS           ", width, height, COLOR_LABEL, scale);
        draw_u64(fb, pitch, vx, y, ticks, width, height, COLOR_VALUE, scale);
        y += 26;

        uint64_t seconds = ticks / 4;
        uint64_t sec = seconds % 60;
        uint64_t min = (seconds / 60) % 60;
        char timebuf[16];
        int n = 0;
        timebuf[n++] = (char)('0' + min / 10);
        timebuf[n++] = (char)('0' + min % 10);
        timebuf[n++] = ':';
        timebuf[n++] = (char)('0' + sec / 10);
        timebuf[n++] = (char)('0' + sec % 10);
        timebuf[n] = 0;
        draw_text(fb, pitch, lx, y, "TIME (MM:SS)    ", width, height, COLOR_LABEL, scale);
        draw_text(fb, pitch, vx, y, timebuf, width, height, COLOR_VALUE, scale);
        y += 40;

        // Utility 2: palette ramp
        draw_text(fb, pitch, lx, y, "PALETTE RAMP", width, height, COLOR_LABEL, scale);
        y += 26;
        for (int i = 0; i < 16; i++)
        {
            uint32_t v = (uint32_t)(i * 255) / 15;
            uint32_t col = (v << 16) | (v << 8) | v;
            fill(fb, pitch, lx + i * 30, y, lx + i * 30 + 26, y + 34, width, height, col);
        }
        y += 50;

        // Redraw only the clock/palette area once per loop is wasteful but simple;
        // we repaint the panel region each iteration.

        // Utility 3: bouncing ball primitive (right panel)
        fill(fb, pitch, area_x1, area_y1, area_x1 + area_w, area_y1 + area_h, width, height, 0x00080810);
        fill(fb, pitch, area_x1, area_y1, area_x1 + area_w, area_y1 + 3, width, height, COLOR_LABEL);
        fill(fb, pitch, area_x1, area_y1 + area_h - 3, area_x1 + area_w, area_y1 + area_h, width, height, COLOR_LABEL);
        fill(fb, pitch, area_x1, area_y1, area_x1 + 3, area_y1 + area_h, width, height, COLOR_LABEL);
        fill(fb, pitch, area_x1 + area_w - 3, area_y1, area_x1 + area_w, area_y1 + area_h, width, height, COLOR_LABEL);
        draw_text(fb, pitch, area_x1 + 10, area_y1 + 10, "BOUNCING BALL", width, height, COLOR_LABEL, scale);

        // clear old + move + draw
        // Clear whole ball area to box bg each frame
        fill(fb, pitch, area_x1 + 6, area_y1 + 40, area_x1 + area_w - 6, area_y1 + area_h - 6, width, height, 0x00080810);

        draw_circle((volatile uint32_t *)fb, pitch, bx, by, radius, width, height, COLOR_BALL);

        bx += vx_b;
        by += vy_b;
        if (bx - radius <= area_x1 + 6 || bx + radius >= area_x1 + area_w - 6)
            vx_b = -vx_b;
        if (by - radius <= area_y1 + 40 || by + radius >= area_y1 + area_h - 6)
            vy_b = -vy_b;

        ticks++;
        for (volatile unsigned int d = 0; d < 1500000; d++)
            ;
    }

    __builtin_unreachable();
}
