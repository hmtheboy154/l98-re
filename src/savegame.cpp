/*
 * savegame.cpp - in-memory snapshot (Ctrl+S / Ctrl+L) and .l98 save files
 *
 * Original: 0x406260 (save to memory), 0x4062f0 (restore from memory),
 *           0x406e50 (write .l98 file), 0x407010 (read .l98 file),
 *           0x4032f0 (load entry point), 0x408d10 (save/open file dialog).
 *
 * Byte-compatible v5.0 .l98 file format (105 bytes total):
 *   [0..2]   "L98"
 *   [3]      loadCount (0x41e272)        -- note: original 0x407010 reads [3] into stepBackCount
 *   [4]      stepBackCount (0x41e271)    -- and [4] into loadCount (preserved for compatibility)
 *   [5]      gameType + countdown*3
 *   [6..9]   int32 score
 *   [10..13] uint32 rngSeed (pre-next-colors RNG state)
 *   [14..17] int32 turnTimer
 *   [18]     uint8 newBalls
 *   [19]     uint8 timeLeft (low byte, matching 0x406e50)
 *   [20]     uint8 timeCoeff
 *   [21]     uint8 startTimeIdx
 *   [22..23] uint16 elapsed
 *   [24..104] uint8 board[81] (0xff = empty, 0..6 = color)
 *
 * Legacy 100-byte .l98 files (no "L98" header) are also decoded verbatim
 * matching 0x407010.
 */
#include "lines98.h"
#include <cstdio>
#include <cstring>

MemSavedGame g_memSave;

/* Default in-memory saved board from original .data at 0x411628:
   an X-diagonal pattern of color-0 balls. */
void InitDefaultMemSave()
{
    memset(&g_memSave, 0, sizeof(g_memSave));
    g_memSave.newBalls = 3;
    for (int y = 0; y < BOARD_H; ++y)
    {
        for (int x = 0; x < BOARD_W; ++x)
        {
            g_memSave.board[y * BOARD_W + x] =
                (x == y || x + y == BOARD_W - 1) ? 0 : EMPTY;
        }
    }
}

/* 0x406260: Ctrl+S (also called by SaveConfig when AutoSave is enabled) */
void SaveGameToMemory()
{
    g_memSave.score = g_score;
    memcpy(g_memSave.board, g_board, sizeof(g_board));
    g_memSave.elapsed = GetElapsedSeconds();
    g_memSave.loadCount = g_loadCount;
    g_memSave.stepBackCount = g_stepBackCount;
    g_memSave.gameTypeMode = (unsigned char)((g_gameType % 3) + (g_countdown ? 3 : 0));
    g_memSave.coeff = (unsigned char)g_timeCoeff;
    g_memSave.startTime = (unsigned char)g_startTimeIdx;
    g_memSave.newBalls = (unsigned char)g_newBalls;
    g_memSave.turnTimer = g_turnTimer;
    g_memSave.rngSeed = GetPreNextRngState();
}

/* 0x4062f0: Ctrl+L (also called on startup when AutoLoad is enabled) */
bool LoadGameFromMemory()
{
    if (g_memSave.stepBackCount < 4 && g_memSave.loadCount == 1)
    {
        if (!ShowConfirmDialog(g_hWnd, 2))
            return false;
    }

    g_score = g_memSave.score;
    memcpy(g_board, g_memSave.board, sizeof(g_board));
    g_loadCount = g_memSave.loadCount;
    g_stepBackCount = g_memSave.stepBackCount;
    g_countdown = ((signed char)g_memSave.gameTypeMode > 2);
    g_gameType = (int)((signed char)g_memSave.gameTypeMode % 3);
    if (g_gameType < 0) g_gameType = 0;
    g_startTimeIdx = (int)(signed char)g_memSave.startTime;
    g_newBalls = (int)(signed char)g_memSave.newBalls;
    if (g_newBalls < 3 || g_newBalls > MAX_NEXT) g_newBalls = 3;
    g_timeCoeff = (int)(signed char)g_memSave.coeff;
    g_turnTimer = g_memSave.turnTimer;
    g_elapsed = g_memSave.elapsed;

    RestoreNextFromSeed(g_memSave.rngSeed);
    ++g_loadCount;
    return true;
}

