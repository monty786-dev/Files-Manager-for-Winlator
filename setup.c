/* ==========================================================================
   Setup for "Files (Winlator/Wine)" by Monty
   One program that
     - installs Files like a normal Windows application (Program Files folder, Start-menu entry, Wine desktop shortcut, "Programs" list entry)
     - and, when it is started as Uninstall.exe from the install folder, removes it again.
   Both builds of the application (32-bit and 64-bit) are stored inside this program as resources; the matching one is installed.
   Plain Win32 (no extra DLLs): build with  -municode -mwindows -static
   Silent install:  Setup.exe /S [/D=C:\Folder] [/ARCH=32|64] [/NODESKTOP] [/NOSTART] [/NOREG]
   ========================================================================== */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define _WIN32_IE 0x0600
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <wchar.h>

#define APP_TITLE   L"Files (Winlator/Wine)"
#define APP_FOLDER  L"Files (Winlator Wine)"
#define APP_VERSION L"3.1"
#define APP_EXE     L"WinShellFM.exe"
#define UNINST_EXE  L"Uninstall.exe"
#define LOG_FILE    L"install.log"
#define REG_UNINST  L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\WinShellFM"
#define RES_X86 101
#define RES_X64 102

enum { IDB_BACK = 1001, IDB_NEXT, IDB_CANCEL, IDB_BROWSE = 1010, IDE_DIR, IDR_AUTO = 1020, IDR_X86, IDR_X64, IDC_START = 1030, IDC_DESK, IDC_REG, IDC_LAUNCH, IDC_KEEPCFG, IDL_LOG = 1040, IDP_BAR };
#define WM_APP_GO (WM_APP + 1)

static HINSTANCE g_inst; static HWND g_wnd; static int g_dpi = 96;
static HFONT g_font, g_fbig, g_fbold; static HBRUSH g_white; static HICON g_icon;
#define S(n) MulDiv((n), g_dpi, 96)

typedef struct { WCHAR dir[MAX_PATH]; int arch /* 0 auto, 1 x86, 2 x64 */, start, desk, reg, launch, silent, keepcfg; } Opt;
static Opt O; static int g_uninst_mode, g_stage2, g_has_x86, g_has_x64, g_is64, g_upgrade, g_done, g_ok, g_busy;
static WCHAR g_old_dir[MAX_PATH], g_self[MAX_PATH];

static void wfmt(WCHAR *o, int n, const WCHAR *f, ...) { va_list a; va_start(a, f); _vsnwprintf(o, n, f, a); va_end(a); o[n - 1] = 0; }
static void scpy(WCHAR *d, int n, const WCHAR *s) { lstrcpynW(d, s ? s : L"", n); }
static void path_join(WCHAR *o, int n, const WCHAR *a, const WCHAR *b) { scpy(o, n, a); int l = lstrlenW(o); if (l && o[l - 1] != '\\' && l + 1 < n) { o[l++] = '\\'; o[l] = 0; } lstrcpynW(o + l, b, n - l); }

/* ---------------- resources and files ---------------- */
static const BYTE *res_data(int id, DWORD *sz) {
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(id), (LPCWSTR)RT_RCDATA); if (!r) return NULL; HGLOBAL h = LoadResource(NULL, r); if (!h) return NULL; *sz = SizeofResource(NULL, r); return (const BYTE *)LockResource(h);
}
static int write_file(const WCHAR *p, const BYTE *d, DWORD n, DWORD *err) {
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (h == INVALID_HANDLE_VALUE) { *err = GetLastError(); return 0; }
    while (n) { DWORD c = n > (1u << 22) ? (1u << 22) : n, w = 0; if (!WriteFile(h, d, c, &w, NULL) || !w) { *err = GetLastError(); CloseHandle(h); DeleteFileW(p); return 0; } d += w; n -= w; } CloseHandle(h); return 1;
}
static int dir_exists(const WCHAR *p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
static int file_exists(const WCHAR *p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static void special(int csidl, WCHAR *o) { o[0] = 0; if (!SHGetSpecialFolderPathW(NULL, o, csidl, TRUE)) o[0] = 0; }
static void default_dir(WCHAR *o, int arch64) {
    WCHAR pf[MAX_PATH] = L""; if (arch64 && GetEnvironmentVariableW(L"ProgramW6432", pf, MAX_PATH) == 0) pf[0] = 0; if (!pf[0]) special(CSIDL_PROGRAM_FILES, pf); if (!pf[0]) scpy(pf, MAX_PATH, L"C:\\Program Files");
    path_join(o, MAX_PATH, pf, APP_FOLDER);
}
static int sys_is64(void) { SYSTEM_INFO si; GetNativeSystemInfo(&si); return si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64 || si.wProcessorArchitecture == 12 /* ARM64 */; }
static int arch_choice(void) { if (O.arch == 1) return 1; if (O.arch == 2) return 2; return (g_is64 && g_has_x64) ? 2 : (g_has_x86 ? 1 : 2); }

/* ---------------- shortcuts ---------------- */
static int make_link(const WCHAR *lnk, const WCHAR *target, const WCHAR *workdir, const WCHAR *desc) {
    IShellLinkW *sl = NULL; IPersistFile *pf = NULL; int ok = 0;
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&sl)) || !sl) return 0;
    sl->lpVtbl->SetPath(sl, target); sl->lpVtbl->SetWorkingDirectory(sl, workdir); sl->lpVtbl->SetDescription(sl, desc); sl->lpVtbl->SetIconLocation(sl, target, 0);
    if (SUCCEEDED(sl->lpVtbl->QueryInterface(sl, &IID_IPersistFile, (void **)&pf)) && pf) { ok = SUCCEEDED(pf->lpVtbl->Save(pf, lnk, TRUE)); pf->lpVtbl->Release(pf); }
    sl->lpVtbl->Release(sl); return ok;
}
static void link_path(int which /* 0 start menu, 1 desktop */, WCHAR *o) {
    WCHAR d[MAX_PATH] = L""; if (which == 0) special(CSIDL_PROGRAMS, d); else special(CSIDL_DESKTOPDIRECTORY, d);
    if (!d[0]) { WCHAR h[MAX_PATH]; if (!GetEnvironmentVariableW(L"USERPROFILE", h, MAX_PATH)) scpy(h, MAX_PATH, L"C:\\users\\Public"); path_join(d, MAX_PATH, h, which == 0 ? L"Start Menu\\Programs" : L"Desktop"); }
    SHCreateDirectoryExW(NULL, d, NULL); WCHAR n[MAX_PATH]; wfmt(n, MAX_PATH, L"%ls.lnk", APP_FOLDER); path_join(o, MAX_PATH, d, n);
}

