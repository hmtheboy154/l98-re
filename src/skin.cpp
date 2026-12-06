/*
 * skin.cpp - .skn (RAR) extraction and skin.ini parsing
 *
 * Original: 0x4018a0 (LoadSkin), 0x4061b0 (RAR extraction),
 *           0x401630/0x4016f0 (ini number/list parsing).
 *
 * A skin is a RAR archive containing BMP sprite sheets and skin.ini.
 * The game extracts it into the current directory using unrar.dll and
 * records the archive name plus file list in a file called "cache".
 */
#include "lines98.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <algorithm>

SkinMetrics g_skin;
std::string g_skinPath = "lines98.skn";

/* ------------------------------------------------------------------ */
/* unrar.dll interface                                                 */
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

static bool WriteWholeFile(const char *path, const std::string &data)
{
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(data.c_str(), (std::streamsize)data.size());
    return f.good();
}

/* ------------------------------------------------------------------ */
/* Extract a .skn archive                                              */
/* ------------------------------------------------------------------ */
bool ExtractSkinArchive(const char *sknPath)
{
    HMODULE dll = LoadLibraryA("unrar.dll");
    DebugLog("ExtractSkinArchive: dll=%p err=%lu", (void *)dll, GetLastError());
    if (!dll)
    {
        MessageBoxA(g_hWnd, L(1), L(0), MB_ICONERROR);
        return false;
    }

    PFN_RAROpenArchive pOpen = (PFN_RAROpenArchive)GetProcAddress(dll, "RAROpenArchive");
    PFN_RARReadHeader pRead = (PFN_RARReadHeader)GetProcAddress(dll, "RARReadHeader");
    PFN_RARProcessFile pProc = (PFN_RARProcessFile)GetProcAddress(dll, "RARProcessFile");
    PFN_RARCloseArchive pClose = (PFN_RARCloseArchive)GetProcAddress(dll, "RARCloseArchive");
    DebugLog("ExtractSkinArchive: procs %p %p %p %p", (void *)pOpen, (void *)pRead,
             (void *)pProc, (void *)pClose);

    if (!pOpen || !pRead || !pProc || !pClose)
    {
        FreeLibrary(dll);
        MessageBoxA(g_hWnd, L(1), L(0), MB_ICONERROR);
        return false;
    }

    RAROpenArchiveData openData;
    memset(&openData, 0, sizeof(openData));
    openData.ArcName = (char *)sknPath;
    /* 0x4061b0 passes 1 (extract mode). */
    openData.OpenMode = 1;

    void *arc = pOpen(&openData);
    DebugLog("ExtractSkinArchive: arc=%p openResult=%u", arc, openData.OpenResult);
    if (!arc || openData.OpenResult != 0)
    {
        if (arc) pClose(arc);
        FreeLibrary(dll);
        return false;
    }

    std::string cache = sknPath;
    cache += "\n";

    RARHeaderData hdr;
    memset(&hdr, 0, sizeof(hdr));
    int rc = pRead(arc, &hdr);
    DebugLog("ExtractSkinArchive: first read rc=%d name=%s", rc, hdr.FileName);

    while (rc == 0)
    {
        cache += hdr.FileName;
        cache += "\n";

        /* Original skips the archive's "SOUND" directory entry. */
        int op = (_stricmp(hdr.FileName, "SOUND") != 0) ? 2 : 0;
        DebugLog("ExtractSkinArchive: extracting %s (op=%d)", hdr.FileName, op);
        rc = pProc(arc, op, NULL, NULL);
        DebugLog("ExtractSkinArchive: process rc=%d", rc);
        if (rc != 0) break;

        memset(&hdr, 0, sizeof(hdr));
        rc = pRead(arc, &hdr);
        DebugLog("ExtractSkinArchive: next read rc=%d name=%s", rc, hdr.FileName);
    }

    pClose(arc);
    FreeLibrary(dll);

    WriteWholeFile("cache", cache);
    return true;
}

/* ------------------------------------------------------------------ */
/* skin.ini helpers                                                    */
/* ------------------------------------------------------------------ */
struct IniMap
{
    std::vector<std::pair<std::string, std::string> > kv;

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
    const char *comma = strchr(p, ',');
    if (comma) b = atoi(comma + 1);
}

