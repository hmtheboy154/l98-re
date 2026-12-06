/*
 * game.cpp - board, rules, path finding, scoring, turn flow
 *
 * Original function map:
 *   0x4031b0  NewGame
 *   0x402870  generate next colors / hint positions
 *   0x4026a0  pick next-ball position
 *   0x4058f0  count connected same-color cells (Squares)
 *   0x4059c0  mark connected same-color cells (Squares)
 *   0x405a90  DetectAndClearLines
 *   0x405eb0  distance fill (path finding)
 *   0x405fb0  path reconstruction
 *   0x4060a0  FindPath
 *   0x402da0  AnimateDestruction
 *   0x402770  place next balls
 *   0x402550  draw hint
 *   0x403100  turn end / next balls / game over
 *   0x402ff0  SaveSnapshot
 *   0x403030  StepBack
 *   0x4033f0  game over + leader entry
 */
#include "lines98.h"
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <cstdio>

int          g_board[BOARD_CELLS];
int          g_mark[BOARD_CELLS];
int          g_selX = 0, g_selY = 0;
int          g_selFrame = 0;
bool         g_hasSelection = false;
int          g_nextColor[MAX_NEXT] = { 0, 1, 2, 3, 4 };
int          g_nextX[MAX_NEXT] = { 0, 1, 2, 3, 4 };
int          g_nextY[MAX_NEXT] = { 0, 1, 2, 3, 4 };
int          g_newBalls = 3;
int          g_gameType = 0;
bool         g_countdown = false;
int          g_timeCoeff = 0;
int          g_idleTimer = 0;
int          g_timeLeft = 0;
int          g_timeLimit = 0;
unsigned int g_startTick = 0;
int          g_elapsed = 0;
int          g_score = 0;
int          g_highScore = 0;
int          g_maxJumps = 100;
bool         g_paused = false;
bool         g_gameActive = false;
bool         g_demoMode = false;
int          g_speedJump = 100;
int          g_speedExplosion = 100;
int          g_speedMovement = 100;
int          g_speedAppearance = 100;
int          g_nextColorMode = 3;
bool         g_soundOn = true;
bool         g_autoLoad = false;
bool         g_autoSave = false;
GameSnapshot g_snapshot;

static unsigned int s_rng = 0x12345678;
static unsigned int s_clockTick = 0;
static unsigned int s_lastActionTick = 0;

static void SetStepBackEnabled(bool enabled)
{
    if (!g_hWnd) return;
    HMENU menu = GetMenu(g_hWnd);
    if (!menu) return;
    EnableMenuItem(menu, IDM_STEPBACK,
                   MF_BYCOMMAND | (enabled ? MF_ENABLED : MF_GRAYED));
}

void NoteGameAction()
{
    s_lastActionTick = GetTickCount();
}

void ResetStepBack()
{
    g_snapshot.valid = false;
    NoteGameAction();
    SetStepBackEnabled(false);
}

void CheckIdleTimer()
{
    /* 0x403ad0 WM_TIMER(2): after the configured idle period the original
       copies the board into the undo slot and enables Game/Step Back. */
    if (!g_gameActive || g_paused || g_idleTimer < 1 || g_snapshot.valid)
        return;

    unsigned int now = GetTickCount();
    if (now - s_lastActionTick <= (unsigned int)g_idleTimer * 1000u)
        return;

    DebugLog("idle snapshot after %u ms (timer=%d)",
             (unsigned)(now - s_lastActionTick), g_idleTimer);
    SaveSnapshot();
    SetStepBackEnabled(true);
}

/* Original LCG: 0x401300 / 0x401320.
   return ((state >> 16) & 0x7fff) * n >> 15 */
static unsigned int Rand15()
{
    s_rng = s_rng * 0x15a4e35u + 1u;
    return (s_rng >> 16) & 0x7fff;
}

int RandomColor()
{
    return (int)((Rand15() * COLOR_COUNT) >> 15);
}

static int RandomRange(int n)
{
    if (n <= 0) return 0;
    return (int)((Rand15() * (unsigned)n) >> 15);
}

static void SeedRng(unsigned int seed)
{
    if (seed == 0) seed = 1;
    s_rng = seed;
}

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

bool IsBoardFull()
{
    return CountEmptyCells() == 0;
}

int LeaderMode()
{
    return (g_countdown ? 3 : 0) + (g_gameType % 3);
}