/* 0x406e50: write 105-byte .l98 file */
bool SaveGameToFile(const char *path)
{
    if (!path || !*path) return false;

    HANDLE h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_WRITE, NULL,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;

    unsigned char buf[105];
    int p = 0;

    buf[p++] = 'L';
    buf[p++] = '9';
    buf[p++] = '8';
    buf[p++] = g_loadCount;
    buf[p++] = g_stepBackCount;
    buf[p++] = (unsigned char)((g_gameType % 3) + (g_countdown ? 3 : 0));

    int score = g_score;
    unsigned int seed = GetPreNextRngState();
    int turnTimer = g_turnTimer;
    memcpy(buf + p, &score, 4);     p += 4;
    memcpy(buf + p, &seed, 4);      p += 4;
    memcpy(buf + p, &turnTimer, 4); p += 4;

    buf[p++] = (unsigned char)g_newBalls;
    buf[p++] = (unsigned char)(g_timeLeft & 0xff);
    buf[p++] = (unsigned char)g_timeCoeff;
    buf[p++] = (unsigned char)g_startTimeIdx;

    /* Original 0x406e50 writes DAT_0041e28c (g_memSave.elapsed) directly without
       calling GetElapsedSeconds(). See patches/0006-fix-l98-save-elapsed-time.patch. */
    unsigned short elapsed16 = (unsigned short)(g_memSave.elapsed & 0xffff);
    memcpy(buf + p, &elapsed16, 2); p += 2;

    for (int i = 0; i < BOARD_CELLS; ++i)
        buf[p++] = (g_board[i] == EMPTY) ? (unsigned char)0xff : (unsigned char)g_board[i];

    DWORD written = 0;
    BOOL ok = WriteFile(h, buf, (DWORD)p, &written, NULL);
    CloseHandle(h);
    return ok && written == 105;
}

/* 0x407010: read 105-byte v5 or 100-byte legacy .l98 file */
bool LoadGameFromFile(const char *path)
{
    if (!path || !*path) return false;

    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;

    DWORD fileSize = GetFileSize(h, NULL);
    DWORD got = 0;

    if (fileSize == 100)
    {
        unsigned char buf[100];
        if (!ReadFile(h, buf, 100, &got, NULL) || got != 100)
        {
            CloseHandle(h);
            return false;
        }
        CloseHandle(h);

        g_gameType = (int)(signed char)buf[0];
        if (g_gameType < 0 || (g_gameType > 2 && g_gameType < 10)) g_gameType = 0;
        memcpy(&g_score, buf + 1, 4);

        unsigned int packedNext[3];
        memcpy(packedNext, buf + 5, 12);

        unsigned short elapsed16 = 0;
        memcpy(&elapsed16, buf + 17, 2);
        g_elapsed = g_memSave.elapsed = (int)elapsed16;

        for (int i = 0; i < BOARD_CELLS; ++i)
            g_board[i] = (buf[19 + i] == 0xff) ? EMPTY : (int)buf[19 + i];

        for (int k = 0; k < 3; ++k)
        {
            unsigned int pos = packedNext[k] / 10u;
            g_nextX[k] = (int)(pos % 9u);
            g_nextY[k] = (int)(pos / 9u);
            g_nextColor[k] = (int)(packedNext[k] % 10u);
        }

        g_newBalls = 3;
        g_loadCount = 1;
        g_stepBackCount = 0;
        g_countdown = false;
        return true;
    }

    unsigned char buf[105];
    if (!ReadFile(h, buf, 105, &got, NULL) || got < 105)
    {
        CloseHandle(h);
        return false;
    }
    CloseHandle(h);

    if (memcmp(buf, "L98", 3) != 0)
        return false;

    /* Match 0x407010 byte [3] / [4] confirmation check and swapped assignment.
       See patches/0005-fix-l98-swapped-counters.patch. */
    signed char b3 = (signed char)buf[3];
    signed char b4 = (signed char)buf[4];
    if (b3 < 4 && b4 == 1)
    {
        if (!ShowConfirmDialog(g_hWnd, 2))
            return false;
    }

    g_stepBackCount = (unsigned char)b3;
    g_loadCount = (unsigned char)b4;

    signed char gt = (signed char)buf[5];
    g_countdown = (gt > 2);
    g_gameType = (int)(gt % 3);
    if (g_gameType < 0) g_gameType = 0;

    unsigned int seed = 0;
    memcpy(&g_score, buf + 6, 4);
    memcpy(&seed, buf + 10, 4);
    memcpy(&g_turnTimer, buf + 14, 4);

    g_newBalls = (int)(signed char)buf[18];
    if (g_newBalls < 3 || g_newBalls > MAX_NEXT) g_newBalls = 3;
    g_timeLeft = (int)buf[19];
    g_timeCoeff = (int)(signed char)buf[20];
    g_startTimeIdx = (int)(signed char)buf[21];

    unsigned short elapsed16 = 0;
    memcpy(&elapsed16, buf + 22, 2);
    g_elapsed = g_memSave.elapsed = (int)elapsed16;

    for (int i = 0; i < BOARD_CELLS; ++i)
        g_board[i] = (buf[24 + i] == 0xff) ? EMPTY : (int)buf[24 + i];

    RestoreNextFromSeed(seed);
    ++g_loadCount;
    return true;
}

