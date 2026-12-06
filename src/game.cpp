/*
 * game.cpp - board, rules, path finding, scoring, animations, turn flow
 *
 * Original function map:
 *   0x401300/0x401320/0x401340  LCG RNG (state * 0x15a4e35 + 1)
 *   0x402310/0x402340/0x402360  elapsed & countdown timers
 *   0x402550                    DrawHintOnField
 *   0x4025d0                    AnimateMove
 *   0x4026a0                    PickNextPosition
 *   0x402770                    AnimateAppearance
 *   0x402870/0x4028f0           GenerateNextColors / RestoreNextFromSeed
 *   0x402da0                    AnimateDestruction
 *   0x402f60                    MarkCellUnique
 *   0x402fb0/0x402ff0/0x403030  Step Back enable, SaveSnapshot, StepBack
 *   0x403100                    AddNextBalls (turn end)
 *   0x4031b0                    NewGame
 *   0x4033f0                    EndGame
 *   0x4058d0                    BoardCellEmpty
 *   0x4058f0/0x4059c0           flood count / flood mark (Blocks & SameGame)
 *   0x405a90                    DetectAndClearLines (Lines / Squares / Blocks)
 *   0x405eb0/0x405fb0/0x4060a0  shortest path finder
 *   0x406170                    HasRoomForNextBalls
 */
#include "lines98.h"
#include <mmsystem.h>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <cstdio>

int          g_board[BOARD_CELLS];
int          g_mark[BOARD_CELLS];

int          g_selX = 0, g_selY = 0;
int          g_selColor = 0;
int          g_selFrame = 0;
bool         g_hasSelection = false;

int          g_nextColor[MAX_NEXT] = { 0, 1, 2, 3, 4 };
int          g_nextX[MAX_NEXT] = { 0, 1, 2, 3, 4 };
int          g_nextY[MAX_NEXT] = { 0, 1, 2, 3, 4 };
bool         g_hintsHidden = false;

int          g_newBalls = 3;
int          g_gameType = 0;
bool         g_countdown = false;
int          g_timeCoeff = 0;
int          g_startTimeIdx = 0;
int          g_turnTimer = 0;
int          g_timeLeft = 0;
unsigned int g_startTick = 0;
int          g_elapsed = 0;
int          g_lastTimeDrawn = -1;

int          g_score = 0;
int          g_dialogPause = 0;
bool         g_gameActive = false;

short        g_speedJump = -100;
short        g_speedAppearance = 100;
short        g_speedExplosion = 100;
short        g_speedMovement = 100;

int          g_nextColorMode = 3;
bool         g_autoLoad = false;
bool         g_autoSave = false;

unsigned char g_stepBackCount = 0;
unsigned char g_loadCount = 0;

GameSnapshot g_snapshot;

static unsigned int s_rng = 0x12345678;     /* DAT_0042117c */
static unsigned int s_preNextRng = 0;       /* DAT_00421174 */
static unsigned int s_countdownTick = 0;    /* DAT_0041d054 */
static unsigned int s_lastActionTick = 0;   /* DAT_00416e2c */

/* ------------------------------------------------------------------ */
/* RNG (0x401300 / 0x401320 / 0x401340)                                */
/* ------------------------------------------------------------------ */
void SeedRng(unsigned int seed)
{
    s_rng = seed;
}

unsigned int GetRngState()
{
    return s_rng;
}

unsigned int GetPreNextRngState()
{
    return s_preNextRng;
}

void SetPreNextRngState(unsigned int seed)
{
    s_preNextRng = seed;
}

static unsigned int Rand15()
{
    s_rng = s_rng * 0x15a4e35u + 1u;
    return (s_rng >> 16) & 0x7fffu;
}

static int RandomRange(int n)
{
    if (n <= 0) return 0;
    return (int)((Rand15() * (unsigned int)n) >> 15);
}

int RandomColor()
{
    return RandomRange(COLOR_COUNT);
}

/* ------------------------------------------------------------------ */
/* Clock / timers (0x402310 / 0x402340 / 0x402360)                     */
/* ------------------------------------------------------------------ */
void SetElapsedBase(int seconds)
{
    g_startTick = GetTickCount() - (unsigned int)seconds * 1000u;
    g_lastTimeDrawn = -1;
}

int GetElapsedSeconds()
{
    return (int)((GetTickCount() - g_startTick) / 1000u);
}