static std::vector<int> GetList(const IniMap &ini, const char *key)
{
    std::vector<int> out;
    const std::string *v = ini.Find(key);
    if (!v) return out;
    const char *p = v->c_str();
    while (*p)
    {
        while (*p && (*p == ',' || *p == ' ' || *p == '\t')) ++p;
        if (!*p) break;
        out.push_back(atoi(p));
        while (*p && *p != ',') ++p;
    }
    return out;
}

static std::string GetStr(const IniMap &ini, const char *key, const char *def)
{
    const std::string *v = ini.Find(key);
    return v ? *v : std::string(def);
}

/* ------------------------------------------------------------------ */
/* LoadSkin (0x4018a0)                                                 */
/* ------------------------------------------------------------------ */
bool LoadSkin(const char *path)
{
    DebugLog("LoadSkin(%s)", path ? path : "(null)");
    if (!path || !*path) return false;

    std::string skinFile = path;
    g_skinPath = skinFile;

    /* Validate the archive signature "Rar!". */
    std::string head;
    if (!ReadWholeFile(skinFile.c_str(), head) || head.size() < 4 ||
        memcmp(head.c_str(), "Rar!", 4) != 0)
    {
        DebugLog("LoadSkin: bad archive (size=%u)", (unsigned)head.size());
        char msg[512];
        _snprintf(msg, sizeof(msg), L(0x0b), skinFile.c_str());
        msg[sizeof(msg) - 1] = 0;
        MessageBoxA(g_hWnd, msg, L(1), MB_ICONERROR);
        return false;
    }

    /* Check the cache file: if its first line matches, the archive has
       already been extracted into the current directory. */
    bool cached = false;
    std::string cacheText;
    if (ReadWholeFile("cache", cacheText))
    {
        size_t nl = cacheText.find('\n');
        std::string first = (nl == std::string::npos) ? cacheText : cacheText.substr(0, nl);
        if (first == skinFile) cached = true;
    }

    if (!cached)
    {
        DebugLog("LoadSkin: extracting %s", skinFile.c_str());
        if (!ExtractSkinArchive(skinFile.c_str()))
        {
            DebugLog("LoadSkin: extraction failed");
            MessageBoxA(g_hWnd, L(1), L(0), MB_ICONERROR);
            return false;
        }
    }
    else
    {
        DebugLog("LoadSkin: cache hit");
    }

    /* Read skin.ini. */
    std::string iniText;
    if (!ReadWholeFile("skin.ini", iniText))
    {
        DebugLog("LoadSkin: no skin.ini");
        MessageBoxA(g_hWnd, L(0x0b), L(1), MB_ICONERROR);
        return false;
    }
    DebugLog("LoadSkin: skin.ini %u bytes", (unsigned)iniText.size());

    IniMap ini;
    ParseIni(iniText, ini);

    /* Defaults (the shipped skin values). */
    g_skin.bkgW = 410; g_skin.bkgH = 461;
    g_skin.ballW = 40; g_skin.ballH = 40;
    g_skin.nextW = 25; g_skin.nextH = 25;
    g_skin.timeW = 7; g_skin.timeH = 13;
    g_skin.gtypeW = 34; g_skin.gtypeH = 5;
    g_skin.hscoreW = 18; g_skin.hscoreH = 35;
    g_skin.yscoreW = 18; g_skin.yscoreH = 35;
    g_skin.ballX0 = 5; g_skin.ballY0 = 56;
    g_skin.ballDX = 45; g_skin.ballDY = 45;
    g_skin.yourScoreX = 290; g_skin.yourScoreY = 7; g_skin.yourScoreGap = 3;
    g_skin.highScoreX = 19; g_skin.highScoreY = 7; g_skin.highScoreGap = 3;
    g_skin.timeX = 183; g_skin.timeY = 34; g_skin.timeGap = 2; g_skin.timeComma = 1;
    g_skin.gtypeX = 188; g_skin.gtypeY = 3;
    g_skin.nextX[0] = 164; g_skin.nextX[1] = 193; g_skin.nextX[2] = 222;
    g_skin.nextY[0] = 9; g_skin.nextY[1] = 9; g_skin.nextY[2] = 9;
    g_skin.ballFrames = 22;
    g_skin.ballHint = 21;
    g_skin.ballSelected.clear();
    g_skin.ballAppearance.clear();
    g_skin.ballDestruction.clear();
    g_skin.delayJump = 60;
    g_skin.delayAppearance = 60;
    g_skin.delayDestruction = 30;
    g_skin.delayMove = 20;
    g_skin.copyright1 = "Skin in use: Lines'98 Default 1.2";
    g_skin.copyright2 = "Copyright (c) 2000 SORCERER";
    g_skin.developer = "http://sorcerersoft.com";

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
    g_skin.ballHint = GetInt(ini, "BallHint", 21);

    std::vector<int> sel = GetList(ini, "BallSelected");
    if (!sel.empty()) g_skin.ballSelected = sel;
    else { g_skin.ballSelected.push_back(1); }

    std::vector<int> app = GetList(ini, "BallAppearence");
    if (app.empty()) app = GetList(ini, "BallAppearance");
    if (!app.empty()) g_skin.ballAppearance = app;
    else { g_skin.ballAppearance.push_back(0); }

    std::vector<int> des = GetList(ini, "BallDestruction");
    if (!des.empty()) g_skin.ballDestruction = des;
    else { g_skin.ballDestruction.push_back(0); }

    g_skin.delayJump = GetInt(ini, "DelayJump", 60);
    g_skin.delayAppearance = GetInt(ini, "DelayAppearence", 60);
    g_skin.delayDestruction = GetInt(ini, "DelayDestruction", 30);
    g_skin.delayMove = GetInt(ini, "DelayMove", 20);

    g_skin.copyright1 = GetStr(ini, "CopyrightLine1", "");
    g_skin.copyright2 = GetStr(ini, "CopyrightLine2", "");
    g_skin.developer = GetStr(ini, "DeveloperContactInfo", "http://sorcerersoft.com");

    /* Load the sprite sheets named in skin.ini. */
    std::string bkg = GetStr(ini, "BKG", "bkg.bmp");
    std::string balls = GetStr(ini, "BALLS", "balls.bmp");
    std::string gtype = GetStr(ini, "GTYPE", "lbs.bmp");
    std::string next = GetStr(ini, "NEXT", "next.bmp");
    std::string time = GetStr(ini, "TIME", "time.bmp");
    std::string yscore = GetStr(ini, "YSCORE", "digits.bmp");
    std::string hscore = GetStr(ini, "HSCORE", "digits.bmp");

    DebugLog("LoadSkin: bitmaps bkg=%s balls=%s", bkg.c_str(), balls.c_str());
    if (!LoadSkinBitmaps(bkg.c_str(), balls.c_str(), gtype.c_str(),
                         next.c_str(), time.c_str(), yscore.c_str(),
                         hscore.c_str()))
    {
        DebugLog("LoadSkin: LoadSkinBitmaps failed");
        char msg[512];
        _snprintf(msg, sizeof(msg), L(0x0a), skinFile.c_str());
        msg[sizeof(msg) - 1] = 0;
        MessageBoxA(g_hWnd, msg, L(1), MB_ICONERROR);
        return false;
    }

    return true;
}

