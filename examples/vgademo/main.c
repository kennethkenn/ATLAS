// VGA Text Interactive Demo - NotableAtlasOS Example
// 32-bit standalone kernel using the VGA text buffer at 0xB8000.
// Demonstrates: colored banner, a debug grid, scrolling lines, and
// a blinking caret to show a simple interactive feel.

#define FBUF ((volatile unsigned char *)0xB8000)
#define COLS 80
#define ROWS 25

static void vga_clear(unsigned char attr)
{
    for (int i = 0; i < COLS * ROWS * 2; i += 2) {
        FBUF[i] = ' ';
        FBUF[i + 1] = attr;
    }
}

static void vga_put(int row, int col, char c, unsigned char attr)
{
    if (row < 0 || row >= ROWS || col < 0 || col >= COLS) return;
    int idx = (row * COLS + col) * 2;
    FBUF[idx] = (unsigned char)c;
    FBUF[idx + 1] = attr;
}

static void vga_text(int row, int col, const char *s, unsigned char attr)
{
    while (*s) {
        vga_put(row, col, *s, attr);
        s++;
        col++;
    }
}

static void vga_fill_row(int row, char c, unsigned char attr)
{
    for (int col = 0; col < COLS; col++)
        vga_put(row, col, c, attr);
}

void _start(void)
{
    vga_clear(0x00);

    // Banner using block characters + bright colors
    vga_fill_row(0, 0xDB, 0x70); // dark gray blocks for a title bar
    vga_text(0, 2, "  ** VGA TEXT DEMO **  ", 0x1F); // blue bg, white text
    vga_fill_row(1, '=', 0x07);

    // A small "HUD" grid showing a running counter (hex)
    vga_text(2, 2, "Counter:", 0x0A);
    const char digits[] = "0123456789ABCDEF";
    // We'll blit the counter in the loop.

    // Scrolling region: print colored guide lines
    static const struct { const char *label; unsigned char attr; } samples[] = {
        {"Red channel     ", 0x0C},
        {"Green channel   ", 0x0A},
        {"Blue channel    ", 0x09},
        {"Yellow channel  ", 0x0E},
        {"Magenta channel ", 0x0D},
        {"Cyan channel    ", 0x0B},
        {"White channel   ", 0x0F},
    };
    int sample_count = sizeof(samples) / sizeof(samples[0]);

    vga_text(3, 2, "Color wheel (press keys to change brightness)", 0x07);
    vga_text(4, 2, "Scrolling feed (auto):", 0x07);

    // Start scrolling feed from row 6
    int scroll_top = 6;
    int scroll_bottom = 23;
    int brightness = 0x0;
    int counter = 0;
    int feed_line = scroll_top;

    while (1)
    {
        // Update HUD counter (4 hex digits at cols 12..15)
        int val = counter & 0xFFFF;
        for (int i = 0; i < 4; i++) {
            int nib = (val >> ((3 - i) * 4)) & 0xF;
            vga_put(2, 12 + i, digits[nib], 0x0F);
        }

        // Color wheel: re-paint sample rows with current brightness
        for (int i = 0; i < sample_count && 0; i++) {
            // (reserved for interactive keys; not active in auto mode)
        }

        // Draw brightness bar
        unsigned char base = (unsigned char)(brightness << 4);
        for (int i = 0; i < 16; i++) {
            unsigned char attr = (unsigned char)(base | (i & 0x0F));
            vga_put(4, 41 + i, 0xDB, attr);
        }

        // Auto scroll: push a new timestamped-ish line
        static const char *feed[] = {
            "tick", "heartbeat", "frame", "pulse", "tock", "blink"
        };
        int fi = (counter >> 2) % 6;
        char line[16];
        int n = 0;
        const char *f = feed[fi];
        while (f[n]) { line[n] = f[n]; n++; }
        line[n++] = ' ';
        line[n++] = digits[(counter >> 8) & 0xF];
        line[n++] = digits[(counter >> 4) & 0xF];
        line[n++] = digits[counter & 0xF];
        line[n] = 0;

        vga_text(feed_line, 2, line, 0x07);

        // scroll up
        if (feed_line == scroll_bottom) {
            for (int r = scroll_top; r < scroll_bottom; r++) {
                for (int c = 0; c < COLS; c++) {
                    int src = ((r + 1) * COLS + c) * 2;
                    int dst = (r * COLS + c) * 2;
                    FBUF[dst] = FBUF[src];
                    FBUF[dst + 1] = FBUF[src + 1];
                }
            }
            vga_fill_row(scroll_bottom, ' ', 0x07);
        } else {
            feed_line++;
        }

        // Blinking caret to add interactivity
        static int blink = 0;
        blink = !blink;
        int caret = feed_line;
        if (caret > scroll_bottom) caret = scroll_bottom;
        vga_put(caret, 2, blink ? '_' : ' ', 0x0F);

        // Advance counter with a delay (rough ~0.25s each)
        counter++;
        for (volatile unsigned int d = 0; d < 4000000; d++);
    }
}