/* ---------------- log shown on the progress page ---------------- */
static HWND g_log, g_bar; static WCHAR g_lines[80][420]; static int g_nlines;
static void say(const WCHAR *fmt, ...) {
    WCHAR t[900]; va_list a; va_start(a, fmt); _vsnwprintf(t, 900, fmt, a); va_end(a); t[899] = 0;
    if (g_nlines < 80) { lstrcpynW(g_lines[g_nlines], t, 420); g_nlines++; }
    if (g_log) { int n = (int)SendMessageW(g_log, LB_ADDSTRING, 0, (LPARAM)t); SendMessageW(g_log, LB_SETTOPINDEX, n, 0); UpdateWindow(g_log); }
}
static void step(int pct) { if (g_bar) { SendMessageW(g_bar, PBM_SETPOS, pct, 0); UpdateWindow(g_bar); } MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } }

/* ---------------- install ---------------- */
static int install_all(void) {
    int a = arch_choice(); DWORD sz = 0, err = 0; const BYTE *data = res_data(a == 2 ? RES_X64 : RES_X86, &sz);
    if (!data || !sz) { say(L"This setup does not contain the %ls version of the program.", a == 2 ? L"64-bit" : L"32-bit"); return 0; }
    say(L"Installing the %ls version into %ls", a == 2 ? L"64-bit" : L"32-bit", O.dir); step(5);
    if (!dir_exists(O.dir)) { int r = SHCreateDirectoryExW(NULL, O.dir, NULL); if (r != ERROR_SUCCESS && r != ERROR_ALREADY_EXISTS && !dir_exists(O.dir)) { say(L"Cannot create the folder (error %d). Choose another folder.", r); return 0; } }
    WCHAR exe[MAX_PATH], un[MAX_PATH], lg[MAX_PATH]; path_join(exe, MAX_PATH, O.dir, APP_EXE); path_join(un, MAX_PATH, O.dir, UNINST_EXE); path_join(lg, MAX_PATH, O.dir, LOG_FILE);
    for (;;) {
        if (write_file(exe, data, sz, &err)) break;
        say(L"Cannot write %ls (error %lu).", APP_EXE, (unsigned long)err);
        if (O.silent || MessageBoxW(g_wnd, L"The program file could not be written. Is Files still running?\n\nClose it and press Retry.", APP_TITLE, MB_RETRYCANCEL | MB_ICONWARNING) != IDRETRY) return 0;
    }
    say(L"Copied %ls", APP_EXE); step(45);
    if (!CopyFileW(g_self, un, FALSE)) say(L"Could not create %ls (error %lu) - the program can still be removed from the Programs list.", UNINST_EXE, (unsigned long)GetLastError()); else say(L"Created %ls", UNINST_EXE); step(60);
    WCHAR *lb = (WCHAR *)calloc(4096, sizeof(WCHAR)); wfmt(lb, 4096, L"\xFEFFversion=%ls\r\nexe=%ls\r\n", APP_VERSION, exe);
    if (O.start) { WCHAR l[MAX_PATH]; link_path(0, l); if (make_link(l, exe, O.dir, APP_TITLE)) { say(L"Start menu shortcut: %ls", l); lstrcatW(lb, L"link="); lstrcatW(lb, l); lstrcatW(lb, L"\r\n"); } else say(L"Could not create the Start menu shortcut."); } step(72);
    if (O.desk) { WCHAR l[MAX_PATH]; link_path(1, l); if (make_link(l, exe, O.dir, APP_TITLE)) { say(L"Desktop shortcut: %ls", l); lstrcatW(lb, L"link="); lstrcatW(lb, l); lstrcatW(lb, L"\r\n"); } else say(L"Could not create the desktop shortcut."); } step(84);
    if (O.reg) {
        HKEY k = NULL; LONG r = RegCreateKeyExW(HKEY_LOCAL_MACHINE, REG_UNINST, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL); if (r != ERROR_SUCCESS) r = RegCreateKeyExW(HKEY_CURRENT_USER, REG_UNINST, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL);
        if (r == ERROR_SUCCESS && k) { WCHAR us[MAX_PATH + 8], ic[MAX_PATH + 4]; wfmt(us, MAX_PATH + 8, L"\"%ls\"", un); wfmt(ic, MAX_PATH + 4, L"%ls,0", exe);
#define RS(n, v) RegSetValueExW(k, n, 0, REG_SZ, (const BYTE *)(v), (lstrlenW(v) + 1) * sizeof(WCHAR))
            RS(L"DisplayName", APP_TITLE); RS(L"DisplayVersion", APP_VERSION); RS(L"Publisher", L"Monty"); RS(L"InstallLocation", O.dir); RS(L"UninstallString", us); RS(L"DisplayIcon", ic);
#undef RS
            DWORD one = 1; RegSetValueExW(k, L"NoModify", 0, REG_DWORD, (const BYTE *)&one, 4); RegSetValueExW(k, L"NoRepair", 0, REG_DWORD, (const BYTE *)&one, 4); RegCloseKey(k); say(L"Added to the Programs list"); lstrcatW(lb, L"reg=1\r\n"); }
        else say(L"Could not write the Programs list entry (registry).");
    }
    { DWORD e2 = 0; write_file(lg, (const BYTE *)lb, (DWORD)(lstrlenW(lb) * sizeof(WCHAR)), &e2); } free(lb); step(100); say(L"Done."); return 1;
}