/* ------------------------------------------------------------------ */
/* New game (0x4031b0)                                                 */
/* ------------------------------------------------------------------ */
void NewGame(bool demo)
{
    DebugLog("NewGame demo=%d type=%d balls=%d idle=%d",
             (int)demo, g_gameType, g_newBalls, g_idleTimer);
    SeedRng((unsigned int)GetTickCount() ^ (unsigned int)(size_t)GetActiveWindow());

    g_hasSelection = false;
    g_selFrame = 0;
    ResetStepBack();
    g_score = 0;
    g_paused = false;
    g_gameActive = true;
    g_elapsed = 0;
    g_startTick = GetTickCount();
    g_timeLeft = 0;
    g_timeLimit = 0;
    s_clockTick = g_startTick;

    if (g_countdown)
    {
        /* Original: ((coeff == 2) + 1 + coeff) * 900 seconds. */
        g_timeLimit = (g_timeCoeff + 1 + (g_timeCoeff == 2 ? 1 : 0)) * 900;
        g_timeLeft = g_timeLimit;
    }

    for (int i = 0; i < BOARD_CELLS; ++i)
        g_board[i] = EMPTY;

    if (demo || g_gameType >= 10)
    {
        /* Easter egg: completely filled board. */
        g_demoMode = true;
        for (int i = 0; i < BOARD_CELLS; ++i)
            g_board[i] = RandomColor();
    }
    else
    {
        g_demoMode = false;
        /* The original starts with five balls. */
        for (int n = 0; n < 5; ++n)
        {
            int x, y;
            do {
                x = RandomRange(BOARD_W);
                y = RandomRange(BOARD_H);
            } while (!BoardCellEmpty(x, y));
            g_board[y * BOARD_W + x] = RandomColor();
        }
    }

    GenerateNextColors();
    DrawEverything();
    DebugLog("NewGame done");
}

/* ------------------------------------------------------------------ */
/* Next-ball selection (0x402870 / 0x4026a0)                           */
/* ------------------------------------------------------------------ */
static void PickNextPosition(int i)
{
    int x = 0, y = 0;
    bool duplicate;

    /* Bounded retry: the board can be nearly full. */
    for (int attempt = 0; attempt < 1000; ++attempt)
    {
        x = RandomRange(BOARD_W);
        y = RandomRange(BOARD_H);
        duplicate = false;
        for (int j = 0; j < i; ++j)
            if (g_nextX[j] == x && g_nextY[j] == y)
                duplicate = true;
        if (BoardCellEmpty(x, y) && !duplicate)
            break;
    }

    g_nextX[i] = x;
    g_nextY[i] = y;
}

void GenerateNextColors()
{
    if (g_newBalls < 1) g_newBalls = 3;
    if (g_newBalls > MAX_NEXT) g_newBalls = MAX_NEXT;

    for (int i = 0; i < g_newBalls; ++i)
        g_nextColor[i] = RandomColor();

    /* Original 0x402870 only chooses hint positions when the board has
       room for every next ball (FUN_00406170). */
    if (CountEmptyCells() >= g_newBalls)
    {
        for (int i = 0; i < g_newBalls; ++i)
            PickNextPosition(i);
    }

    DrawNextPreview();
    DrawHintOnField();
}

/* ------------------------------------------------------------------ */
/* Line detection (0x405a90)                                           */
/* ------------------------------------------------------------------ */
static void ClearMarks()
{
    memset(g_mark, 0, sizeof(g_mark));
}

static void MarkCell(int x, int y)
{
    if (x < 0 || x >= BOARD_W || y < 0 || y >= BOARD_H) return;
    g_mark[y * BOARD_W + x] = 1;
}

static int CountMarks()
{
    int n = 0;
    for (int i = 0; i < BOARD_CELLS; ++i)
        if (g_mark[i]) ++n;
    return n;
}

/* Flood fill used by Squares mode.  Returns group size, optionally marks. */
static int FloodCount(int x, int y, int color, bool mark)
{
    static bool seen[BOARD_CELLS];
    int stack[BOARD_CELLS];
    int top = 0, count = 0;

    memset(seen, 0, sizeof(seen));
    stack[top++] = y * BOARD_W + x;
    seen[y * BOARD_W + x] = true;

    while (top > 0)
    {
        int idx = stack[--top];
        int cx = idx % BOARD_W;
        int cy = idx / BOARD_W;
        ++count;
        if (mark) g_mark[idx] = 1;

        static const int dx[4] = { 1, -1, 0, 0 };
        static const int dy[4] = { 0, 0, 1, -1 };
        for (int d = 0; d < 4; ++d)
        {
            int nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || nx >= BOARD_W || ny < 0 || ny >= BOARD_H) continue;
            int ni = ny * BOARD_W + nx;
            if (!seen[ni] && g_board[ni] == color)
            {
                seen[ni] = true;
                stack[top++] = ni;
            }
        }
    }
    return count;
}

