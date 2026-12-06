/*
 * dialogs.cpp - dialog procedures
 *
 * Original procedures:
 *   0x404370  Name (0x3ea), Leaders (0x3eb), NewGame (0x3ef), Message/Confirm (0x3f0)
 *   0x404ab0  Options (0x3ee)
 *   0x405340  About (0x3e9)
 *   0x408280  Register reminder (0x3ec) & Enter Code (0x3ed)
 *   0x4088c0  Registration modal flow
 *   0x408990  Center dialog on main window
 */
#include "lines98.h"
#include "resource.h"
#include <mmsystem.h>
#include <shellapi.h>
#include <cstdio>
#include <cstring>
#include <string>

static void SetText(HWND dlg, int id, const char *text)
{
    SetDlgItemTextA(dlg, id, text ? text : "");
}

/* 0x408990: center dialog on main window using MoveWindow */
static void CenterDialog(HWND dlg)
{
    if (!g_hWnd) return;
    RECT mw, dw;
    GetWindowRect(g_hWnd, &mw);
    GetWindowRect(dlg, &dw);
    int w = dw.right - dw.left;
    int h = dw.bottom - dw.top;
    int x = mw.left + ((mw.right - mw.left) - w) / 2;
    int y = mw.top + ((mw.bottom - mw.top) - h) / 2;
    MoveWindow(dlg, x, y, w, h, TRUE);
}

static void CenterDialogScreen(HWND dlg)
{
    RECT dw;
    GetWindowRect(dlg, &dw);
    int w = dw.right - dw.left;
    int h = dw.bottom - dw.top;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    MoveWindow(dlg, x, y, w, h, TRUE);
}

static HCURSOR LoadHandCursor()
{
    HCURSOR c = LoadCursorA(g_hInst, MAKEINTRESOURCEA(IDC_URLHAND));
    if (!c)
        c = LoadCursorA(NULL, MAKEINTRESOURCEA(32649)); /* IDC_HAND */
    return c;
}

/* ------------------------------------------------------------------ */
/* URL static control (shared by About 0x405340 and Reminder 0x408280) */
/* ------------------------------------------------------------------ */
#define IDC_URL_STATIC 12321
static bool s_urlHot = false;

static void UrlMouseMove(HWND dlg, LPARAM lParam, const char *urlText)
{
    POINT pt;
    pt.x = (short)LOWORD(lParam);
    pt.y = (short)HIWORD(lParam);
    HWND child = ChildWindowFromPoint(dlg, pt);
    bool hot = (child != NULL && GetDlgCtrlID(child) == IDC_URL_STATIC);
    if (hot)
        SetCursor(LoadHandCursor());
    if (hot != s_urlHot)
    {
        s_urlHot = hot;
        SetDlgItemTextA(dlg, IDC_URL_STATIC, urlText);
    }
}

static bool UrlClick(HWND dlg, LPARAM lParam, const char *urlText)
{
    POINT pt;
    pt.x = (short)LOWORD(lParam);
    pt.y = (short)HIWORD(lParam);
    HWND child = ChildWindowFromPoint(dlg, pt);
    if (child && GetDlgCtrlID(child) == IDC_URL_STATIC)
    {
        ShellExecuteA(g_hWnd, "open", urlText, NULL, NULL, SW_SHOWNORMAL);
        return true;
    }
    return false;
}

