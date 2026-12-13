/*
 * render.cpp - GDI sprite renderer with transparency mask compositing
 *
 * Original: 0x4012b0 (SelectObject guard), 0x4012d0/0x4012e0 (window chrome),
 *           0x4013a0 (BlitSprite with optional mask), 0x401560 (FreeSkinMasks),
 *           0x401750 (LoadSkinSprite with +mask preprocessing),
 *           0x4023c0/0x4023f0 (scaled delay), 0x402410..0x402d50 (draw helpers).
 *
 * The original allocates a 1024x768 offscreen compatible bitmap in WM_CREATE,
 * renders every sprite into it and mirrors each blit directly to the window DC.
 * When a skin specifies "sprite.bmp+mask.bmp", LoadSkinSprite pre-masks the
 * sprite with NOTSRCCOPY + NOTSRCERASE so BlitSprite can composite with
 * SRCCOPY(mask) -> SRCAND(bkg) -> SRCPAINT(sprite).
 */
#include "lines98.h"
#include <cstdio>
#include <cstring>

HDC     g_wndDC = NULL;
HDC     g_memDC = NULL;
HBITMAP g_memBmp = NULL;
HDC     g_srcDC = NULL;
HDC     g_auxDC = NULL;

static HGDIOBJ s_memOld = NULL;
static HGDIOBJ s_srcOld = NULL;
static HGDIOBJ s_auxOld = NULL;

static HBITMAP s_bmpBkg = NULL;
static HBITMAP s_bmpBalls = NULL;
static HBITMAP s_bmpGtype = NULL;
static HBITMAP s_bmpNext = NULL;
static HBITMAP s_bmpTime = NULL;
static HBITMAP s_bmpYScore = NULL;
static HBITMAP s_bmpHScore = NULL;

static bool    s_hasMask[MASK_COUNT];
static HBITMAP s_bmpMask[MASK_COUNT];

static int s_bufW = 1024;
static int s_bufH = 768;

/* 0x4012d0: horizontal window chrome width */
int GetFrameExtraW()
{
    return GetSystemMetrics(SM_CXFIXEDFRAME) * 2;
}

/* 0x4012e0: vertical window chrome height (frame + menu + caption) */
int GetFrameExtraH()
{
    return GetSystemMetrics(SM_CYFIXEDFRAME) * 2 +
           GetSystemMetrics(SM_CYMENU) +
           GetSystemMetrics(SM_CYCAPTION);
}

static void EnsureBackbufferSize(int w, int h)
{
    if (!g_wndDC || !g_memDC) return;
    if (w <= s_bufW && h <= s_bufH) return;

    int nw = (w > s_bufW) ? w : s_bufW;
    int nh = (h > s_bufH) ? h : s_bufH;
    HBITMAP nb = CreateCompatibleBitmap(g_wndDC, nw, nh);
    if (!nb) return;

    SelectObject(g_memDC, nb);
    if (g_memBmp) DeleteObject(g_memBmp);
    g_memBmp = nb;
    s_bufW = nw;
    s_bufH = nh;
}

bool InitRenderer(HWND hwnd)
{
    g_wndDC = GetDC(hwnd);
    if (!g_wndDC) return false;

    s_bufW = 1024;
    s_bufH = 768;

    g_memDC = CreateCompatibleDC(g_wndDC);
    g_memBmp = CreateCompatibleBitmap(g_wndDC, s_bufW, s_bufH);
    g_srcDC = CreateCompatibleDC(g_memDC);
    g_auxDC = CreateCompatibleDC(g_memDC);

    if (!g_memDC || !g_memBmp || !g_srcDC || !g_auxDC)
        return false;

    s_memOld = SelectObject(g_memDC, g_memBmp);
    /* Capture default 1x1 stock bitmaps so we can safely unselect before DeleteObject. */
    HBITMAP dummy = CreateCompatibleBitmap(g_wndDC, 1, 1);
    s_srcOld = SelectObject(g_srcDC, dummy);
    SelectObject(g_srcDC, s_srcOld);
    s_auxOld = SelectObject(g_auxDC, dummy);
    SelectObject(g_auxDC, s_auxOld);
    DeleteObject(dummy);

    memset(s_hasMask, 0, sizeof(s_hasMask));
    memset(s_bmpMask, 0, sizeof(s_bmpMask));
    return true;
}

/* 0x401560 */
void FreeSkinMasks()
{
    if (g_auxDC && s_auxOld) SelectObject(g_auxDC, s_auxOld);
    if (g_srcDC && s_srcOld) SelectObject(g_srcDC, s_srcOld);
    for (int i = 0; i < MASK_COUNT; ++i)
    {
        if (s_hasMask[i] && s_bmpMask[i])
            DeleteObject(s_bmpMask[i]);
        s_bmpMask[i] = NULL;
        s_hasMask[i] = false;
    }
}