/* 0x4032f0: common loader for "*" (in-memory) or file path */
void LoadGameEntry(const char *pathOrStar)
{
    g_gameActive = true;
    NoteGameAction();

    if (!pathOrStar || !*pathOrStar)
        return;

    bool ok;
    if (pathOrStar[0] == '*')
        ok = LoadGameFromMemory();
    else
        ok = LoadGameFromFile(pathOrStar);

    if (!ok)
        return;

    SetStepBackEnabled(false);
    SetElapsedBase(g_elapsed);
    ResetCountdownTick();
    g_hasSelection = false;

    RenderBackground();
    DrawNextPreview();
    DrawHighScore();
    DrawScore();
    DrawGameType();
    DrawBoard();
    if (HasRoomForNextBalls())
        DrawHintOnField();
    else
        GenerateNextColors();
    DrawTime(false);
    Present();
}

/* 0x408d10: Save / Load file dialog */
static bool ChooseSaveLoadPath(HWND owner, bool save, char *outPath, int outSize)
{
    char file[1024];
    file[0] = 0;

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner ? owner : g_hWnd;
    ofn.lpstrFilter = "Lines 98 Files (*.l98)\0*.l98\0All Files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof(file);
    ofn.lpstrInitialDir = g_baseDir[0] ? g_baseDir : NULL;
    ofn.lpstrTitle = L(save ? 0x4a : 0x49);
    /* Original 0x408d10 uses 0x804 (OFN_PATHMUSTEXIST | OFN_HIDEREADONLY) on save.
       See patches/0006-fix-l98-save-elapsed-time.patch. */
    ofn.Flags = save ? (OFN_PATHMUSTEXIST | OFN_HIDEREADONLY)
                     : (OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY);
    ofn.lpstrDefExt = "l98";

    BOOL ok = save ? GetSaveFileNameA(&ofn) : GetOpenFileNameA(&ofn);
    if (g_baseDir[0])
        SetCurrentDirectoryA(g_baseDir);

    if (!ok)
        return false;

    lstrcpynA(outPath, file, outSize);
    return true;
}

void DoSaveGame(HWND owner)
{
    char file[1024];
    if (!ChooseSaveLoadPath(owner, true, file, sizeof(file)))
        return;
    SaveGameToFile(file);
}

void DoLoadGame(HWND owner)
{
    char file[1024];
    if (!ChooseSaveLoadPath(owner, false, file, sizeof(file)))
        return;
    LoadGameEntry(file);
}
