/*
 * render.cpp - GDI sprite renderer
 *
 * The original keeps a 1024x768 compatible bitmap (0x4012b0, 0x4013a0),
 * draws everything into it and blits the visible part to the window.
 * The skin bitmaps are sprite sheets; see skin.ini for the layout.
 */
#include "lines98.h"
#include <cstdio>

HDC       g_memDC = NULL;
HBITMAP   g_memBmp = NULL;
HDC       g_srcDC = NULL;

static HBITMAP s_bmpBkg = NULL;
static HBITMAP s_bmpBalls = NULL;
static HBITMAP s_bmpGtype = NULL;
static HBITMAP s_bmpNext = NULL;
static HBITMAP s_bmpTime = NULL;
static HBITMAP s_bmpYScore = NULL;
static HBITMAP s_bmpHScore = NULL;

static int s_clientW = 0;
static int s_clientH = 0;

static HBITMAP LoadBmpFile(const char *path)
{
    if (!path || !*path) return NULL;
    return (HBITMAP)LoadImageA(NULL, path, IMAGE_BITMAP, 0, 0,
                               LR_LOADFROMFILE | LR_CREATEDIBSECTION);
}

static void Blit(HDC dst, HBITMAP src, int dx, int dy, int w, int h,
                 int sx, int sy, DWORD rop = SRCCOPY)
{
    if (!src || !dst) return;
    HGDIOBJ old = SelectObject(g_srcDC, src);
    BitBlt(dst, dx, dy, w, h, g_srcDC, sx, sy, rop);
    SelectObject(g_srcDC, old);
}

bool InitRenderer(HWND hwnd)
{
    HDC wndDC = GetDC(hwnd);
    if (!wndDC) return false;

    s_clientW = g_skin.bkgW;
    s_clientH = g_skin.bkgH;

    g_memDC = CreateCompatibleDC(wndDC);
    g_memBmp = CreateCompatibleBitmap(wndDC, s_clientW, s_clientH);
    g_srcDC = CreateCompatibleDC(wndDC);

    if (!g_memDC || !g_memBmp || !g_srcDC)
    {
        ReleaseDC(hwnd, wndDC);
        return false;
    }

    SelectObject(g_memDC, g_memBmp);
    SetBkMode(g_memDC, TRANSPARENT);
    ReleaseDC(hwnd, wndDC);
    return true;
}

void ShutdownRenderer()
{
    if (g_memBmp) { DeleteObject(g_memBmp); g_memBmp = NULL; }
    if (g_memDC) { DeleteDC(g_memDC); g_memDC = NULL; }
    if (g_srcDC) { DeleteDC(g_srcDC); g_srcDC = NULL; }
    FreeSkin();
}

bool LoadSkinBitmaps(const char *bkg, const char *balls, const char *gtype,
                     const char *next, const char *time, const char *yscore,
                     const char *hscore)
{
    FreeSkin();

    s_bmpBkg    = LoadBmpFile(bkg);
    s_bmpBalls  = LoadBmpFile(balls);
    s_bmpGtype  = LoadBmpFile(gtype);
    s_bmpNext   = LoadBmpFile(next);
    s_bmpTime   = LoadBmpFile(time);
    s_bmpYScore = LoadBmpFile(yscore);
    s_bmpHScore = LoadBmpFile(hscore);

    return s_bmpBkg && s_bmpBalls && s_bmpGtype && s_bmpNext &&
           s_bmpTime && s_bmpYScore && s_bmpHScore;
}

void FreeSkin()
{
    HBITMAP *list[] = { &s_bmpBkg, &s_bmpBalls, &s_bmpGtype, &s_bmpNext,
                        &s_bmpTime, &s_bmpYScore, &s_bmpHScore };
    for (size_t i = 0; i < sizeof(list) / sizeof(list[0]); ++i)
    {
        if (*list[i]) { DeleteObject(*list[i]); *list[i] = NULL; }
    }
}

void RenderBackground()
{
    Blit(g_memDC, s_bmpBkg, 0, 0, g_skin.bkgW, g_skin.bkgH, 0, 0);
}

void EraseCell(int x, int y)
{
    int px = g_skin.ballX0 + x * g_skin.ballDX;
    int py = g_skin.ballY0 + y * g_skin.ballDY;
    Blit(g_memDC, s_bmpBkg, px, py, g_skin.ballW, g_skin.ballH, px, py);
}

void DrawCell(int x, int y, int color, int frame)
{
    if (x < 0 || x >= BOARD_W || y < 0 || y >= BOARD_H) return;

    int px = g_skin.ballX0 + x * g_skin.ballDX;
    int py = g_skin.ballY0 + y * g_skin.ballDY;

    if (color < 0 || color >= COLOR_COUNT ||
        frame < 0 || frame >= g_skin.ballFrames)
    {
        EraseCell(x, y);
        return;
    }

    Blit(g_memDC, s_bmpBalls, px, py, g_skin.ballW, g_skin.ballH,
         frame * g_skin.ballW, color * g_skin.ballH);
}

void DrawBoard()
{
    for (int y = 0; y < BOARD_H; ++y)
        for (int x = 0; x < BOARD_W; ++x)
            DrawCell(x, y, g_board[y * BOARD_W + x], 0);
}

