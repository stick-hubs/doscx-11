/* DOS/CX-11 v0.2 kernel, by Albrecht Richter (Connexion), 2026.
 * Runs straight on the (virtual) hardware: VGA text screen, PS/2 keyboard, serial port, clock chip.
 * Everything shown is sent to both the screen and the serial port, so DOS/CX-11 also works in a terminal. */

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

#define VERSION "0.2"

/* ---------- ports ---------- */
static inline void outb(u16 p, u8 v) { __asm__ volatile("outb %0, %1" :: "a"(v), "Nd"(p)); }
static inline u8 inb(u16 p) { u8 v; __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(p)); return v; }
static inline void outw(u16 p, u16 v) { __asm__ volatile("outw %0, %1" :: "a"(v), "Nd"(p)); }
static inline u16 inw(u16 p) { u16 v; __asm__ volatile("inw %1, %0" : "=a"(v) : "Nd"(p)); return v; }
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
enum { K_UP = 0x100, K_DOWN, K_LEFT, K_RIGHT, K_HOME, K_END, K_DEL };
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
static int nav_key(u8 sc) {
    switch (sc) {
        case 0x48: return K_UP;   case 0x50: return K_DOWN;
        case 0x4B: return K_LEFT; case 0x4D: return K_RIGHT;
        case 0x47: return K_HOME; case 0x4F: return K_END;
        case 0x53: return K_DEL;
    }
    return -1;
}
static int shift, e0;
static int kbd_poll(void) {
    u8 st = inb(0x64);
    if (!(st & 1)) return -1;
    u8 sc = inb(0x60);
    if (st & 0x20) return -1;              /* mouse byte */
    if (sc == 0xE0) { e0 = 1; return -1; }
    if (e0) { e0 = 0; return (sc & 0x80) ? -1 : nav_key(sc); }   /* arrows, Home, End, Delete */
    if (sc == 0x2A || sc == 0x36) { shift = 1; return -1; }
    if (sc == 0xAA || sc == 0xB6) { shift = 0; return -1; }
    if (sc & 0x80) return -1;
    char c = shift ? ks[sc] : km[sc];
    if (!c) return nav_key(sc);            /* number pad with Num Lock off */
    return (u8)c;
}
static int ser_wait(void) {               /* next byte of a terminal key code, or -1 */
    for (int t = 0; t < 200000; t++) if (inb(COM + 5) & 1) return inb(COM);
    return -1;
}
static int ser_poll(void) {
    if (!ser_ok || !(inb(COM + 5) & 1)) return -1;
    u8 c = inb(COM);
    if (c == 27) {                          /* terminal key codes: ESC [ A, ESC [ 3 ~, ESC O H ... */
        int a = ser_wait();
        if (a != '[' && a != 'O') return -1;
        int b = ser_wait(), num = 0;
        while (b >= '0' && b <= '9') { num = num * 10 + (b - '0'); b = ser_wait(); }
        while (b == ';' || (b >= '0' && b <= '9')) b = ser_wait();   /* skip modifiers like ;5 */
        switch (b) {
            case 'A': return K_UP;   case 'B': return K_DOWN;
            case 'C': return K_RIGHT; case 'D': return K_LEFT;
            case 'H': return K_HOME; case 'F': return K_END;
            case '~':
                if (num == 1 || num == 7) return K_HOME;
                if (num == 4 || num == 8) return K_END;
                if (num == 3) return K_DEL;
        }
        return -1;
    }
    if (c == '\r') return '\n';
    if (c == 127) return 8;
    return c;
}
static int key_poll(void) { int c = ser_poll(); if (c < 0) c = kbd_poll(); return c; }
static int getkey(void) { int c; while ((c = key_poll()) < 0) __asm__ volatile("pause"); return c; }

/* ---------- moving the cursor on the line ---------- */
static void ser_num(int n) { char b[8]; int i = 0; do { b[i++] = (char)('0' + n % 10); n /= 10; } while (n); while (i) ser_raw((u8)b[--i]); }
static void cur_left(int k)  { if (k <= 0) return; col -= k; vga_cursor(); ser_str("\x1b["); ser_num(k); ser_raw('D'); }
static void cur_right(int k) { if (k <= 0) return; col += k; vga_cursor(); ser_str("\x1b["); ser_num(k); ser_raw('C'); }
static void put_n(const char *s, int n) { for (int i = 0; i < n; i++) putc_((u8)s[i]); }