void ResetCountdownTick()
{
    s_countdownTick = GetTickCount();
}

void NoteGameAction()
{
    s_lastActionTick = GetTickCount();
}

/* 0x402fb0 */
void SetStepBackEnabled(bool enabled)
{
    g_snapshot.valid = enabled;
    if (!g_hWnd) return;
    HMENU menu = GetMenu(g_hWnd);
    if (!menu) return;
    EnableMenuItem(menu, IDM_STEPBACK,
                   MF_BYCOMMAND | (enabled ? MF_ENABLED : MF_GRAYED));
}

/* 0x403ad0 WM_TIMER(2): turn-timeout timer.
   When g_turnTimer > 0 and the player has not acted for g_turnTimer seconds
   (while the window is active and no dialog is open), save an undo snapshot
   and drop the next balls onto the board automatically. */
void CheckTurnTimer()
{
    if (g_dialogPause == 2)
    {
        g_dialogPause = 0;
        s_lastActionTick = GetTickCount();
    }

    if (!g_gameActive)
        return;

    TickGameClock();

    if (g_dialogPause == 1 || g_turnTimer < 1)
        return;

    unsigned int now = GetTickCount();
    int diff = (int)(now - s_lastActionTick);
    if (diff < 0) diff = -diff;
    if (diff <= g_turnTimer * 1000)
        return;

    DebugLog("turn timeout after %d ms (timer=%d)", diff, g_turnTimer);
    SaveSnapshot();
    if (AddNextBalls())
        EndGame();
}

void TickGameClock()
{
    if (!g_gameActive) return;

    if (g_countdown)
    {
        unsigned int bonus = (unsigned int)(g_score / 1000);
        if (bonus > 10) bonus = 10;
        unsigned int interval = 1000u - bonus * 100u;

        unsigned int now = GetTickCount();
        if (now - s_countdownTick >= interval)
        {
            s_countdownTick = now;
            if (g_timeLeft > 0) --g_timeLeft;
        }
        DrawTime(true);
        if (g_timeLeft <= 0)
        {
            g_timeLeft = 0;
            EndGame();
        }
    }
    else
    {
        DrawTime(true);
    }
}

/* ------------------------------------------------------------------ */
/* Board helpers (0x4058d0 / 0x406170)                                 */
/* ------------------------------------------------------------------ */
bool BoardCellEmpty(int x, int y)
{
    if (x < 0 || x >= BOARD_W || y < 0 || y >= BOARD_H) return false;
    return g_board[y * BOARD_W + x] == EMPTY;
}

int CountEmptyCells()
{
    int n = 0;
    for (int i = 0; i < BOARD_CELLS; ++i)
        if (g_board[i] == EMPTY) ++n;
    return n;
}

bool HasRoomForNextBalls()
{
    return CountEmptyCells() >= g_newBalls;
}

int LeaderMode()
{
    int gt = g_gameType;
    if (gt >= 10) gt = gt % 3;
    if (gt < 0 || gt > 2) gt = 0;
    return (g_countdown ? 3 : 0) + gt;
}

/* ------------------------------------------------------------------ */
/* Next-ball selection (0x4026a0 / 0x402870 / 0x4028f0)                */
/* ------------------------------------------------------------------ */
static void PickNextPosition(int index)
{
    int x = 0, y = 0;
    for (int attempt = 0; attempt < 2000; ++attempt)
    {
        x = RandomRange(BOARD_W);
        y = RandomRange(BOARD_H);
        if (!BoardCellEmpty(x, y))
            continue;
        bool dup = false;
        for (int j = 0; j < index; ++j)
        {
            if (g_nextX[j] == x && g_nextY[j] == y)
            {
                dup = true;
                break;
            }
        }
        if (!dup)
            break;
    }
    g_nextX[index] = x;
    g_nextY[index] = y;
}

/* 0x402870: record RNG state, generate next colors & hint positions */
void GenerateNextColors()
{
    s_preNextRng = s_rng;

    if (g_newBalls < 1) g_newBalls = 3;
    if (g_newBalls > MAX_NEXT) g_newBalls = MAX_NEXT;

    for (int i = 0; i < g_newBalls; ++i)
        g_nextColor[i] = RandomColor();

    g_hintsHidden = true;
    if (HasRoomForNextBalls())
    {
        for (int i = 0; i < g_newBalls; ++i)
            PickNextPosition(i);
        DrawHintOnField();
        g_hintsHidden = false;
    }
}

