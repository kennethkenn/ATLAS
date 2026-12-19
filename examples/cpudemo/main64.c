// CPU / Register / I/O Ports Demo (64-bit) - NotableAtlasOS Example
// Reads CPUID, control registers, and probes the 8254 PIT / 8259 PIC.
// Displays results on the linear framebuffer.

#include <stdint.h>

struct boot_info
{
    uint64_t fb_base;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
};

#define PORT_PIC1_CMD 0x20
#define PORT_PIT_CMD 0x43
#define PORT_PIT_DATA 0x40
#define PORT_PS2_CMD 0x64

#define COLOR_BG 0x00101018
#define COLOR_PANEL 0x00202038
#define COLOR_TEXT 0x00DDDDDD
#define COLOR_LABEL 0x0000FFAA
#define COLOR_VALUE 0x00FFFFFF

static inline unsigned char inb(unsigned short port)
{
    unsigned char v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}

static inline void outb(unsigned short port, unsigned char val)
{
    __asm__ volatile("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline void cpuid(unsigned int leaf, unsigned int *a, unsigned int *b,
                         unsigned int *c, unsigned int *d)
{
    __asm__ volatile("cpuid" : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d) : "a"(leaf), "c"(0));
}

static inline uint64_t rdtsc(void)
{
    uint32_t lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

static inline void put_px(uint32_t *fb, uint32_t pitch, int x, int y,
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

// Only 0-9, A-F glyphs needed (headline) plus we reuse for all labels.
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

// Limited A-Z alpha for labels.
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
    // fallback: draw nothing (or a block)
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

static void draw_hex64(volatile uint32_t *fb, uint32_t pitch, int x, int y, uint64_t val,
                       uint32_t w, uint32_t h, uint32_t color, int scale)
{
    char buf[17];
    for (int i = 15; i >= 0; i--)
    {
        int nib = (int)((val >> (i * 4)) & 0xF);
        buf[15 - i] = (char)(nib < 10 ? ('0' + nib) : ('A' + nib - 10));
    }
    buf[16] = 0;
    draw_text(fb, pitch, x, y, buf, w, h, color, scale);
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
    draw_text((volatile uint32_t *)fb, pitch, 40, 20, "CPU / REGISTER / IO DEMO", width, height, 0x00FFFFFF, 3);
    fill((volatile uint32_t *)fb, pitch, 0, 70, (int)width, 76, width, height, 0x0000AAAA);

    int y = 110;
    int scale = 2;
    int lx = 40;
    int vx = 340;

    unsigned int a, b, c, d;
    cpuid(0, &a, &b, &c, &d);

    char vendor[13];
    vendor[0] = (char)(b & 0xFF);
    vendor[1] = (char)((b >> 8) & 0xFF);
    vendor[2] = (char)((b >> 16) & 0xFF);
    vendor[3] = (char)((b >> 24) & 0xFF);
    vendor[4] = (char)(d & 0xFF);
    vendor[5] = (char)((d >> 8) & 0xFF);
    vendor[6] = (char)((d >> 16) & 0xFF);
    vendor[7] = (char)((d >> 24) & 0xFF);
    vendor[8] = (char)(c & 0xFF);
    vendor[9] = (char)((c >> 8) & 0xFF);
    vendor[10] = (char)((c >> 16) & 0xFF);
    vendor[11] = (char)((c >> 24) & 0xFF);
    vendor[12] = 0;

    draw_text(fb, pitch, lx, y, "VENDOR          ", width, height, COLOR_LABEL, scale);
    draw_text(fb, pitch, vx, y, vendor, width, height, COLOR_VALUE, scale);
    y += 30;

    draw_text(fb, pitch, lx, y, "MAX CPUID       ", width, height, COLOR_LABEL, scale);
    draw_u64(fb, pitch, vx, y, (uint64_t)a, width, height, COLOR_VALUE, scale);
    y += 30;

    unsigned int a1, b1, c1, d1;
    cpuid(1, &a1, &b1, &c1, &d1);

    unsigned int family = (a1 >> 8) & 0xF;
    unsigned int model = (a1 >> 4) & 0xF;
    unsigned int stepping = a1 & 0xF;

    draw_text(fb, pitch, lx, y, "FAMILY          ", width, height, COLOR_LABEL, scale);
    draw_u64(fb, pitch, vx, y, family, width, height, COLOR_VALUE, scale);
    y += 30;

    draw_text(fb, pitch, lx, y, "MODEL           ", width, height, COLOR_LABEL, scale);
    draw_u64(fb, pitch, vx, y, model, width, height, COLOR_VALUE, scale);
    y += 30;

    draw_text(fb, pitch, lx, y, "STEPPING        ", width, height, COLOR_LABEL, scale);
    draw_u64(fb, pitch, vx, y, stepping, width, height, COLOR_VALUE, scale);
    y += 30;

    // Control registers
    uint64_t cr0, cr3, cr4;
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    __asm__ volatile("mov %%cr3, %0" : "=r"(cr3));
    __asm__ volatile("mov %%cr4, %0" : "=r"(cr4));

    draw_text(fb, pitch, lx, y, "CR0             ", width, height, COLOR_LABEL, scale);
    draw_hex64(fb, pitch, vx, y, cr0, width, height, COLOR_VALUE, scale);
    y += 30;

    draw_text(fb, pitch, lx, y, "CR3 (PDBR)      ", width, height, COLOR_LABEL, scale);
    draw_hex64(fb, pitch, vx, y, cr3, width, height, COLOR_VALUE, scale);
    y += 30;

    draw_text(fb, pitch, lx, y, "CR4             ", width, height, COLOR_LABEL, scale);
    draw_hex64(fb, pitch, vx, y, cr4, width, height, COLOR_VALUE, scale);
    y += 30;

    // TSC delta
    uint64_t t1 = rdtsc();
    for (volatile int i = 0; i < 100000; i++)
        ;
    uint64_t t2 = rdtsc();

    draw_text(fb, pitch, lx, y, "RDTSC DELTA     ", width, height, COLOR_LABEL, scale);
    draw_u64(fb, pitch, vx, y, (t2 - t1), width, height, COLOR_VALUE, scale);
    y += 50;

    // Separator
    fill((volatile uint32_t *)fb, pitch, lx, y, (int)width - 40, y + 2, width, height, 0x00333333);
    y += 20;

    draw_text(fb, pitch, lx, y, "IO PORTS", width, height, COLOR_LABEL, scale);
    y += 34;

    unsigned char pic = inb(PORT_PIC1_CMD);
    unsigned char ps2 = inb(PORT_PS2_CMD);

    draw_text(fb, pitch, lx, y, "PIC1 CMD 0x20   ", width, height, COLOR_LABEL, scale);
    draw_text(fb, pitch, vx, y, "0x", width, height, COLOR_VALUE, scale);
    draw_char(fb, pitch, vx + 2 * 6 * scale, y, "0123456789ABCDEF"[(pic >> 4) & 0xF], width, height, COLOR_VALUE, scale);
    draw_char(fb, pitch, vx + 3 * 6 * scale, y, "0123456789ABCDEF"[pic & 0xF], width, height, COLOR_VALUE, scale);
    y += 30;

    draw_text(fb, pitch, lx, y, "PS2 STA 0x64    ", width, height, COLOR_LABEL, scale);
    draw_text(fb, pitch, vx, y, "0x", width, height, COLOR_VALUE, scale);
    draw_char(fb, pitch, vx + 2 * 6 * scale, y, "0123456789ABCDEF"[(ps2 >> 4) & 0xF], width, height, COLOR_VALUE, scale);
    draw_char(fb, pitch, vx + 3 * 6 * scale, y, "0123456789ABCDEF"[ps2 & 0xF], width, height, COLOR_VALUE, scale);
    y += 30;

    // 8254 PIT latch
    outb(PORT_PIT_CMD, 0x00);
    unsigned char lo = inb(PORT_PIT_DATA);
    unsigned char hi = inb(PORT_PIT_DATA);
    uint32_t count = lo | (hi << 8);

    draw_text(fb, pitch, lx, y, "PIT COUNT 0     ", width, height, COLOR_LABEL, scale);
    draw_u64(fb, pitch, vx, y, count, width, height, COLOR_VALUE, scale);
    y += 30;

    // Drain / show drift of PIT count over time
    outb(PORT_PIT_CMD, 0x00);
    lo = inb(PORT_PIT_DATA);
    hi = inb(PORT_PIT_DATA);
    uint32_t count2 = lo | (hi << 8);

    draw_text(fb, pitch, lx, y, "PIT DRIFT       ", width, height, COLOR_LABEL, scale);
    draw_u64(fb, pitch, vx, y, (count > count2) ? (count - count2) : 0, width, height, COLOR_VALUE, scale);
    y += 30;

    // Pause forever (interrupts off by default after jump in many cases)
    for (;;)
    {
        __asm__ volatile("hlt");
    }

    __builtin_unreachable();
}
