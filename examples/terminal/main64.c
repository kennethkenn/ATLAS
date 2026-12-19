// Simple Terminal / Typing Demo (64-bit) - NotableAtlasOS Example
// Framebuffer terminal that reads the PS/2 keyboard and echoes typed text
// with a blinking caret and a printable-character font.

#include <stdint.h>

struct boot_info
{
    uint64_t fb_base;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
};

#define PORT_DATA 0x60
#define PORT_STATUS 0x64

#define COLOR_BG 0x00101018
#define COLOR_PANEL 0x00202038
#define COLOR_TEXT 0x00DDDDDD
#define COLOR_CARET 0x00FFFFFF
#define COLOR_PROMPT 0x00FFFF55

static inline unsigned char inb(unsigned short port)
{
    unsigned char v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}

static inline int kbd_can_read(void)
{
    return (inb(PORT_STATUS) & 0x01) != 0;
}

static const char scancode_ascii[128] = {
    0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b', '\t',
    'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n', 0,
    'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0, '\\',
    'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0, '*', 0, ' ',
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    '7', '8', '9', '-', '4', '5', '6', '+', '1', '2', '3', '0', '.'};

static int kbd_getchar(void)
{
    static int shift = 0;
    int sc = inb(PORT_DATA);
    int release = (sc & 0x80) != 0;
    sc &= 0x7F;

    if (sc == 0x2A || sc == 0x36)
    {
        shift = 1;
        return 0;
    }
    if (sc == 0xAA || sc == 0xB6)
    {
        shift = 0;
        return 0;
    }
    if (release || sc == 0 || sc >= 128)
        return 0;

    char c = scancode_ascii[sc];
    if (shift && c >= 'a' && c <= 'z')
        return c - 32;
    return c;
}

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