/* Mark all runs of >=5 in the four directions for one color. */
static void MarkLinesForColor(int color)
{
    static const int dx[4] = { 1, 0, 1, 1 };
    static const int dy[4] = { 0, 1, 1, -1 };

    for (int y = 0; y < BOARD_H; ++y)
    {
        for (int x = 0; x < BOARD_W; ++x)
        {
            if (g_board[y * BOARD_W + x] != color) continue;
            for (int d = 0; d < 4; ++d)
            {
                int px = x - dx[d], py = y - dy[d];
                if (px >= 0 && px < BOARD_W && py >= 0 && py < BOARD_H &&
                    g_board[py * BOARD_W + px] == color)
                    continue;

                int len = 0;
                int cx = x, cy = y;
                while (cx >= 0 && cx < BOARD_W && cy >= 0 && cy < BOARD_H &&
                       g_board[cy * BOARD_W + cx] == color)
                {
                    ++len;
                    cx += dx[d];
                    cy += dy[d];
                }
                if (len >= 5)
                {
                    cx = x; cy = y;
                    for (int k = 0; k < len; ++k)
                    {
                        MarkCell(cx, cy);
                        cx += dx[d];
                        cy += dy[d];
                    }
                }
            }
        }
    }
}

bool DetectAndClearLines()
{
    bool cleared = false;

    if (g_gameType == 0)
    {
        /* Lines: five or more in a row; bonus is total-4. */
        for (int color = 0; color < COLOR_COUNT; ++color)
        {
            ClearMarks();
            MarkLinesForColor(color);
            int n = CountMarks();
            if (n >= 5)
            {
                AnimateDestruction(n - 4);
                cleared = true;
            }
        }
    }
    else if (g_gameType == 1)
    {
        /* Squares: connected group larger than six; bonus is total-6. */
        for (int color = 0; color < COLOR_COUNT; ++color)
        {
            ClearMarks();
            for (int y = 0; y < BOARD_H; ++y)
                for (int x = 0; x < BOARD_W; ++x)
                    if (g_board[y * BOARD_W + x] == color && !g_mark[y * BOARD_W + x])
                        if (FloodCount(x, y, color, false) > 6)
                            FloodCount(x, y, color, true);

            int n = CountMarks();
            if (n > 6)
            {
                AnimateDestruction(n - 6);
                cleared = true;
            }
        }
    }
    else
    {
        /* Blocks: any 2x2 same-color square; bonus is total-3. */
        for (int color = 0; color < COLOR_COUNT; ++color)
        {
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
                        MarkCell(x, y);
                        MarkCell(x + 1, y);
                        MarkCell(x, y + 1);
                        MarkCell(x + 1, y + 1);
                    }
                }
            }
            int n = CountMarks();
            if (n >= 4)
            {
                AnimateDestruction(n - 3);
                cleared = true;
            }
        }
    }

    ClearMarks();
    return cleared;
}

/* ------------------------------------------------------------------ */
/* Path finding (0x4060a0 / 0x405eb0 / 0x405fb0)                       */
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
    for (i = 0; i < BOARD_CELLS; ++i) { dist[i] = -1; prev[i] = -1; }

    int start = sy * BOARD_W + sx;
    int target = ty * BOARD_W + tx;
    int queue[BOARD_CELLS];
    int head = 0, tail = 0;

    dist[start] = 0;
    queue[tail++] = start;

    static const int dx[4] = { 1, -1, 0, 0 };
    static const int dy[4] = { 0, 0, 1, -1 };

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

    if (dist[target] < 0) return false;
    if (dist[target] > g_maxJumps) return false;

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
/* Animations                                                          */
/* ------------------------------------------------------------------ */
void AnimateMove(const std::vector<POINT> &path)
{
    if (path.size() < 2) return;

    int sx = path.front().x, sy = path.front().y;
    int color = g_board[sy * BOARD_W + sx];
    if (color == EMPTY) return;

    PlaySoundFile(g_sndMove, false);

    EraseCell(sx, sy);
    g_board[sy * BOARD_W + sx] = EMPTY;

    for (size_t i = 1; i < path.size(); ++i)
    {
        int x = path[i].x, y = path[i].y;
        DrawCell(x, y, color, 0);
        Present();
        WaitScaled(g_skin.delayMove, g_speedMovement);
        if (i + 1 < path.size())
            EraseCell(x, y);
    }

    int tx = path.back().x, ty = path.back().y;
    g_board[ty * BOARD_W + tx] = color;
    DrawCell(tx, ty, color, 0);
    Present();
}