static BOOL UrlCtlColor(WPARAM wParam, LPARAM lParam)
{
    if (GetDlgCtrlID((HWND)lParam) == IDC_URL_STATIC)
    {
        HDC dc = (HDC)wParam;
        /* 0x405340: 0x00ff0000 (blue) normal, 0x00ff6633 (#3366FF) hovered */
        SetTextColor(dc, s_urlHot ? RGB(0x33, 0x66, 0xff) : RGB(0, 0, 255));
        SetBkColor(dc, GetSysColor(COLOR_BTNFACE));
        return (BOOL)(DWORD_PTR)GetSysColorBrush(COLOR_BTNFACE);
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* About (0x405340)                                                    */
/* ------------------------------------------------------------------ */
static const char *kAboutUrl = "http://sorcerersoft.com/lines98/";

BOOL CALLBACK AboutDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_INITDIALOG:
        s_urlHot = false;
        g_dialogPause = 1;
        CenterDialog(dlg);
        SetText(dlg, IDOK, L(0x51));
        SetWindowTextA(dlg, L(0x11));

        if (LoadRegistration())
        {
            char reg[192];
            _snprintf(reg, sizeof(reg), "Registered to: %s", g_regName);
            reg[sizeof(reg) - 1] = 0;
            SetText(dlg, IDC_ABOUT_STATUS, reg);
        }

        {
            std::string title = "Lines 98";
            if (g_proMode)
                title += " Pro";
            title += " Ver 5.0   Compiled: 8 Feb, 2004\n"
                     "Copyright \xa9 1997-2004 SORCERER Soft";
            SetText(dlg, IDC_ABOUT_TITLE, title.c_str());
        }

        SetText(dlg, IDC_ABOUT_COPY, g_skin.copyrightText.c_str());

        {
            HICON icon = LoadIconA(g_hInst, MAKEINTRESOURCEA(IDI_MAINICON));
            if (!icon) icon = LoadIconA(NULL, IDI_APPLICATION);
            SendDlgItemMessageA(dlg, IDC_ABOUT_ICON, STM_SETICON, (WPARAM)icon, 0);
        }
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(dlg, 1);
            g_dialogPause = 2;
        }
        return TRUE;

    case WM_MOUSEMOVE:
        UrlMouseMove(dlg, lParam, kAboutUrl);
        break;

    case WM_LBUTTONDOWN:
        if (UrlClick(dlg, lParam, kAboutUrl))
            return FALSE;
        break;

    case WM_CTLCOLORSTATIC:
        return UrlCtlColor(wParam, lParam);
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Name entry (0x404370, id == 0x3ea)                                  */
/* ------------------------------------------------------------------ */
static char *s_nameOut = NULL;
static int   s_nameCap = 0;

BOOL CALLBACK NameDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;
    switch (msg)
    {
    case WM_INITDIALOG:
        g_dialogPause = 1;
        CenterDialog(dlg);
        SetText(dlg, IDOK, L(0x51));
        SetWindowTextA(dlg, L(0x10)); /* "Game over" */
        SetText(dlg, IDC_NAME_LABEL, L(0x15)); /* "Please enter your name" */
        SetDlgItemTextA(dlg, IDC_NAME_EDIT, g_lastName.c_str());
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            char buf[32];
            buf[0] = 0;
            GetDlgItemTextA(dlg, IDC_NAME_EDIT, buf, 25);
            buf[24] = 0;
            if (!CheckLatinName(buf))
                return TRUE;

            g_lastName = buf;
            if (s_nameOut && s_nameCap > 0)
                lstrcpynA(s_nameOut, buf, s_nameCap);

            EndDialog(dlg, 1);
            g_dialogPause = 2;
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Leaders table (0x404370, id == 0x3eb)                               */
/* ------------------------------------------------------------------ */
BOOL CALLBACK LeadersDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (msg)
    {
    case WM_INITDIALOG:
        g_dialogPause = 1;
        CenterDialog(dlg);
        SetText(dlg, IDOK, L(0x51));
        SetWindowTextA(dlg, L(0x12));
        {
            int mode = LeaderMode();
            for (int i = 0; i < LEADER_SLOTS; ++i)
            {
                const LeaderEntry &e = g_leaders[mode][i];
                SetDlgItemTextA(dlg, IDC_LEADER_NAME0 + i, e.name);
                SetDlgItemInt(dlg, IDC_LEADER_SCORE0 + i, (UINT)e.score, TRUE);
                std::string t = FormatClock((int)e.timeSeconds);
                SetDlgItemTextA(dlg, IDC_LEADER_TIME0 + i, t.c_str());
            }
        }
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(dlg, 1);
            g_dialogPause = 2;
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Options (0x404ab0)                                                  */
/* ------------------------------------------------------------------ */
static char s_optSndJump[1024];
static char s_optSndDestroy[1024];
static char s_optSndMove[1024];
static char s_optSndCant[1024];

static void OptionsInit(HWND dlg)
{
    g_dialogPause = 1;
    CenterDialog(dlg);
    SetText(dlg, IDOK, L(0x51));
    SetText(dlg, IDCANCEL, L(0x52));

    lstrcpynA(s_optSndMove,    g_sndMove.c_str(),    sizeof(s_optSndMove));
    lstrcpynA(s_optSndDestroy, g_sndDestroy.c_str(), sizeof(s_optSndDestroy));
    lstrcpynA(s_optSndJump,    g_sndJump.c_str(),    sizeof(s_optSndJump));
    lstrcpynA(s_optSndCant,    g_sndCant.c_str(),    sizeof(s_optSndCant));

    SetWindowTextA(dlg, L(0x13));
    SetText(dlg, IDC_OPT_GROUP1, L(0x1f));
    SetText(dlg, IDC_OPT_GROUP2, L(0x20));
    SetText(dlg, IDC_OPT_GROUP3, L(0x21));
    SetText(dlg, IDC_OPT_AUTOLOAD, L(0x22));
    SetText(dlg, IDC_OPT_AUTOSAVE, L(0x23));

    SetText(dlg, IDC_OPT_NEXT0, L(0x28));
    SetText(dlg, IDC_OPT_NEXT1, L(0x29));
    SetText(dlg, IDC_OPT_NEXT2, L(0x2a));
    SetText(dlg, IDC_OPT_NEXT3, L(0x2b));

    SetText(dlg, IDC_OPT_DELAY0, L(0x2c));
    SetText(dlg, IDC_OPT_DELAY1, L(0x2d));
    SetText(dlg, IDC_OPT_DELAY2, L(0x2e));
    SetText(dlg, IDC_OPT_DELAY3, L(0x2f));

    SetText(dlg, IDC_OPT_LABEL0, L(0x30));
    SetText(dlg, IDC_OPT_LABEL1, L(0x31));
    SetText(dlg, IDC_OPT_LABEL2, L(0x32));
    SetText(dlg, IDC_OPT_LABEL3, L(0x33));

    /* 0x404ab0: 2205 (0x89d) = Load Sound Set (L(0x48)), 2206 (0x89e) = Save Sound Set (L(0x47)) */
    SetText(dlg, IDC_OPT_SNDLOAD, L(0x48));
    SetText(dlg, IDC_OPT_SNDSAVE, L(0x47));

    int i;
    for (i = 0; i < 4; ++i)
        SetText(dlg, IDC_OPT_CHANGE0 + i, L(0x34));

    CheckDlgButton(dlg, IDC_OPT_NEXT0 + (g_nextColorMode & 3), BST_CHECKED);
    CheckDlgButton(dlg, IDC_OPT_AUTOSAVE, g_autoSave ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_OPT_AUTOLOAD, g_autoLoad ? BST_CHECKED : BST_UNCHECKED);

    /* Order matches 0x404ab0 lines 420-439:
       113/118 = Jump, 114/119 = Explosion, 115/120 = Movement, 116/121 = Appearance/Cant */
    short speeds[4] = { g_speedJump, g_speedExplosion, g_speedMovement, g_speedAppearance };
    for (i = 0; i < 4; ++i)
    {
        int mag = speeds[i] < 0 ? -speeds[i] : speeds[i];
        SetDlgItemInt(dlg, IDC_OPT_SPEED0 + i, (UINT)mag, FALSE);
        CheckDlgButton(dlg, IDC_OPT_DELAY0 + i,
                       speeds[i] > 0 ? BST_CHECKED : BST_UNCHECKED);
    }
}

static void OptionsApply(HWND dlg)
{
    g_sndMove    = s_optSndMove;
    g_sndDestroy = s_optSndDestroy;
    g_sndJump    = s_optSndJump;
    g_sndCant    = s_optSndCant;

    g_autoSave = (IsDlgButtonChecked(dlg, IDC_OPT_AUTOSAVE) == BST_CHECKED);
    g_autoLoad = (IsDlgButtonChecked(dlg, IDC_OPT_AUTOLOAD) == BST_CHECKED);

    short s;
    s = (short)GetDlgItemInt(dlg, IDC_OPT_SPEED0, NULL, FALSE);
    g_speedJump = s;
    UpdateJumpTimer();
    if (IsDlgButtonChecked(dlg, IDC_OPT_DELAY0) != BST_CHECKED)
        g_speedJump = (short)(-g_speedJump);

    s = (short)GetDlgItemInt(dlg, IDC_OPT_SPEED1, NULL, FALSE);
    g_speedExplosion = (IsDlgButtonChecked(dlg, IDC_OPT_DELAY1) == BST_CHECKED) ? s : (short)(-s);

    s = (short)GetDlgItemInt(dlg, IDC_OPT_SPEED2, NULL, FALSE);
    g_speedMovement = (IsDlgButtonChecked(dlg, IDC_OPT_DELAY2) == BST_CHECKED) ? s : (short)(-s);

    s = (short)GetDlgItemInt(dlg, IDC_OPT_SPEED3, NULL, FALSE);
    g_speedAppearance = (IsDlgButtonChecked(dlg, IDC_OPT_DELAY3) == BST_CHECKED) ? s : (short)(-s);

    NoteGameAction();

    for (int i = 0; i < 4; ++i)
        if (IsDlgButtonChecked(dlg, IDC_OPT_NEXT0 + i) == BST_CHECKED)
            g_nextColorMode = i;

    DrawNextPreview();
    if (!g_hintsHidden)
        DrawHintOnField();
    Present();
}

BOOL CALLBACK OptionsDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (msg)
    {
    case WM_INITDIALOG:
        OptionsInit(dlg);
        return TRUE;

    case WM_COMMAND:
    {
        int id = LOWORD(wParam);
        int code = HIWORD(wParam);

        if (id == IDOK)
        {
            OptionsApply(dlg);
            EndDialog(dlg, 1);
            g_dialogPause = 2;
            return TRUE;
        }
        if (id == IDCANCEL)
        {
            EndDialog(dlg, 1);
            g_dialogPause = 2;
            return TRUE;
        }

        if (code != BN_CLICKED)
            return FALSE;

        if (id == IDC_OPT_LANGUAGE)
        {
            SelectLanguageFile(dlg);
            MessageBoxA(g_hWnd, "Please re-run the game for changes to take effect.",
                        "Lines 98", MB_OK);
            EndDialog(dlg, 1);
            g_dialogPause = 2;
            return TRUE;
        }
        if (id == IDC_OPT_CHANGE0) { ChooseSoundFile(dlg, s_optSndJump,    sizeof(s_optSndJump));    return FALSE; }
        if (id == IDC_OPT_CHANGE1) { ChooseSoundFile(dlg, s_optSndDestroy, sizeof(s_optSndDestroy)); return FALSE; }
        if (id == IDC_OPT_CHANGE2) { ChooseSoundFile(dlg, s_optSndMove,    sizeof(s_optSndMove));    return FALSE; }
        if (id == IDC_OPT_CHANGE3) { ChooseSoundFile(dlg, s_optSndCant,    sizeof(s_optSndCant));    return FALSE; }

        if (id == IDC_OPT_PLAY0) { PlaySoundRaw(s_optSndJump,    SND_ASYNC); return FALSE; }
        if (id == IDC_OPT_PLAY1) { PlaySoundRaw(s_optSndDestroy, SND_ASYNC); return FALSE; }
        if (id == IDC_OPT_PLAY2) { PlaySoundRaw(s_optSndMove,    SND_ASYNC); return FALSE; }
        if (id == IDC_OPT_PLAY3) { PlaySoundRaw(s_optSndCant,    SND_ASYNC); return FALSE; }

        if (id == IDC_OPT_SNDLOAD)
        {
            char path[1024];
            if (ChooseSoundSetFile(dlg, path, sizeof(path), false))
            {
                std::string j = s_optSndJump, d = s_optSndDestroy,
                            m = s_optSndMove, c = s_optSndCant;
                if (LoadSoundSetPaths(path, j, d, m, c))
                {
                    lstrcpynA(s_optSndJump,    j.c_str(), sizeof(s_optSndJump));
                    lstrcpynA(s_optSndDestroy, d.c_str(), sizeof(s_optSndDestroy));
                    lstrcpynA(s_optSndMove,    m.c_str(), sizeof(s_optSndMove));
                    lstrcpynA(s_optSndCant,    c.c_str(), sizeof(s_optSndCant));
                }
            }
            return FALSE;
        }
        if (id == IDC_OPT_SNDSAVE)
        {
            char path[1024];
            if (ChooseSoundSetFile(dlg, path, sizeof(path), true))
                SaveSoundSetPaths(path, s_optSndJump, s_optSndDestroy,
                                  s_optSndMove, s_optSndCant);
            return FALSE;
        }
        break;
    }
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* New game parameters (0x404370, id == 0x3ef)                         */
/* ------------------------------------------------------------------ */
static void EnableCountdownRadios(HWND dlg, BOOL on)
{
    EnableWindow(GetDlgItem(dlg, IDC_NG_COEFF0), on);
    EnableWindow(GetDlgItem(dlg, IDC_NG_COEFF1), on);
    EnableWindow(GetDlgItem(dlg, IDC_NG_COEFF2), on);
    EnableWindow(GetDlgItem(dlg, IDC_NG_TIME0), on);
    EnableWindow(GetDlgItem(dlg, IDC_NG_TIME1), on);
    EnableWindow(GetDlgItem(dlg, IDC_NG_TIME2), on);
}

BOOL CALLBACK NewGameDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (msg)
    {
    case WM_INITDIALOG:
        g_dialogPause = 1;
        CenterDialog(dlg);
        SetWindowTextA(dlg, L(0x0f));
        SetText(dlg, IDOK, L(0x51));
        SetText(dlg, IDCANCEL, L(0x52));
        SetText(dlg, IDC_NG_GROUP1, L(0x1e));
        SetText(dlg, IDC_NG_GROUP2, L(0x02));
        SetText(dlg, IDC_NG_LABEL0, L(0x27));
        SetText(dlg, IDC_NG_LABEL1, L(0x26));
        SetText(dlg, IDC_NG_TIMER, L(0x24));
        SetText(dlg, IDC_NG_COUNTDOWN, L(0x25));

        CheckDlgButton(dlg, IDC_NG_TYPE0 + (g_gameType % 3), BST_CHECKED);
        CheckDlgButton(dlg, IDC_NG_BALLS0 + (g_newBalls - 3), BST_CHECKED);

        {
            BOOL timerOn = (g_turnTimer > 0) ? TRUE : FALSE;
            int shown = g_turnTimer < 0 ? -g_turnTimer : g_turnTimer;
            CheckDlgButton(dlg, IDC_NG_TIMER, timerOn ? BST_CHECKED : BST_UNCHECKED);
            SetDlgItemInt(dlg, IDC_NG_TIMEREDIT, (UINT)shown, FALSE);
            EnableWindow(GetDlgItem(dlg, IDC_NG_TIMEREDIT), timerOn);
        }

        EnableCountdownRadios(dlg, g_countdown ? TRUE : FALSE);
        CheckDlgButton(dlg, IDC_NG_COUNTDOWN, g_countdown ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(dlg, IDC_NG_COEFF0 + (g_timeCoeff % 3), BST_CHECKED);
        CheckDlgButton(dlg, IDC_NG_TIME0 + (g_startTimeIdx % 3), BST_CHECKED);
        return TRUE;

    case WM_COMMAND:
    {
        int id = LOWORD(wParam);
        if (id == IDC_NG_TIMER)
        {
            BOOL on = (IsDlgButtonChecked(dlg, IDC_NG_TIMER) == BST_CHECKED);
            EnableWindow(GetDlgItem(dlg, IDC_NG_TIMEREDIT), on);
            return FALSE;
        }
        if (id == IDC_NG_COUNTDOWN)
        {
            BOOL on = (IsDlgButtonChecked(dlg, IDC_NG_COUNTDOWN) == BST_CHECKED);
            EnableCountdownRadios(dlg, on);
            return FALSE;
        }
        if (id == IDOK || id == IDCANCEL)
        {
            /* Preserves original 0x404370 (0x404550..0x40466f) behavior verbatim:
               both IDOK and IDCANCEL read controls, IDC_NG_COEFF0..2 all write 0,
               and IDC_NG_TIME0 checks IDC_NG_TYPE0 (0x65) while all three write 1.
               See patches/0002-fix-newgame-countdown-radios.patch. */
            if (IsDlgButtonChecked(dlg, IDC_NG_TYPE0) == BST_CHECKED) g_gameType = 0;
            if (IsDlgButtonChecked(dlg, IDC_NG_TYPE1) == BST_CHECKED) g_gameType = 1;
            if (IsDlgButtonChecked(dlg, IDC_NG_TYPE2) == BST_CHECKED) g_gameType = 2;

            if (IsDlgButtonChecked(dlg, IDC_NG_BALLS0) == BST_CHECKED) g_newBalls = 3;
            if (IsDlgButtonChecked(dlg, IDC_NG_BALLS1) == BST_CHECKED) g_newBalls = 4;
            if (IsDlgButtonChecked(dlg, IDC_NG_BALLS2) == BST_CHECKED) g_newBalls = 5;

            g_countdown = (IsDlgButtonChecked(dlg, IDC_NG_COUNTDOWN) == BST_CHECKED);

            int val = (int)GetDlgItemInt(dlg, IDC_NG_TIMEREDIT, NULL, FALSE);
            if (IsDlgButtonChecked(dlg, IDC_NG_TIMER) != BST_CHECKED)
                val = -val;
            g_turnTimer = val;

            if (IsDlgButtonChecked(dlg, IDC_NG_COEFF0) == BST_CHECKED) g_timeCoeff = 0;
            if (IsDlgButtonChecked(dlg, IDC_NG_COEFF1) == BST_CHECKED) g_timeCoeff = 0;
            if (IsDlgButtonChecked(dlg, IDC_NG_COEFF2) == BST_CHECKED) g_timeCoeff = 0;

            if (IsDlgButtonChecked(dlg, IDC_NG_TYPE0)  == BST_CHECKED) g_startTimeIdx = 1;
            if (IsDlgButtonChecked(dlg, IDC_NG_TIME1)  == BST_CHECKED) g_startTimeIdx = 1;
            if (IsDlgButtonChecked(dlg, IDC_NG_TIME2)  == BST_CHECKED) g_startTimeIdx = 1;

            EndDialog(dlg, id);
            g_dialogPause = 2;
            return TRUE;
        }
        break;
    }
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Confirmation dialog (0x401350 / 0x404370 id == 0x3f0)               */
/* ------------------------------------------------------------------ */
static int s_confirmKind = 0; /* 0 = cancel game (0x4e), 1 = step back (0x4f), 2 = load (0x50) */

BOOL CALLBACK MessageDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (msg)
    {
    case WM_INITDIALOG:
        g_dialogPause = 1;
        CenterDialog(dlg);
        SetWindowTextA(dlg, L(0x4d));
        SetText(dlg, IDOK, L(0x51));
        SetText(dlg, IDCANCEL, L(0x52));
        if (s_confirmKind == 0) SetText(dlg, IDC_MSG_TEXT, L(0x4e));
        if (s_confirmKind == 1) SetText(dlg, IDC_MSG_TEXT, L(0x4f));
        if (s_confirmKind == 2) SetText(dlg, IDC_MSG_TEXT, L(0x50));
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK)
        {
            EndDialog(dlg, IDOK);
            g_dialogPause = 2;
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(dlg, IDCANCEL);
            g_dialogPause = 2;
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Shareware Reminder & Enter Code (0x408280 / 0x4088c0)               */
/* ------------------------------------------------------------------ */
static const char *kRegisterUrl = "http://sorcerersoft.com/lines98/register.htm";
static int  s_reminderTicks = 0; /* counts up to 5 (starts at 3 for russian.txt 0x968) */
static RECT s_reminderRect;
static bool s_reminderRectValid = false;
static bool s_enterCodeResult = false;

BOOL CALLBACK RegisterDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (msg)
    {
    case WM_INITDIALOG:
        DebugLog("RegisterDlgProc init");
        g_dialogPause = 1;
        s_urlHot = false;
        CenterDialogScreen(dlg);
        GetWindowRect(dlg, &s_reminderRect);
        s_reminderRectValid = true;

        SetText(dlg, IDOK, L(0x1a));
        SetText(dlg, IDC_REG_TEXT, L(0x16));
        SetText(dlg, IDC_REG_ENTERCODE, L(0x17));
        SetText(dlg, IDC_REG_HELP, L(0x18));
        SetText(dlg, IDC_REG_REGISTER, L(0x19));

        {
            int days = g_todayDay - g_firstRunDay;
            /* 0x408280: russian.txt is 0x968 bytes -> skips expiry and uses 2s countdown */
            bool isRussian = (g_langFileSize == 0x968);
            if (!isRussian &&
                (days > 7 || g_todayDay < g_firstRunDay || g_runCount > 100))
            {
                /* Original leaves Continue (IDOK) DISABLED and writes L(6) into control 200. */
                SetText(dlg, IDC_REG_SECONDS, L(6));
                s_reminderTicks = 0;
                return TRUE;
            }

            char num[32], buf[256];
            _snprintf(num, sizeof(num), "%d", days);
            num[sizeof(num) - 1] = 0;
            _snprintf(buf, sizeof(buf), L(5), num);
            buf[sizeof(buf) - 1] = 0;
            SetText(dlg, IDC_REG_DAYS, buf);

            s_reminderTicks = isRussian ? 3 : 0;
            int rem = 5 - s_reminderTicks;
            _snprintf(num, sizeof(num), "%d", rem);
            num[sizeof(num) - 1] = 0;
            _snprintf(buf, sizeof(buf), L(7), num);
            buf[sizeof(buf) - 1] = 0;
            SetText(dlg, IDC_REG_SECONDS, buf);

            EnableWindow(GetDlgItem(dlg, IDOK), FALSE);
            SetTimer(dlg, 3, 1000, NULL);
        }
        return TRUE;

    case WM_TIMER:
        if (wParam == 3)
        {
            ++s_reminderTicks;
            if (s_reminderTicks >= 5)
            {
                s_reminderTicks = 5;
                SetText(dlg, IDC_REG_SECONDS, "");
                KillTimer(dlg, 3);
                EnableWindow(GetDlgItem(dlg, IDOK), TRUE);
            }
            else
            {
                char num[32], buf[256];
                _snprintf(num, sizeof(num), "%d", 5 - s_reminderTicks);
                num[sizeof(num) - 1] = 0;
                _snprintf(buf, sizeof(buf), L(7), num);
                buf[sizeof(buf) - 1] = 0;
                SetText(dlg, IDC_REG_SECONDS, buf);
            }
            return TRUE;
        }
        break;

    case WM_COMMAND:
    {
        int id = LOWORD(wParam);
        if (id == IDC_REG_HELP)
        {
            WinHelpA(dlg, "lines98.hlp", HELP_CONTEXT, 0x38f);
            return TRUE;
        }
        if (id == IDOK)
        {
            /* 0x408280: ignore Continue until countdown has finished */
            if (s_reminderTicks != 5)
                return TRUE;
            EndDialog(dlg, IDOK);
            g_dialogPause = 2;
            return TRUE;
        }
        if (id == IDC_REG_ENTERCODE)
        {
            EndDialog(dlg, IDC_REG_ENTERCODE);
            g_dialogPause = 2;
            return TRUE;
        }
        if (id == IDC_REG_REGISTER || id == IDCANCEL)
        {
            EndDialog(dlg, IDC_REG_REGISTER);
            g_dialogPause = 2;
            return TRUE;
        }
        break;
    }

    case WM_MOUSEMOVE:
        UrlMouseMove(dlg, lParam, kRegisterUrl);
        break;

    case WM_LBUTTONDOWN:
        if (UrlClick(dlg, lParam, kRegisterUrl))
            return FALSE;
        break;

    case WM_CTLCOLORSTATIC:
        return UrlCtlColor(wParam, lParam);
    }
    return FALSE;
}

BOOL CALLBACK EnterCodeDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (msg)
    {
    case WM_INITDIALOG:
        g_dialogPause = 1;
        if (s_reminderRectValid)
        {
            RECT dw;
            GetWindowRect(dlg, &dw);
            int w = dw.right - dw.left, h = dw.bottom - dw.top;
            int x = s_reminderRect.left + ((s_reminderRect.right - s_reminderRect.left) - w) / 2;
            int y = s_reminderRect.top + ((s_reminderRect.bottom - s_reminderRect.top) - h) / 2;
            MoveWindow(dlg, x, y, w, h, TRUE);
        }
        else
        {
            CenterDialogScreen(dlg);
        }
        SetWindowTextA(dlg, L(0x14));
        SetText(dlg, IDOK, L(0x51));
        SetText(dlg, IDC_CODE_LABEL0, L(0x1b));
        SetText(dlg, IDC_CODE_LABEL1, L(0x1c));
        SetText(dlg, IDC_CODE_LABEL2, L(0x1d));
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK)
        {
            char name[100], email[100], code[100];
            name[0] = email[0] = code[0] = 0;
            GetDlgItemTextA(dlg, IDC_CODE_NAME, name, sizeof(name));
            GetDlgItemTextA(dlg, IDC_CODE_EMAIL, email, sizeof(email));
            GetDlgItemTextA(dlg, IDC_CODE_CODE, code, sizeof(code));

            s_enterCodeResult = SaveRegistration(name, email, code);
            EndDialog(dlg, IDOK);
            g_dialogPause = 2;
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            s_enterCodeResult = false;
            EndDialog(dlg, IDCANCEL);
            g_dialogPause = 2;
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Helpers used by main.cpp / game.cpp / savegame.cpp                  */
/* ------------------------------------------------------------------ */
void ShowAbout(HWND owner)
{
    DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_ABOUT), owner, AboutDlgProc, 0);
}

void ShowLeaders(HWND owner)
{
    DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_LEADERS), owner, LeadersDlgProc, 0);
}

void ShowOptions(HWND owner)
{
    DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_OPTIONS), owner, OptionsDlgProc, 0);
}

bool ShowNewGameDialog(HWND owner)
{
    return DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_NEWGAME), owner,
                           NewGameDlgProc, 0) == IDOK;
}