void DrawSelectionFrame()
{
    if (!g_hasSelection) return;
    int color = g_board[g_selY * BOARD_W + g_selX];
    int frame = 0;
    if (!g_skin.ballSelected.empty())
        frame = g_skin.ballSelected[g_selFrame % (int)g_skin.ballSelected.size()];
    DrawCell(g_selX, g_selY, color, frame);
}

static void DrawDigits(HBITMAP bmp, int digitW, int digitH, int x, int y,
                       int gap, int value, int digits)
{
    for (int pos = digits - 1; pos >= 0; --pos)
    {
        int div = 1;
        for (int i = 0; i < digits - 1 - pos; ++i) div *= 10;
        int digit = (value / div) % 10;
        Blit(g_memDC, bmp, x + (digitW + gap) * pos, y, digitW, digitH,
             digit * digitW, 0);
    }
}

void DrawScore()
{
    DrawDigits(s_bmpYScore, g_skin.yscoreW, g_skin.yscoreH,
               g_skin.yourScoreX, g_skin.yourScoreY, g_skin.yourScoreGap,
               g_score, 5);
}

void DrawHighScore()
{
    DrawDigits(s_bmpHScore, g_skin.hscoreW, g_skin.hscoreH,
               g_skin.highScoreX, g_skin.highScoreY, g_skin.highScoreGap,
               g_highScore, 5);
}

void DrawTime()
{
    int t = g_countdown ? g_timeLeft : g_elapsed;
    if (t < 0) t = 0;

    int hours = (t / 3600) % 10;
    int minutes = (t % 3600) / 60;
    int seconds = t % 60;

    int step = g_skin.timeW + g_skin.timeGap;
    int commaOff = g_skin.timeW + g_skin.timeGap + g_skin.timeComma;

    /* Hours */
    Blit(g_memDC, s_bmpTime, g_skin.timeX, g_skin.timeY,
         g_skin.timeW, g_skin.timeH, hours * g_skin.timeW, 0);

    /* Minutes: tens at +commaOff, ones at +step+commaOff */
    Blit(g_memDC, s_bmpTime, g_skin.timeX + commaOff, g_skin.timeY,
         g_skin.timeW, g_skin.timeH, (minutes / 10) * g_skin.timeW, 0);
    Blit(g_memDC, s_bmpTime, g_skin.timeX + step + commaOff, g_skin.timeY,
         g_skin.timeW, g_skin.timeH, (minutes % 10) * g_skin.timeW, 0);

    /* Seconds: tens at +2*step+commaOff, ones at +3*step+commaOff */
    Blit(g_memDC, s_bmpTime, g_skin.timeX + 2 * step + commaOff, g_skin.timeY,
         g_skin.timeW, g_skin.timeH, (seconds / 10) * g_skin.timeW, 0);
    Blit(g_memDC, s_bmpTime, g_skin.timeX + 3 * step + commaOff, g_skin.timeY,
         g_skin.timeW, g_skin.timeH, (seconds % 10) * g_skin.timeW, 0);
}

void DrawGameType()
{
    Blit(g_memDC, s_bmpGtype, g_skin.gtypeX, g_skin.gtypeY,
         g_skin.gtypeW, g_skin.gtypeH, g_gameType * g_skin.gtypeW, 0);
}

void DrawNextPreview()
{
    for (int i = 0; i < 3; ++i)
    {
        int px = g_skin.nextX[i];
        int py = g_skin.nextY[i];
        if (g_nextColorMode > 1)
        {
            Blit(g_memDC, s_bmpNext, px, py, g_skin.nextW, g_skin.nextH,
                 g_nextColor[i] * g_skin.nextW, 0);
        }
        else
        {
            Blit(g_memDC, s_bmpBkg, px, py, g_skin.nextW, g_skin.nextH, px, py);
        }
    }
}

void DrawHintOnField()
{
    int count = g_newBalls;
    if (count < 0) count = 0;
    if (count > MAX_NEXT) count = MAX_NEXT;

    for (int i = 0; i < count; ++i)
    {
        int x = g_nextX[i], y = g_nextY[i];
        if (!BoardCellEmpty(x, y)) continue;
        if (g_nextColorMode & 1)
            DrawCell(x, y, g_nextColor[i], g_skin.ballHint);
        else
            EraseCell(x, y);
    }
}

void DrawEverything()
{
    RenderBackground();
    DrawBoard();
    DrawHighScore();
    DrawScore();
    DrawTime();
    DrawGameType();
    DrawNextPreview();
    DrawHintOnField();
    if (g_hasSelection) DrawSelectionFrame();
    Present();
}

void Present()
{
    if (!g_hWnd || !g_memDC) return;
    HDC dc = GetDC(g_hWnd);
    if (dc)
    {
        BitBlt(dc, 0, 0, s_clientW, s_clientH, g_memDC, 0, 0, SRCCOPY);
        ReleaseDC(g_hWnd, dc);
    }
}

/* Original 0x4023c0: busy-wait; we sleep and stay responsive enough. */
void WaitScaled(int baseMs, int speed)
{
    if (baseMs <= 0) return;
    if (speed <= 0) speed = 100;
    int ms = (baseMs * 100) / speed;
    if (ms > 0) Sleep(ms);
}