static const uint8_t font[95 * 7] = {
    // space (idx 0 = ' ')
    0, 0, 0, 0, 0, 0, 0,
    // '!'
    0x04, 0x04, 0x04, 0x04, 0x04, 0, 0x04,
    // '"'
    0x0A, 0x0A, 0x0A, 0, 0, 0, 0,
    // '#'
    0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0, 0,
    // '$'
    0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04,
    // '%'
    0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03,
    // '&'
    0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D,
    // '\''
    0x04, 0x04, 0x08, 0, 0, 0, 0,
    // '('
    0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02,
    // ')'
    0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08,
    // '*'
    0, 0x04, 0x15, 0x0E, 0x15, 0x04, 0,
    // '+'
    0, 0x04, 0x04, 0x1F, 0x04, 0x04, 0,
    // ','
    0, 0, 0, 0, 0, 0x04, 0x08,
    // '-'
    0, 0, 0, 0x1F, 0, 0, 0,
    // '.'
    0, 0, 0, 0, 0, 0x0C, 0x0C,
    // '/'
    0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10,
    // '0'
    0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E,
    // '1'
    0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E,
    // '2'
    0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F,
    // '3'
    0x0E, 0x11, 0x01, 0x0E, 0x01, 0x11, 0x0E,
    // '4'
    0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02,
    // '5'
    0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E,
    // '6'
    0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E,
    // '7'
    0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08,
    // '8'
    0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E,
    // '9'
    0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E,
    // ':'
    0, 0x0C, 0x0C, 0, 0x0C, 0x0C, 0,
    // ';'
    0, 0x0C, 0x0C, 0, 0x0C, 0x04, 0x08,
    // '<'
    0x01, 0x02, 0x04, 0x08, 0x04, 0x02, 0x01,
    // '='
    0, 0, 0x1F, 0, 0x1F, 0, 0,
    // '>'
    0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10,
    // '?'
    0x0E, 0x11, 0x01, 0x02, 0x04, 0, 0x04,
    // '@'
    0x0E, 0x11, 0x17, 0x15, 0x15, 0x0F, 0x01,
    // 'A'
    0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11,
    // 'B'
    0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E,
    // 'C'
    0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E,
    // 'D'
    0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E,
    // 'E'
    0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F,
    // 'F'
    0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10,
    // 'G'
    0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F,
    // 'H'
    0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11,
    // 'I'
    0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E,
    // 'J'
    0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C,
    // 'K'
    0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11,
    // 'L'
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F,
    // 'M'
    0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11,
    // 'N'
    0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11,
    // 'O'
    0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E,
    // 'P'
    0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10,
    // 'Q'
    0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D,
    // 'R'
    0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11,
    // 'S'
    0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E,
    // 'T'
    0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04,
    // 'U'
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E,
    // 'V'
    0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04,
    // 'W'
    0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A,
    // 'X'
    0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11,
    // 'Y'
    0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04,
    // 'Z'
    0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F,
    // '['
    0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E,
    // '\'
    0x10, 0x08, 0x08, 0x04, 0x02, 0x02, 0x01,
    // ']'
    0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E,
    // '^'
    0x04, 0x0A, 0x11, 0, 0, 0, 0,
    // '_'
    0, 0, 0, 0, 0, 0, 0x1F,
    // '`'
    0x08, 0x04, 0x02, 0, 0, 0, 0,
    // 'a'
    0, 0, 0x0E, 0x01, 0x0F, 0x11, 0x0F,
    // 'b'
    0x10, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x1E,
    // 'c'
    0, 0, 0x0E, 0x10, 0x10, 0x10, 0x0E,
    // 'd'
    0x01, 0x01, 0x0F, 0x11, 0x11, 0x11, 0x0F,
    // 'e'
    0, 0, 0x0E, 0x11, 0x1F, 0x10, 0x0E,
    // 'f'
    0x06, 0x09, 0x08, 0x1C, 0x08, 0x08, 0x08,
    // 'g'
    0, 0, 0x0F, 0x11, 0x11, 0x0F, 0x01,
    // 'h'
    0x10, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x11,
    // 'i'
    0x04, 0, 0x0C, 0x04, 0x04, 0x04, 0x0E,
    // 'j'
    0x07, 0, 0x06, 0x02, 0x02, 0x02, 0x0C,
    // 'k'
    0x10, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11,
    // 'l'
    0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E,
    // 'm'
    0, 0, 0x1A, 0x15, 0x15, 0x11, 0x11,
    // 'n'
    0, 0, 0x1E, 0x11, 0x11, 0x11, 0x11,
    // 'o'
    0, 0, 0x0E, 0x11, 0x11, 0x11, 0x0E,
    // 'p'
    0, 0, 0x1E, 0x11, 0x11, 0x1E, 0x10,
    // 'q'
    0, 0, 0x0F, 0x11, 0x11, 0x0F, 0x01,
    // 'r'
    0, 0, 0x16, 0x19, 0x10, 0x10, 0x10,
    // 's'
    0, 0, 0x0F, 0x10, 0x0E, 0x01, 0x1E,
    // 't'
    0x08, 0x08, 0x1C, 0x08, 0x08, 0x09, 0x06,
    // 'u'
    0, 0, 0x11, 0x11, 0x11, 0x11, 0x0F,
    // 'v'
    0, 0, 0x11, 0x11, 0x11, 0x0A, 0x04,
    // 'w'
    0, 0, 0x11, 0x11, 0x15, 0x15, 0x0A,
    // 'x'
    0, 0, 0x11, 0x0A, 0x04, 0x0A, 0x11,
    // 'y'
    0, 0, 0x11, 0x11, 0x11, 0x0F, 0x01,
    // 'z'
    0, 0, 0x1F, 0x02, 0x04, 0x08, 0x1F,
    // '{'
    0x02, 0x04, 0x04, 0x08, 0x04, 0x04, 0x02,
    // '|'
    0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04,
    // '}'
    0x08, 0x04, 0x04, 0x02, 0x04, 0x04, 0x08,
    // '~'
    0x0C, 0x12, 0x12, 0, 0, 0, 0,
    // 0x7f DEL
    0, 0, 0, 0, 0, 0, 0};

