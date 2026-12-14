/* DOS/CX-11 launcher for Windows (Connexion).
 * Starts DOS/CX-11 inside QEMU, a free program that pretends to be a computer.
 * DOS/CX-11 lives in doscx11.img and can't see or change your Windows files.
 * doscx.exe        -> DOS/CX-11 in this terminal window
 * doscx-window.exe -> DOS/CX-11 in QEMU's own window (use it if the terminal one acts weird) */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int exists(const char *p) { DWORD a = GetFileAttributesA(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }

static int find_qemu(const char *dir, char *out) {
    const char *names[3]; char a[MAX_PATH];
    snprintf(a, sizeof a, "%s\\qemu\\qemu-system-i386.exe", dir);
    names[0] = a;
    names[1] = "C:\\Program Files\\qemu\\qemu-system-i386.exe";
    names[2] = "C:\\Program Files (x86)\\qemu\\qemu-system-i386.exe";
    for (int i = 0; i < 3; i++) if (exists(names[i])) { strcpy(out, names[i]); return 1; }
    char *f; if (SearchPathA(NULL, "qemu-system-i386.exe", NULL, MAX_PATH, out, &f)) return 1;
    return 0;
}

int main(int argc, char **argv) {
    char dir[MAX_PATH], self[MAX_PATH], qemu[MAX_PATH], img[MAX_PATH], cmd[4096];
    GetModuleFileNameA(NULL, self, MAX_PATH);
    strcpy(dir, self);
    char *slash = strrchr(dir, '\\'); if (slash) *slash = 0;
    char *base = slash ? slash + 1 : self;
    int window = strstr(base, "window") != NULL;
    for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "--window")) window = 1;

    SetConsoleTitleA("DOS/CX-11");
    SetConsoleOutputCP(CP_UTF8);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE); DWORD m;
    if (GetConsoleMode(out, &m)) SetConsoleMode(out, m | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    /* arrow keys, Home, End and Delete reach DOS/CX-11 as terminal key codes */
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE); DWORD im = 0, im_old = 0;
    int have_in = !window && GetConsoleMode(in, &im_old);
    if (have_in) { im = (im_old | ENABLE_VIRTUAL_TERMINAL_INPUT) & ~(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT); SetConsoleMode(in, im); }

    snprintf(img, sizeof img, "%s\\doscx11.img", dir);
    if (!exists(img)) {
        printf("DOS/CX-11 can't start: doscx11.img is missing next to doscx.exe.\nPress Enter to close.\n");
        getchar(); return 1;
    }
    if (!find_qemu(dir, qemu)) {
        printf("DOS/CX-11 needs QEMU to run, and QEMU isn't installed yet.\n\n");
        printf("QEMU is a free program that pretends to be a computer, so DOS/CX-11 runs safely\n");
        printf("without touching your Windows files.\n\n");
        printf("1. Ask a parent first.\n");
        printf("2. Get the Windows installer from the official page: https://www.qemu.org/download/#windows\n");
        printf("3. Install it to the normal place (C:\\Program Files\\qemu).\n");
        printf("4. Open doscx.exe again.\n\nPress Enter to close.\n");
        getchar(); return 1;
    }
    if (window)
        snprintf(cmd, sizeof cmd, "\"%s\" -name DOS/CX-11 -drive file=\"%s\",format=raw -rtc base=localtime -m 128", qemu, img);
    else
        snprintf(cmd, sizeof cmd, "\"%s\" -name DOS/CX-11 -drive file=\"%s\",format=raw -rtc base=localtime -m 128 -display none -serial stdio", qemu, img);

    STARTUPINFOA si; PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    memset(&pi, 0, sizeof pi);
    if (!CreateProcessA(NULL, cmd, NULL, NULL, TRUE, window ? CREATE_NO_WINDOW : 0, NULL, dir, &si, &pi)) {
        printf("QEMU didn't start (error %lu).\nPress Enter to close.\n", GetLastError());
        getchar(); return 1;
    }
    if (window) { FreeConsole(); }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0; GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    if (have_in) SetConsoleMode(in, im_old);
    if (!window) printf("\x1b[0m\nDOS/CX-11 is off. You can close this window.\n");
    return (int)code;
}