void FreeSkinBitmaps()
{
    if (g_auxDC && s_auxOld) SelectObject(g_auxDC, s_auxOld);
    if (g_srcDC && s_srcOld) SelectObject(g_srcDC, s_srcOld);

    HBITMAP *list[] = { &s_bmpBkg, &s_bmpBalls, &s_bmpGtype, &s_bmpNext,
                        &s_bmpTime, &s_bmpYScore, &s_bmpHScore };
    for (size_t i = 0; i < sizeof(list) / sizeof(list[0]); ++i)
    {
        if (*list[i])
        {
            DeleteObject(*list[i]);
            *list[i] = NULL;
        }
    }
    FreeSkinMasks();
}

void FreeSkin()
{
    FreeSkinBitmaps();
}

void ShutdownRenderer()
{
    FreeSkinBitmaps();
    if (g_memDC && s_memOld) SelectObject(g_memDC, s_memOld);
    if (g_memBmp) { DeleteObject(g_memBmp); g_memBmp = NULL; }
    if (g_hWnd && g_wndDC) { ReleaseDC(g_hWnd, g_wndDC); g_wndDC = NULL; }
    if (g_memDC) { DeleteDC(g_memDC); g_memDC = NULL; }
    if (g_srcDC) { DeleteDC(g_srcDC); g_srcDC = NULL; }
    if (g_auxDC) { DeleteDC(g_auxDC); g_auxDC = NULL; }
}

/* 0x401750: load sprite bitmap (and optional "+mask.bmp") scaled to (cx, cy) */
bool LoadSkinSprite(HBITMAP &outBmp, const char *spec, int cx, int cy, int maskSlot)
{
    if (!spec || !*spec)
        return false;

    char mainPath[260];
    char maskPath[260];
    maskPath[0] = 0;

    const char *plus = strchr(spec, '+');
    if (plus)
    {
        size_t n = (size_t)(plus - spec);
        if (n >= sizeof(mainPath)) n = sizeof(mainPath) - 1;
        memcpy(mainPath, spec, n);
        mainPath[n] = 0;
        lstrcpynA(maskPath, plus + 1, sizeof(maskPath));
    }
    else
    {
        lstrcpynA(mainPath, spec, sizeof(mainPath));
    }

    if (outBmp)
    {
        if (g_auxDC && s_auxOld) SelectObject(g_auxDC, s_auxOld);
        if (g_srcDC && s_srcOld) SelectObject(g_srcDC, s_srcOld);
        DeleteObject(outBmp);
        outBmp = NULL;
    }

    HBITMAP bmp = (HBITMAP)LoadImageA(g_hInst, mainPath, IMAGE_BITMAP,
                                      cx, cy, LR_LOADFROMFILE);
    if (!bmp)
        return false;

    outBmp = bmp;

    if (maskSlot >= 0 && maskSlot < MASK_COUNT && maskPath[0])
    {
        HBITMAP mask = (HBITMAP)LoadImageA(g_hInst, maskPath, IMAGE_BITMAP,
                                           cx, cy, LR_LOADFROMFILE);
        if (mask && g_auxDC && g_srcDC)
        {
            s_bmpMask[maskSlot] = mask;
            s_hasMask[maskSlot] = true;

            /* 0x401750: pre-mask sprite so transparent (white mask) pixels become 0.
               sprite = ~((~sprite) | mask) = sprite & ~mask. */
            SelectObject(g_auxDC, bmp);
            SelectObject(g_srcDC, mask);
            BitBlt(g_auxDC, 0, 0, cx, cy, g_auxDC, 0, 0, NOTSRCCOPY);
            BitBlt(g_auxDC, 0, 0, cx, cy, g_srcDC, 0, 0, NOTSRCERASE);
            SelectObject(g_auxDC, s_auxOld);
            SelectObject(g_srcDC, s_srcOld);
        }
    }
    return true;
}

