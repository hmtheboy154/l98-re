/*
 * skin.cpp - .skn (RAR) extraction, cache cleanup and skin.ini parsing
 *
 * Original: 0x4015a0..0x401840 (ini & cache helpers), 0x4018a0 (LoadSkin),
 *           0x4061b0 (RAR extraction), 0x408e20 (open skin dialog).
 *
 * A skin is a RAR archive containing BMP sprite sheets (plus optional mask
 * bitmaps specified as "sprite.bmp+mask.bmp") and skin.ini.  The game
 * extracts it into the current directory via unrar.dll, deletes previously
 * cached bitmaps listed in "cache", and writes the new "cache".
 */
#include "lines98.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>

SkinMetrics g_skin;
std::string g_skinPath = "lines98.skn";

/* Declared in render.cpp */
bool LoadSkinBitmaps(const char *bkg, const char *balls, const char *gtype,
                     const char *next, const char *time, const char *yscore,
                     const char *hscore);

/* ------------------------------------------------------------------ */
/* unrar.dll interface (0x4061b0)                                      */
/* ------------------------------------------------------------------ */
typedef struct RAROpenArchiveData
{
    char *ArcName;
    unsigned int OpenMode;
    unsigned int OpenResult;
    char *CmtBuf;
    unsigned int CmtBufSize;
    unsigned int CmtSize;
    unsigned int CmtState;
} RAROpenArchiveData;

typedef struct RARHeaderData
{
    char ArcName[260];
    char FileName[260];
    unsigned int Flags;
    unsigned int PackSize;
    unsigned int UnpSize;
    unsigned int HostOS;
    unsigned int FileCRC;
    unsigned int FileTime;
    unsigned int UnpVer;
    unsigned int Method;
    unsigned int FileAttr;
    char *CmtBuf;
    unsigned int CmtBufSize;
    unsigned int CmtSize;
    unsigned int CmtState;
} RARHeaderData;

typedef void *(__stdcall *PFN_RAROpenArchive)(RAROpenArchiveData *);
typedef int   (__stdcall *PFN_RARReadHeader)(void *, RARHeaderData *);
typedef int   (__stdcall *PFN_RARProcessFile)(void *, int, char *, char *);
typedef int   (__stdcall *PFN_RARCloseArchive)(void *);

static std::string Trim(const std::string &s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static bool ReadWholeFile(const char *path, std::string &out)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

/* 0x4061b0: extract .skn RAR archive into current directory */
bool ExtractSkinArchive(const char *sknPath)
{
    HMODULE dll = LoadLibraryA("unrar.dll");
    DebugLog("ExtractSkinArchive: dll=%p err=%lu", (void *)dll, GetLastError());
    if (!dll)
        return false;

    PFN_RAROpenArchive pOpen = (PFN_RAROpenArchive)(void *)GetProcAddress(dll, "RAROpenArchive");
    PFN_RARReadHeader  pRead = (PFN_RARReadHeader)(void *)GetProcAddress(dll, "RARReadHeader");
    PFN_RARProcessFile pProc = (PFN_RARProcessFile)(void *)GetProcAddress(dll, "RARProcessFile");
    PFN_RARCloseArchive pClose = (PFN_RARCloseArchive)(void *)GetProcAddress(dll, "RARCloseArchive");

    if (!pOpen || !pRead || !pProc || !pClose)
    {
        FreeLibrary(dll);
        return false;
    }

    RAROpenArchiveData openData;
    memset(&openData, 0, sizeof(openData));
    openData.ArcName = (char *)sknPath;
    openData.OpenMode = 1; /* RAR_OM_EXTRACT */

    void *arc = pOpen(&openData);
    DebugLog("ExtractSkinArchive: arc=%p openResult=%u", arc, openData.OpenResult);
    if (!arc || openData.OpenResult != 0)
    {
        if (arc) pClose(arc);
        FreeLibrary(dll);
        return false;
    }

    RARHeaderData hdr;
    memset(&hdr, 0, sizeof(hdr));
    int rc = pRead(arc, &hdr);
    int procErr = 0;

    while (rc == 0)
    {
        /* 0x4061b0 skips "SOUND" directory entry (op=0), extracts everything else (op=2). */
        int op = (_stricmp(hdr.FileName, "SOUND") != 0) ? 2 : 0;
        procErr = pProc(arc, op, NULL, NULL);
        if (procErr != 0) break;

        memset(&hdr, 0, sizeof(hdr));
        rc = pRead(arc, &hdr);
    }

    pClose(arc);
    FreeLibrary(dll);
    /* rc == 10 (ERAR_END_ARCHIVE) is normal completion; 12 (0xc) is bad data. */
    return (procErr == 0 && rc != 12);
}

/* ------------------------------------------------------------------ */
/* skin.ini helpers (0x4015a0..0x401740)                               */
/* ------------------------------------------------------------------ */
struct IniMap
{
    std::vector<std::pair<std::string, std::string> > kv;

    /* Returns FIRST matching key (matches strstr in 0x4015a0, needed by 3dmax.skn). */
    const std::string *Find(const char *key) const
    {
        for (size_t i = 0; i < kv.size(); ++i)
            if (_stricmp(kv[i].first.c_str(), key) == 0)
                return &kv[i].second;
        return NULL;
    }
};

static void ParseIni(const std::string &text, IniMap &ini)
{
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line))
    {
        size_t semi = line.find(';');
        if (semi != std::string::npos) line = line.substr(0, semi);
        line = Trim(line);
        if (line.empty()) continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = Trim(line.substr(0, eq));
        std::string val = Trim(line.substr(eq + 1));
        ini.kv.push_back(std::make_pair(key, val));
    }
}