/* ---------- command history ---------- */
#define LINE_MAX 73                      /* the prompt + a line always fit on one row */
#define HIST 20
static char hist[HIST][LINE_MAX];
static int hist_n;                       /* how many lines are saved (up to HIST) */
static int hist_total;                   /* how many lines were ever typed, for numbering */
static void hist_add(const char *s) {
    while (*s == ' ') s++;
    if (!*s) return;
    if (hist_n && seq(hist[hist_n - 1], s)) return;     /* same as last time */
    if (hist_n == HIST) { for (int i = 1; i < HIST; i++) memcpy(hist[i - 1], hist[i], LINE_MAX); hist_n--; }
    int i = 0; for (; s[i] && i < LINE_MAX - 1; i++) hist[hist_n][i] = s[i];
    hist[hist_n][i] = 0; hist_n++; hist_total++;
}

/* ---------- the command list ---------- */
static void do_help(char *a); static void do_cls(char *a); static void do_ver(char *a); static void do_mem(char *a);
static void do_time(char *a); static void do_drive(char *a); static void do_cpu(char *a); static void do_calc(char *a);
static void do_history(char *a); static void do_echo(char *a); static void do_color(char *a);
static void do_restart(char *a); static void do_stop(char *a);
struct cmd { const char *name, *alias, *about, *more; void (*fn)(char *); };
static const struct cmd cmds[] = {
    {"help", "get-help", "show all commands, or help <command> for one",
        "help shows every command.\nhelp <command> explains one command, like: help get-drive", do_help},
    {"clear-screen", "cls", "clear the screen",
        "Wipes the screen and puts the prompt at the top.", do_cls},
    {"get-ver", "ver", "show the DOS/CX-11 version",
        "Shows which version of DOS/CX-11 is running.", do_ver},
    {"get-mem", "mem", "show memory (RAM)",
        "Shows how much memory (RAM) the computer has, how much DOS/CX-11 uses\nand how much is free, in MB.", do_mem},
    {"get-time", "time", "show the date and time",
        "Shows the day, date and time from the computer's clock chip.", do_time},
    {"get-drive", 0, "show the drive's space (add -s for a bar)",
        "Shows drive C: how much space is used, how much is free and the total.\n"
        "  get-drive       the table\n  get-drive -s    the table and a bar", do_drive},
    {"get-cpu", "cpu", "show the processor",
        "Shows the computer's processor (CPU): its name, who made it\nand what it can do.", do_cpu},
    {"get-calc", "calc", "do math, like: calc 5*12+3",
        "A calculator. It knows + - * / % ^ and ( ).\n"
        "  calc 5*12+3       = 63\n  calc (2+3)*4      = 20\n  calc 7/2          = 3.5\n  calc 2^10         = 1024\n"
        "You can write x for times: calc 6x7", do_calc},
    {"get-history", "history", "show the commands you typed",
        "Shows your last 20 commands.\nPress Up and Down at the prompt to bring one back.", do_history},
    {"write-text", "echo", "print text, like: write-text Hello",
        "Prints the text after it.\n  write-text Hello world", do_echo},
    {"set-color", "color", "change the text color, like: set-color green",
        "Changes the color of the text.\n  set-color         shows all colors\n  set-color green   makes the text green", do_color},
    {"restart-cx", 0, "restart DOS/CX-11", "Restarts the computer and starts DOS/CX-11 again.", do_restart},
    {"stop-cx", 0, "shut down DOS/CX-11", "Shuts DOS/CX-11 down and closes it.", do_stop},
};
#define NCMDS (int)(sizeof cmds / sizeof cmds[0])

