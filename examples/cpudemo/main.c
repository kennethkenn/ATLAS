// CPU / Register / I/O Ports Demo - NotableAtlasOS Example
// 32-bit standalone kernel. Reads CPUID, GDT/IDTR, a few general-purpose
// registers, and probes the 8254 PIT / 8259 PIC to show system info.

#define FBUF ((volatile unsigned char *)0xB8000)
#define COLS 80
#define ROWS 25

#define PORT_PIC1_CMD 0x20
#define PORT_PIT_CMD 0x43
#define PORT_PIT_DATA 0x40
#define PORT_PS2_CMD 0x64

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

static void vga_hex32(int row, int col, unsigned int val, unsigned char attr)
{
    const char *hex = "0123456789ABCDEF";
    for (int i = 0; i < 8; i++)
    {
        unsigned int nib = (val >> ((7 - i) * 4)) & 0xF;
        vga_put(row, col + i, hex[nib], attr);
    }
}

static void vga_decimal(int row, int col, unsigned int val, unsigned char attr)
{
    // Store digits reversed, print them back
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

void _start(void)
{
    vga_clear(0x00);
    vga_text(0, 0, "==================================================================================", 0x07);
    vga_text(1, 2, "CPU / REGISTER / I/O DEMO", 0x1F);
    vga_text(2, 0, "==================================================================================", 0x07);

    // --- CPUID vendor string (leaf 0) ---
    unsigned int a = 0, b = 0, c = 0, d = 0;
    char vendor[13];
    cpuid(0, &a, &b, &c, &d);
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

    vga_text(3, 2, "Vendor      : ", 0x0A);
    vga_text(3, 16, vendor, 0x0F);

    unsigned int max_leaf = a;
    vga_text(4, 2, "Max CPUID   : ", 0x0A);
    vga_decimal(4, 16, max_leaf, 0x0F);

    // --- CPUID leaf 1: stepping/model/family + features ---
    unsigned int a1 = 0, b1 = 0, c1 = 0, d1 = 0;
    cpuid(1, &a1, &b1, &c1, &d1);

    unsigned int stepping = a1 & 0xF;
    unsigned int model = (a1 >> 4) & 0xF;
    unsigned int family = (a1 >> 8) & 0xF;
    vga_text(5, 2, "Family      : ", 0x0A);
    vga_decimal(5, 16, family, 0x0F);
    vga_text(6, 2, "Model       : ", 0x0A);
    vga_decimal(6, 16, model, 0x0F);
    vga_text(7, 2, "Stepping    : ", 0x0A);
    vga_decimal(7, 16, stepping, 0x0F);

    // Feature flags (EDX)
    vga_text(8, 2, "Features    : ", 0x0A);
    int feat = 0;
    if (d1 & (1 << 0))
        vga_text(8, 16 + feat * 12, "FPU", 0x0F), feat++;
    if (d1 & (1 << 4))
        vga_text(8, 16 + feat * 12, "TSC", 0x0F), feat++;
    if (d1 & (1 << 15))
        vga_text(8, 16 + feat * 12, "CMOV", 0x0F), feat++;
    if (d1 & (1 << 23))
        vga_text(8, 16 + feat * 12, "MMX", 0x0F), feat++;
    if (d1 & (1 << 25))
        vga_text(8, 16 + feat * 12, "SSE", 0x0F), feat++;
    if (d1 & (1 << 26))
        vga_text(8, 16 + feat * 12, "SSE2", 0x0F), feat++;

    // --- Control/status registers ---
    unsigned int cr0, cr3, cr4;
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    __asm__ volatile("mov %%cr3, %0" : "=r"(cr3));
    __asm__ volatile("mov %%cr4, %0" : "=r"(cr4));

    vga_text(9, 2, "CR0         : ", 0x0A);
    vga_hex32(9, 16, cr0, 0x0F);
    vga_text(10, 2, "CR3 (PDBR)  : ", 0x0A);
    vga_hex32(10, 16, cr3, 0x0F);
    vga_text(11, 2, "CR4         : ", 0x0A);
    vga_hex32(11, 16, cr4, 0x0F);

    // --- Current code selector (CS) via far return trick ---
    unsigned short cs, ds;
    __asm__ volatile("mov %%cs, %0" : "=r"(cs));
    __asm__ volatile("mov %%ds, %0" : "=r"(ds));
    vga_text(12, 2, "CS / DS     : ", 0x0A);
    vga_text(12, 16, "CS=", 0x0F);
    vga_hex32(12, 19, cs, 0x0F);
    vga_text(12, 27, " DS=", 0x0F);
    vga_hex32(12, 31, ds, 0x0F);

    // --- Read TSC (if available) to show an example counter ---
    unsigned long long tsc1, tsc2;
    __asm__ volatile("rdtsc" : "=A"(tsc1));
    for (volatile int i = 0; i < 1000; i++)
        ;
    __asm__ volatile("rdtsc" : "=A"(tsc2));

    vga_text(13, 2, "RDTSC delta : ", 0x0A);
    vga_decimal(13, 16, (tsc2 - tsc1), 0x0F);

    // --- I/O port probes ---
    vga_text(15, 2, "I/O PORTS", 0x1D);
    vga_text(16, 2, "PIC1 cmd (0x20) : ", 0x0A);
    vga_text(16, 19, "reading...", 0x0F);
    unsigned char pic = inb(PORT_PIC1_CMD);
    vga_text(16, 19, "0x", 0x0F);
    const char *hx = "0123456789ABCDEF";
    vga_put(16, 21, hx[(pic >> 4) & 0xF], 0x0F);
    vga_put(16, 22, hx[pic & 0xF], 0x0F);

    vga_text(17, 2, "PS/2 status(0x64): ", 0x0A);
    unsigned char ps2 = inb(PORT_PS2_CMD);
    vga_put(17, 21, hx[(ps2 >> 4) & 0xF], 0x0F);
    vga_put(17, 22, hx[ps2 & 0xF], 0x0F);

    // --- 8254 PIT: read current count (latch) ---
    vga_text(19, 2, "PROGRAMMABLE INTERVAL TIMER", 0x1D);
    outb(PORT_PIT_CMD, 0x00); // Latch counter 0
    unsigned char lo = inb(PORT_PIT_DATA);
    unsigned char hi = inb(PORT_PIT_DATA);
    unsigned int count = lo | (hi << 8);

    vga_text(20, 2, "PIT counter 0        : ", 0x0A);
    vga_text(20, 24, "0x", 0x0F);
    vga_hex32(20, 26, count, 0x0F);
    vga_text(20, 34, " (", 0x07);
    vga_decimal(20, 36, count, 0x0F);
    vga_text(20, 41, ")", 0x07);

    while (1)
        ;
}