static int GetInt(const IniMap &ini, const char *key, int def)
{
    const std::string *v = ini.Find(key);
    if (!v) return def;
    return atoi(v->c_str());
}

static void GetPair(const IniMap &ini, const char *key, int &a, int &b)
{
    const std::string *v = ini.Find(key);
    if (!v) return;
    const char *p = v->c_str();
    a = atoi(p);
    /* Original 0x4018a0 normalizes ',' to '*' and 0x401630 splits on '*'. */
    const char *sep = strpbrk(p, ",*");
    if (sep) b = atoi(sep + 1);
}

/* 0x4016f0: frame lists in skin.ini are 1-based -> subtract 1 for 0-based sprite index */
static std::vector<int> GetFrameList1Based(const IniMap &ini, const char *key)
{
    std::vector<int> out;
    const std::string *v = ini.Find(key);
    if (!v) return out;
    const char *p = v->c_str();
    while (*p)
    {
        while (*p && (*p == ',' || *p == '*' || *p == ' ' || *p == '\t')) ++p;
        if (!*p) break;
        int n = atoi(p);
        out.push_back(n - 1);
        while (*p && *p != ',' && *p != '*') ++p;
    }
    return out;
}

static std::string GetStr(const IniMap &ini, const char *key, const char *def)
{
    const std::string *v = ini.Find(key);
    return v ? *v : std::string(def);
}

/* 0x401840: write main (and optional +mask) bitmap filenames to cache */
static void WriteCacheSpec(FILE *f, const std::string &spec)
{
    if (!f || spec.empty()) return;
    size_t plus = spec.find('+');
    if (plus != std::string::npos)
    {
        fprintf(f, "%s\n", spec.substr(0, plus).c_str());
        fprintf(f, "%s\n", spec.substr(plus + 1).c_str());
    }
    else
    {
        fprintf(f, "%s\n", spec.c_str());
    }
}

void UpdateJumpTimer()
{
    if (!g_hWnd) return;
    UINT ms;
    if (g_speedJump == 0)
    {
        ms = 60;
    }
    else
    {
        int t = (g_skin.delayJump * 100) / (int)g_speedJump;
        if (t < 0) t = -t;
        if (t == 0) t = 1;
        ms = (UINT)t;
    }
    SetTimer(g_hWnd, 1, ms, NULL);
}

