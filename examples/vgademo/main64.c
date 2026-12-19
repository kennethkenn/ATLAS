// VGA Text Interactive Demo (64-bit) - NotableAtlasOS Example
// Framebuffer version. Renders a scrolling terminal-style feed with a
// blinking caret, a color/brightness bar, and an ANSI-ish palette swatch.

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
#define COLOR_CARET 0x00FFFFFF
#define COLOR_BAR_BG 0x00000000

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

// 5x7 font (first 15 glyphs). Each glyph is 7 rows of 5 bits.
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

static void draw_char(uint32_t *fb, uint32_t pitch, int x, int y, char c,
                      uint32_t w, uint32_t h, uint32_t color, int scale)
{
    unsigned idx = (unsigned char)c & 0x0F;
    for (int row = 0; row < 7; row++)
    {
        uint8_t bits = font[idx][row];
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

static void draw_text(uint32_t *fb, uint32_t pitch, int x, int y, const char *s,
                      uint32_t w, uint32_t h, uint32_t color, int scale)
{
    while (*s)
    {
        draw_char(fb, pitch, x, y, *s, w, h, color, scale);
        x += 6 * scale;
        s++;
    }
}

static void draw_hex(uint32_t *fb, uint32_t pitch, int x, int y, uint32_t val,
                     uint32_t w, uint32_t h, uint32_t color, int scale)
{
    char buf[9];
    for (int i = 7; i >= 0; i--)
    {
        int nib = (val >> (i * 4)) & 0xF;
        buf[7 - i] = (char)(nib < 10 ? ('0' + nib) : ('A' + nib - 10));
    }
    buf[8] = 0;
    draw_text(fb, pitch, x, y, buf, w, h, color, scale);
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

    fill((uint32_t *)fb, pitch, 0, 0, (int)width, (int)height, width, height, COLOR_BG);

    // Title banner
    fill((uint32_t *)fb, pitch, 0, 0, (int)width, 70, width, height, COLOR_PANEL);
    draw_text((uint32_t *)fb, pitch, 40, 18, "VGA TEXT DEMO (64-bit)", width, height, 0x00FFFFFF, 3);
    fill((uint32_t *)fb, pitch, 0, 70, (int)width, 76, width, height, 0x0000AAAA);

    // Left panel: brightness bar + palette
    draw_text((uint32_t *)fb, pitch, 40, 110, "Brightness scale", width, height, 0x00FFFFAA, 2);
    for (int i = 0; i < 16; i++)
    {
        uint32_t v = (uint32_t)(i * 255) / 15;
        uint32_t col = (v << 16) | (v << 8) | v;
        fill((uint32_t *)fb, pitch, 40 + i * 22, 150, 40 + i * 22 + 18, 190, width, height, col);
    }

    draw_text((uint32_t *)fb, pitch, 40, 230, "Palette", width, height, 0x00FFFFAA, 2);
    static const uint32_t palette[8] = {
        0x00FF0000, 0x0000FF00, 0x000000FF, 0x00FFFF00,
        0x00FF00FF, 0x0000FFFF, 0x00FFFFFF, 0x00FFA500};
    for (int i = 0; i < 8; i++)
    {
        fill((uint32_t *)fb, pitch, 40 + i * 45, 270, 40 + i * 45 + 38, 310, width, height, palette[i]);
    }

    // Right panel: scrolling feed
    int feed_x = 620;
    int line_h = 26;
    int feed_top = 150;
    int feed_lines = 20;
    char lines[20][16];
    int line_index = 0;
    int line_count = 0;
    int counter = 0;
    int caret = 0;

    draw_text((uint32_t *)fb, pitch, feed_x, 110, "Scrolling feed", width, height, 0x00FFFFAA, 2);

    for (;;)
    {
        // Build next line: "line <hex>"
        char *dst = lines[line_index];
        const char *tag = "line";
        int k = 0;
        while (tag[k])
            dst[k++] = tag[k];
        dst[k++] = ' ';
        // two hex digits
        int h = (counter >> 4) & 0xF;
        int l = counter & 0xF;
        dst[k++] = (char)(h < 10 ? '0' + h : 'A' + h - 10);
        dst[k++] = (char)(l < 10 ? '0' + l : 'A' + l - 10);
        dst[k] = 0;
        line_count++;
        if (line_count > feed_lines)
            line_count = feed_lines;
        line_index = (line_index + 1) % feed_lines;
        counter++;

        // Render visible lines (oldest at top). We keep a simple approach:
        // show last `feed_lines` lines, ordered oldest->newest.
        for (int j = 0; j < feed_lines; j++)
        {
            int src = (line_index + j) % feed_lines;
            // clear line bg
            fill((uint32_t *)fb, pitch, feed_x, feed_top + j * line_h,
                 feed_x + 500, feed_top + j * line_h + line_h - 4, width, height, 0x00181828);
        }
        // Draw the actual lines oldest->newest
        int start = line_count - feed_lines;
        if (start < 0)
            start = 0;
        for (int j = 0; j < line_count; j++)
        {
            int idx = (line_index - line_count + j + 2 * feed_lines) % feed_lines;
            if (idx < 0)
                idx += feed_lines;
            draw_text((uint32_t *)fb, pitch, feed_x, feed_top + j * line_h,
                      lines[idx], width, height, 0x00CCFFCC, 1);
        }

        // Blinking caret under the feed
        caret = !caret;
        fill((uint32_t *)fb, pitch, feed_x, feed_top + feed_lines * line_h,
             feed_x + 60, feed_top + feed_lines * line_h + 8, width, height,
             caret ? COLOR_CARET : COLOR_BG);

        // Bottom status bar with live hex counter
        fill((uint32_t *)fb, pitch, 0, (int)height - 50, (int)width, (int)height, width, height, COLOR_PANEL);
        draw_text((uint32_t *)fb, pitch, 40, (int)height - 34, "frames:", width, height, 0x00FFFFFF, 2);
        draw_hex((uint32_t *)fb, pitch, 180, (int)height - 34, (uint32_t)counter, width, height, 0x00FFFF55, 2);

        for (volatile unsigned int d = 0; d < 3000000; d++)
            ;
    }

    __builtin_unreachable();
}
