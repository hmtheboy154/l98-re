/*
 * main.cpp - WinMain, main window procedure, menu wiring
 *
 * Original: 0x403490 (WinMain), 0x403ad0 (WndProc), 0x402240 (cleanup).
 */
#include "lines98.h"
#include "resource.h"
#include <mmsystem.h>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <cstdlib>

HINSTANCE g_hInst = NULL;
HWND      g_hWnd = NULL;
bool      g_running = false;
char      g_baseDir[1024] = "";

static bool   s_debug = false;
static HACCEL s_accel = NULL;
static bool   s_exitFromReminder = false;

void DebugLog(const char *fmt, ...)
{
    if (!s_debug) return;
    FILE *f = fopen("debug.log", "a");
    if (!f) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static const char *kClassName = "Lines98Window";

/* ------------------------------------------------------------------ */
/* Menu labels (WinMain 0x403490)                                      */
/* ------------------------------------------------------------------ */
static void SetupMenuLabels(HWND hwnd)
{
    HMENU menu = GetMenu(hwnd);
    DebugLog("SetupMenuLabels menu=%p lang53=%s", (void *)menu, L(0x35));
    if (!menu) return;

    ModifyMenuA(menu, 0, MF_BYPOSITION | MF_STRING, (UINT_PTR)-1, L(0x35)); /* &File */
    ModifyMenuA(menu, 1, MF_BYPOSITION | MF_STRING, (UINT_PTR)-1, L(0x3b)); /* &Game */
    ModifyMenuA(menu, 2, MF_BYPOSITION | MF_STRING, (UINT_PTR)-1, L(0x42)); /* &Help */
    /* Original 0x403490 passes 0x400 (MF_BYPOSITION | MF_STRING) without MF_HELP,
       which clears the resource's HELP flag and keeps High Scores left-aligned. */
    ModifyMenuA(menu, 3, MF_BYPOSITION | MF_STRING, IDM_LEADERS, L(0x46));

    HMENU file = GetSubMenu(menu, 0);
    if (file)
    {
        ModifyMenuA(file, 0, MF_BYPOSITION | MF_STRING, IDM_SAVE, L(0x36));
        ModifyMenuA(file, 1, MF_BYPOSITION | MF_STRING, IDM_LOAD, L(0x37));
        ModifyMenuA(file, 3, MF_BYPOSITION | MF_STRING, IDM_SKIN, L(0x38));
        ModifyMenuA(file, 5, MF_BYPOSITION | MF_STRING, IDM_OPTIONS, L(0x39));
        ModifyMenuA(file, 7, MF_BYPOSITION | MF_STRING, IDM_EXIT, L(0x3a));
    }

    HMENU game = GetSubMenu(menu, 1);
    if (game)
    {
        ModifyMenuA(game, 0, MF_BYPOSITION | MF_STRING, IDM_NEWPARAM, L(0x3d));
        ModifyMenuA(game, 1, MF_BYPOSITION | MF_STRING, IDM_NEW, L(0x3c));
        ModifyMenuA(game, 3, MF_BYPOSITION | MF_STRING, IDM_STEPBACK, L(0x41));
        ModifyMenuA(game, 5, MF_BYPOSITION | MF_STRING, IDM_SAVEGAME, L(0x3e));
        ModifyMenuA(game, 6, MF_BYPOSITION | MF_STRING, IDM_LOADGAME, L(0x3f));
        ModifyMenuA(game, 7, MF_BYPOSITION | MF_STRING, IDM_ENDGAME, L(0x40));
    }

    HMENU help = GetSubMenu(menu, 2);
    if (help)
    {
        ModifyMenuA(help, 0, MF_BYPOSITION | MF_STRING, IDM_HELP, L(0x43));
        ModifyMenuA(help, 1, MF_BYPOSITION | MF_STRING, IDM_HOWTO, L(0x44));
        ModifyMenuA(help, 3, MF_BYPOSITION | MF_STRING, IDM_ABOUT, L(0x45));
    }
}

/* 0x402240: shutdown timers, GDI resources, config save and quit */
static bool s_cleanedUp = false;

static void CleanupAndQuit(HWND hwnd)
{
    if (s_cleanedUp) return;
    s_cleanedUp = true;
    KillTimer(hwnd, 1);
    KillTimer(hwnd, 2);
    if (!s_exitFromReminder)
        SaveConfig();
    ShutdownRenderer();
    if (s_accel) { DestroyAcceleratorTable(s_accel); s_accel = NULL; }
    g_hWnd = NULL;
    PostQuitMessage(0);
}

/* ------------------------------------------------------------------ */
/* Window procedure (0x403ad0)                                         */
/* ------------------------------------------------------------------ */
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
        g_hWnd = hwnd;
        DebugLog("WM_CREATE lang=%d reg=%d", (int)g_languageLoaded, (int)g_registered);
        if (!InitRenderer(hwnd))
        {
            DebugLog("WM_CREATE: InitRenderer failed");
            return -1;
        }
        if (!g_languageLoaded)
            return 0;

        if (!LoadRegistration())
        {
            bool registeredNow = false;
            if (!ShowRegisterFlow(hwnd, registeredNow))
            {
                s_exitFromReminder = true;
                return 0;
            }
            if (registeredNow)
                SetWindowTextA(hwnd, "Lines 98"); /* 0x403ad0 uses s_Lines_98_0041150c */
        }
        return 0;

    case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            if (dc && g_memDC)
                BitBlt(dc, 0, 0, g_skin.bkgW, g_skin.bkgH, g_memDC, 0, 0, SRCCOPY);
            EndPaint(hwnd, &ps);
        }
        return 0;

    case WM_ACTIVATE:
        /* 0x403ad0: 1 while inactive/dialog open, 2 when reactivated */
        g_dialogPause = (LOWORD(wParam) != 0) ? 2 : 1;
        return 0;

    case WM_LBUTTONDOWN:
        OnBoardClick((int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam));
        return 0;

    case WM_TIMER:
        if (wParam == 1)
        {
            if (g_hasSelection)
            {
                int n = (int)g_skin.ballSelected.size();
                if (n > 0)
                {
                    ++g_selFrame;
                    if (g_selFrame >= n) g_selFrame = 0;
                    /* 0x403ad0: play jump sound on last frame if speedJump > 0, with SND_ASYNC|SND_NOSTOP */
                    if (g_selFrame == n - 1 && g_speedJump > 0)
                        PlayGameSound('j', SND_ASYNC | SND_NOSTOP);
                    DrawCell(g_selX, g_selY, g_selColor, g_skin.ballSelected[g_selFrame]);
                }
            }
            if (g_dialogPause == 2)
            {
                g_dialogPause = 0;
                NoteGameAction();
            }
            return 0;
        }
        if (wParam == 2)
        {
            CheckTurnTimer();
            return 0;
        }
        break;

    case WM_COMMAND:
        DebugLog("WM_COMMAND id=%04x notify=%04x", LOWORD(wParam), HIWORD(wParam));
        switch (LOWORD(wParam))
        {
        case IDM_SAVE:
            DoSaveGame(hwnd);
            return 0;

        case IDM_LOAD:
            DoLoadGame(hwnd);
            return 0;

        case IDM_SKIN:
            {
                char skinFile[1024];
                if (ChooseSkinFile(hwnd, skinFile, sizeof(skinFile)))
                {
                    if (LoadSkin(skinFile))
                        DrawEverything();
                }
            }
            return 0;

        case IDM_OPTIONS:
            ShowOptions(hwnd);
            return 0;

        case IDM_EXIT:
            CleanupAndQuit(hwnd);
            return 0;

        case IDM_NEWPARAM:
            if (ShowNewGameDialog(hwnd))
                NewGame();
            return 0;

        case IDM_NEW:
            /* 0x403ad0: confirm only if elapsed >= 61 seconds (0x3d) */
            if (GetElapsedSeconds() < 61 || ShowConfirmDialog(hwnd, 0))
                NewGame();
            return 0;

        case IDM_STEPBACK:
            if (g_snapshot.valid)
                StepBack();
            return 0;

        case IDM_SAVEGAME:
            SaveGameToMemory();
            return 0;

        case IDM_LOADGAME:
            LoadGameEntry("*");
            return 0;

        case IDM_ENDGAME:
            /* 0x403ad0: IDM_ENDGAME jumps directly to EndGame without confirmation */
            EndGame();
            return 0;

        case IDM_HELP:
            WinHelpA(hwnd, "lines98.hlp", HELP_CONTEXT, 1);
            return 0;

        case IDM_HOWTO:
            WinHelpA(hwnd, "lines98.hlp", HELP_CONTEXT, 100);
            return 0;

        case IDM_ABOUT:
            ShowAbout(hwnd);
            return 0;

        case IDM_LEADERS:
            LoadLeaders();
            ShowLeaders(hwnd);
            DrawHighScore();
            return 0;
        }
        break;

    case WM_DESTROY:
        CleanupAndQuit(hwnd);
        return 0;
    }

    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