/* ------------------------------------------------------------------ */
/* LoadSkin (0x4018a0)                                                 */
/* ------------------------------------------------------------------ */
bool LoadSkin(const char *path)
{
    DebugLog("LoadSkin(%s)", path ? path : "(null)");
    if (!path || !*path)
        return false;

    std::string skinFile = path;

    /* 0x4018a0: verify skin file can be opened and begins with "Rar!" */
    FILE *fp = fopen(skinFile.c_str(), "rb");
    if (!fp)
    {
        char msg[512];
        _snprintf(msg, sizeof(msg), L(0x0a), skinFile.c_str());
        msg[sizeof(msg) - 1] = 0;
        MessageBoxA(g_hWnd, msg, L(1), MB_ICONERROR);
        return false;
    }
    char magic[4];
    size_t got = fread(magic, 1, 4, fp);
    fclose(fp);
    if (got < 4 || memcmp(magic, "Rar!", 4) != 0)
    {
        char msg[512];
        _snprintf(msg, sizeof(msg), L(0x0b), skinFile.c_str());
        msg[sizeof(msg) - 1] = 0;
        MessageBoxA(g_hWnd, msg, L(1), MB_ICONERROR);
        return false;
    }

    SetCursor(LoadCursorA(NULL, IDC_WAIT));

    /* Check cache: if line 1 matches skinFile and skin.ini is present, skip extract.
       Otherwise delete previously cached bitmap files before extracting. */
    bool needExtract = true;
    FILE *cf = fopen("cache", "rb");
    if (cf)
    {
        char line[1024];
        if (fgets(line, sizeof(line), cf))
        {
            size_t len = strlen(line);
            while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n'))
                line[--len] = 0;

            if (strncmp(line, skinFile.c_str(), skinFile.size()) == 0 &&
                line[skinFile.size()] == 0 &&
                GetFileAttributesA("skin.ini") != INVALID_FILE_ATTRIBUTES)
            {
                needExtract = false;
            }
            else
            {
                while (fgets(line, sizeof(line), cf))
                {
                    len = strlen(line);
                    while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n'))
                        line[--len] = 0;
                    if (len > 0)
                        DeleteFileA(line);
                }
            }
        }
        fclose(cf);
    }

    if (needExtract)
    {
        DebugLog("LoadSkin: extracting %s", skinFile.c_str());
        if (!ExtractSkinArchive(skinFile.c_str()))
        {
            SetCursor(LoadCursorA(NULL, IDC_ARROW));
            MessageBoxA(g_hWnd, L(1), L(0), MB_ICONERROR);
            return false;
        }
    }
    else
    {
        DebugLog("LoadSkin: cache hit");
    }

    std::string iniText;
    if (!ReadWholeFile("skin.ini", iniText))
    {
        SetCursor(LoadCursorA(NULL, IDC_ARROW));
        MessageBoxA(g_hWnd, L(1), L(0), MB_ICONERROR);
        return false;
    }

    IniMap ini;
    ParseIni(iniText, ini);

    /* Defaults matching shipped lines98.skn */
    g_skin.bkgW = 410; g_skin.bkgH = 461;
    g_skin.ballW = 40; g_skin.ballH = 40;
    g_skin.nextW = 25; g_skin.nextH = 25;
    g_skin.timeW = 7;  g_skin.timeH = 13;
    g_skin.gtypeW = 34; g_skin.gtypeH = 5;
    g_skin.hscoreW = 18; g_skin.hscoreH = 35;
    g_skin.yscoreW = 18; g_skin.yscoreH = 35;
    g_skin.ballX0 = 5;  g_skin.ballY0 = 56;
    g_skin.ballDX = 45; g_skin.ballDY = 45;
    g_skin.yourScoreX = 290; g_skin.yourScoreY = 7; g_skin.yourScoreGap = 3;
    g_skin.highScoreX = 19;  g_skin.highScoreY = 7; g_skin.highScoreGap = 3;
    g_skin.timeX = 183; g_skin.timeY = 34; g_skin.timeGap = 2; g_skin.timeComma = 1;
    g_skin.gtypeX = 188; g_skin.gtypeY = 3;
    g_skin.nextX[0] = 164; g_skin.nextX[1] = 193; g_skin.nextX[2] = 222;
    g_skin.nextY[0] = 9;   g_skin.nextY[1] = 9;   g_skin.nextY[2] = 9;
    g_skin.ballFrames = 22;
    g_skin.ballHint = 21;
    g_skin.ballSelected.clear();
    g_skin.ballAppearance.clear();
    g_skin.ballDestruction.clear();
    g_skin.delayJump = 60;
    g_skin.delayAppearance = 60;
    g_skin.delayDestruction = 30;
    g_skin.delayMove = 20;

    GetPair(ini, "BKGSize", g_skin.bkgW, g_skin.bkgH);
    GetPair(ini, "BallSize", g_skin.ballW, g_skin.ballH);
    GetPair(ini, "NextColorSize", g_skin.nextW, g_skin.nextH);
    GetPair(ini, "TimeDigitSize", g_skin.timeW, g_skin.timeH);
    GetPair(ini, "GameTypeSize", g_skin.gtypeW, g_skin.gtypeH);
    GetPair(ini, "HScoreDigitSize", g_skin.hscoreW, g_skin.hscoreH);
    GetPair(ini, "YScoreDigitSize", g_skin.yscoreW, g_skin.yscoreH);
    GetPair(ini, "UpperLeftBall", g_skin.ballX0, g_skin.ballY0);

    int gapX = 5, gapY = 5;
    GetPair(ini, "BetweenBalls", gapX, gapY);
    g_skin.ballDX = g_skin.ballW + gapX;
    g_skin.ballDY = g_skin.ballH + gapY;

    GetPair(ini, "YourScorePos", g_skin.yourScoreX, g_skin.yourScoreY);
    g_skin.yourScoreGap = GetInt(ini, "YourScoreBetweenX", 3);
    GetPair(ini, "HighScorePos", g_skin.highScoreX, g_skin.highScoreY);
    g_skin.highScoreGap = GetInt(ini, "HighScoreBetweenX", 3);
    GetPair(ini, "TimePos", g_skin.timeX, g_skin.timeY);
    GetPair(ini, "TimeBetweenAndComma", g_skin.timeGap, g_skin.timeComma);
    GetPair(ini, "GameTypePos", g_skin.gtypeX, g_skin.gtypeY);
    GetPair(ini, "NextColor1", g_skin.nextX[0], g_skin.nextY[0]);
    GetPair(ini, "NextColor2", g_skin.nextX[1], g_skin.nextY[1]);
    GetPair(ini, "NextColor3", g_skin.nextX[2], g_skin.nextY[2]);

    g_skin.ballFrames = GetInt(ini, "BallFrames", 22);
    /* BallHint is already 0-based in skin.ini (e.g. 21 for 22 frames, 3 for 11 frames). */
    g_skin.ballHint = GetInt(ini, "BallHint", 21);

    /* BallSelected, BallAppearence, BallDestruction are 1-based in skin.ini (0x4016f0). */
    std::vector<int> sel = GetFrameList1Based(ini, "BallSelected");
    if (!sel.empty()) g_skin.ballSelected = sel;
    else g_skin.ballSelected.push_back(0);

    std::vector<int> app = GetFrameList1Based(ini, "BallAppearence");
    if (app.empty()) app = GetFrameList1Based(ini, "BallAppearance");
    if (!app.empty()) g_skin.ballAppearance = app;
    else g_skin.ballAppearance.push_back(0);

    std::vector<int> des = GetFrameList1Based(ini, "BallDestruction");
    if (!des.empty()) g_skin.ballDestruction = des;
    else g_skin.ballDestruction.push_back(0);

    g_skin.delayJump = GetInt(ini, "DelayJump", 60);
    g_skin.delayAppearance = GetInt(ini, "DelayAppearence", 60);
    g_skin.delayDestruction = GetInt(ini, "DelayDestruction", 30);
    g_skin.delayMove = GetInt(ini, "DelayMove", 20);

    std::string bkg    = GetStr(ini, "BKG", "bkg.bmp");
    std::string balls  = GetStr(ini, "BALLS", "balls.bmp");
    std::string gtype  = GetStr(ini, "GTYPE", "lbs.bmp");
    std::string next   = GetStr(ini, "NEXT", "next.bmp");
    std::string time   = GetStr(ini, "TIME", "time.bmp");
    std::string yscore = GetStr(ini, "YSCORE", "digits.bmp");
    std::string hscore = GetStr(ini, "HSCORE", "digits.bmp");

    if (!LoadSkinBitmaps(bkg.c_str(), balls.c_str(), gtype.c_str(),
                         next.c_str(), time.c_str(), yscore.c_str(),
                         hscore.c_str()))
    {
        SetCursor(LoadCursorA(NULL, IDC_ARROW));
        char msg[512];
        _snprintf(msg, sizeof(msg), L(0x0a), skinFile.c_str());
        msg[sizeof(msg) - 1] = 0;
        MessageBoxA(g_hWnd, msg, L(1), MB_ICONERROR);
        return false;
    }

    RenderBackground();

    std::string c1 = GetStr(ini, "CopyrightLine1", "");
    std::string c2 = GetStr(ini, "CopyrightLine2", "");
    g_skin.copyrightText = c1 + "\n" + c2;
    g_skin.developer = GetStr(ini, "DeveloperContactInfo", "http://sorcerersoft.com");

    /* 0x4018a0: on freshly extracted skin, apply optional skin sound overrides
       and rewrite "cache" with skin path + extracted bitmap filenames. */
    if (needExtract)
    {
        const std::string *v;
        if ((v = ini.Find("SoundJump")) != NULL && !v->empty())      g_sndJump = *v;
        if ((v = ini.Find("SoundDestroy")) != NULL && !v->empty())   g_sndDestroy = *v;
        if ((v = ini.Find("SoundMove")) != NULL && !v->empty())      g_sndMove = *v;
        if ((v = ini.Find("SoundWrongMove")) != NULL && !v->empty()) g_sndCant = *v;

        FILE *out = fopen("cache", "wb");
        if (out)
        {
            fprintf(out, "%s\n", skinFile.c_str());
            WriteCacheSpec(out, bkg);
            WriteCacheSpec(out, balls);
            WriteCacheSpec(out, yscore);
            WriteCacheSpec(out, hscore);
            WriteCacheSpec(out, next);
            WriteCacheSpec(out, time);
            WriteCacheSpec(out, gtype);
            fclose(out);
        }
    }

    if (g_hWnd)
    {
        RECT rc;
        GetWindowRect(g_hWnd, &rc);
        MoveWindow(g_hWnd, rc.left, rc.top,
                   g_skin.bkgW + GetFrameExtraW(),
                   g_skin.bkgH + GetFrameExtraH(), TRUE);
    }

    g_skinPath = skinFile;
    UpdateJumpTimer();
    SetCursor(LoadCursorA(NULL, IDC_ARROW));
    return true;
}

/* 0x408e20: Open Skin File dialog */
bool ChooseSkinFile(HWND owner, char *outPath, int outSize)
{
    if (!outPath || outSize <= 0)
        return false;

    char file[1024];
    file[0] = 0;

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner ? owner : g_hWnd;
    ofn.lpstrFilter = "Skin for Lines 98 Files (*.skn)\0*.skn\0All Files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof(file);
    ofn.lpstrInitialDir = g_baseDir[0] ? g_baseDir : NULL;
    ofn.lpstrTitle = L(0x4b);
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrDefExt = "skn";

    BOOL ok = GetOpenFileNameA(&ofn);
    if (g_baseDir[0])
        SetCurrentDirectoryA(g_baseDir);

    if (!ok)
        return false;

    lstrcpynA(outPath, file, outSize);
    return true;
}