bool LoadSkinBitmaps(const char *bkg, const char *balls, const char *gtype,
                     const char *next, const char *time, const char *yscore,
                     const char *hscore)
{
    FreeSkinBitmaps();
    EnsureBackbufferSize(g_skin.bkgW, g_skin.bkgH);

    bool ok = true;
    if (!LoadSkinSprite(s_bmpBkg,    bkg,    g_skin.bkgW, g_skin.bkgH, -1)) ok = false;
    if (!LoadSkinSprite(s_bmpBalls,  balls,  g_skin.ballFrames * g_skin.ballW, g_skin.ballH * COLOR_COUNT, MASK_BALLS)) ok = false;
    /* Original 0x4018a0/0x402ac0 accidentally swapped HScoreDigitSize and YScoreDigitSize
       when loading and drawing YSCORE vs HSCORE (invisible on shipped skins where both match).
       See patches/0007-fix-swapped-score-digit-sizes.patch. */
    if (!LoadSkinSprite(s_bmpYScore, yscore, g_skin.hscoreW * 10, g_skin.hscoreH, MASK_YSCORE)) ok = false;
    if (!LoadSkinSprite(s_bmpHScore, hscore, g_skin.yscoreW * 10, g_skin.yscoreH, MASK_HSCORE)) ok = false;
    if (!LoadSkinSprite(s_bmpNext,   next,   g_skin.nextW * COLOR_COUNT, g_skin.nextH, MASK_NEXT)) ok = false;
    if (!LoadSkinSprite(s_bmpTime,   time,   g_skin.timeW * 10, g_skin.timeH, MASK_TIME)) ok = false;
    if (!LoadSkinSprite(s_bmpGtype,  gtype,  g_skin.gtypeW * 3, g_skin.gtypeH, MASK_GTYPE)) ok = false;
    return ok;
}

/* 0x4013a0: blit into offscreen buffer and mirror immediately to window DC */
void BlitSprite(int dx, int dy, int w, int h, int sx, int sy, int maskSlot)
{
    if (!g_memDC || !g_auxDC || !g_srcDC) return;

    if (maskSlot == -1)
    {
        if (!s_bmpBkg) return;
        SelectObject(g_auxDC, s_bmpBkg);
        BitBlt(g_memDC, dx, dy, w, h, g_auxDC, sx, sy, SRCCOPY);
        if (g_wndDC)
            BitBlt(g_wndDC, dx, dy, w, h, g_auxDC, sx, sy, SRCCOPY);
        SelectObject(g_auxDC, s_auxOld);
        return;
    }

    if (maskSlot < 0 || maskSlot >= MASK_COUNT || !s_hasMask[maskSlot])
    {
        BitBlt(g_memDC, dx, dy, w, h, g_srcDC, sx, sy, SRCCOPY);
        if (g_wndDC)
            BitBlt(g_wndDC, dx, dy, w, h, g_srcDC, sx, sy, SRCCOPY);
        return;
    }

    /* Masked transparent composite: (mask & bkg) | preMaskedSprite */
    SelectObject(g_auxDC, s_bmpMask[maskSlot]);
    BitBlt(g_memDC, dx, dy, w, h, g_auxDC, sx, sy, SRCCOPY);
    SelectObject(g_auxDC, s_bmpBkg);
    BitBlt(g_memDC, dx, dy, w, h, g_auxDC, dx, dy, SRCAND);
    BitBlt(g_memDC, dx, dy, w, h, g_srcDC, sx, sy, SRCPAINT);
    if (g_wndDC)
        BitBlt(g_wndDC, dx, dy, w, h, g_memDC, dx, dy, SRCCOPY);
    SelectObject(g_auxDC, s_auxOld);
}

static void BlitBitmap(HBITMAP bmp, int dx, int dy, int w, int h,
                       int sx, int sy, int maskSlot)
{
    if (!bmp || !g_srcDC) return;
    SelectObject(g_srcDC, bmp);
    BlitSprite(dx, dy, w, h, sx, sy, maskSlot);
    SelectObject(g_srcDC, s_srcOld);
}

void RenderBackground()
{
    BlitSprite(0, 0, g_skin.bkgW, g_skin.bkgH, 0, 0, -1);
}

/* 0x402410 */
void EraseCell(int x, int y)
{
    int px = g_skin.ballX0 + x * g_skin.ballDX;
    int py = g_skin.ballY0 + y * g_skin.ballDY;
    BlitSprite(px, py, g_skin.ballW, g_skin.ballH, px, py, -1);
}

/* 0x402460 / 0x4024b0 */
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

    BlitBitmap(s_bmpBalls, px, py, g_skin.ballW, g_skin.ballH,
               frame * g_skin.ballW, color * g_skin.ballH, MASK_BALLS);
}

/* 0x402be0 */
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