void AnimateAppearance()
{
    PlaySoundFile(g_sndJump, false);

    int count = g_newBalls;
    if (count > MAX_NEXT) count = MAX_NEXT;

    for (size_t f = 0; f < g_skin.ballAppearance.size(); ++f)
    {
        int frame = g_skin.ballAppearance[f];
        for (int i = 0; i < count; ++i)
            DrawCell(g_nextX[i], g_nextY[i], g_nextColor[i], frame);
        Present();
        WaitScaled(g_skin.delayAppearance, g_speedAppearance);
    }

    for (int i = 0; i < count; ++i)
    {
        g_board[g_nextY[i] * BOARD_W + g_nextX[i]] = g_nextColor[i];
        DrawCell(g_nextX[i], g_nextY[i], g_nextColor[i], 0);
    }
    Present();
}

void AnimateDestruction(int bonus)
{
    int n = CountMarks();
    if (n <= 0) return;

    if (bonus < 1) bonus = 1;

    PlaySoundFile(g_sndDestroy, false);

    for (size_t f = 0; f < g_skin.ballDestruction.size(); ++f)
    {
        int frame = g_skin.ballDestruction[f];

        if (f == 0)
        {
            g_score += bonus * n;
            if (g_countdown)
                g_timeLeft += bonus * 2 * n;
            DrawScore();
        }

        for (int y = 0; y < BOARD_H; ++y)
            for (int x = 0; x < BOARD_W; ++x)
                if (g_mark[y * BOARD_W + x])
                    DrawCell(x, y, g_board[y * BOARD_W + x], frame);

        Present();
        WaitScaled(g_skin.delayDestruction, g_speedExplosion);
    }

    for (int y = 0; y < BOARD_H; ++y)
    {
        for (int x = 0; x < BOARD_W; ++x)
        {
            if (g_mark[y * BOARD_W + x])
            {
                g_board[y * BOARD_W + x] = EMPTY;
                EraseCell(x, y);
            }
        }
    }
    Present();

    if (g_score > g_highScore)
    {
        g_highScore = g_score;
        DrawHighScore();
    }

    /* Original 0x402da0: if the board became empty, immediately start
       the next turn so the player is not left without any balls. */
    if (CountEmptyCells() == BOARD_CELLS)
        AddNextBalls();

    DrawHintOnField();
}

/* ------------------------------------------------------------------ */
/* Turn flow (0x403100)                                                */
/* ------------------------------------------------------------------ */
void AddNextBalls()
{
    bool cleared = DetectAndClearLines();

    if (!cleared)
    {
        /* Original 0x406170: there must be room for every next ball. */
        if (CountEmptyCells() < g_newBalls)
        {
            CheckGameOver();
            EndGame();
            return;
        }

        /* If a previewed cell was filled, pick another one. */
        for (int i = 0; i < g_newBalls; ++i)
        {
            if (!BoardCellEmpty(g_nextX[i], g_nextY[i]))
                PickNextPosition(i);
        }

        AnimateAppearance();
        GenerateNextColors();
        DrawNextPreview();
        DrawHintOnField();
        DetectAndClearLines();
    }

    CheckGameOver();
}

void CheckGameOver()
{
    if (!g_gameActive) return;
    if (IsBoardFull())
        EndGame();
}

/* ------------------------------------------------------------------ */
/* Mouse handling (WM_LBUTTONDOWN, 0x403ad0)                           */
/* ------------------------------------------------------------------ */
void OnBoardClick(int px, int py)
{
    if (!g_gameActive || g_paused) return;

    int cx = (px - g_skin.ballX0) / g_skin.ballDX;
    int cy = (py - g_skin.ballY0) / g_skin.ballDY;
    bool outside = (px < g_skin.ballX0 || py < g_skin.ballY0 ||
                    px >= g_skin.ballX0 + g_skin.ballDX * BOARD_W ||
                    py >= g_skin.ballY0 + g_skin.ballDY * BOARD_H);

    if (outside)
    {
        if (g_hasSelection)
        {
            DrawCell(g_selX, g_selY, g_board[g_selY * BOARD_W + g_selX], 0);
            g_hasSelection = false;
        }
        return;
    }

    if (cx < 0 || cx >= BOARD_W || cy < 0 || cy >= BOARD_H) return;

    int color = g_board[cy * BOARD_W + cx];

    if (!g_hasSelection)
    {
        if (color == EMPTY) return;
        g_selX = cx; g_selY = cy;
        g_selFrame = 0;
        g_hasSelection = true;
        DrawSelectionFrame();
        return;
    }

    if (cx == g_selX && cy == g_selY)
        return;

    std::vector<POINT> path;
    bool found = FindPath(g_selX, g_selY, cx, cy, path);

    if (!found)
    {
        if (color != EMPTY)
        {
            /* Switch selection to the clicked ball. */
            DrawCell(g_selX, g_selY, g_board[g_selY * BOARD_W + g_selX], 0);
            g_selX = cx; g_selY = cy;
            g_selFrame = 0;
            g_hasSelection = true;
            DrawSelectionFrame();
        }
        else
        {
            PlaySoundFile(g_sndCant, false);
        }
        return;
    }

    DrawCell(g_selX, g_selY, g_board[g_selY * BOARD_W + g_selX], 0);
    g_hasSelection = false;

    NoteGameAction();
    AnimateMove(path);
    AddNextBalls();
}