/* 0x4028f0: restore RNG seed and regenerate exact next balls & hints */
void RestoreNextFromSeed(unsigned int seed)
{
    SeedRng(seed);
    GenerateNextColors();
}

/* ------------------------------------------------------------------ */
/* New game (0x4031b0)                                                 */
/* ------------------------------------------------------------------ */
void NewGame()
{
    DebugLog("NewGame type=%d balls=%d timer=%d countdown=%d",
             g_gameType, g_newBalls, g_turnTimer, (int)g_countdown);

    g_gameActive = true;
    g_stepBackCount = 0;
    g_loadCount = 0;
    SetStepBackEnabled(false);
    SetElapsedBase(0);

    /* Original 0x4031b0: ((startTimeIdx == 2) + 1 + startTimeIdx) * 900 -> 15/30/60 min */
    g_timeLeft = ((g_startTimeIdx == 2 ? 1 : 0) + 1 + g_startTimeIdx) * 900;
    ResetCountdownTick();

    RenderBackground();
    g_score = 0;
    g_hasSelection = false;
    g_selFrame = 0;

    DrawHighScore();
    DrawScore();

    if (g_gameType < 10)
    {
        for (int i = 0; i < BOARD_CELLS; ++i)
            g_board[i] = EMPTY;

        for (int n = 0; n < 5; ++n)
        {
            PickNextPosition(0);
            int c = RandomColor();
            g_board[g_nextY[0] * BOARD_W + g_nextX[0]] = c;
            DrawCell(g_nextX[0], g_nextY[0], c, 0);
        }
    }
    else
    {
        /* Easter egg (gameType >= 10): completely filled SameGame board */
        for (int y = 0; y < BOARD_H; ++y)
        {
            for (int x = 0; x < BOARD_W; ++x)
            {
                int c = RandomColor();
                g_board[y * BOARD_W + x] = c;
                DrawCell(x, y, c, 0);
            }
        }
    }

    GenerateNextColors();
    DrawNextPreview();
    DrawTime(false);
    DrawGameType();
    Present();
    NoteGameAction();
}

/* ------------------------------------------------------------------ */
/* Flood fill & line/square/block detection (0x4058f0..0x405a90)       */
/* ------------------------------------------------------------------ */
static void ClearMarks()
{
    memset(g_mark, 0, sizeof(g_mark));
}

/* 0x402f60 */
static void MarkUnique(int x, int y, int &count, bool &dirFlag)
{
    int idx = y * BOARD_W + x;
    if (g_mark[idx] == 0)
        ++count;
    g_mark[idx] = 1;
    dirFlag = false;
}

/* 0x4058f0: count connected cells of `color`, marking visited cells as -1 */
static int FloodCount(int y, int x, int color)
{
    int idx = y * BOARD_W + x;
    if (g_mark[idx] == -1)
        return 0;
    g_mark[idx] = -1;
    int total = 1;
    if (x < BOARD_W - 1 && g_board[idx + 1] == color)
        total += FloodCount(y, x + 1, color);
    if (y < BOARD_H - 1 && g_board[idx + BOARD_W] == color)
        total += FloodCount(y + 1, x, color);
    if (x > 0 && g_board[idx - 1] == color)
        total += FloodCount(y, x - 1, color);
    if (y > 0 && g_board[idx - BOARD_W] == color)
        total += FloodCount(y - 1, x, color);
    return total;
}

/* 0x4059c0: mark connected component of `color` as 1 */
static void FloodMark(int y, int x, int color)
{
    int idx = y * BOARD_W + x;
    if (g_mark[idx] == 1)
        return;
    g_mark[idx] = 1;
    if (x < BOARD_W - 1 && g_board[idx + 1] == color)
        FloodMark(y, x + 1, color);
    if (y < BOARD_H - 1 && g_board[idx + BOARD_W] == color)
        FloodMark(y + 1, x, color);
    if (x > 0 && g_board[idx - 1] == color)
        FloodMark(y, x - 1, color);
    if (y > 0 && g_board[idx - BOARD_W] == color)
        FloodMark(y - 1, x, color);
}

static int CountMarkedOnes()
{
    int n = 0;
    for (int i = 0; i < BOARD_CELLS; ++i)
        if (g_mark[i] == 1) ++n;
    return n;
}