static void draw_char(volatile uint32_t *fb, uint32_t pitch, int x, int y, char c,
                      uint32_t w, uint32_t h, uint32_t color, int scale)
{
    int idx = (int)(unsigned char)c - 0x20;
    if (idx < 0 || idx > 94)
        return;
    const uint8_t *glyph = &font[idx * 7];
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

static void draw_text(volatile uint32_t *fb, uint32_t pitch, int x, int y, const char *s,
                      uint32_t w, uint32_t h, uint32_t color, int scale)
{
    while (*s)
    {
        if (*s == '\n')
        {
            y += 8 * scale;
            x = 0;
            s++;
            continue;
        }
        draw_char(fb, pitch, x, y, *s, w, h, color, scale);
        x += 6 * scale;
        s++;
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
    draw_text((volatile uint32_t *)fb, pitch, 40, 20, "SIMPLE TERMINAL DEMO (64-bit)", width, height, 0x00FFFFFF, 3);
    fill((volatile uint32_t *)fb, pitch, 0, 70, (int)width, 76, width, height, 0x0000AAAA);

    draw_text((volatile uint32_t *)fb, pitch, 40, 110, "Type on the keyboard - text echoes in the box below.", width, height, COLOR_TEXT, 2);
    draw_text((volatile uint32_t *)fb, pitch, 40, 140, "Enter scrolls the line up; backspace erases.", width, height, COLOR_TEXT, 2);

    // Terminal box
    int box_x = 40;
    int box_y = 190;
    int box_w = (int)width - 80;
    int box_h = (int)height - 240;
    fill((volatile uint32_t *)fb, pitch, box_x, box_y, box_x + box_w, box_y + box_h, width, height, 0x00080810);
    // border
    fill((volatile uint32_t *)fb, pitch, box_x, box_y, box_x + box_w, box_y + 3, width, height, COLOR_PROMPT);
    fill((volatile uint32_t *)fb, pitch, box_x, box_y + box_h - 3, box_x + box_w, box_y + box_h, width, height, COLOR_PROMPT);
    fill((volatile uint32_t *)fb, pitch, box_x, box_y, box_x + 3, box_y + box_h, width, height, COLOR_PROMPT);
    fill((volatile uint32_t *)fb, pitch, box_x + box_w - 3, box_y, box_x + box_w, box_y + box_h, width, height, COLOR_PROMPT);

    char buffer[128];
    int len = 0;
    int input = 1;
    int scale = 2;

    for (;;)
    {
        int got = 0;
        while (kbd_can_read() && got < 64)
        {
            int c = kbd_getchar();
            if (c == 0)
                continue;
            got++;

            if (c == '\n')
            {
                // Commit the line into the fake terminal display then reset.
                // We just redraw a "history" heading; simplest is to echo next.
                draw_text((uint32_t *)fb, pitch, box_x + 20, box_y + 140,
                          "> (execute) line committed", width, height, 0x0000FFFF, scale);
                len = 0;
            }
            else if (c == '\b')
            {
                if (len > 0)
                    len--;
            }
            else if (len < 120)
            {
                buffer[len++] = (char)c;
            }
        }

        // Redraw input line area
        fill((volatile uint32_t *)fb, pitch, box_x + 8, box_y + box_h - 40, box_x + box_w - 8, box_y + box_h - 8, width, height, 0x00080810);
        draw_text((volatile uint32_t *)fb, pitch, box_x + 12, box_y + box_h - 34, "> ", width, height, COLOR_PROMPT, scale);

        // Draw buffer chars one by one (so we control cursor)
        buffer[len] = 0;
        static char prev[129];
        for (int i = 0; i < len; i++)
            prev[i] = buffer[i];
        prev[len] = 0;
        draw_text((volatile uint32_t *)fb, pitch, box_x + 12 + 6 * 2 * scale, box_y + box_h - 34,
                  prev, width, height, COLOR_TEXT, scale);

        static int caret = 0;
        caret = !caret;
        if (caret)
        {
            fill((volatile uint32_t *)fb, pitch,
                 box_x + 12 + (6 * (len + 2)) * scale, box_y + box_h - 34,
                 box_x + 12 + (6 * (len + 3)) * scale, box_y + box_h - 34 + 8 * scale,
                 width, height, COLOR_CARET);
        }

        // IO debounce delay
        for (volatile unsigned int d = 0; d < 200000; d++)
            ;
    }

    __builtin_unreachable();
}