/* ------------------------------------------------------------------ */
/* Undo (0x402ff0 / 0x403030)                                          */
/* ------------------------------------------------------------------ */
void SaveSnapshot()
{
    g_snapshot.valid = true;
    memcpy(g_snapshot.board, g_board, sizeof(g_board));
    g_snapshot.score = g_score;
    g_snapshot.highScore = g_highScore;
    g_snapshot.timeLeft = g_timeLeft;
    g_snapshot.timeLimit = g_timeLimit;
    g_snapshot.gameType = g_gameType;
    g_snapshot.countdown = g_countdown;
    g_snapshot.newBalls = g_newBalls;
    g_snapshot.elapsed = g_elapsed;
}

void RestoreSnapshot()
{
    if (!g_snapshot.valid) return;
    memcpy(g_board, g_snapshot.board, sizeof(g_board));
    g_score = g_snapshot.score;
    g_highScore = g_snapshot.highScore;
    g_timeLeft = g_snapshot.timeLeft;
    g_timeLimit = g_snapshot.timeLimit;
    g_gameType = g_snapshot.gameType;
    g_countdown = g_snapshot.countdown;
    g_newBalls = g_snapshot.newBalls;
    g_elapsed = g_snapshot.elapsed;
    g_snapshot.valid = false;
    g_hasSelection = false;
    g_gameActive = true;
    DrawEverything();
}

void StepBack()
{
    if (!g_gameActive) return;
    if (!g_snapshot.valid) return;

    int r = MessageBoxA(g_hWnd, L(0x4f), L(0x4d), MB_YESNO | MB_ICONQUESTION);
    if (r != IDYES) return;

    RestoreSnapshot();
    NoteGameAction();
    SetStepBackEnabled(false);
}

/* ------------------------------------------------------------------ */
/* Clock                                                               */
/* ------------------------------------------------------------------ */
void UpdateElapsed()
{
    g_elapsed = (int)((GetTickCount() - g_startTick) / 1000);
}

void TickGameClock()
{
    if (!g_gameActive || g_paused) return;

    UpdateElapsed();

    if (g_countdown)
    {
        unsigned int now = GetTickCount();
        int bonus = g_score / 1000;
        if (bonus > 10) bonus = 10;
        unsigned int interval = (unsigned int)(1000 - bonus * 100);
        if (interval < 100) interval = 100;

        if (s_clockTick == 0) s_clockTick = now;
        if (now - s_clockTick >= interval)
        {
            s_clockTick = now;
            if (g_timeLeft > 0) --g_timeLeft;
            DrawTime();
        }

        if (g_timeLeft <= 0)
        {
            g_timeLeft = 0;
            EndGame();
        }
    }
    else
    {
        DrawTime();
    }
}

/* ------------------------------------------------------------------ */
/* End of game                                                         */
/* ------------------------------------------------------------------ */
void EndGame()
{
    if (!g_gameActive) return;
    g_gameActive = false;
    g_hasSelection = false;
    UpdateElapsed();

    int mode = LeaderMode();

    if (g_score > 0 && LeaderRank(mode, g_score) < LEADER_SLOTS)
    {
        char name[64];
        strncpy(name, g_lastName.c_str(), sizeof(name) - 1);
        name[sizeof(name) - 1] = 0;

        if (DialogBoxParamA(g_hInst, MAKEINTRESOURCEA(IDD_NAME), g_hWnd,
                            NameDlgProc, (LPARAM)name) == IDOK)
        {
            InsertLeader(mode, name, g_score, g_elapsed);
            SaveLeaders();
            g_lastName = name;
            SaveConfig();
        }
    }

    ShowLeaders(g_hWnd);
    NewGame(false);
}