/* 0x405a90: returns true if any shape was cleared */
bool DetectAndClearLines()
{
    bool cleared = false;

    if (g_gameType == 0)
    {
        /* Lines (gameType == 0): 5..9 in a row, bonus = total - 4 */
        for (int color = 0; color < COLOR_COUNT; ++color)
        {
            ClearMarks();
            int total = 0;
            bool okH = true, okV = true, okD1 = true, okD2 = true;

            for (int len = 9; len >= 5; --len)
            {
                for (int y = 0; y < BOARD_H; ++y)
                {
                    for (int x = 0; x < BOARD_W; ++x)
                    {
                        int k, m;
                        /* Horizontal */
                        if (okH && x + len <= BOARD_W)
                        {
                            m = 0;
                            for (k = 0; k < len; ++k)
                                if (g_board[y * BOARD_W + x + k] == color) ++m;
                            if (m == len)
                                for (k = 0; k < len; ++k)
                                    MarkUnique(x + k, y, total, okH);
                        }
                        /* Vertical */
                        if (okV && y + len <= BOARD_H)
                        {
                            m = 0;
                            for (k = 0; k < len; ++k)
                                if (g_board[(y + k) * BOARD_W + x] == color) ++m;
                            if (m == len)
                                for (k = 0; k < len; ++k)
                                    MarkUnique(x, y + k, total, okV);
                        }
                        /* Diagonal down-right */
                        if (okD1 && x + len <= BOARD_W && y + len <= BOARD_H)
                        {
                            m = 0;
                            for (k = 0; k < len; ++k)
                                if (g_board[(y + k) * BOARD_W + (x + k)] == color) ++m;
                            if (m == len)
                                for (k = 0; k < len; ++k)
                                    MarkUnique(x + k, y + k, total, okD1);
                        }
                        /* Diagonal down-left */
                        if (okD2 && x - len >= -1 && y + len <= BOARD_H)
                        {
                            m = 0;
                            for (k = 0; k < len; ++k)
                                if (g_board[(y + k) * BOARD_W + (x - k)] == color) ++m;
                            if (m == len)
                                for (k = 0; k < len; ++k)
                                    MarkUnique(x - k, y + k, total, okD2);
                        }
                    }
                }
            }

            if (total > 0)
            {
                cleared = true;
                AnimateDestruction(total - 4);
            }
        }
    }
    else if (g_gameType == 1)
    {
        /* Squares (gameType == 1, 0x405d06..0x405dd8): any 2x2 same-color square;
           bonus = total - 3.
           Preserves the original binary's misplaced row-loop brace at 0x405d6e
           (total accumulation and AnimateDestruction occur inside the y loop
           without clearing g_mark). See patches/0001-fix-squares-row-loop-scoring.patch. */
        for (int color = 0; color < COLOR_COUNT; ++color)
        {
            int total = 0;
            ClearMarks();
            for (int y = 0; y < BOARD_H - 1; ++y)
            {
                for (int x = 0; x < BOARD_W - 1; ++x)
                {
                    int i = y * BOARD_W + x;
                    if (g_board[i] == color &&
                        g_board[i + 1] == color &&
                        g_board[i + BOARD_W] == color &&
                        g_board[i + BOARD_W + 1] == color)
                    {
                        g_mark[i] = 1;
                        g_mark[i + 1] = 1;
                        g_mark[i + BOARD_W] = 1;
                        g_mark[i + BOARD_W + 1] = 1;
                    }
                }
                total += CountMarkedOnes();
                if (total > 3)
                {
                    cleared = true;
                    AnimateDestruction(total - 3);
                }
            }
        }
    }
    else
    {
        /* Blocks (gameType == 2, 0x405dd9): connected group > 6;
           bonus = total - 6. */
        for (int color = 0; color < COLOR_COUNT; ++color)
        {
            ClearMarks();
            for (int y = 0; y < BOARD_H; ++y)
            {
                for (int x = 0; x < BOARD_W; ++x)
                {
                    if (g_board[y * BOARD_W + x] == color &&
                        g_mark[y * BOARD_W + x] == 0)
                    {
                        if (FloodCount(y, x, color) > 6)
                            FloodMark(y, x, color);
                    }
                }
            }
            int total = CountMarkedOnes();
            if (total > 6)
            {
                cleared = true;
                AnimateDestruction(total - 6);
            }
        }
    }

    ClearMarks();
    return cleared;
}