/* ---------------- uninstall ---------------- */
static int del_try(const WCHAR *p) { for (int i = 0; i < 25; i++) { SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL); if (DeleteFileW(p) || !file_exists(p)) return 1; Sleep(200); } return 0; }
static void rm_tree(const WCHAR *dir) {
    WCHAR pat[MAX_PATH]; path_join(pat, MAX_PATH, dir, L"*"); WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd); if (h == INVALID_HANDLE_VALUE) return;
    do { if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue; WCHAR c[MAX_PATH]; path_join(c, MAX_PATH, dir, fd.cFileName);
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) { rm_tree(c); RemoveDirectoryW(c); } else { SetFileAttributesW(c, FILE_ATTRIBUTE_NORMAL); DeleteFileW(c); } } while (FindNextFileW(h, &fd)); FindClose(h);
}
static int uninstall_all(const WCHAR *dir, int keepcfg) {
    WCHAR lg[MAX_PATH], exe[MAX_PATH], un[MAX_PATH]; path_join(lg, MAX_PATH, dir, LOG_FILE); path_join(exe, MAX_PATH, dir, APP_EXE); path_join(un, MAX_PATH, dir, UNINST_EXE); int ok = 1; step(5);
    int nl = 0; { HANDLE hf = CreateFileW(lg, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (hf != INVALID_HANDLE_VALUE) { DWORD sz = GetFileSize(hf, NULL), rd = 0; if (sz && sz < (1u << 20)) { WCHAR *tx = (WCHAR *)calloc(sz / 2 + 2, sizeof(WCHAR)); if (ReadFile(hf, tx, sz, &rd, NULL)) { WCHAR *p = tx[0] == 0xFEFF ? tx + 1 : tx; while (*p) { WCHAR *e = wcschr(p, '\n'); if (e) *e = 0; int l = lstrlenW(p); while (l && (p[l - 1] == '\r')) p[--l] = 0; if (!wcsncmp(p, L"link=", 5)) { if (del_try(p + 5)) say(L"Removed shortcut %ls", p + 5); nl++; } if (!e) break; p = e + 1; } } free(tx); } CloseHandle(hf); } }
    if (!nl) { WCHAR l[MAX_PATH]; for (int w = 0; w < 2; w++) { link_path(w, l); if (file_exists(l)) { del_try(l); say(L"Removed shortcut %ls", l); } } }
    step(30); if (file_exists(exe)) { if (del_try(exe)) say(L"Removed %ls", APP_EXE); else { say(L"Could not remove %ls - close Files first and run the uninstaller again.", APP_EXE); ok = 0; } }
    step(55); if (ok) { RegDeleteKeyW(HKEY_LOCAL_MACHINE, REG_UNINST); RegDeleteKeyW(HKEY_CURRENT_USER, REG_UNINST); say(L"Removed the Programs list entry"); }
    step(70); if (ok) { del_try(lg); del_try(un); RemoveDirectoryW(dir); if (dir_exists(dir)) say(L"The folder %ls still holds other files and was kept.", dir); else say(L"Removed the folder %ls", dir); }
    if (ok && !keepcfg) { WCHAR pd[MAX_PATH], cd[MAX_PATH]; if (!GetEnvironmentVariableW(L"PROGRAMDATA", pd, MAX_PATH)) scpy(pd, MAX_PATH, L"C:\\ProgramData"); path_join(cd, MAX_PATH, pd, L"WinShell"); if (dir_exists(cd)) { rm_tree(cd); RemoveDirectoryW(cd); say(L"Removed settings, icons and backups (%ls)", cd); } }
    step(100); say(ok ? L"Files (Winlator/Wine) was removed." : L"Removal was not completed."); return ok;
}

/* ---------------- wizard window ---------------- */
enum { P_WELCOME, P_FOLDER, P_OPTIONS, P_READY, P_INSTALL, P_FINISH, U_CONFIRM = 10, U_WORK, U_FINISH };
static int g_page; static HWND g_ctl[40]; static int g_nctl; static HWND g_bback, g_bnext, g_bcancel;
static HWND mk(const WCHAR *cls, const WCHAR *txt, DWORD style, int x, int y, int w, int h, int id, DWORD ex) {
    HWND c = CreateWindowExW(ex, cls, txt, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), g_wnd, (HMENU)(INT_PTR)id, g_inst, NULL); SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE); if (g_nctl < 40) g_ctl[g_nctl++] = c; return c;
}
static HWND label(const WCHAR *t, int x, int y, int w, int h) { return mk(L"STATIC", t, SS_LEFT, x, y, w, h, -1, 0); }
static HWND heading(const WCHAR *t) { HWND c = mk(L"STATIC", t, SS_LEFT, 214, 22, 404, 30, -1, 0); SendMessageW(c, WM_SETFONT, (WPARAM)g_fbig, TRUE); return c; }
static void clear_page(void) { for (int i = 0; i < g_nctl; i++) if (g_ctl[i]) DestroyWindow(g_ctl[i]); g_nctl = 0; g_log = NULL; g_bar = NULL; }
static void buttons(const WCHAR *back, const WCHAR *next, int back_on, int next_on, int cancel_on, const WCHAR *cancel) {
    SetWindowTextW(g_bback, back ? back : L"< Back"); SetWindowTextW(g_bnext, next ? next : L"Next >"); SetWindowTextW(g_bcancel, cancel ? cancel : L"Cancel");
    EnableWindow(g_bback, back_on); ShowWindow(g_bback, back_on || back ? SW_SHOW : SW_HIDE); EnableWindow(g_bnext, next_on); EnableWindow(g_bcancel, cancel_on);
}
static void update_arch_note(void);
static HWND g_note;
static void show_page(int p) {
    clear_page(); g_page = p; WCHAR t[1200];
    switch (p) {
    case P_WELCOME:
        heading(L"Welcome to the Files (Winlator/Wine) setup");
        label(L"This setup installs Files (Winlator/Wine) - a file manager for Wine and Winlator - like a normal Windows application:\n\n  -  the program is copied to the Program Files folder\n  -  a shortcut is added to the Start menu (Programs)\n  -  a shortcut is placed on the Wine desktop (you choose)\n  -  it can be removed later from the Programs list or with Uninstall.exe", 214, 68, 404, 150);
        if (g_upgrade) { wfmt(t, 1200, L"An earlier installation was found in:\n%ls\nIt will be updated; your settings are kept.", g_old_dir); label(t, 214, 228, 404, 50); }
        wfmt(t, 1200, L"Version %ls   -   made and developed by Monty", APP_VERSION); label(t, 214, 292, 404, 22);
        label(L"Click Next to continue.", 214, 318, 404, 22); buttons(NULL, L"Next >", 0, 1, 1, NULL); break;
    case P_FOLDER: {
        heading(L"Where should Files be installed?");
        label(L"Files (Winlator/Wine) will be installed in this folder. To use another folder, type it or press Browse.", 214, 62, 404, 36);
        HWND e = mk(L"EDIT", O.dir, WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, 214, 106, 318, 24, IDE_DIR, 0); SendMessageW(e, EM_SETLIMITTEXT, MAX_PATH - 20, 0);
        mk(L"BUTTON", L"Browse...", BS_PUSHBUTTON | WS_TABSTOP, 540, 105, 78, 26, IDB_BROWSE, 0);
        label(L"Program version:", 214, 152, 404, 20);
        mk(L"BUTTON", L"Automatic - the best one for this system (recommended)", BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 224, 176, 394, 22, IDR_AUTO, 0);
        HWND r1 = mk(L"BUTTON", L"32-bit (x86)", BS_AUTORADIOBUTTON, 224, 200, 394, 22, IDR_X86, 0); HWND r2 = mk(L"BUTTON", L"64-bit (x64)", BS_AUTORADIOBUTTON, 224, 224, 394, 22, IDR_X64, 0);
        if (!g_has_x86) EnableWindow(r1, FALSE); if (!g_has_x64) EnableWindow(r2, FALSE);
        CheckRadioButton(g_wnd, IDR_AUTO, IDR_X64, IDR_AUTO + O.arch); g_note = label(L"", 214, 258, 404, 40); update_arch_note();
        buttons(L"< Back", L"Next >", 1, 1, 1, NULL); break; }
    case P_OPTIONS:
        heading(L"Shortcuts and Programs list");
        label(L"Choose what setup should add:", 214, 62, 404, 22);
        { HWND c;
          c = mk(L"BUTTON", L"Add a shortcut to the Start menu / Programs", BS_AUTOCHECKBOX | WS_TABSTOP, 224, 92, 394, 24, IDC_START, 0); Button_SetCheck(c, O.start);
          c = mk(L"BUTTON", L"Add a shortcut to the Wine desktop", BS_AUTOCHECKBOX | WS_TABSTOP, 224, 122, 394, 24, IDC_DESK, 0); Button_SetCheck(c, O.desk);
          c = mk(L"BUTTON", L"List Files in the Programs list so it can be uninstalled", BS_AUTOCHECKBOX | WS_TABSTOP, 224, 152, 394, 24, IDC_REG, 0); Button_SetCheck(c, O.reg); }
        label(L"The Start menu shortcut also makes Files appear in the Apps / Programs tab of the file manager itself.", 214, 196, 404, 40); buttons(L"< Back", L"Next >", 1, 1, 1, NULL); break;
    case P_READY: {
        heading(L"Ready to install");
        label(L"Setup will now install Files (Winlator/Wine) with these settings:", 214, 62, 404, 22);
        wfmt(t, 1200, L"Folder:\r\n    %ls\r\nVersion:\r\n    %ls\r\nShortcuts:\r\n    Start menu: %ls\r\n    Wine desktop: %ls\r\n    Programs list: %ls", O.dir, arch_choice() == 2 ? L"64-bit (x64)" : L"32-bit (x86)", O.start ? L"yes" : L"no", O.desk ? L"yes" : L"no", O.reg ? L"yes" : L"no");
        mk(L"EDIT", t, WS_BORDER | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 214, 92, 404, 190, -1, 0); label(L"Click Install to start.", 214, 294, 404, 22); buttons(L"< Back", L"Install", 1, 1, 1, NULL); break; }
    case P_INSTALL: case U_WORK:
        heading(p == P_INSTALL ? L"Installing..." : L"Removing..."); g_bar = mk(PROGRESS_CLASSW, L"", PBS_SMOOTH, 214, 62, 404, 20, IDP_BAR, 0); SendMessageW(g_bar, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
        g_log = mk(L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOSEL | LBS_NOINTEGRALHEIGHT, 214, 96, 404, 230, IDL_LOG, 0); buttons(L"< Back", L"Next >", 0, 0, 0, NULL); ShowWindow(g_bback, SW_HIDE);
        PostMessageW(g_wnd, WM_APP_GO, 0, 0); break;
    case P_FINISH:
        heading(g_ok ? L"Setup is complete" : L"Setup could not finish");
        if (g_ok) { wfmt(t, 1200, L"Files (Winlator/Wine) was installed in:\n%ls\n\nOpen it from the Start menu, from the Wine desktop shortcut or from the installation folder.", O.dir); label(t, 214, 68, 404, 110); { HWND c = mk(L"BUTTON", L"Start Files (Winlator/Wine) now", BS_AUTOCHECKBOX | WS_TABSTOP, 224, 196, 394, 24, IDC_LAUNCH, 0); Button_SetCheck(c, O.launch); } }
        else label(L"Something went wrong - the log of the last step is shown below. Go back to change the folder or close the programs that use the files, then try again.", 214, 68, 404, 60);
        if (!g_ok) { g_log = mk(L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOSEL | LBS_NOINTEGRALHEIGHT, 214, 134, 404, 190, IDL_LOG, 0); for (int i = 0; i < g_nlines; i++) SendMessageW(g_log, LB_ADDSTRING, 0, (LPARAM)g_lines[i]); }
        buttons(g_ok ? NULL : L"< Back", L"Finish", !g_ok, 1, 0, NULL); EnableWindow(g_bcancel, FALSE); break;
    case U_CONFIRM:
        heading(L"Remove Files (Winlator/Wine)");
        wfmt(t, 1200, L"This removes Files (Winlator/Wine) from:\n%ls\n\nShortcuts and the Programs list entry are removed too.", O.dir); label(t, 214, 68, 404, 90);
        { HWND c = mk(L"BUTTON", L"Keep my settings, custom icons and backups", BS_AUTOCHECKBOX | WS_TABSTOP, 224, 176, 394, 24, IDC_KEEPCFG, 0); Button_SetCheck(c, O.keepcfg); }
        label(L"Turn this off to delete the settings folder as well.", 224, 204, 394, 22); buttons(NULL, L"Remove", 0, 1, 1, NULL); break;
    case U_FINISH:
        heading(g_ok ? L"Files was removed" : L"Removal was not completed"); label(g_ok ? L"Files (Winlator/Wine) has been removed from this computer." : L"Some files could not be removed. Close Files (if it is running) and run the uninstaller again.", 214, 68, 404, 60);
        buttons(NULL, L"Finish", 0, 1, 0, NULL); EnableWindow(g_bcancel, FALSE); break;
    }
    InvalidateRect(g_wnd, NULL, TRUE);
}
static void update_arch_note(void) {
    if (!g_note) return; WCHAR t[300]; int a = arch_choice(); wfmt(t, 300, L"This system: %ls.  Setup will install the %ls version.", g_is64 ? L"64-bit Windows / Wine" : L"32-bit Windows / Wine", a == 2 ? L"64-bit" : L"32-bit"); SetWindowTextW(g_note, t);
}
static void read_page_values(void) {   /* fills Opt from the controls of the page that is being left */
    if (g_page == P_FOLDER) { WCHAR t[MAX_PATH]; GetDlgItemTextW(g_wnd, IDE_DIR, t, MAX_PATH); PathRemoveBackslashW(t); if (t[0]) scpy(O.dir, MAX_PATH, t);
        O.arch = IsDlgButtonChecked(g_wnd, IDR_X86) ? 1 : IsDlgButtonChecked(g_wnd, IDR_X64) ? 2 : 0; }
    else if (g_page == P_OPTIONS) { O.start = IsDlgButtonChecked(g_wnd, IDC_START); O.desk = IsDlgButtonChecked(g_wnd, IDC_DESK); O.reg = IsDlgButtonChecked(g_wnd, IDC_REG); }
    else if (g_page == P_FINISH) O.launch = IsDlgButtonChecked(g_wnd, IDC_LAUNCH);
    else if (g_page == U_CONFIRM) O.keepcfg = IsDlgButtonChecked(g_wnd, IDC_KEEPCFG);
}
static int valid_dir(void) {
    if (lstrlenW(O.dir) < 4 || O.dir[1] != ':' || O.dir[2] != '\\') { MessageBoxW(g_wnd, L"Please enter a full folder path such as C:\\Program Files\\Files.", APP_TITLE, MB_OK | MB_ICONINFORMATION); return 0; }
    if (wcspbrk(O.dir + 2, L"<>\"|?*")) { MessageBoxW(g_wnd, L"The folder name contains characters that are not allowed.", APP_TITLE, MB_OK | MB_ICONINFORMATION); return 0; } return 1;
}
static void browse(void) {
    BROWSEINFOW bi; memset(&bi, 0, sizeof bi); bi.hwndOwner = g_wnd; bi.lpszTitle = L"Choose the folder to install Files (Winlator/Wine) in"; bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi); if (pidl) { WCHAR p[MAX_PATH]; if (SHGetPathFromIDListW(pidl, p)) { WCHAR full[MAX_PATH]; if (!StrStrIW(p, APP_FOLDER)) path_join(full, MAX_PATH, p, APP_FOLDER); else scpy(full, MAX_PATH, p); SetDlgItemTextW(g_wnd, IDE_DIR, full); } CoTaskMemFree(pidl); }
}
static void start_uninstall_stage2(void) {   /* the running Uninstall.exe cannot delete itself: a temporary copy does the work */
    WCHAR tmp[MAX_PATH], me[MAX_PATH]; GetTempPathW(MAX_PATH, tmp); wfmt(me, MAX_PATH, L"%lsfm_unins_%lu.exe", tmp, (unsigned long)GetTickCount());
    if (!CopyFileW(g_self, me, FALSE)) { MessageBoxW(g_wnd, L"The uninstaller could not start (no temporary copy).", APP_TITLE, MB_OK | MB_ICONERROR); return; }
    WCHAR cmd[MAX_PATH * 2 + 40]; wfmt(cmd, MAX_PATH * 2 + 40, L"\"%ls\" /_U \"%ls\"%ls", me, O.dir, O.keepcfg ? L" /KEEP" : L""); STARTUPINFOW si; memset(&si, 0, sizeof si); si.cb = sizeof si; PROCESS_INFORMATION pi; memset(&pi, 0, sizeof pi);
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); DestroyWindow(g_wnd); } else MessageBoxW(g_wnd, L"The uninstaller could not start.", APP_TITLE, MB_OK | MB_ICONERROR);
}
static void do_next(void) {
    read_page_values();
    switch (g_page) {
    case P_WELCOME: show_page(P_FOLDER); break;
    case P_FOLDER: if (!valid_dir()) return; show_page(P_OPTIONS); break;
    case P_OPTIONS: show_page(P_READY); break;
    case P_READY: show_page(P_INSTALL); break;
    case P_FINISH: if (g_ok && O.launch) { WCHAR exe[MAX_PATH]; path_join(exe, MAX_PATH, O.dir, APP_EXE); ShellExecuteW(NULL, L"open", exe, NULL, O.dir, SW_SHOWNORMAL); } DestroyWindow(g_wnd); break;
    case U_CONFIRM: start_uninstall_stage2(); break;
    case U_FINISH: DestroyWindow(g_wnd); break;
    }
}
static void do_back(void) { read_page_values(); if (g_page == P_FOLDER) show_page(P_WELCOME); else if (g_page == P_OPTIONS) show_page(P_FOLDER); else if (g_page == P_READY) show_page(P_OPTIONS); else if (g_page == P_FINISH && !g_ok) show_page(P_READY); }
static void paint_left(HDC dc, RECT *rc) {
    int lw = S(196), H = rc->bottom; for (int y = 0; y < H; y++) { int t = y * 255 / (H ? H : 1); HBRUSH b = CreateSolidBrush(RGB(30 + t / 12, 70 + t / 5, 160 - t / 6)); RECT r = { 0, y, lw, y + 1 }; FillRect(dc, &r, b); DeleteObject(b); }
    if (g_icon) DrawIconEx(dc, S(46), S(40), g_icon, S(96), S(96), 0, NULL, DI_NORMAL);
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255)); HGDIOBJ o = SelectObject(dc, g_fbig); RECT t1 = { S(10), S(150), lw - S(10), S(180) }; DrawTextW(dc, L"Files", -1, &t1, DT_CENTER | DT_SINGLELINE);
    SelectObject(dc, g_font); RECT t2 = { S(10), S(182), lw - S(10), S(220) }; DrawTextW(dc, L"(Winlator/Wine)", -1, &t2, DT_CENTER | DT_SINGLELINE);
    SetTextColor(dc, RGB(205, 225, 255)); RECT t3 = { S(10), H - S(120), lw - S(10), H - S(70) }; DrawTextW(dc, g_uninst_mode ? L"Uninstall" : L"Setup\nversion " APP_VERSION, -1, &t3, DT_CENTER); SelectObject(dc, o);
}
static LRESULT CALLBACK wnd_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE: g_wnd = h; g_bback = mk(L"BUTTON", L"< Back", BS_PUSHBUTTON | WS_TABSTOP, 330, 392, 86, 28, IDB_BACK, 0); g_bnext = mk(L"BUTTON", L"Next >", BS_DEFPUSHBUTTON | WS_TABSTOP, 422, 392, 86, 28, IDB_NEXT, 0); g_bcancel = mk(L"BUTTON", L"Cancel", BS_PUSHBUTTON | WS_TABSTOP, 520, 392, 86, 28, IDB_CANCEL, 0);
        g_nctl = 0; return 0;
    case WM_ERASEBKGND: { HDC dc = (HDC)w; RECT rc; GetClientRect(h, &rc); RECT r = { S(196), 0, rc.right, rc.bottom - S(54) }; FillRect(dc, &r, g_white); RECT bar = { S(196), rc.bottom - S(54), rc.right, rc.bottom }; FillRect(dc, &bar, GetSysColorBrush(COLOR_BTNFACE));
        RECT ln = { S(196), rc.bottom - S(54), rc.right, rc.bottom - S(53) }; FillRect(dc, &ln, GetSysColorBrush(COLOR_BTNSHADOW)); paint_left(dc, &rc); return 1; }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: { HDC dc = (HDC)w; SetBkColor(dc, RGB(255, 255, 255)); SetTextColor(dc, RGB(30, 30, 30)); return (LRESULT)g_white; }
    case WM_COMMAND: {
        int id = LOWORD(w); if (id == IDOK) { if (IsWindowEnabled(g_bnext)) id = IDB_NEXT; else return 0; } if (id == IDCANCEL) { if (IsWindowEnabled(g_bcancel)) id = IDB_CANCEL; else return 0; }
        if (HIWORD(w) == BN_CLICKED || id == IDB_NEXT) {
            if (id == IDB_NEXT) do_next(); else if (id == IDB_BACK) do_back(); else if (id == IDB_BROWSE) browse();
            else if (id == IDB_CANCEL) { if (g_busy) return 0; if (MessageBoxW(h, g_uninst_mode ? L"Cancel the removal of Files (Winlator/Wine)?" : L"Cancel the setup of Files (Winlator/Wine)?", APP_TITLE, MB_YESNO | MB_ICONQUESTION) == IDYES) DestroyWindow(h); }
            else if (id == IDR_AUTO || id == IDR_X86 || id == IDR_X64) { O.arch = id - IDR_AUTO; update_arch_note(); } }
        return 0; }
    case WM_APP_GO: { g_busy = 1; EnableWindow(g_bnext, FALSE); EnableWindow(g_bcancel, FALSE);
        if (g_page == P_INSTALL) { g_ok = install_all(); g_busy = 0; if (g_ok) show_page(P_FINISH); else { WCHAR keep[900] = L""; (void)keep; show_page(P_FINISH); } }
        else { g_ok = uninstall_all(O.dir, O.keepcfg); g_busy = 0; show_page(U_FINISH); } return 0; }
    case WM_CLOSE: if (g_busy) return 0; if (g_page == P_FINISH || g_page == U_FINISH) { DestroyWindow(h); return 0; } if (MessageBoxW(h, L"Quit the setup now?", APP_TITLE, MB_YESNO | MB_ICONQUESTION) == IDYES) DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

