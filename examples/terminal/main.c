// Simple Terminal / Typing Demo - NotableAtlasOS Example
// 32-bit standalone kernel. Reads the PS/2 keyboard via port I/O and
// echoes typed characters into a VGA text "terminal" with a moving caret.

#define FBUF ((volatile unsigned char *)0xB8000)
#define COLS 80
#define ROWS 25

#define PORT_DATA  0x60
#define PORT_STATUS 0x64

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

static inline int kbd_can_read(void)
{
    return (inb(PORT_STATUS) & 0x01) != 0;
}

// US scancode set 1 -> ASCII (only printable + backspace/enter handled)
static const char scancode_ascii[128] = {
    0, 27, '1','2','3','4','5','6','7','8','9','0','-','=','\b','\t',
    'q','w','e','r','t','y','u','i','o','p','[',']','\n',0,
    'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\',
    'z','x','c','v','b','n','m',',','.','/',0,'*',0,' ',
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    '7','8','9','-','4','5','6','+','1','2','3','0','.'
};

static int kbd_getchar(void)
{
    static int shift = 0;
    int sc = inb(PORT_DATA);
    int release = (sc & 0x80) != 0;
    sc &= 0x7F;

    if (sc == 0x2A || sc == 0x36) { shift = 1; return 0; }
    if (sc == 0xAA || sc == 0xB6) { shift = 0; return 0; }
    if (release || sc == 0 || sc >= 128) return 0;

    char c = scancode_ascii[sc];
    if (shift && c >= 'a' && c <= 'z') return c - 32;
    return c;
}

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

static void vga_hide_caret(void)
{
    for (int c = 0; c < COLS; c++) {
        int idx = (ROWS - 1) * COLS * 2 + c * 2;
        if (FBUF[idx] == '_') FBUF[idx] = ' ';
    }
}

void _start(void)
{
    vga_clear(0x00);
    vga_text(0, 0, "==================================================================================", 0x07);
    vga_text(1, 2, "SIMPLE TERMINAL DEMO", 0x1F);
    vga_text(2, 2, "Type on the keyboard - text echoes below. Use backspace to erase.", 0x07);
    vga_text(3, 2, "The bottom line is your input buffer with a blinking caret.", 0x07);
    vga_text(4, 0, "==================================================================================", 0x07);

    char buffer[COLS];
    int len = 0;

    while (1)
    {
        // Flush any pending keys (so holding a key scrolls fast)
        int got = 0;
        while (kbd_can_read() && got < 64) {
            int c = kbd_getchar();
            if (c == 0) continue;
            got++;

            if (c == '\n') {
                // "execute": scroll the line up into the history then clear
                vga_hide_caret();
                for (int r = 5; r < ROWS - 1; r++) {
                    for (int cc = 0; cc < COLS; cc++) {
                        int src = ((r + 1) * COLS + cc) * 2;
                        int dst = (r * COLS + cc) * 2;
                        FBUF[dst] = FBUF[src];
                        FBUF[dst + 1] = FBUF[src + 1];
                    }
                }
                for (int cc = 0; cc < COLS; cc++) {
                    int idx = ((ROWS - 1) * COLS + cc) * 2;
                    FBUF[idx] = ' ';
                    FBUF[idx + 1] = 0x07;
                }
                len = 0;
            }
            else if (c == '\b') {
                if (len > 0) len--;
            }
            else if (len < COLS - 1) {
                buffer[len++] = c;
            }
        }

        // Draw the current buffer
        for (int c = 0; c < len; c++)
            vga_put(ROWS - 1, c, buffer[c], 0x0F);
        for (int c = len; c < COLS; c++)
            vga_put(ROWS - 1, c, ' ', 0x0F);

        // Blinking caret
        static int blink = 0;
        blink = !blink;
        vga_put(ROWS - 1, len, blink ? '_' : ' ', 0x0F);

        for (volatile unsigned int d = 0; d < 200000; d++);
    }
}