/* ------------------------------------------------------------------ */
/* Path finding (0x405eb0 / 0x405fb0 / 0x4060a0)                       */
/* ------------------------------------------------------------------ */
bool FindPath(int sx, int sy, int tx, int ty, std::vector<POINT> &path)
{
    path.clear();
    if (sx < 0 || sx >= BOARD_W || sy < 0 || sy >= BOARD_H) return false;
    if (tx < 0 || tx >= BOARD_W || ty < 0 || ty >= BOARD_H) return false;
    if (!BoardCellEmpty(tx, ty)) return false;
    if (sx == tx && sy == ty) return false;

    int dist[BOARD_CELLS];
    int prev[BOARD_CELLS];
    int i;
    for (i = 0; i < BOARD_CELLS; ++i)
    {
        dist[i] = -1;
        prev[i] = -1;
    }

    int start = sy * BOARD_W + sx;
    int target = ty * BOARD_W + tx;
    int queue[BOARD_CELLS];
    int head = 0, tail = 0;

    dist[start] = 0;
    queue[tail++] = start;

    static const int dx[4] = { 0, 0, -1, 1 };
    static const int dy[4] = { -1, 1, 0, 0 };

    while (head < tail)
    {
        int idx = queue[head++];
        if (idx == target) break;

        int cx = idx % BOARD_W;
        int cy = idx / BOARD_W;

        for (int d = 0; d < 4; ++d)
        {
            int nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || nx >= BOARD_W || ny < 0 || ny >= BOARD_H) continue;
            int ni = ny * BOARD_W + nx;
            if (dist[ni] != -1) continue;
            if (g_board[ni] != EMPTY) continue;
            dist[ni] = dist[idx] + 1;
            prev[ni] = idx;
            queue[tail++] = ni;
        }
    }

    if (dist[target] < 0 || dist[target] >= 100)
        return false;

    for (i = target; i != -1; i = prev[i])
    {
        POINT p;
        p.x = i % BOARD_W;
        p.y = i / BOARD_W;
        path.push_back(p);
    }
    std::reverse(path.begin(), path.end());
    return true;
}

/* ------------------------------------------------------------------ */
/* Animations (0x4025d0 / 0x402770 / 0x402da0)                         */
/* ------------------------------------------------------------------ */
/* 0x4025d0 */
void AnimateMove(const std::vector<POINT> &path)
{
    if (path.size() < 2) return;

    int sx = path.front().x, sy = path.front().y;
    int tx = path.back().x,  ty = path.back().y;
    int color = g_board[sy * BOARD_W + sx];
    if (color == EMPTY) return;

    g_board[ty * BOARD_W + tx] = color;
    g_board[sy * BOARD_W + sx] = EMPTY;

    if (g_speedMovement > 0)
        PlayGameSound('m', SND_ASYNC);

    for (size_t i = 1; i < path.size(); ++i)
    {
        if (!g_hintsHidden)
            DrawHintOnField();
        DrawCell(path[i].x, path[i].y, color, 0);
        EraseCell(path[i - 1].x, path[i - 1].y);
        WaitScaled(g_skin.delayMove, g_speedMovement);
    }
}

/* 0x402770 */
void AnimateAppearance()
{
    int count = g_newBalls;
    if (count > MAX_NEXT) count = MAX_NEXT;

    int i;
    for (i = 0; i < count; ++i)
        g_board[g_nextY[i] * BOARD_W + g_nextX[i]] = g_nextColor[i];

    for (size_t f = 0; f < g_skin.ballAppearance.size(); ++f)
    {
        WaitScaled(g_skin.delayAppearance, g_speedAppearance);
        int frame = g_skin.ballAppearance[f];
        for (i = 0; i < count; ++i)
            DrawCell(g_nextX[i], g_nextY[i], g_nextColor[i], frame);
    }

    WaitScaled(g_skin.delayAppearance, g_speedAppearance);
    for (i = 0; i < count; ++i)
        DrawCell(g_nextX[i], g_nextY[i], g_nextColor[i], 0);
}