/* ---------------- start ---------------- */
static int arg_has(int argc, WCHAR **argv, const WCHAR *a) { for (int i = 1; i < argc; i++) if (!_wcsicmp(argv[i], a)) return 1; return 0; }
static const WCHAR *arg_val(int argc, WCHAR **argv, const WCHAR *pfx) { size_t n = wcslen(pfx); for (int i = 1; i < argc; i++) if (!_wcsnicmp(argv[i], pfx, n)) return argv[i] + n; return NULL; }
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, LPWSTR cmd, int show) {
    (void)hp; (void)cmd; g_inst = hi; CoInitialize(NULL); INITCOMMONCONTROLSEX ic = { sizeof ic, ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES }; InitCommonControlsEx(&ic);
    GetModuleFileNameW(NULL, g_self, MAX_PATH); int argc = 0; WCHAR **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    DWORD sz; g_has_x86 = res_data(RES_X86, &sz) != NULL; g_has_x64 = res_data(RES_X64, &sz) != NULL; g_is64 = sys_is64();
    { HDC sdc = GetDC(NULL); g_dpi = GetDeviceCaps(sdc, LOGPIXELSX); ReleaseDC(NULL, sdc); if (g_dpi < 96) g_dpi = 96; if (g_dpi > 240) g_dpi = 240; }
    O.start = 1; O.desk = 1; O.reg = 1; O.launch = 1; O.keepcfg = 1; O.arch = 0;
    const WCHAR *self_name = PathFindFileNameW(g_self); g_stage2 = arg_has(argc, argv, L"/_U"); g_uninst_mode = g_stage2 || !_wcsnicmp(self_name, L"Uninstall", 9) || arg_has(argc, argv, L"/UNINSTALL");
    /* an earlier installation? */
    { HKEY k; WCHAR v[MAX_PATH]; DWORD n = sizeof v, ty = 0; HKEY roots[2] = { HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER };
      for (int i = 0; i < 2 && !g_old_dir[0]; i++) if (RegOpenKeyExW(roots[i], REG_UNINST, 0, KEY_READ, &k) == ERROR_SUCCESS) { n = sizeof v; if (RegQueryValueExW(k, L"InstallLocation", NULL, &ty, (BYTE *)v, &n) == ERROR_SUCCESS && ty == REG_SZ && dir_exists(v)) scpy(g_old_dir, MAX_PATH, v); RegCloseKey(k); }
      g_upgrade = g_old_dir[0] != 0; }
    if (g_uninst_mode) {
        if (g_stage2) { const WCHAR *d = NULL; for (int i = 1; i + 1 < argc; i++) if (!_wcsicmp(argv[i], L"/_U")) d = argv[i + 1]; if (!d) return 1; scpy(O.dir, MAX_PATH, d); O.keepcfg = arg_has(argc, argv, L"/KEEP"); }
        else { WCHAR d[MAX_PATH]; scpy(d, MAX_PATH, g_self); PathRemoveFileSpecW(d); scpy(O.dir, MAX_PATH, d); if (g_old_dir[0] && !file_exists(g_self)) scpy(O.dir, MAX_PATH, g_old_dir); }
        if (arg_has(argc, argv, L"/S") && !g_stage2) { O.silent = 1; O.keepcfg = !arg_has(argc, argv, L"/PURGE"); WCHAR me[MAX_PATH], tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp); wfmt(me, MAX_PATH, L"%lsfm_unins_%lu.exe", tmp, (unsigned long)GetTickCount()); CopyFileW(g_self, me, FALSE);
            WCHAR c2[MAX_PATH * 2 + 40]; wfmt(c2, MAX_PATH * 2 + 40, L"\"%ls\" /_U \"%ls\" /S%ls", me, O.dir, O.keepcfg ? L" /KEEP" : L""); STARTUPINFOW si; memset(&si, 0, sizeof si); si.cb = sizeof si; PROCESS_INFORMATION pi; memset(&pi, 0, sizeof pi); if (CreateProcessW(NULL, c2, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return 0; } return 1; }
        if (g_stage2 && arg_has(argc, argv, L"/S")) { O.silent = 1; return uninstall_all(O.dir, O.keepcfg) ? 0 : 1; }
    } else {
        const WCHAR *d = arg_val(argc, argv, L"/D="); const WCHAR *ar = arg_val(argc, argv, L"/ARCH="); if (ar) O.arch = !wcscmp(ar, L"32") ? 1 : !wcscmp(ar, L"64") ? 2 : 0;
        if (arg_has(argc, argv, L"/NODESKTOP")) O.desk = 0; if (arg_has(argc, argv, L"/NOSTART")) O.start = 0; if (arg_has(argc, argv, L"/NOREG")) O.reg = 0;
        if (d && d[0]) scpy(O.dir, MAX_PATH, d); else if (g_upgrade) scpy(O.dir, MAX_PATH, g_old_dir); else default_dir(O.dir, arch_choice() == 2);
        if (arg_has(argc, argv, L"/S")) { O.silent = 1; PathRemoveBackslashW(O.dir); return install_all() ? 0 : 1; }
    }
    NONCLIENTMETRICSW ncm; memset(&ncm, 0, sizeof ncm); ncm.cbSize = sizeof ncm; LOGFONTW lf; if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0)) lf = ncm.lfMessageFont; else { memset(&lf, 0, sizeof lf); lf.lfHeight = -12; lstrcpyW(lf.lfFaceName, L"Tahoma"); }
    int bh = lf.lfHeight ? -lf.lfHeight : 12; if (g_dpi > 96 && ncm.lfMessageFont.lfHeight == 0) bh = S(12); lf.lfHeight = -bh; lf.lfWeight = FW_NORMAL; g_font = CreateFontIndirectW(&lf);
    lf.lfHeight = -bh * 17 / 10; lf.lfWeight = FW_BOLD; g_fbig = CreateFontIndirectW(&lf); lf.lfHeight = -bh; g_fbold = CreateFontIndirectW(&lf);
    g_white = CreateSolidBrush(RGB(255, 255, 255)); g_icon = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(1), IMAGE_ICON, S(96), S(96), LR_DEFAULTCOLOR); if (!g_icon) g_icon = LoadIconW(NULL, IDI_APPLICATION);
    WNDCLASSEXW wc; memset(&wc, 0, sizeof wc); wc.cbSize = sizeof wc; wc.lpfnWndProc = wnd_proc; wc.hInstance = hi; wc.lpszClassName = L"WinShellFMSetup"; wc.hCursor = LoadCursorW(NULL, IDC_ARROW); wc.hbrBackground = NULL; wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); wc.hIconSm = wc.hIcon; RegisterClassExW(&wc);
    RECT r = { 0, 0, S(630), S(432) }; DWORD st = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN; AdjustWindowRectEx(&r, st, FALSE, 0); int ww = r.right - r.left, wh = r.bottom - r.top;
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0); int x = wa.left + (wa.right - wa.left - ww) / 2, y = wa.top + (wa.bottom - wa.top - wh) / 2; if (x < 0) x = 0; if (y < 0) y = 0;
    WCHAR title[160]; wfmt(title, 160, g_uninst_mode ? L"Uninstall %ls" : L"%ls Setup", APP_TITLE);
    HWND w = CreateWindowExW(0, L"WinShellFMSetup", title, st, x, y, ww, wh, NULL, NULL, hi, NULL); if (!w) return 1; ShowWindow(w, show ? show : SW_SHOWNORMAL);
    show_page(g_stage2 ? U_WORK : g_uninst_mode ? U_CONFIRM : P_WELCOME); UpdateWindow(w);
    MSG msg; while (GetMessageW(&msg, NULL, 0, 0) > 0) { if (!IsDialogMessageW(w, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); } }
    CoUninitialize(); return 0;
}