/* ------------------------------------------------------------------ */
/* WinMain (0x403490)                                                  */
/* ------------------------------------------------------------------ */
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                   LPSTR lpCmdLine, int nCmdShow)
{
    (void)hPrevInstance;

    g_hInst = hInstance;
    s_debug = (getenv("LINES98_DEBUG") != NULL);
    DebugLog("WinMain start");

    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIconA(hInstance, MAKEINTRESOURCEA(IDI_MAINICON));
    if (!wc.hIcon) wc.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(GRAY_BRUSH);
    wc.lpszClassName = kClassName;
    wc.lpszMenuName = "MMENU";

    if (!RegisterClassA(&wc))
        return 0;

    GetCurrentDirectoryA(sizeof(g_baseDir), g_baseDir);
    SetLastError(0);

    std::string cmdArg = lpCmdLine ? lpCmdLine : "";
    if (strcmp(cmdArg.c_str(), "SelectLang") == 0)
    {
        SelectLanguageFile(NULL);
        cmdArg.erase();
    }

    LoadConfig();
    DebugLog("config: skin=%s type=%d balls=%d timer=%d reg=%d",
             g_skinPath.c_str(), g_gameType, g_newBalls, g_turnTimer, (int)g_registered);

    std::string windowTitle = "Lines 98";
    if (!LoadRegistration())
        windowTitle += " - Unregistered";
    else if (g_proMode)
        windowTitle += " Pro";

    s_exitFromReminder = false;
    HWND hwnd = CreateWindowExA(
        0, kClassName, windowTitle.c_str(),
        WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        g_winX, g_winY,
        GetFrameExtraW(), GetFrameExtraH(),
        NULL, NULL, hInstance, NULL);

    if (!hwnd || s_exitFromReminder)
    {
        if (hwnd)
        {
            ShutdownRenderer();
            DestroyWindow(hwnd);
        }
        return 0;
    }

    if (!g_languageLoaded)
    {
        MessageBoxA(hwnd, "Unable to open Language File \"lang.txt\"!!!",
                    "Lines 98 Fatal Error!!!", MB_ICONERROR);
        ShutdownRenderer();
        DestroyWindow(hwnd);
        return 1;
    }

    /* 0x403490: command line arg (if not SelectLang) overrides configured skin path */
    const char *initialSkin = cmdArg.empty() ? g_skinPath.c_str() : cmdArg.c_str();
    if (!LoadSkin(initialSkin))
    {
        char chosen[1024];
        if (!ChooseSkinFile(hwnd, chosen, sizeof(chosen)) || !LoadSkin(chosen))
        {
            MessageBoxA(hwnd, L(0x0d), L(1), MB_ICONERROR);
            ShutdownRenderer();
            DestroyWindow(hwnd);
            return 1;
        }
    }

    /* Build the exact original accelerator table at runtime so Alt+F4 (0x73)
       is never mis-normalized under Wine. */
    {
        static const ACCEL kAccel[] = {
            { FVIRTKEY | FALT,     VK_F4, IDM_EXIT },
            { FVIRTKEY | FCONTROL, 'B',   IDM_STEPBACK },
            { FVIRTKEY | FCONTROL, 'N',   IDM_NEW },
            { FVIRTKEY | FCONTROL, 'L',   IDM_LOADGAME },
            { FVIRTKEY | FCONTROL, 'S',   IDM_SAVEGAME },
            { FVIRTKEY | FCONTROL, 'E',   IDM_ENDGAME },
            { FVIRTKEY | FCONTROL, 'O',   IDM_OPTIONS },
            { FVIRTKEY | FALT,     'S',   IDM_SAVE },
            { FVIRTKEY | FALT,     'L',   IDM_LOAD },
            { FVIRTKEY | FALT,     'N',   IDM_NEWPARAM }
        };
        s_accel = CreateAcceleratorTableA((LPACCEL)kAccel,
                                          sizeof(kAccel) / sizeof(kAccel[0]));
    }

    /* 0x403490: seed RNG from SYSTEMTIME (wHour * wMinute + wSecond + wMilliseconds) */
    {
        SYSTEMTIME st;
        GetSystemTime(&st);
        SeedRng((unsigned int)st.wHour * (unsigned int)st.wMinute +
                (unsigned int)st.wSecond + (unsigned int)st.wMilliseconds);
    }

    SetupMenuLabels(hwnd);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    if (g_autoLoad)
        LoadGameEntry("*");
    else
        NewGame();

    UpdateJumpTimer();
    SetTimer(hwnd, 2, 100, NULL);

    /* 0x403490: warn if display color depth is below 15 bpp */
    {
        int bpp = g_wndDC ? GetDeviceCaps(g_wndDC, BITSPIXEL) : 32;
        if (bpp < 15)
        {
            char warn[512];
            _snprintf(warn, sizeof(warn), L(0x0e), bpp);
            warn[sizeof(warn) - 1] = 0;
            MessageBoxA(hwnd, warn, L(0), MB_ICONWARNING);
        }
    }

    g_running = true;

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0)
    {
        if (s_accel && TranslateAcceleratorA(hwnd, s_accel, &msg))
            continue;
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    g_running = false;
    return (int)msg.wParam;
}