bool ShowNameDialog(HWND owner, char *nameBuf, int bufSize)
{
    s_nameOut = nameBuf;
    s_nameCap = bufSize;
    DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_NAME), owner, NameDlgProc, 0);
    s_nameOut = NULL;
    s_nameCap = 0;
    return true;
}

/* 0x401350: 0 = cancel game, 1 = step back, 2 = load game */
bool ShowConfirmDialog(HWND owner, int kind)
{
    s_confirmKind = kind;
    return DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_MESSAGE), owner,
                           MessageDlgProc, 0) == IDOK;
}

/* 0x4088c0: returns true to keep running the game, false to exit immediately */
bool ShowRegisterFlow(HWND owner, bool &outRegisteredNow)
{
    outRegisteredNow = false;
    if (g_registered)
        return true;

    INT_PTR r = DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_REGISTER), owner,
                                RegisterDlgProc, 0);
    if (r == IDC_REG_REGISTER)
        return false; /* Exit */

    if (r != IDC_REG_ENTERCODE)
        return true;  /* Continue */

    s_enterCodeResult = false;
    INT_PTR er = DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_ENTERCODE), owner,
                                 EnterCodeDlgProc, 0);
    if (er == IDCANCEL)
        return false;

    if (!s_enterCodeResult)
    {
        /* 0x4088c0: Wrong Code -> error box and exit (DAT_00421220 = 'f') */
        MessageBoxA(owner, L(8), L(3), MB_OK | MB_ICONERROR);
        return false;
    }

    MessageBoxA(owner, L(9), L(4), MB_OK);
    outRegisteredNow = true;
    return true;
}