/* ------------------------------------------------------------------ */
/* File selection                                                      */
/* ------------------------------------------------------------------ */
void ChooseSkinFile(HWND owner)
{
    char file[MAX_PATH];
    file[0] = 0;

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = "Skin for Lines 98 Files (*.skn)\0*.skn\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L(0x4b);
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrDefExt = "skn";

    if (!GetOpenFileNameA(&ofn)) return;

    if (LoadSkin(file))
    {
        /* Resize the main window to the new background. */
        RECT rc = { 0, 0, g_skin.bkgW, g_skin.bkgH };
        AdjustWindowRectEx(&rc, (DWORD)GetWindowLongA(g_hWnd, GWL_STYLE), TRUE,
                           (DWORD)GetWindowLongA(g_hWnd, GWL_EXSTYLE));
        SetWindowPos(g_hWnd, NULL, 0, 0,
                     rc.right - rc.left, rc.bottom - rc.top,
                     SWP_NOMOVE | SWP_NOZORDER);

        if (g_memBmp) { DeleteObject(g_memBmp); g_memBmp = NULL; }
        if (g_memDC) { DeleteDC(g_memDC); g_memDC = NULL; }
        if (g_srcDC) { DeleteDC(g_srcDC); g_srcDC = NULL; }
        InitRenderer(g_hWnd);
        DrawEverything();
    }
}
