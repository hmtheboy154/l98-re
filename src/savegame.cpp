/*
 * savegame.cpp - in-memory snapshot and .l98 save files
 *
 * Original: 0x406260 (Ctrl+S snapshot to memory), 0x4062f0 (Ctrl+L
 *           restore), 0x406e50 (write file), 0x407010 (read file).
 *
 * The original file starts with the 3-byte tag "L98", followed by the
 * game state.  Older 100-byte saves are still accepted (no tag).
 */
#include "lines98.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#pragma pack(push, 1)
struct FileHeader
{
    char          tag[3];       /* "L98" */
    unsigned char version;      /* 1 */
    unsigned char flags;
    unsigned char gameType;     /* 0..2, +3 when countdown */
    int           score;
    int           highScore;
    int           timeLeft;
    unsigned char newBalls;
    unsigned char countdown;
    unsigned char timeCoeff;
    unsigned char nextColorMode;
    unsigned char board[BOARD_CELLS];
    unsigned short elapsed;
    unsigned char nextColor[MAX_NEXT];
    unsigned char nextX[MAX_NEXT];
    unsigned char nextY[MAX_NEXT];
};
#pragma pack(pop)

struct MemoryGame
{
    bool valid;
    FileHeader header;
};
static MemoryGame s_mem;

static void CaptureHeader(FileHeader &h)
{
    memset(&h, 0, sizeof(h));
    memcpy(h.tag, "L98", 3);
    h.version = 1;
    h.gameType = (unsigned char)(g_gameType + (g_countdown ? 3 : 0));
    h.score = g_score;
    h.highScore = g_highScore;
    h.timeLeft = g_timeLeft;
    h.newBalls = (unsigned char)g_newBalls;
    h.countdown = g_countdown ? 1 : 0;
    h.timeCoeff = (unsigned char)g_timeCoeff;
    h.nextColorMode = (unsigned char)g_nextColorMode;
    h.elapsed = (unsigned short)(g_elapsed < 0 ? 0 : (g_elapsed > 65535 ? 65535 : g_elapsed));

    int i;
    for (i = 0; i < BOARD_CELLS; ++i)
        h.board[i] = (unsigned char)(g_board[i] < 0 ? 0xff : g_board[i]);

    for (i = 0; i < MAX_NEXT; ++i)
    {
        h.nextColor[i] = (unsigned char)(g_nextColor[i] < 0 ? 0 : g_nextColor[i]);
        h.nextX[i] = (unsigned char)(g_nextX[i] < 0 ? 0 : g_nextX[i]);
        h.nextY[i] = (unsigned char)(g_nextY[i] < 0 ? 0 : g_nextY[i]);
    }
}

static void ApplyHeader(const FileHeader &h)
{
    g_gameType = h.gameType % 3;
    g_countdown = (h.gameType >= 3) || h.countdown != 0;
    g_score = h.score;
    g_highScore = h.highScore;
    g_timeLeft = h.timeLeft;
    g_newBalls = h.newBalls;
    if (g_newBalls < 3 || g_newBalls > MAX_NEXT) g_newBalls = 3;
    g_timeCoeff = h.timeCoeff;
    if (g_timeCoeff > 2) g_timeCoeff = 0;
    g_nextColorMode = h.nextColorMode;
    g_elapsed = h.elapsed;

    int i;
    for (i = 0; i < BOARD_CELLS; ++i)
        g_board[i] = (h.board[i] == 0xff) ? EMPTY : (int)h.board[i];

    for (i = 0; i < MAX_NEXT; ++i)
    {
        g_nextColor[i] = h.nextColor[i] % COLOR_COUNT;
        g_nextX[i] = h.nextX[i] % BOARD_W;
        g_nextY[i] = h.nextY[i] % BOARD_H;
    }

    g_startTick = GetTickCount() - (unsigned int)g_elapsed * 1000u;
    g_hasSelection = false;
    g_gameActive = true;
    g_paused = false;
    ResetStepBack();
}

bool SaveGameToFile(const char *path)
{
    FileHeader h;
    CaptureHeader(h);

    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write((const char *)&h, sizeof(h));
    return f.good();
}

static bool LoadLegacy100(std::ifstream &f)
{
    unsigned char buf[100];
    f.seekg(0, std::ios::beg);
    f.read((char *)buf, sizeof(buf));
    if (f.gcount() != (std::streamsize)sizeof(buf))
        return false;

    /* 0x407010: gameType, score, 12 bytes of next data, 2 bytes,
       then 81 board bytes. */
    g_gameType = buf[0] % 3;
    g_countdown = buf[0] >= 3;
    memcpy(&g_score, buf + 1, 4);
    g_highScore = g_score;
    g_timeLeft = 0;
    g_timeCoeff = 0;
    g_newBalls = 3;

    for (int i = 0; i < BOARD_CELLS; ++i)
    {
        unsigned char b = buf[19 + i];
        g_board[i] = (b == 0xff) ? EMPTY : (int)b;
    }

    g_elapsed = 0;
    g_startTick = GetTickCount();
    g_hasSelection = false;
    g_gameActive = true;
    g_paused = false;
    ResetStepBack();
    return true;
}

bool LoadGameFromFile(const char *path)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;

    f.seekg(0, std::ios::end);
    std::streamoff size = f.tellg();
    f.seekg(0, std::ios::beg);

    if (size == 100)
        return LoadLegacy100(f);

    FileHeader h;
    f.read((char *)&h, sizeof(h));
    if (f.gcount() != (std::streamsize)sizeof(h))
        return false;
    if (memcmp(h.tag, "L98", 3) != 0 || h.version > 1)
        return false;

    ApplyHeader(h);
    DrawEverything();
    return true;
}

void DoSaveGame(HWND owner)
{
    char file[MAX_PATH];
    file[0] = 0;

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner ? owner : g_hWnd;
    ofn.lpstrFilter = "Lines 98 Files (*.l98)\0*.l98\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L(0x4a);
    ofn.lpstrDefExt = "l98";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT;

    if (!GetSaveFileNameA(&ofn)) return;
    SaveGameToFile(file);
}

void DoLoadGame(HWND owner)
{
    char file[MAX_PATH];
    file[0] = 0;

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner ? owner : g_hWnd;
    ofn.lpstrFilter = "Lines 98 Files (*.l98)\0*.l98\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L(0x49);
    ofn.lpstrDefExt = "l98";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;

    if (!GetOpenFileNameA(&ofn)) return;
    if (LoadGameFromFile(file))
        DrawEverything();
}

/* ------------------------------------------------------------------ */
/* Ctrl+S / Ctrl+L in-memory slot                                      */
/* ------------------------------------------------------------------ */
void SaveGameToMemory()
{
    CaptureHeader(s_mem.header);
    s_mem.valid = true;
}

bool LoadGameFromMemory()
{
    if (!s_mem.valid) return false;
    ApplyHeader(s_mem.header);
    DrawEverything();
    return true;
}