/* 0x402da0 (no bonus < 1 clamp; see patches/0003-fix-samegame-two-ball-score.patch) */
void AnimateDestruction(int bonus)
{
    int n = CountMarkedOnes();
    if (n <= 0) return;

    if (!g_hintsHidden)
        DrawHintOnField();

    if (g_speedExplosion > 0)
        PlayGameSound('d', SND_ASYNC);

    size_t frames = g_skin.ballDestruction.size();
    bool scoreDrawn = false;
    for (size_t f = 0; f < frames; ++f)
    {
        int frame = g_skin.ballDestruction[f];
        for (int y = 0; y < BOARD_H; ++y)
        {
            for (int x = 0; x < BOARD_W; ++x)
            {
                int idx = y * BOARD_W + x;
                if (g_mark[idx] != 1) continue;

                if (f == 0)
                {
                    g_score += bonus;
                    if (g_countdown)
                        g_timeLeft += bonus * 2;
                }
                if (f == frames - 1)
                {
                    EraseCell(x, y);
                    g_board[idx] = EMPTY;
                }
                else if (f == 1)
                {
                    DrawScore();
                    scoreDrawn = true;
                }
                else
                {
                    DrawCell(x, y, g_board[idx], frame);
                }
            }
        }
        WaitScaled(g_skin.delayDestruction, g_speedExplosion);
    }

    if (!scoreDrawn)
        DrawScore();

    if (g_countdown)
    {
        ResetCountdownTick();
        DrawTime(false);
    }

    for (int i = 0; i < BOARD_CELLS; ++i)
    {
        if (g_mark[i] == 1)
        {
            g_board[i] = EMPTY;
            EraseCell(i % BOARD_W, i / BOARD_W);
        }
    }

    if (CountEmptyCells() == BOARD_CELLS)
        AddNextBalls();

    if (!g_hintsHidden)
        DrawHintOnField();
}

/* ------------------------------------------------------------------ */
/* Turn flow (0x403100)                                                */
/* ------------------------------------------------------------------ */
bool AddNextBalls()
{
    NoteGameAction();

    if (!DetectAndClearLines())
    {
        if (!HasRoomForNextBalls())
            return true; /* game over */

        /* 0x403100: if a hint cell was just occupied by the moved ball,
           relocate that hint to the vacated source cell (g_selX, g_selY). */
        for (int i = 0; i < g_newBalls; ++i)
        {
            if (!BoardCellEmpty(g_nextX[i], g_nextY[i]))
            {
                if (BoardCellEmpty(g_selX, g_selY))
                {
                    g_nextX[i] = g_selX;
                    g_nextY[i] = g_selY;
                }
                else
                {
                    PickNextPosition(i);
                }
            }
        }

        AnimateAppearance();
        GenerateNextColors();
        DrawNextPreview();
        DetectAndClearLines();
    }

    return CountEmptyCells() == 0;
}

/* ------------------------------------------------------------------ */
/* Hidden SameGame click handler (0x403ad0 when gameType >= 10)        */
/* ------------------------------------------------------------------ */
static void OnSameGameClick(int px, int py)
{
    int relX = px - g_skin.ballX0;
    int relY = py - g_skin.ballY0;
    if (relX < 0 || relY < 0 ||
        relX > g_skin.ballW + g_skin.ballDX * 8 ||
        relY > g_skin.ballH + g_skin.ballDY * 8)
        return;

    int cx = relX / g_skin.ballDX;
    int cy = relY / g_skin.ballDY;
    if (cx < 0 || cx >= BOARD_W || cy < 0 || cy >= BOARD_H) return;

    int color = g_board[cy * BOARD_W + cx];
    if (color == EMPTY) return;

    ClearMarks();
    if (FloodCount(cy, cx, color) > 1)
        FloodMark(cy, cx, color);

    int count = CountMarkedOnes();
    if (count == 0)
    {
        PlayGameSound('c', SND_ASYNC);
        return;
    }

    AnimateDestruction(count - 2);

    /* Apply gravity row-by-row until no empty cells remain, matching 0x403ad0 */
    bool moved;
    do
    {
        moved = false;
        for (int y = BOARD_H - 1; y >= 0; --y)
        {
            for (int x = 0; x < BOARD_W; ++x)
            {
                if (g_board[y * BOARD_W + x] == EMPTY)
                {
                    moved = true;
                    for (int k = y; k >= 0; --k)
                    {
                        if (k == 0)
                            g_board[x] = RandomColor();
                        else
                            g_board[k * BOARD_W + x] = g_board[(k - 1) * BOARD_W + x];
                    }
                }
            }
        }
        DrawBoard();
        WaitScaled(g_skin.delayMove * 15, g_speedMovement);
    } while (moved);
}