/* 0x402ac0 / 0x402d50 (uses hscoreW/H for YSCORE matching original swap; see patch 0007) */
void DrawScore()
{
    int v = g_score;
    if (v < 0) v = 0;
    for (int pos = 4; pos >= 0; --pos)
    {
        int digit = v % 10;
        v /= 10;
        int dx = g_skin.yourScoreX + (g_skin.hscoreW + g_skin.yourScoreGap) * pos;
        BlitBitmap(s_bmpYScore, dx, g_skin.yourScoreY,
                   g_skin.hscoreW, g_skin.hscoreH,
                   digit * g_skin.hscoreW, 0, MASK_YSCORE);
    }
}

/* 0x402b70: displays top leader score for current mode (uses yscoreW/H matching original swap) */
void DrawHighScore()
{
    int v = GetHighScoreForMode(LeaderMode());
    if (v < 0) v = 0;
    for (int pos = 4; pos >= 0; --pos)
    {
        int digit = v % 10;
        v /= 10;
        int dx = g_skin.highScoreX + (g_skin.yscoreW + g_skin.highScoreGap) * pos;
        BlitBitmap(s_bmpHScore, dx, g_skin.highScoreY,
                   g_skin.yscoreW, g_skin.yscoreH,
                   digit * g_skin.yscoreW, 0, MASK_HSCORE);
    }
}

/* 0x402910 */
static void DrawTimeDigit(int baseOffset, int pos, int digit)
{
    int dx = g_skin.timeX + baseOffset + (g_skin.timeW + g_skin.timeGap) * pos;
    BlitBitmap(s_bmpTime, dx, g_skin.timeY,
               g_skin.timeW, g_skin.timeH,
               digit * g_skin.timeW, 0, MASK_TIME);
}

/* 0x402970: exact H:MM:SS digit layout with two comma offsets */
void DrawTime(bool onlyIfChanged)
{
    int t = g_countdown ? g_timeLeft : GetElapsedSeconds();
    if (t < 0) t = 0;

    if (onlyIfChanged && t == g_lastTimeDrawn)
        return;
    g_lastTimeDrawn = t;

    int hours   = (t / 3600) % 10;
    int minutes = (t % 3600) / 60;
    int seconds = t % 60;

    int step = g_skin.timeW + g_skin.timeGap;
    int minBase = step + g_skin.timeComma;
    int secBase = step * 3 + g_skin.timeComma * 2;

    DrawTimeDigit(0, 0, hours);
    DrawTimeDigit(minBase, 0, minutes / 10);
    DrawTimeDigit(minBase, 1, minutes % 10);
    DrawTimeDigit(secBase, 0, seconds / 10);
    DrawTimeDigit(secBase, 1, seconds % 10);
}

/* 0x402ce0 */
void DrawGameType()
{
    BlitSprite(g_skin.gtypeX, g_skin.gtypeY, g_skin.gtypeW, g_skin.gtypeH,
               g_skin.gtypeX, g_skin.gtypeY, -1);
    if (g_gameType < 0 || g_gameType > 2)
        return;
    BlitBitmap(s_bmpGtype, g_skin.gtypeX, g_skin.gtypeY,
               g_skin.gtypeW, g_skin.gtypeH,
               g_gameType * g_skin.gtypeW, 0, MASK_GTYPE);
}

/* 0x402c20 */
void DrawNextPreview()
{
    if (g_gameType >= 10)
        return;

    for (int i = 0; i < 3; ++i)
    {
        int px = g_skin.nextX[i];
        int py = g_skin.nextY[i];
        if (g_nextColorMode > 1)
        {
            BlitBitmap(s_bmpNext, px, py, g_skin.nextW, g_skin.nextH,
                       g_nextColor[i] * g_skin.nextW, 0, MASK_NEXT);
        }
        else
        {
            BlitSprite(px, py, g_skin.nextW, g_skin.nextH, px, py, -1);
        }
    }
}

/* 0x402550 */
void DrawHintOnField()
{
    if (g_gameType >= 10)
        return;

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
    DrawNextPreview();
    DrawHighScore();
    DrawScore();
    DrawGameType();
    DrawBoard();
    if (!g_hintsHidden)
        DrawHintOnField();
    DrawTime(false);
    if (g_hasSelection)
        DrawSelectionFrame();
    Present();
}

void Present()
{
    if (!g_hWnd || !g_memDC || !g_wndDC) return;
    BitBlt(g_wndDC, 0, 0, g_skin.bkgW, g_skin.bkgH, g_memDC, 0, 0, SRCCOPY);
}

/* 0x4023c0 / 0x4023f0: speed==0 skips delay; negative speed uses abs(speed) */
void WaitScaled(int baseMs, int speed)
{
    if (baseMs <= 0 || speed == 0) return;
    int ms = (baseMs * 100) / speed;
    if (ms < 0) ms = -ms;
    if (ms > 0) Sleep((DWORD)ms);
}