/* how different two words are (edits needed), for "did you mean?" */
static int distance(const char *a, const char *b) {
    int la = slen(a), lb = slen(b);
    if (la > 30 || lb > 30) return 99;
    static int d[31][31];
    for (int i = 0; i <= la; i++) d[i][0] = i;
    for (int j = 0; j <= lb; j++) d[0][j] = j;
    for (int i = 1; i <= la; i++)
        for (int j = 1; j <= lb; j++) {
            int cost = lower(a[i - 1]) != lower(b[j - 1]);
            int m = d[i - 1][j - 1] + cost;
            if (d[i - 1][j] + 1 < m) m = d[i - 1][j] + 1;
            if (d[i][j - 1] + 1 < m) m = d[i][j - 1] + 1;
            if (i > 1 && j > 1 && lower(a[i - 1]) == lower(b[j - 2]) && lower(a[i - 2]) == lower(b[j - 1]) && d[i - 2][j - 2] + 1 < m)
                m = d[i - 2][j - 2] + 1;            /* two letters swapped counts as one mistake */
            d[i][j] = m;
        }
    return d[la][lb];
}
static const char *closest(const char *w) {
    const char *best = 0; int bd = 99;
    for (int i = 0; i < NCMDS; i++) {
        const char *names[2] = {cmds[i].name, cmds[i].alias};
        for (int k = 0; k < 2; k++) if (names[k]) {
            int dd = distance(w, names[k]);
            if (dd < bd) { bd = dd; best = cmds[i].name; }
        }
    }
    int lim = slen(w) <= 4 ? 1 : 2;
    return bd <= lim ? best : 0;
}
static const struct cmd *find_cmd(const char *w) {
    for (int i = 0; i < NCMDS; i++)
        if (seq(w, cmds[i].name) || (cmds[i].alias && seq(w, cmds[i].alias))) return &cmds[i];
    return 0;
}