/* ------------------------------------------------------------------ */
/* Mouse handling (WM_LBUTTONDOWN, 0x403ad0)                           */
/* ------------------------------------------------------------------ */
void OnBoardClick(int px, int py)
{
    if (!g_gameActive) return;

    if (g_gameType >= 10)
    {
        OnSameGameClick(px, py);
        return;
    }

    int relX = px - g_skin.ballX0;
    int relY = py - g_skin.ballY0;
    if (relX < 0 || relY < 0 ||
        relX > g_skin.ballW + g_skin.ballDX * 8 ||
        relY > g_skin.ballH + g_skin.ballDY * 8)
        return;

    int cx = relX / g_skin.ballDX;
    int cy = relY / g_skin.ballDY;
    if (cx < 0 || cx >= BOARD_W || cy < 0 || cy >= BOARD_H) return;

    if (!g_hasSelection)
    {
        if (BoardCellEmpty(cx, cy))
            return;
        g_selX = cx;
        g_selY = cy;
        g_selColor = g_board[cy * BOARD_W + cx];
        g_selFrame = 0;
        g_hasSelection = true;
        return;
    }

    std::vector<POINT> path;
    if (!FindPath(g_selX, g_selY, cx, cy, path))
    {
        if (!BoardCellEmpty(cx, cy))
        {
            /* Switch selection to clicked ball */
            DrawCell(g_selX, g_selY, g_board[g_selY * BOARD_W + g_selX], 0);
            g_selX = cx;
            g_selY = cy;
            g_selColor = g_board[cy * BOARD_W + cx];
            g_selFrame = 0;
            g_hasSelection = true;
        }
        else if (g_speedAppearance > 0)
        {
            /* Sign of g_speedAppearance controls Can't Move sound (0x403ad0). */
            PlayGameSound('c', SND_ASYNC);
        }
        return;
    }

    /* Valid move: unselect, save undo snapshot, animate move, finish turn */
    DrawCell(g_selX, g_selY, g_board[g_selY * BOARD_W + g_selX], 0);
    SaveSnapshot();
    g_hasSelection = false;

    AnimateMove(path);
    if (AddNextBalls())
        EndGame();
}

/* ------------------------------------------------------------------ */
/* Undo / Step Back (0x402ff0 / 0x403030)                              */
/* ------------------------------------------------------------------ */
void SaveSnapshot()
{
    SetStepBackEnabled(true);
    g_snapshot.score = g_score;
    memcpy(g_snapshot.board, g_board, sizeof(g_board));
    g_snapshot.rngSeed = s_preNextRng;
}

void StepBack()
{
    if (!g_snapshot.valid) return;

    /* 0x403030: 3 free Step Backs (0,1,2); on 4th (==3), confirm disqualification */
    if (g_stepBackCount == 3)
    {
        if (!ShowConfirmDialog(g_hWnd, 1))
            return;
    }

    NoteGameAction();
    SetStepBackEnabled(false);

    g_score = g_snapshot.score;
    memcpy(g_board, g_snapshot.board, sizeof(g_board));
    RestoreNextFromSeed(g_snapshot.rngSeed);

    RenderBackground();
    DrawNextPreview();
    g_hasSelection = false;
    DrawHighScore();
    DrawScore();
    DrawBoard();
    DrawGameType();
    DrawTime(false);
    if (HasRoomForNextBalls())
        DrawHintOnField();
    else
        GenerateNextColors();
    Present();

    ++g_stepBackCount;
}

/* ------------------------------------------------------------------ */
/* End of game (0x4033f0)                                              */
/* ------------------------------------------------------------------ */
void EndGame()
{
    if (!g_gameActive) return;
    g_gameActive = false;
    g_hasSelection = false;

    int finalSeconds = GetElapsedSeconds();
    LoadLeaders();

    int slot = -1;
    if (InsertLeaderPending(g_score, finalSeconds, slot))
    {
        char name[64];
        lstrcpynA(name, g_lastName.c_str(), sizeof(name));
        ShowNameDialog(g_hWnd, name, sizeof(name));
        SetLeaderName(LeaderMode(), slot, name);
        SaveLeaders();
    }

    ShowLeaders(g_hWnd);
    NewGame();
}
