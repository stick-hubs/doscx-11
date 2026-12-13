/* DOS/CX-11 v0.1 kernel, by Albrecht Richter (Connexion), 2026.
 * Runs straight on the (virtual) hardware: VGA text screen, PS/2 keyboard, serial port, clock chip.
 * Everything shown is sent to both the screen and the serial port, so DOS/CX-11 also works in a terminal. */

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

#define VERSION "0.1"

/* ---------- ports ---------- */
static inline void outb(u16 p, u8 v) { __asm__ volatile("outb %0, %1" :: "a"(v), "Nd"(p)); }
static inline u8 inb(u16 p) { u8 v; __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(p)); return v; }
static inline void outw(u16 p, u16 v) { __asm__ volatile("outw %0, %1" :: "a"(v), "Nd"(p)); }
static void io_wait(void) { outb(0x80, 0); }

void *memset(void *d, int c, unsigned n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, unsigned n) { u8 *a = d; const u8 *b = s; while (n--) *a++ = *b++; return d; }

static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static char lower(char c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
static int seq(const char *a, const char *b) { while (*a && *b) { if (lower(*a) != lower(*b)) return 0; a++; b++; } return *a == *b; }

/* ---------- serial port (COM1) ---------- */
#define COM 0x3F8
static int ser_ok;
static void ser_init(void) {
    outb(COM + 7, 0x5A);
    if (inb(COM + 7) != 0x5A) return;
    outb(COM + 1, 0x00); outb(COM + 3, 0x80); outb(COM + 0, 0x01); outb(COM + 1, 0x00);
    outb(COM + 3, 0x03); outb(COM + 2, 0xC7); outb(COM + 4, 0x0B);
    ser_ok = 1;
}
static void ser_raw(u8 c) {
    if (!ser_ok) return;
    for (int i = 0; i < 100000 && !(inb(COM + 5) & 0x20); i++) {}
    outb(COM, c);
}
static void ser_str(const char *s) { while (*s) ser_raw((u8)*s++); }
static void ser_putc(u8 c) {
    /* the screen uses old PC block characters; the terminal wants UTF-8 */
    switch (c) {
        case 0xDB: ser_str("\xE2\x96\x88"); return;  /* full block */
        case 0xB0: ser_str("\xE2\x96\x91"); return;
        case 0xB1: ser_str("\xE2\x96\x92"); return;
        case 0xB2: ser_str("\xE2\x96\x93"); return;
        case 0xFE: ser_str("\xE2\x96\xAA"); return;
        case '\n': ser_raw('\r'); ser_raw('\n'); return;
        case '\b': ser_str("\b \b"); return;
    }
    ser_raw(c);
}

/* ---------- VGA text screen ---------- */
#define VGA ((volatile u16 *)0xB8000)
static int row, col;
static u8 attr = 0x07;
static void vga_cursor(void) {
    u16 pos = (u16)(row * 80 + col);
    outb(0x3D4, 0x0F); outb(0x3D5, pos & 0xFF);
    outb(0x3D4, 0x0E); outb(0x3D5, pos >> 8);
}
static void vga_clear(void) {
    for (int i = 0; i < 80 * 25; i++) VGA[i] = (u16)((attr << 8) | ' ');
    row = col = 0; vga_cursor();
}
static void vga_putc(u8 c) {
    if (c == '\n') { col = 0; row++; }
    else if (c == '\r') col = 0;
    else if (c == '\b') { if (col > 0) { col--; VGA[row * 80 + col] = (u16)((attr << 8) | ' '); } }
    else { VGA[row * 80 + col] = (u16)((attr << 8) | c); if (++col == 80) { col = 0; row++; } }
    if (row == 25) {
        for (int i = 0; i < 24 * 80; i++) VGA[i] = VGA[i + 80];
        for (int i = 24 * 80; i < 25 * 80; i++) VGA[i] = (u16)((attr << 8) | ' ');
        row = 24;
    }
    vga_cursor();
}

/* ---------- colors ---------- */
struct color { const char *name; u8 vga; const char *ansi; };
static const struct color colors[] = {
    {"orange", 0x06, "38;5;208"}, {"white", 0x0F, "97"}, {"gray", 0x07, "37"}, {"green", 0x0A, "92"},
    {"cyan", 0x0B, "96"}, {"red", 0x0C, "91"}, {"yellow", 0x0E, "93"}, {"blue", 0x09, "94"}, {"pink", 0x0D, "95"},
};
#define NCOLORS (int)(sizeof colors / sizeof colors[0])
enum { C_ORANGE, C_WHITE, C_GRAY, C_GREEN, C_CYAN, C_RED, C_YELLOW, C_BLUE, C_PINK };
static int text_color = C_GRAY, cur_color = -1;
static void setc(int i) {
    if (i == cur_color) return;
    cur_color = i; attr = colors[i].vga;
    ser_str("\x1b["); ser_str(colors[i].ansi); ser_raw('m');
}

/* ---------- output ---------- */
static void putc_(u8 c) { vga_putc(c); ser_putc(c); }
static void puts_(const char *s) { while (*s) putc_((u8)*s++); }
static void cputs(int color, const char *s) { setc(color); puts_(s); setc(text_color); }
static void putu(u32 n, int width, char pad) {
    char b[12]; int i = 0;
    do { b[i++] = (char)('0' + n % 10); n /= 10; } while (n);
    while (i < width) b[i++] = pad;
    while (i) putc_((u8)b[--i]);
}
static void puthex(u32 n, int digits) { const char *h = "0123456789ABCDEF"; for (int i = digits - 1; i >= 0; i--) putc_((u8)h[(n >> (i * 4)) & 15]); }
static void pad_to(const char *s, int w) { puts_(s); for (int i = slen(s); i < w; i++) putc_(' '); }
static void clear_screen(void) { vga_clear(); ser_str("\x1b[2J\x1b[H"); }

/* ---------- keyboard (PS/2) and serial input ---------- */
static const char km[128] = {
    0, 27, '1','2','3','4','5','6','7','8','9','0','-','=', 8, 9,
    'q','w','e','r','t','y','u','i','o','p','[',']', 10, 0, 'a','s',
    'd','f','g','h','j','k','l',';','\'','`', 0, '\\','z','x','c','v',
    'b','n','m',',','.','/', 0, '*', 0, ' ' };
static const char ks[128] = {
    0, 27, '!','@','#','$','%','^','&','*','(',')','_','+', 8, 9,
    'Q','W','E','R','T','Y','U','I','O','P','{','}', 10, 0, 'A','S',
    'D','F','G','H','J','K','L',':','"','~', 0, '|','Z','X','C','V',
    'B','N','M','<','>','?', 0, '*', 0, ' ' };
static int shift, e0;
static int kbd_poll(void) {
    u8 st = inb(0x64);
    if (!(st & 1)) return -1;
    u8 sc = inb(0x60);
    if (st & 0x20) return -1;              /* mouse byte */
    if (sc == 0xE0) { e0 = 1; return -1; }
    if (e0) { e0 = 0; return -1; }         /* arrows etc. come later */
    if (sc == 0x2A || sc == 0x36) { shift = 1; return -1; }
    if (sc == 0xAA || sc == 0xB6) { shift = 0; return -1; }
    if (sc & 0x80) return -1;
    char c = shift ? ks[sc] : km[sc];
    return c ? (u8)c : -1;
}
static int ser_poll(void) {
    if (!ser_ok || !(inb(COM + 5) & 1)) return -1;
    u8 c = inb(COM);
    if (c == 27) {                          /* skip terminal key codes like arrows */
        for (int i = 0; i < 3; i++) {
            int t = 0; while (t < 20000 && !(inb(COM + 5) & 1)) t++;
            if (!(inb(COM + 5) & 1)) break;
            u8 n = inb(COM);
            if (i > 0 && n >= 0x40) break;
        }
        return -1;
    }
    if (c == '\r') return '\n';
    if (c == 127) return 8;
    return c;
}
static int key_poll(void) { int c = ser_poll(); if (c < 0) c = kbd_poll(); return c; }
static int getkey(void) { int c; while ((c = key_poll()) < 0) __asm__ volatile("pause"); return c; }

static void readline(char *buf, int max) {
    int n = 0;
    for (;;) {
        int c = getkey();
        if (c == '\n') { putc_('\n'); break; }
        if (c == 8) { if (n > 0) { n--; putc_('\b'); } continue; }
        if (c < 32 || c > 126) continue;
        if (n < max - 1) { buf[n++] = (char)c; putc_((u8)c); }
    }
    buf[n] = 0;
}

/* ---------- clock chip (RTC) ---------- */
static u8 cmos(u8 r) { outb(0x70, r); io_wait(); return inb(0x71); }
struct tm_ { int y, mo, d, h, mi, s; };
static void get_time(struct tm_ *t) {
    while (cmos(0x0A) & 0x80) {}
    u8 s = cmos(0), mi = cmos(2), h = cmos(4), d = cmos(7), mo = cmos(8), y = cmos(9), b = cmos(0x0B);
    if (!(b & 4)) {
        s = (u8)((s & 15) + (s >> 4) * 10); mi = (u8)((mi & 15) + (mi >> 4) * 10);
        h = (u8)(((h & 0x0F) + (((h & 0x70) >> 4) * 10)) | (h & 0x80));
        d = (u8)((d & 15) + (d >> 4) * 10); mo = (u8)((mo & 15) + (mo >> 4) * 10); y = (u8)((y & 15) + (y >> 4) * 10);
    }
    if (!(b & 2) && (h & 0x80)) h = (u8)(((h & 0x7F) + 12) % 24);
    t->s = s; t->mi = mi; t->h = h & 0x7F; t->d = d; t->mo = mo; t->y = 2000 + y;
}
static int weekday(int y, int m, int d) {
    static const int k[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) y -= 1;
    return (y + y / 4 - y / 100 + y / 400 + k[m - 1] + d) % 7;
}

/* ---------- small helpers ---------- */
static u32 rnd_state = 1;
static u32 rnd(void) { rnd_state = rnd_state * 1103515245u + 12345u; return rnd_state >> 8; }
static void delay_ms(int ms) { for (int i = 0; i < ms * 600; i++) io_wait(); }
extern char __bss_end[];

/* ---------- commands ---------- */
static void banner(void) {
    setc(C_ORANGE);
    puts_(" ____   ___  ____     __ ______  __     _ _\n");
    puts_("|  _ \\ / _ \\/ ___|   / // ___\\ \\/ /    / / |\n");
    puts_("| | | | | | \\___ \\  / /| |    \\  /_____| | |\n");
    puts_("| |_| | |_| |___) |/ / | |___ /  \\_____| | |\n");
    puts_("|____/ \\___/|____//_/   \\____/_/\\_\\    |_|_|\n");
    setc(text_color);
    puts_(" DOS/CX-11 version " VERSION " - by Albrecht Richter\n");
    puts_(" Type "); cputs(C_WHITE, "help"); puts_(" to see all commands.\n\n");
}

static const char *cmd_help[][2] = {
    {"help", "show this list"},
    {"clear-screen", "clear the screen (alias: cls)"},
    {"get-ver", "show the DOS/CX-11 version (alias: ver)"},
    {"get-mem", "show memory (RAM) (alias: mem)"},
    {"get-time", "show the date and time (alias: time)"},
    {"write-text", "print text, like: write-text Hello (alias: echo)"},
    {"set-color", "change the text color, like: set-color green (alias: color)"},
    {"restart-cx", "restart DOS/CX-11"},
    {"stop-cx", "shut down DOS/CX-11"},
};
static void do_help(void) {
    puts_("DOS/CX-11 commands:\n");
    for (unsigned i = 0; i < sizeof cmd_help / sizeof cmd_help[0]; i++) {
        puts_("  "); setc(C_WHITE); pad_to(cmd_help[i][0], 14); setc(text_color); puts_(cmd_help[i][1]); putc_('\n');
    }
    puts_("Coming soon: files (v0.3), programs with run: (v0.4).\n");
}
static void do_ver(void) { puts_("DOS/CX-11 version " VERSION "\n"); }
static void do_mem(void) {
    u32 kb = 640;
    if (*(volatile u16 *)0x508) {
        u32 a = *(volatile u16 *)0x500, b = *(volatile u16 *)0x502, c = *(volatile u16 *)0x504, d = *(volatile u16 *)0x506;
        if (!a) { a = c; b = d; }
        kb = 1024 + a + b * 64;
    }
    u32 total = kb / 1024, used = ((u32)__bss_end + 0x100000 - 1) / 0x100000 + 1;
    if (used > total) used = total;
    puts_("Type     Used (MB)   Free (MB)   Total (MB)\n");
    puts_("----     ---------   ---------   ----------\n");
    puts_("RAM      "); putu(used, 9, ' '); puts_("   "); putu(total - used, 9, ' '); puts_("   "); putu(total, 10, ' '); putc_('\n');
}
static void do_time(void) {
    static const char *days[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char *months[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    struct tm_ t; get_time(&t);
    if (t.mo < 1 || t.mo > 12) { puts_("The clock chip didn't answer.\n"); return; }
    puts_(days[weekday(t.y, t.mo, t.d)]); puts_(", "); putu((u32)t.d, 1, ' '); putc_(' ');
    puts_(months[t.mo - 1]); putc_(' '); putu((u32)t.y, 4, '0'); puts_("  ");
    putu((u32)t.h, 2, '0'); putc_(':'); putu((u32)t.mi, 2, '0'); putc_(':'); putu((u32)t.s, 2, '0'); putc_('\n');
}
static void do_color(const char *a) {
    for (int i = 0; i < NCOLORS; i++) if (seq(a, colors[i].name)) {
        text_color = i; setc(i); puts_("Text color is now "); puts_(colors[i].name); puts_(".\n"); return;
    }
    puts_("Colors: ");
    for (int i = 0; i < NCOLORS; i++) { setc(i); puts_(colors[i].name); setc(text_color); if (i < NCOLORS - 1) puts_(", "); }
    puts_("\nLike: set-color green\n");
}
static void do_restart(void) {
    puts_("Restarting DOS/CX-11...\n");
    for (int i = 0; i < 100000 && (inb(0x64) & 2); i++) {}
    outb(0x64, 0xFE);
    for (;;) __asm__ volatile("cli; hlt");
}
static void do_stop(void) {
    puts_("Shutting down DOS/CX-11. Bye!\n");
    outw(0x604, 0x2000);   /* QEMU */
    outw(0xB004, 0x2000);  /* Bochs and old QEMU */
    outw(0x4004, 0x3400);  /* VirtualBox */
    puts_("It's now safe to turn off your computer.\n");
    for (;;) __asm__ volatile("cli; hlt");
}
static void do_secret(void) {
    static const char *w[] = {"ACCESS_NODE", "DECRYPT", "TRACE ROUTE", "BYPASS", "INJECT", "SCAN PORT", "UPLINK"};
    setc(C_GREEN);
    for (;;) {
        u32 r = rnd();
        puts_(w[r % 7]); putc_(' ');
        if (r & 1) { puts_("0x"); puthex(rnd(), 8); }
        else for (int i = 0; i < 8; i++) putc_((rnd() & 1) ? '1' : '0');
        puts_(" >> CX-11 >> ");
        for (int i = 0; i < 6; i++) putc_((u8)(0xB0 + rnd() % 3));
        putc_((u8)0xDB);
        puts_((rnd() & 3) ? " OK\n" : " GRANTED\n");
        for (int t = 0; t < 40; t++) {
            int c = key_poll();
            if (c == 'r' || c == 'R') {
                putc_('\n'); setc(C_ORANGE);
                puts_(">> SECRET UNLOCKED\n>> Welcome, hacker. You found it.\n");
                setc(text_color); return;
            }
            delay_ms(1);
        }
    }
}

static void run_command(char *line) {
    while (*line == ' ') line++;
    if (!*line) return;
    char *arg = line;
    while (*arg && *arg != ' ') arg++;
    if (*arg) { *arg++ = 0; while (*arg == ' ') arg++; }
    char *cmd = line;

    if (seq(cmd, "help") || seq(cmd, "get-help")) do_help();
    else if (seq(cmd, "clear-screen") || seq(cmd, "cls")) clear_screen();
    else if (seq(cmd, "get-ver") || seq(cmd, "ver")) do_ver();
    else if (seq(cmd, "get-mem") || seq(cmd, "mem")) do_mem();
    else if (seq(cmd, "get-time") || seq(cmd, "time")) do_time();
    else if (seq(cmd, "write-text") || seq(cmd, "echo")) { puts_(arg); putc_('\n'); }
    else if (seq(cmd, "set-color") || seq(cmd, "color")) do_color(arg);
    else if (seq(cmd, "restart-cx")) do_restart();
    else if (seq(cmd, "stop-cx")) do_stop();
    else if (seq(cmd, "get-hacker-secret")) do_secret();
    else if (seq(cmd, "get-drive")) puts_("get-drive is coming in v0.2.\n");
    else if (seq(cmd, "dir") || seq(cmd, "cd") || seq(cmd, "get-item") || seq(cmd, "set-loc") || seq(cmd, "copy") ||
             seq(cmd, "del") || seq(cmd, "type") || seq(cmd, "md") || seq(cmd, "get-content"))
        puts_("Files are coming in v0.3.\n");
    else if (cmd[0] && lower(cmd[0]) == 'r' && lower(cmd[1]) == 'u' && lower(cmd[2]) == 'n' && cmd[3] == ':')
        puts_("Programs (.com) are coming in v0.4.\n");
    else { puts_("Unknown command: "); puts_(cmd); puts_(". Type "); cputs(C_WHITE, "help"); puts_(" to see all commands.\n"); }
}

void kmain(void) {
    ser_init();
    setc(text_color);
    clear_screen();
    struct tm_ t; get_time(&t);
    rnd_state = (u32)(t.s * 3600 + t.mi * 60 + t.h) | 1;
    banner();
    static char line[200];
    for (;;) {
        cputs(C_ORANGE, "C:> ] ");
        readline(line, sizeof line);
        run_command(line);
    }
}