/* ---------- typing a line: editing, history, Tab ---------- */
static void prompt(void) { cputs(C_ORANGE, "C:> ] "); }
static int starts_with(const char *s, const char *pre, int n) { for (int i = 0; i < n; i++) if (!s[i] || lower(s[i]) != lower(pre[i])) return 0; return 1; }
static void readline(char *buf) {
    int n = 0, pos = 0, browse = hist_n;
    static char draft[LINE_MAX];
    buf[0] = 0;
    for (;;) {
        int c = getkey();
        if (c == '\n') { putc_('\n'); break; }
        if (c == K_LEFT)  { if (pos > 0) { cur_left(1); pos--; } continue; }
        if (c == K_RIGHT) { if (pos < n) { cur_right(1); pos++; } continue; }
        if (c == K_HOME)  { cur_left(pos); pos = 0; continue; }
        if (c == K_END)   { cur_right(n - pos); pos = n; continue; }
        if (c == 8 || c == K_DEL) {
            if (c == 8) { if (pos == 0) continue; pos--; cur_left(1); }
            else if (pos == n) continue;
            for (int i = pos; i < n; i++) buf[i] = buf[i + 1];
            n--;
            put_n(buf + pos, n - pos); putc_(' '); cur_left(n - pos + 1);
            continue;
        }
        if (c == K_UP || c == K_DOWN) {
            int nb = browse + (c == K_UP ? -1 : 1);
            if (nb < 0 || nb > hist_n) continue;
            if (browse == hist_n) { buf[n] = 0; memcpy(draft, buf, LINE_MAX); }
            browse = nb;
            const char *src = browse == hist_n ? draft : hist[browse];
            int m = slen(src);
            cur_left(pos);
            memcpy(buf, src, (unsigned)m + 1);
            put_n(buf, m);
            if (n > m) { for (int i = m; i < n; i++) putc_(' '); cur_left(n - m); }
            n = pos = m;
            continue;
        }
        if (c == 9) {                    /* Tab: finish the command's name */
            buf[n] = 0;
            int has_space = 0; for (int i = 0; i < n; i++) if (buf[i] == ' ') has_space = 1;
            if (has_space || pos != n || n == 0) continue;
            const char *match[2 * NCMDS]; int nm = 0;
            for (int i = 0; i < NCMDS; i++) {
                if (starts_with(cmds[i].name, buf, n)) match[nm++] = cmds[i].name;
                if (cmds[i].alias && starts_with(cmds[i].alias, buf, n)) match[nm++] = cmds[i].alias;
            }
            if (!nm) continue;
            int common = slen(match[0]);
            for (int k = 1; k < nm; k++) { int j = 0; while (j < common && lower(match[k][j]) == lower(match[0][j])) j++; common = j; }
            if (common > n || nm == 1) {
                int add = 0;
                for (int i = n; i < common && n < LINE_MAX - 1; i++) { buf[n++] = match[0][i]; putc_((u8)match[0][i]); add++; }
                if (nm == 1 && n < LINE_MAX - 1) { buf[n++] = ' '; putc_(' '); }
                pos = n; buf[n] = 0;
                if (add || nm == 1) continue;
            }
            putc_('\n');                 /* several commands fit: show them */
            for (int k = 0; k < nm; k++) { cputs(C_WHITE, match[k]); puts_("  "); }
            putc_('\n'); prompt(); put_n(buf, n); pos = n;
            continue;
        }
        if (c < 32 || c > 126) continue;
        if (n >= LINE_MAX - 1) continue;
        for (int i = n; i > pos; i--) buf[i] = buf[i - 1];
        buf[pos] = (char)c; n++;
        put_n(buf + pos, n - pos); pos++; cur_left(n - pos);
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
extern char __bss_end[], __data_end[];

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

static void unknown(const char *w) {
    puts_("Unknown command: "); puts_(w); puts_(".");
    const char *m = closest(w);
    if (m) { puts_(" Did you mean "); cputs(C_WHITE, m); puts_("?\n"); }
    else { puts_(" Type "); cputs(C_WHITE, "help"); puts_(" to see all commands.\n"); }
}
static void do_help(char *a) {
    if (*a) {
        const struct cmd *c = find_cmd(a);
        if (!c) { unknown(a); return; }
        cputs(C_WHITE, c->name);
        if (c->alias) { puts_("  (short: "); cputs(C_WHITE, c->alias); puts_(")"); }
        putc_('\n'); puts_(c->more); putc_('\n');
        return;
    }
    puts_("DOS/CX-11 commands:\n");
    for (int i = 0; i < NCMDS; i++) {
        puts_("  "); setc(C_WHITE); pad_to(cmds[i].name, 13); setc(text_color);
        if (cmds[i].alias && !seq(cmds[i].alias, "get-help")) { pad_to(cmds[i].alias, 9); } else pad_to("", 9);
        puts_(cmds[i].about); putc_('\n');
    }
    puts_("Keys: Up/Down = old commands, Tab = finish a command, Left/Right/Home/End/Delete = edit.\n");
    puts_("Coming soon: files (v0.3), programs with run: (v0.4).\n");
}
static void do_cls(char *a) { (void)a; clear_screen(); }
static void do_ver(char *a) { (void)a; puts_("DOS/CX-11 version " VERSION "\n"); }
static void do_mem(char *a) {
    (void)a;
    u32 kb = 640;
    if (*(volatile u16 *)0x508) {
        u32 x = *(volatile u16 *)0x500, y = *(volatile u16 *)0x502, c = *(volatile u16 *)0x504, d = *(volatile u16 *)0x506;
        if (!x) { x = c; y = d; }
        kb = 1024 + x + y * 64;
    }
    u32 total = kb / 1024, used = ((u32)__bss_end + 0x100000 - 1) / 0x100000 + 1;
    if (used > total) used = total;
    puts_("Type     Used (MB)   Free (MB)   Total (MB)\n");
    puts_("----     ---------   ---------   ----------\n");
    puts_("RAM      "); putu(used, 9, ' '); puts_("   "); putu(total - used, 9, ' '); puts_("   "); putu(total, 10, ' '); putc_('\n');
}
static void do_time(char *a) {
    (void)a;
    static const char *days[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char *months[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    struct tm_ t; get_time(&t);
    if (t.mo < 1 || t.mo > 12) { puts_("The clock chip didn't answer.\n"); return; }
    puts_(days[weekday(t.y, t.mo, t.d)]); puts_(", "); putu((u32)t.d, 1, ' '); putc_(' ');
    puts_(months[t.mo - 1]); putc_(' '); putu((u32)t.y, 4, '0'); puts_("  ");
    putu((u32)t.h, 2, '0'); putc_(':'); putu((u32)t.mi, 2, '0'); putc_(':'); putu((u32)t.s, 2, '0'); putc_('\n');
}

/* --- get-drive: asks the disk itself (ATA IDENTIFY) how big it is --- */
static u16 ata_id[256];
static int ata_ok = -1;
static int ata_wait(u8 mask, u8 want) {
    for (int i = 0; i < 1000000; i++) { u8 s = inb(0x1F7); if (s & 1) return 0; if ((s & mask) == want) return 1; }
    return 0;
}
static int ata_identify(void) {
    if (ata_ok >= 0) return ata_ok;
    ata_ok = 0;
    if (inb(0x1F7) == 0xFF) return 0;                   /* nothing there */
    outb(0x1F6, 0xA0); for (int i = 0; i < 15; i++) inb(0x1F7);
    outb(0x1F2, 0); outb(0x1F3, 0); outb(0x1F4, 0); outb(0x1F5, 0);
    outb(0x1F7, 0xEC);
    if (!inb(0x1F7)) return 0;
    if (!ata_wait(0x80, 0)) return 0;
    if (inb(0x1F4) || inb(0x1F5)) return 0;             /* not a hard disk */
    if (!ata_wait(0x08, 0x08)) return 0;
    for (int i = 0; i < 256; i++) ata_id[i] = inw(0x1F0);
    return ata_ok = 1;
}
static void put_size(u32 kb) {                           /* 9 KB, 15.9 MB, 476.0 GB */
    if (kb < 1024) { putu(kb, 1, ' '); puts_(" KB"); return; }
    u32 unit = 1024; const char *u = " MB";
    if (kb >= 1024u * 1024u) { unit = 1024u * 1024u; u = " GB"; }
    u32 whole = kb / unit, tenth = ((kb % unit) * 10) / unit;
    putu(whole, 1, ' '); putc_('.'); putu(tenth, 1, ' '); puts_(u);
}
static int size_len(u32 kb) {
    u32 w = kb < 1024 ? kb : kb < 1024u * 1024u ? kb / 1024 : kb / (1024u * 1024u);
    int n = 0; do { n++; w /= 10; } while (w);
    return n + (kb < 1024 ? 3 : 5);
}
static void size_col(u32 kb, int w) { put_size(kb); for (int i = size_len(kb); i < w; i++) putc_(' '); }
static void do_drive(char *a) {
    if (!ata_identify()) { puts_("I can't read drive C: here. get-drive works in QEMU.\n"); return; }
    u32 sectors = (ata_id[83] & (1 << 10)) ? (ata_id[100] | ((u32)ata_id[101] << 16)) : (ata_id[60] | ((u32)ata_id[61] << 16));
    u32 total = sectors / 2;                                       /* 512-byte sectors -> KB */
    u32 used = (512 + ((u32)__data_end - 0x10000) + 1023) / 1024;   /* boot sector + kernel */
    if (used > total) used = total;
    char model[41]; int m = 0;
    for (int i = 27; i <= 46; i++) { model[m++] = (char)(ata_id[i] >> 8); model[m++] = (char)(ata_id[i] & 0xFF); }
    while (m > 0 && model[m - 1] == ' ') m--;
    model[m] = 0;
    puts_("Name   Used        Free        Total       Drive\n");
    puts_("----   ----        ----        -----       -----\n");
    puts_("C      "); size_col(used, 12); size_col(total - used, 12); size_col(total, 12); puts_(model); putc_('\n');
    if (seq(a, "-s")) {
        u32 pct = total ? (used * 100) / total : 0;
        int fill = (int)((used * 30 + total - 1) / (total ? total : 1));
        putc_('\n'); puts_("C: ["); setc(C_ORANGE);
        for (int i = 0; i < 30; i++) putc_(i < fill ? 0xDB : 0xB0);
        setc(text_color); puts_("] "); putu(pct, 1, ' '); puts_("% used\n");
    }
}

/* --- get-cpu: asks the processor itself (CPUID) --- */
static void cpuid(u32 leaf, u32 *a, u32 *b, u32 *c, u32 *d) { __asm__ volatile("cpuid" : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d) : "a"(leaf), "c"(0)); }
static int has_cpuid(void) {
    u32 x, y;
    __asm__ volatile("pushfl; pushfl; popl %0; movl %0, %1; xorl $0x200000, %0; pushl %0; popfl; pushfl; popl %0; popfl"
                     : "=&r"(x), "=&r"(y));
    return ((x ^ y) & 0x200000) != 0;
}
static void do_cpu(char *a) {
    (void)a;
    if (!has_cpuid()) { puts_("This processor is too old to say its name.\n"); return; }
    u32 eax, ebx, ecx, edx, max;
    cpuid(0, &max, &ebx, &ecx, &edx);
    char maker[13]; u32 r[3] = {ebx, edx, ecx};
    for (int i = 0; i < 12; i++) maker[i] = (char)(r[i / 4] >> (8 * (i % 4)));
    maker[12] = 0;
    u32 fam = 0, model = 0, step = 0, f_edx = 0, f_ecx = 0;
    if (max >= 1) {
        cpuid(1, &eax, &ebx, &f_ecx, &f_edx);
        step = eax & 15; model = (eax >> 4) & 15; fam = (eax >> 8) & 15;
        if (fam == 15) fam += (eax >> 20) & 0xFF;
        if (fam == 6 || fam >= 15) model |= ((eax >> 16) & 15) << 4;
    }
    puts_("Name:      ");
    cpuid(0x80000000, &eax, &ebx, &ecx, &edx);
    u32 ext = eax, x_edx = 0;
    if (ext >= 0x80000004) {
        char name[49]; int k = 0;
        for (u32 l = 0x80000002; l <= 0x80000004; l++) {
            u32 q[4]; cpuid(l, &q[0], &q[1], &q[2], &q[3]);
            for (int i = 0; i < 16; i++) name[k++] = (char)(q[i / 4] >> (8 * (i % 4)));
        }
        name[48] = 0;
        char *p = name; while (*p == ' ') p++;
        puts_(p);
    } else puts_("(no name)");
    if (ext >= 0x80000001) cpuid(0x80000001, &eax, &ebx, &ecx, &x_edx);
    putc_('\n');
    puts_("Made by:   "); puts_(maker);
    if (seq(maker, "GenuineIntel")) puts_(" (Intel)"); else if (seq(maker, "AuthenticAMD")) puts_(" (AMD)");
    putc_('\n');
    puts_("Family:    "); putu(fam, 1, ' '); puts_(", model "); putu(model, 1, ' '); puts_(", stepping "); putu(step, 1, ' '); putc_('\n');
    puts_("Can do:    ");
    static const struct { const char *n; int reg, bit; } feat[] = {
        {"FPU", 0, 0}, {"MMX", 0, 23}, {"SSE", 0, 25}, {"SSE2", 0, 26}, {"SSE3", 1, 0}, {"SSE4.2", 1, 20}, {"AVX", 1, 28}, {"64-bit", 2, 29}};
    int any = 0;
    for (unsigned i = 0; i < sizeof feat / sizeof feat[0]; i++) {
        u32 v = feat[i].reg == 0 ? f_edx : feat[i].reg == 1 ? f_ecx : x_edx;
        if (v & (1u << feat[i].bit)) { if (any) puts_(", "); puts_(feat[i].n); any = 1; }
    }
    if (!any) puts_("(nothing special)");
    putc_('\n');
}

/* --- get-calc: a small calculator --- */
static const char *cp; static const char *cerr;
static void sp(void) { while (*cp == ' ') cp++; }
static double c_expr(void);
static double c_prim(void) {
    sp();
    if (*cp == '(') {
        cp++; double v = c_expr(); sp();
        if (*cp != ')') { if (!cerr) cerr = "a ( is missing its )"; return 0; }
        cp++; return v;
    }
    if (*cp == '-') { cp++; return -c_prim(); }
    if (*cp == '+') { cp++; return c_prim(); }
    if (!((*cp >= '0' && *cp <= '9') || *cp == '.')) { if (!cerr) cerr = *cp ? "I don't understand that" : "a number is missing"; return 0; }
    double v = 0;
    while (*cp >= '0' && *cp <= '9') v = v * 10 + (*cp++ - '0');
    if (*cp == '.') { cp++; double f = 0.1; while (*cp >= '0' && *cp <= '9') { v += (*cp++ - '0') * f; f /= 10; } }
    return v;
}
static double c_pow(void) {
    double b = c_prim(); sp();
    if (*cp != '^') return b;
    cp++;
    double e = c_pow();
    int n = (int)e;
    if ((double)n != e || n > 1000 || n < -1000) { if (!cerr) cerr = "powers must be whole numbers"; return 0; }
    double r = 1; int k = n < 0 ? -n : n;
    for (int i = 0; i < k; i++) { r *= b; if (r > 1e300 || r < -1e300) break; }
    if (n < 0) { if (r == 0) { if (!cerr) cerr = "you can't divide by zero"; return 0; } r = 1 / r; }
    return r;
}
static double c_term(void) {
    double v = c_pow();
    for (;;) {
        sp(); char op = *cp;
        if (op != '*' && op != 'x' && op != 'X' && op != '/' && op != '%') return v;
        cp++;
        double r = c_pow();
        if (op == '/' || op == '%') {
            if (r == 0) { if (!cerr) cerr = "you can't divide by zero"; return 0; }
            if (op == '/') v /= r;
            else {
                if (v > 2e9 || v < -2e9 || r > 2e9 || r < -2e9 || (double)(int)v != v || (double)(int)r != r) { if (!cerr) cerr = "% needs whole numbers"; return 0; }
                v = (int)v % (int)r;
            }
        } else v *= r;
    }
}
static double c_expr(void) {
    double v = c_term();
    for (;;) {
        sp();
        if (*cp == '+') { cp++; v += c_term(); }
        else if (*cp == '-') { cp++; v -= c_term(); }
        else return v;
    }
}
static void put_double(double v) {
    if (v < 0) { putc_('-'); v = -v; }
    v += 0.0000005;
    double pw = 1; int digits = 1;
    while (pw * 10 <= v) { pw *= 10; digits++; }
    for (int i = 0; i < digits; i++) { int d = (int)(v / pw); if (d > 9) d = 9; if (d < 0) d = 0; putc_((u8)('0' + d)); v -= d * pw; pw /= 10; }
    char f[6]; int nf = 0;
    for (int i = 0; i < 6; i++) { v *= 10; int d = (int)v; if (d > 9) d = 9; if (d < 0) d = 0; f[i] = (char)('0' + d); v -= d; }
    nf = 6; while (nf > 0 && f[nf - 1] == '0') nf--;
    if (nf) { putc_('.'); put_n(f, nf); }
}
static void do_calc(char *a) {
    if (!*a) { puts_("Give me some math, like: calc 5*12+3\n"); return; }
    cp = a; cerr = 0;
    double v = c_expr(); sp();
    if (!cerr && *cp) cerr = *cp == ')' ? "there's a ) with no (" : "I don't understand that";
    if (cerr) { setc(C_RED); puts_("calc: "); puts_(cerr); puts_(".\n"); setc(text_color); return; }
    if (v != v || v >= 1e15 || v <= -1e15) { puts_("That number is too big for calc.\n"); return; }
    puts_("= "); setc(C_WHITE); put_double(v); setc(text_color); putc_('\n');
}

static void do_history(char *a) {
    (void)a;
    int first = hist_total - hist_n + 1;
    for (int i = 0; i < hist_n; i++) { putu((u32)(first + i), 4, ' '); puts_("  "); puts_(hist[i]); putc_('\n'); }
}
static void do_echo(char *a) { puts_(a); putc_('\n'); }
static void do_color(char *a) {
    for (int i = 0; i < NCOLORS; i++) if (seq(a, colors[i].name)) {
        text_color = i; setc(i); puts_("Text color is now "); puts_(colors[i].name); puts_(".\n"); return;
    }
    puts_("Colors: ");
    for (int i = 0; i < NCOLORS; i++) { setc(i); puts_(colors[i].name); setc(text_color); if (i < NCOLORS - 1) puts_(", "); }
    puts_("\nLike: set-color green\n");
}
static void do_restart(char *a) {
    (void)a;
    puts_("Restarting DOS/CX-11...\n");
    for (int i = 0; i < 100000 && (inb(0x64) & 2); i++) {}
    outb(0x64, 0xFE);
    for (;;) __asm__ volatile("cli; hlt");
}
static void do_stop(char *a) {
    (void)a;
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
    char *end = arg + slen(arg); while (end > arg && end[-1] == ' ') *--end = 0;
    char *cmd = line;

    const struct cmd *c = find_cmd(cmd);
    if (c) { c->fn(arg); return; }
    if (seq(cmd, "get-hacker-secret")) { do_secret(); return; }
    if (seq(cmd, "dir") || seq(cmd, "cd") || seq(cmd, "get-item") || seq(cmd, "set-loc") || seq(cmd, "copy") ||
        seq(cmd, "del") || seq(cmd, "type") || seq(cmd, "md") || seq(cmd, "get-content")) { puts_("Files are coming in v0.3.\n"); return; }
    if (lower(cmd[0]) == 'r' && lower(cmd[1]) == 'u' && lower(cmd[2]) == 'n' && cmd[3] == ':') { puts_("Programs (.com) are coming in v0.4.\n"); return; }
    unknown(cmd);
}

void kmain(void) {
    __asm__ volatile("fninit");          /* the math chip, for calc */
    ser_init();
    setc(text_color);
    clear_screen();
    struct tm_ t; get_time(&t);
    rnd_state = (u32)(t.s * 3600 + t.mi * 60 + t.h) | 1;
    banner();
    static char line[LINE_MAX];
    for (;;) {
        prompt();
        readline(line);
        hist_add(line);
        run_command(line);
    }
}
