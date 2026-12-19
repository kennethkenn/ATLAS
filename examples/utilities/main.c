// Utility Kernels Demo - NotableAtlasOS Example
// 32-bit standalone kernel showcasing a few simple utility functions:
//   1) A software clock / tick counter
//   2) A color palette ramp
//   3) Simple pixel/block drawing primitives on the VGA text buffer

#define FBUF ((volatile unsigned char *)0xB8000)
#define COLS 80
#define ROWS 25

static void vga_clear(unsigned char attr)
{
    for (int i = 0; i < COLS * ROWS * 2; i += 2)
    {
        FBUF[i] = ' ';
        FBUF[i + 1] = attr;
    }
}

static void vga_put(int row, int col, char c, unsigned char attr)
{
    if (row < 0 || row >= ROWS || col < 0 || col >= COLS)
        return;
    int idx = (row * COLS + col) * 2;
    FBUF[idx] = (unsigned char)c;
    FBUF[idx + 1] = attr;
}

static void vga_text(int row, int col, const char *s, unsigned char attr)
{
    while (*s)
    {
        vga_put(row, col, *s, attr);
        s++;
        col++;
    }
}

static void vga_decimal(int row, int col, unsigned int val, unsigned char attr)
{
    char buf[20];
    int n = 0;
    if (val == 0)
    {
        vga_put(row, col, '0', attr);
        return;
    }
    while (val > 0 && n < 19)
    {
        buf[n++] = (char)('0' + (val % 10));
        val /= 10;
    }
    for (int i = n - 1; i >= 0; i--)
        vga_put(row, col++, buf[i], attr);
}

static void vga_hex32(int row, int col, unsigned int val, unsigned char attr)
{
    const char *hx = "0123456789ABCDEF";
    for (int i = 0; i < 8; i++)
        vga_put(row, col + i, hx[(val >> ((7 - i) * 4)) & 0xF], attr);
}

// Utility 3: pixel/block primitives on the text buffer (a "sprite" made of blocks)
static void draw_block_sprite(int row, int col, unsigned char attr)
{
    static const char sprite[3][3] = {
        {0xDB, 0xDB, 0xDB},
        {0xDB, ' ', 0xDB},
        {0xDB, 0xDB, 0xDB}};
    for (int y = 0; y < 3; y++)
        for (int x = 0; x < 3; x++)
            vga_put(row + y, col + x, sprite[y][x], attr);
}

void _start(void)
{
    vga_clear(0x00);
    vga_text(0, 0, "================================================================================", 0x07);
    vga_text(1, 2, "UTILITY KERNELS DEMO (clock / palette / pixels)", 0x1F);
    vga_text(2, 0, "================================================================================", 0x07);

    int ticks = 0;

    while (1)
    {
        // --- Utility 1: software clock / tick counter ---
        vga_text(4, 2, "Clock (ticks)  : ", 0x0A);
        vga_decimal(4, 18, (unsigned int)ticks, 0x0F);

        // Derby a fake seconds counter (ticks / 4 because of the delay below ~250ms)
        unsigned int seconds = (unsigned int)ticks / 4;
        unsigned int sec = seconds % 60;
        unsigned int min = (seconds / 60) % 60;
        vga_text(5, 2, "Time (MM:SS)   : ", 0x0A);
        char hh[3] = {(char)('0' + min / 10), (char)('0' + min % 10), 0};
        vga_text(5, 18, hh, 0x0F);
        vga_text(5, 20, ":", 0x0F);
        char ss[3] = {(char)('0' + sec / 10), (char)('0' + sec % 10), 0};
        vga_text(5, 21, ss, 0x0F);

        // --- Utility 2: color palette ramp (16 colors) ---
        vga_text(8, 2, "Palette ramp   : ", 0x0A);
        for (int i = 0; i < 16; i++)
            vga_put(8, 18 + i, 0xDB, (unsigned char)(0x00 | i));

        // --- Utility 3: pixel block sprite animation ---
        vga_text(11, 2, "Sprite wander  : ", 0x0A);
        int sx = 18 + (int)((ticks / 2) % 40);
        // clear old
        for (int r = 12; r <= 14; r++)
            for (int c = 18; c < 60; c++)
                vga_put(r, c, ' ', 0x00);
        draw_block_sprite(12, sx, 0x1E);

        // Hex dump of tick count as a second utility display
        vga_text(17, 2, "Tick (hex)     : ", 0x0A);
        vga_hex32(17, 18, (unsigned int)ticks, 0x0F);

        // --- Utility 4: memory probe primitive ---
        // Read a word from a known address and show it (the VGA pointer area)
        unsigned int vga_cursor = *(volatile unsigned int *)0x463;
        vga_text(19, 2, "0x463 cursor    : ", 0x0A);
        vga_hex32(19, 18, vga_cursor, 0x0F);

        ticks++;
        for (volatile unsigned int d = 0; d < 4000000; d++)
            ;
    }
}
