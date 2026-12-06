/*
 * main.cpp - WinMain, main window procedure, menu wiring
 *
 * Original: 0x403490 (WinMain), 0x403ad0 (WndProc), 0x406400 (save
 * config on exit), 0x4067a0 (load config at startup).
 */
#include "lines98.h"
#include "resource.h"
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <cstdlib>

HINSTANCE g_hInst = NULL;
HWND      g_hWnd = NULL;
bool      g_running = false;

static bool s_debug = false;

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

static HACCEL s_accel = NULL;
static bool   s_classRegistered = false;

static const char *kClassName = "Lines98Window";

/* ------------------------------------------------------------------ */
/* Menu labels (WinMain 0x403490)                                      */
/* ------------------------------------------------------------------ */
static void SetupMenuLabels(HWND hwnd)
{
    HMENU menu = GetMenu(hwnd);
    DebugLog("SetupMenuLabels menu=%p lang0=%s lang53=%s", (void *)menu,
             L(0x35), L(0x36));
    if (!menu) return;

    ModifyMenuA(menu, 0, MF_BYPOSITION | MF_STRING, 0, L(0x35)); /* File */
    ModifyMenuA(menu, 1, MF_BYPOSITION | MF_STRING, 0, L(0x3b)); /* Game */
    ModifyMenuA(menu, 2, MF_BYPOSITION | MF_STRING, 0, L(0x42)); /* Help */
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

/* ------------------------------------------------------------------ */
/* Window procedure (0x403ad0)                                         */
/* ------------------------------------------------------------------ */
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
        g_hWnd = hwnd;
        DebugLog("WM_CREATE lang=%d skin=%s", (int)g_languageLoaded, g_skinPath.c_str());
        if (!g_languageLoaded)
            return -1;

        if (!LoadSkin(g_skinPath.c_str()))
        {
            DebugLog("WM_CREATE: LoadSkin failed");
            return -1;
        }
        DebugLog("WM_CREATE: skin ok %dx%d ball %dx%d", g_skin.bkgW, g_skin.bkgH,
                 g_skin.ballW, g_skin.ballH);

        if (!InitRenderer(hwnd))
        {
            DebugLog("WM_CREATE: InitRenderer failed");
            return -1;
        }

        /* Size the window to the skin's background. */
        {
            RECT rc = { 0, 0, g_skin.bkgW, g_skin.bkgH };
            AdjustWindowRectEx(&rc, (DWORD)GetWindowLongA(hwnd, GWL_STYLE), TRUE,
                               (DWORD)GetWindowLongA(hwnd, GWL_EXSTYLE));
            SetWindowPos(hwnd, NULL, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
                         SWP_NOMOVE | SWP_NOZORDER);
        }

        SetupMenuLabels(hwnd);
        SetWindowTextA(hwnd, g_registered ? "Lines 98" : "Lines 98 - Unregistered");
        DebugLog("WM_CREATE done");

        {
            static const ACCEL kAccel[] = {
                { 0x11, 0x73, IDM_EXIT }, /* lowercase 's' == VK_F4 */
                { 0x09, 'B',  IDM_STEPBACK },
                { 0x09, 'N',  IDM_NEW },
                { 0x09, 'L',  IDM_LOADGAME },
                { 0x09, 'S',  IDM_SAVEGAME },
                { 0x09, 'E',  IDM_ENDGAME },
                { 0x09, 'O',  IDM_OPTIONS },
                { 0x11, 'S',  IDM_SAVE },
                { 0x11, 'L',  IDM_LOAD },
                { 0x91, 'N',  IDM_NEWPARAM }
            };
            s_accel = CreateAcceleratorTableA((LPACCEL)kAccel,
                                              sizeof(kAccel) / sizeof(kAccel[0]));
        }
        SetTimer(hwnd, 1, 60, NULL);
        SetTimer(hwnd, 2, 100, NULL);
        return 0;

    case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            if (dc && g_memDC)
            {
                RECT rc;
                GetClientRect(hwnd, &rc);
                BitBlt(dc, 0, 0, rc.right, rc.bottom, g_memDC, 0, 0, SRCCOPY);
            }
            EndPaint(hwnd, &ps);
        }
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_LBUTTONDOWN:
        OnBoardClick((int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam));
        return 0;

    case WM_RBUTTONDOWN:
        if (g_hasSelection)
        {
            DrawCell(g_selX, g_selY, g_board[g_selY * BOARD_W + g_selX], 0);
            g_hasSelection = false;
            Present();
        }
        return 0;

    case WM_TIMER:
        if (wParam == 1)
        {
            if (g_hasSelection && g_gameActive && !g_paused)
            {
                int n = (int)g_skin.ballSelected.size();
                if (n > 0)
                {
                    g_selFrame = (g_selFrame + 1) % n;
                    if (g_selFrame == n - 1 && g_speedJump > 0)
                        PlaySoundFile(g_sndJump);
                    DrawSelectionFrame();
                    Present();
                }
            }
            return 0;
        }
        if (wParam == 2)
        {
            TickGameClock();
            CheckIdleTimer();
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
            ChooseSkinFile(hwnd);
            return 0;

        case IDM_OPTIONS:
            ShowOptions(hwnd);
            DrawEverything();
            return 0;

        case IDM_EXIT:
            DestroyWindow(hwnd);
            return 0;

        case IDM_NEWPARAM:
            if (ShowNewGameDialog(hwnd))
                NewGame(false);
            return 0;

        case IDM_NEW:
            if (g_gameActive && g_elapsed >= 60)
            {
                g_dialogMessage = L(0x4e);
                if (DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_MESSAGE), hwnd,
                                    MessageDlgProc, 0) != IDOK)
                    return 0;
            }
            NewGame(false);
            return 0;

        case IDM_STEPBACK:
            StepBack();
            return 0;

        case IDM_SAVEGAME:
            SaveGameToMemory();
            return 0;

        case IDM_LOADGAME:
            LoadGameFromMemory();
            return 0;

        case IDM_ENDGAME:
            g_dialogMessage = L(0x4e);
            if (DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_MESSAGE), hwnd,
                                MessageDlgProc, 0) == IDOK)
                EndGame();
            return 0;

        case IDM_HELP:
            WinHelpA(hwnd, "lines98.hlp", HELP_CONTENTS, 0);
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
            return 0;
        }
        break;

    case WM_CLOSE:
        if (g_autoSave && g_gameActive)
            SaveGameToFile("autosave.l98");
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, 1);
        KillTimer(hwnd, 2);
        if (g_autoSave && g_gameActive)
            SaveGameToFile("autosave.l98");
        SaveConfig();
        ShutdownRenderer();
        if (s_accel) { DestroyAcceleratorTable(s_accel); s_accel = NULL; }
        g_hWnd = NULL;
        PostQuitMessage(0);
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
    s_debug = getenv("LINES98_DEBUG") != NULL;
    DebugLog("WinMain start");
    LoadConfig();
    DebugLog("config: skin=%s type=%d balls=%d reg=%d", g_skinPath.c_str(),
             g_gameType, g_newBalls, (int)g_registered);
    LoadLeaders();

    if (lpCmdLine && _stricmp(lpCmdLine, "SelectLang") == 0)
        SelectLanguageFile(NULL);

    if (!EnsureLanguage())
    {
        MessageBoxA(NULL, "Unable to open Language File \"lang.txt\"!!!",
                    "Lines 98 Fatal Error!!!", MB_ICONERROR);
        return 1;
    }

    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(GRAY_BRUSH);
    wc.lpszClassName = kClassName;
    wc.lpszMenuName = "MMENU";

    if (!RegisterClassA(&wc))
        return 0;
    s_classRegistered = true;

    RECT rc = { 0, 0, 410, 461 };
    AdjustWindowRectEx(&rc, WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, TRUE, 0);

    HWND hwnd = CreateWindowExA(
        0, kClassName, "Lines 98",
        WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        NULL, NULL, hInstance, NULL);

    if (!hwnd)
        return 0;

    /* Original 0x403ad0 shows the shareware reminder during WM_CREATE,
       before the main window becomes visible.  Do the same so the modal
       dialog is not stacked underneath the game window. */
    DebugLog("WinMain: reminder, reg=%d", (int)g_registered);
    if (!g_registered && !ShowRegisterReminder(hwnd))
    {
        DebugLog("WinMain: reminder exit");
        DestroyWindow(hwnd);
        return 0;
    }
    DebugLog("WinMain: reminder done");

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    if (g_autoLoad &&
        GetFileAttributesA("autosave.l98") != INVALID_FILE_ATTRIBUTES)
        LoadGameFromFile("autosave.l98");
    else
        NewGame(false);

    g_running = true;

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0)
    {
        if (s_accel && TranslateAcceleratorA(hwnd, s_accel, &msg))
        {
            DebugLog("accelerator msg=%04x wparam=%04x", msg.message, msg.wParam);
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    g_running = false;
    if (s_classRegistered)
        UnregisterClassA(kClassName, hInstance);
    return (int)msg.wParam;
}
