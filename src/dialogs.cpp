/*
 * dialogs.cpp - dialog procedures
 *
 * Original procedures:
 *   0x405340 About, 0x404370 Name/Leaders/NewGame, 0x404ab0 Options,
 *   0x408280 Register reminder / Enter Code.
 */
#include "lines98.h"
#include "resource.h"
#include <shellapi.h>
#include <cstdio>
#include <cstring>
#include <string>

std::string g_dialogMessage;

static void SetText(HWND dlg, int id, const char *text)
{
    SetDlgItemTextA(dlg, id, text ? text : "");
}

static void CenterDialogOnRect(HWND dlg, const RECT &owner)
{
    RECT r;
    GetWindowRect(dlg, &r);
    int w = r.right - r.left, h = r.bottom - r.top;
    int x = owner.left + ((owner.right - owner.left) - w) / 2;
    int y = owner.top + ((owner.bottom - owner.top) - h) / 2;
    SetWindowPos(dlg, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static void CenterDialog(HWND dlg)
{
    RECT owner;
    HWND parent = GetParent(dlg);
    if (!parent) parent = g_hWnd;
    if (!parent) return;
    GetWindowRect(parent, &owner);
    CenterDialogOnRect(dlg, owner);
}

/* The original reminder dialog is not positioned by FUN_00408990; it is
   centered on the desktop. */
static void CenterDialogScreen(HWND dlg)
{
    RECT r;
    GetWindowRect(dlg, &r);
    int w = r.right - r.left, h = r.bottom - r.top;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    SetWindowPos(dlg, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

/* ------------------------------------------------------------------ */
/* URL static control (shared by About and the reminder)               */
/* ------------------------------------------------------------------ */
#define IDC_URL_STATIC 12321
static bool s_urlHot = false;

/* Original: WM_MOUSEMOVE + ChildWindowFromPoint, IDC_HAND cursor. */
static void UrlMouseMove(HWND dlg, LPARAM lParam)
{
    POINT pt;
    pt.x = (short)LOWORD(lParam);
    pt.y = (short)HIWORD(lParam);
    HWND child = ChildWindowFromPoint(dlg, pt);
    bool hot = child && GetDlgCtrlID(child) == IDC_URL_STATIC;
    if (hot)
        SetCursor(LoadCursorA(NULL, MAKEINTRESOURCEA(32649))); /* IDC_HAND */
    if (hot != s_urlHot)
    {
        s_urlHot = hot;
        InvalidateRect(GetDlgItem(dlg, IDC_URL_STATIC), NULL, TRUE);
    }
}

/* Original: WM_LBUTTONDOWN + ShellExecute on the URL static. */
static bool UrlClick(HWND dlg, LPARAM lParam)
{
    POINT pt;
    pt.x = (short)LOWORD(lParam);
    pt.y = (short)HIWORD(lParam);
    HWND child = ChildWindowFromPoint(dlg, pt);
    if (child && GetDlgCtrlID(child) == IDC_URL_STATIC)
    {
        char url[512];
        GetDlgItemTextA(dlg, IDC_URL_STATIC, url, sizeof(url));
        url[sizeof(url) - 1] = 0;
        ShellExecuteA(dlg, "open", url, NULL, NULL, SW_SHOWNORMAL);
        return true;
    }
    return false;
}

static BOOL UrlCtlColor(HWND dlg, WPARAM wParam, LPARAM lParam)
{
    if (GetDlgCtrlID((HWND)lParam) == IDC_URL_STATIC)
    {
        HDC dc = (HDC)wParam;
        SetTextColor(dc, s_urlHot ? RGB(0x33, 0x66, 0xff) : RGB(0, 0, 255));
        SetBkColor(dc, GetSysColor(COLOR_BTNFACE));
        return (BOOL)(DWORD_PTR)GetSysColorBrush(COLOR_BTNFACE);
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* About (0x405340)                                                    */
/* ------------------------------------------------------------------ */
BOOL CALLBACK AboutDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_INITDIALOG:
        s_urlHot = false;
        CenterDialog(dlg);
        SetWindowTextA(dlg, L(0x11));
        SetText(dlg, IDOK, L(0x51));
        SetText(dlg, IDC_ABOUT_TITLE,
                "Lines 98"
                " Ver 5.0   Compiled: 8 Feb, 2004\r\n"
                "Copyright \xa9 1997-2004 SORCERER Soft");
        SetText(dlg, IDC_ABOUT_URL, "http://sorcerersoft.com/lines98/");
        if (g_registered)
        {
            char reg[192];
            _snprintf(reg, sizeof(reg), "Registered to: %s", g_regName);
            reg[sizeof(reg) - 1] = 0;
            SetText(dlg, IDC_ABOUT_STATUS, reg);
        }
        else
        {
            SetText(dlg, IDC_ABOUT_STATUS, "- Unregistered Shareware -");
        }

        /* 0x4018a0 builds "CopyrightLine1\nCopyrightLine2" from skin.ini. */
        {
            char skin[512];
            _snprintf(skin, sizeof(skin), "%s\r\n%s",
                      g_skin.copyright1.c_str(), g_skin.copyright2.c_str());
            skin[sizeof(skin) - 1] = 0;
            SetText(dlg, IDC_ABOUT_COPY, skin);
        }

        {
            HICON icon = LoadIconA(NULL, IDI_APPLICATION);
            SendDlgItemMessageA(dlg, IDC_ABOUT_ICON, STM_SETICON, (WPARAM)icon, 0);
        }
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        break;

    case WM_MOUSEMOVE:
        UrlMouseMove(dlg, lParam);
        break;

    case WM_LBUTTONDOWN:
        if (UrlClick(dlg, lParam))
            return TRUE;
        break;

    case WM_CTLCOLORSTATIC:
        return UrlCtlColor(dlg, wParam, lParam);
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Name entry (0x404370, DAT_00421328 == 0x3ea)                        */
/* ------------------------------------------------------------------ */
BOOL CALLBACK NameDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_INITDIALOG:
        CenterDialog(dlg);
        SetWindowTextA(dlg, L(0x15));
        SetText(dlg, IDC_NAME_LABEL, L(0x1b));
        SetDlgItemTextA(dlg, IDC_NAME_EDIT, (const char *)lParam);
        SendDlgItemMessageA(dlg, IDC_NAME_EDIT, EM_SETSEL, 0, -1);
        SetFocus(GetDlgItem(dlg, IDC_NAME_EDIT));
        return FALSE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK)
        {
            char name[64];
            GetDlgItemTextA(dlg, IDC_NAME_EDIT, name, sizeof(name));
            if (!name[0])
                return TRUE;
            if (lParam)
                lstrcpynA((char *)lParam, name, 64);
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Leaders table (0x404370, DAT_00421328 == 0x3eb)                     */
/* ------------------------------------------------------------------ */
BOOL CALLBACK LeadersDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (msg)
    {
    case WM_INITDIALOG:
        CenterDialog(dlg);
        SetWindowTextA(dlg, L(0x12));
        SetText(dlg, IDOK, L(0x51));
        {
            int mode = LeaderMode();
            for (int i = 0; i < LEADER_SLOTS; ++i)
            {
                const LeaderEntry &e = g_leaders[mode][i];
                SetDlgItemTextA(dlg, IDC_LEADER_NAME0 + i, e.name);
                SetDlgItemInt(dlg, IDC_LEADER_SCORE0 + i,
                              (UINT)(e.score < 0 ? 0 : e.score), TRUE);
                std::string t = FormatClock((int)e.timeSeconds);
                SetDlgItemTextA(dlg, IDC_LEADER_TIME0 + i, t.c_str());
            }
        }
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Options (0x404ab0)                                                  */
/* ------------------------------------------------------------------ */
static void OptionsInit(HWND dlg)
{
    CenterDialog(dlg);
    SetWindowTextA(dlg, L(0x13));
    SetText(dlg, IDOK, L(0x51));
    SetText(dlg, IDCANCEL, L(0x52));

    SetText(dlg, IDC_OPT_GROUP1, L(0x1f));
    SetText(dlg, IDC_OPT_GROUP2, L(0x20));
    SetText(dlg, IDC_OPT_GROUP3, L(0x21));
    SetText(dlg, IDC_OPT_AUTOLOAD, L(0x22));
    SetText(dlg, IDC_OPT_AUTOSAVE, L(0x23));

    SetText(dlg, IDC_OPT_NEXT0, L(0x28));
    SetText(dlg, IDC_OPT_NEXT1, L(0x29));
    SetText(dlg, IDC_OPT_NEXT2, L(0x2a));
    SetText(dlg, IDC_OPT_NEXT3, L(0x2b));

    SetText(dlg, IDC_OPT_LABEL0, L(0x30));
    SetText(dlg, IDC_OPT_LABEL1, L(0x31));
    SetText(dlg, IDC_OPT_LABEL2, L(0x32));
    SetText(dlg, IDC_OPT_LABEL3, L(0x33));

    SetText(dlg, IDC_OPT_DELAY0, L(0x2c));
    SetText(dlg, IDC_OPT_DELAY1, L(0x2d));
    SetText(dlg, IDC_OPT_DELAY2, L(0x2e));
    SetText(dlg, IDC_OPT_DELAY3, L(0x2f));

    SetText(dlg, IDC_OPT_CHANGE0, L(0x34));
    SetText(dlg, IDC_OPT_CHANGE1, L(0x34));
    SetText(dlg, IDC_OPT_CHANGE2, L(0x34));
    SetText(dlg, IDC_OPT_CHANGE3, L(0x34));

    SetText(dlg, IDC_OPT_SNDSAVE, L(0x47));
    SetText(dlg, IDC_OPT_SNDLOAD, L(0x48));
    SetText(dlg, IDC_OPT_LANGUAGE, "Language");

    CheckRadioButton(dlg, IDC_OPT_NEXT0, IDC_OPT_NEXT3,
                     IDC_OPT_NEXT0 + (g_nextColorMode & 3));
    CheckDlgButton(dlg, IDC_OPT_AUTOSAVE, g_autoSave ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dlg, IDC_OPT_AUTOLOAD, g_autoLoad ? BST_CHECKED : BST_UNCHECKED);

    int speeds[4] = { g_speedJump, g_speedExplosion, g_speedMovement, g_speedAppearance };
    for (int i = 0; i < 4; ++i)
    {
        SetDlgItemInt(dlg, IDC_OPT_SPEED0 + i,
                      (UINT)(speeds[i] < 0 ? -speeds[i] : speeds[i]), FALSE);
        CheckDlgButton(dlg, IDC_OPT_DELAY0 + i,
                       speeds[i] > 0 ? BST_CHECKED : BST_UNCHECKED);
    }

    /* Make sure the dialog is painted immediately; Wine can otherwise
       leave the first exposure black while the game timers run. */
    InvalidateRect(dlg, NULL, TRUE);
    UpdateWindow(dlg);
}

static void ChooseSound(HWND dlg, int index)
{
    char file[MAX_PATH];
    file[0] = 0;

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = dlg;
    ofn.lpstrFilter = "WAVe Files (*.wav)\0*.wav\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L(0x4c);
    ofn.lpstrDefExt = "wav";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;

    if (!GetOpenFileNameA(&ofn)) return;

    switch (index)
    {
    case 0: g_sndJump = file; break;
    case 1: g_sndDestroy = file; break;
    case 2: g_sndMove = file; break;
    case 3: g_sndCant = file; break;
    }
}

static void OptionsApply(HWND dlg)
{
    int i;
    for (i = 0; i < 4; ++i)
    {
        BOOL translated = FALSE;
        UINT v = GetDlgItemInt(dlg, IDC_OPT_SPEED0 + i, &translated, FALSE);
        int s = translated ? (int)v : 100;
        if (s > 1000) s = 1000;
        if (IsDlgButtonChecked(dlg, IDC_OPT_DELAY0 + i) != BST_CHECKED)
            s = -s;

        switch (i)
        {
        case 0: g_speedJump = s; break;
        case 1: g_speedExplosion = s; break;
        case 2: g_speedMovement = s; break;
        case 3: g_speedAppearance = s; break;
        }
    }

    for (i = 0; i < 4; ++i)
        if (IsDlgButtonChecked(dlg, IDC_OPT_NEXT0 + i) == BST_CHECKED)
            g_nextColorMode = i;

    g_autoSave = IsDlgButtonChecked(dlg, IDC_OPT_AUTOSAVE) == BST_CHECKED;
    g_autoLoad = IsDlgButtonChecked(dlg, IDC_OPT_AUTOLOAD) == BST_CHECKED;

    NoteGameAction();
    SaveConfig();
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
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (id == IDCANCEL)
        {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }

        /* Button notifications only; edit controls also send EN_CHANGE
           with the same control id. */
        if (code != BN_CLICKED)
            break;

        if (id == IDC_OPT_LANGUAGE)
        {
            SelectLanguageFile(dlg);
            MessageBoxA(dlg, "Please re-run the game for changes to take effect.",
                        "Lines 98", MB_OK | MB_ICONINFORMATION);
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (id == IDC_OPT_SNDSAVE)
        {
            SelectSoundSet(dlg, true);
            return TRUE;
        }
        if (id == IDC_OPT_SNDLOAD)
        {
            SelectSoundSet(dlg, false);
            return TRUE;
        }
        if (id >= IDC_OPT_CHANGE0 && id <= IDC_OPT_CHANGE3)
        {
            ChooseSound(dlg, id - IDC_OPT_CHANGE0);
            return TRUE;
        }
        if (id >= IDC_OPT_PLAY0 && id <= IDC_OPT_PLAY3)
        {
            switch (id - IDC_OPT_PLAY0)
            {
            case 0: PlaySoundFile(g_sndJump); break;
            case 1: PlaySoundFile(g_sndDestroy); break;
            case 2: PlaySoundFile(g_sndMove); break;
            case 3: PlaySoundFile(g_sndCant); break;
            }
            return TRUE;
        }
        break;
    }
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* New game parameters (0x404370, DAT_00421328 == 0x3ef)               */
/* ------------------------------------------------------------------ */
BOOL CALLBACK NewGameDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (msg)
    {
    case WM_INITDIALOG:
        CenterDialog(dlg);
        SetWindowTextA(dlg, L(0x0f));
        SetText(dlg, IDOK, L(0x51));
        SetText(dlg, IDCANCEL, L(0x52));
        SetText(dlg, IDC_NG_GROUP1, L(0x1e));   /* Game Type */
        SetText(dlg, IDC_NG_GROUP2, L(0x02));   /* Balls Count */
        SetText(dlg, IDC_NG_LABEL0, L(0x27));   /* Coefficient */
        SetText(dlg, IDC_NG_LABEL1, L(0x26));   /* Starting Time */
        SetText(dlg, IDC_NG_TIMER, L(0x24));
        SetText(dlg, IDC_NG_COUNTDOWN, L(0x25));

        CheckRadioButton(dlg, IDC_NG_TYPE0, IDC_NG_TYPE2,
                         IDC_NG_TYPE0 + (g_gameType % 3));
        CheckRadioButton(dlg, IDC_NG_BALLS0, IDC_NG_BALLS2,
                         IDC_NG_BALLS0 + (g_newBalls - 3));
        CheckDlgButton(dlg, IDC_NG_COUNTDOWN,
                       g_countdown ? BST_CHECKED : BST_UNCHECKED);
        {
            /* The visible Timer field is the original's idle-snapshot
               timeout (DAT_0041ec1c).  A negative value means the timer
               is disabled but keeps its absolute value, exactly as the
               original 0x404370 does. */
            BOOL timerOn = g_idleTimer > 0;
            int  shown = g_idleTimer < 0 ? -g_idleTimer : g_idleTimer;
            CheckDlgButton(dlg, IDC_NG_TIMER, timerOn ? BST_CHECKED : BST_UNCHECKED);
            SetDlgItemInt(dlg, IDC_NG_TIMEREDIT, (UINT)shown, FALSE);
            EnableWindow(GetDlgItem(dlg, IDC_NG_TIMEREDIT), timerOn);
        }
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_NG_TIMER && HIWORD(wParam) == BN_CLICKED)
        {
            BOOL on = IsDlgButtonChecked(dlg, IDC_NG_TIMER) == BST_CHECKED;
            EnableWindow(GetDlgItem(dlg, IDC_NG_TIMEREDIT), on);
            return TRUE;
        }
        if (LOWORD(wParam) == IDOK)
        {
            int i;
            for (i = 0; i < 3; ++i)
                if (IsDlgButtonChecked(dlg, IDC_NG_TYPE0 + i) == BST_CHECKED)
                    g_gameType = i;
            for (i = 0; i < 3; ++i)
                if (IsDlgButtonChecked(dlg, IDC_NG_BALLS0 + i) == BST_CHECKED)
                    g_newBalls = 3 + i;

            g_countdown = IsDlgButtonChecked(dlg, IDC_NG_COUNTDOWN) == BST_CHECKED;

            {
                BOOL translated = FALSE;
                UINT seconds = GetDlgItemInt(dlg, IDC_NG_TIMEREDIT, &translated, FALSE);
                int value = translated ? (int)seconds : 0;
                /* 0x404370: unchecked Timer stores a negative value, which
                   disables the idle snapshot while keeping the seconds. */
                if (IsDlgButtonChecked(dlg, IDC_NG_TIMER) == BST_CHECKED)
                    g_idleTimer = value;
                else
                    g_idleTimer = -value;
            }

            SaveConfig();
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Message / confirmation (0x404370, DAT_00421328 == 0x3f0)            */
/* ------------------------------------------------------------------ */
BOOL CALLBACK MessageDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (msg)
    {
    case WM_INITDIALOG:
        CenterDialog(dlg);
        SetWindowTextA(dlg, L(0x4d));
        SetText(dlg, IDOK, L(0x51));
        SetText(dlg, IDCANCEL, L(0x52));
        SetText(dlg, IDC_MSG_TEXT, g_dialogMessage.c_str());
        return TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK)
        {
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Registration (0x408280)                                             */
/* ------------------------------------------------------------------ */
static int s_reminderSeconds = 5;
static RECT s_reminderRect;
static bool s_reminderRectValid = false;

BOOL CALLBACK RegisterDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (msg)
    {
    case WM_INITDIALOG:
        DebugLog("RegisterDlgProc init");
        s_urlHot = false;
        CenterDialogScreen(dlg);
        GetWindowRect(dlg, &s_reminderRect);
        s_reminderRectValid = true;
        SetText(dlg, IDOK, L(0x1a));
        SetText(dlg, IDC_REG_ENTERCODE, L(0x17));
        SetText(dlg, IDC_REG_HELP, L(0x18));
        SetText(dlg, IDC_REG_REGISTER, L(0x19));
        SetText(dlg, IDC_REG_TEXT, L(0x16));

        {
            SYSTEMTIME st;
            GetSystemTime(&st);
            int today = (int)st.wDay + (int)st.wMonth * 30;
            int days = today - g_firstRunDay;

            /* 0x408280: a lang.txt of exactly 0x968 bytes bypasses the
               expiry test and uses a 2-second countdown. */
            bool specialLang = g_langFileSize == 0x968;
            if (!specialLang &&
                (days > 7 || today < g_firstRunDay || g_runCount > 100))
            {
                SetText(dlg, IDC_REG_DAYS, L(6)); /* expired */
                SetText(dlg, IDC_REG_SECONDS, "");
                EnableWindow(GetDlgItem(dlg, IDOK), TRUE);
                s_reminderSeconds = 0;
                return TRUE;
            }

            char num[32], buf[256];
            _snprintf(num, sizeof(num), "%d", days);
            num[sizeof(num) - 1] = 0;
            _snprintf(buf, sizeof(buf), L(5), num);
            buf[sizeof(buf) - 1] = 0;
            SetText(dlg, IDC_REG_DAYS, buf);
        }

        s_reminderSeconds = (g_langFileSize == 0x968) ? 2 : 5;
        {
            char num[16], buf[128];
            _snprintf(num, sizeof(num), "%d", s_reminderSeconds);
            num[sizeof(num) - 1] = 0;
            _snprintf(buf, sizeof(buf), L(7), num);
            buf[sizeof(buf) - 1] = 0;
            SetText(dlg, IDC_REG_SECONDS, buf);
        }
        EnableWindow(GetDlgItem(dlg, IDOK), FALSE);
        SetTimer(dlg, 3, 1000, NULL);
        return TRUE;

    case WM_TIMER:
        if (wParam == 3)
        {
            --s_reminderSeconds;
            if (s_reminderSeconds <= 0)
            {
                KillTimer(dlg, 3);
                SetText(dlg, IDC_REG_SECONDS, "");
                EnableWindow(GetDlgItem(dlg, IDOK), TRUE);
            }
            else
            {
                char num[16], buf[128];
                _snprintf(num, sizeof(num), "%d", s_reminderSeconds);
                num[sizeof(num) - 1] = 0;
                _snprintf(buf, sizeof(buf), L(7), num);
                buf[sizeof(buf) - 1] = 0;
                SetText(dlg, IDC_REG_SECONDS, buf);
            }
            return TRUE;
        }
        break;

    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case IDOK:
            EndDialog(dlg, IDOK);
            return TRUE;
        case IDC_REG_REGISTER:
            /* "Exit" exits the game, as in the original 0x408280. */
            EndDialog(dlg, IDC_REG_REGISTER);
            return TRUE;
        case IDC_REG_HELP:
            WinHelpA(dlg, "lines98.hlp", HELP_CONTEXT, 0x38f);
            return TRUE;
        case IDC_REG_ENTERCODE:
            EndDialog(dlg, IDC_REG_ENTERCODE);
            return TRUE;
        }
        break;

    case WM_MOUSEMOVE:
        UrlMouseMove(dlg, lParam);
        break;

    case WM_LBUTTONDOWN:
        if (UrlClick(dlg, lParam))
            return TRUE;
        break;

    case WM_CTLCOLORSTATIC:
        return UrlCtlColor(dlg, wParam, lParam);
    }
    return FALSE;
}

BOOL CALLBACK EnterCodeDlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    (void)lParam;

    switch (msg)
    {
    case WM_INITDIALOG:
        /* The original opens Enter Code over the just-closed reminder. */
        if (s_reminderRectValid)
            CenterDialogOnRect(dlg, s_reminderRect);
        else
            CenterDialog(dlg);
        SetWindowTextA(dlg, L(0x14));
        SetText(dlg, IDOK, L(0x51));
        SetText(dlg, IDC_CODE_LABEL0, L(0x1b));
        SetText(dlg, IDC_CODE_LABEL1, L(0x1c));
        SetText(dlg, IDC_CODE_LABEL2, L(0x1d));
        SetFocus(GetDlgItem(dlg, IDC_CODE_NAME));
        return FALSE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK)
        {
            char name[128], email[128], code[128];
            GetDlgItemTextA(dlg, IDC_CODE_NAME, name, sizeof(name));
            GetDlgItemTextA(dlg, IDC_CODE_EMAIL, email, sizeof(email));
            GetDlgItemTextA(dlg, IDC_CODE_CODE, code, sizeof(code));

            if (!IsRegistrationCodeValid(name, email, code))
            {
                /* 0x4088c0: title L(3) "Wrong Code", text L(8). */
                MessageBoxA(dlg, L(8), L(3), MB_OK | MB_ICONERROR);
                return TRUE;
            }

            SaveRegistration(name, email, code);
            /* 0x4088c0: title L(4) "Correct Code", text L(9), no icon. */
            MessageBoxA(dlg, L(9), L(4), MB_OK);
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Helpers used by main.cpp / game.cpp                                 */
/* ------------------------------------------------------------------ */
void ShowAbout(HWND owner)
{
    DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_ABOUT), owner,
                    AboutDlgProc, 0);
}

void ShowLeaders(HWND owner)
{
    DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_LEADERS), owner,
                    LeadersDlgProc, 0);
}

void ShowOptions(HWND owner)
{
    DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_OPTIONS), owner,
                    OptionsDlgProc, 0);
}

bool ShowNewGameDialog(HWND owner)
{
    return DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_NEWGAME), owner,
                           NewGameDlgProc, 0) == IDOK;
}

void ShowMessage(HWND owner, const char *text, bool confirm)
{
    g_dialogMessage = text ? text : "";
    if (confirm)
        DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_MESSAGE), owner,
                        MessageDlgProc, 0);
    else
        MessageBoxA(owner, g_dialogMessage.c_str(), L(0x4d), MB_OK | MB_ICONINFORMATION);
}

bool ShowRegisterReminder(HWND owner)
{
    if (g_registered) return true;

    INT_PTR r = DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_REGISTER), owner,
                                RegisterDlgProc, 0);

    if (r == IDC_REG_REGISTER)
        return false;               /* Exit was pressed. */
    if (r == IDC_REG_ENTERCODE)
        ShowEnterCode(owner);
    return true;
}

bool ShowEnterCode(HWND owner)
{
    return DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_ENTERCODE), owner,
                           EnterCodeDlgProc, 0) == IDOK;
}
