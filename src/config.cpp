/*
 * config.cpp - registry configuration, first-run tracking, registration
 *
 * Original: 0x4063c0/0x406400 (save config + 387-byte Data blob),
 *           0x406760/0x4067a0 (load config + 0x183 / 0x55f Data blob + 23118.tds),
 *           0x4079c0/0x407e80 (registration check), 0x401000..0x401210 (Pro code),
 *           0x407d00/0x4081c0 (load registration), 0x407dc0 (store registration),
 *           0x401240 (Latin name validation).
 *
 * Registry layout:
 *   HKEY_LOCAL_MACHINE\SOFTWARE\SORCERER\Lines98
 *   (with fallback to HKEY_CURRENT_USER when HKLM is not writable).
 *   Strings (Skin, SndMove, SndDestroy, SndJump, SndCant, LastName,
 *   LeadersPath, CGI, Version, RegName, RegEmail, RegCode) are stored
 *   via RegSetValueA / RegQueryValueA (subkey default values), while
 *   "Data" is a 387-byte (0x183) REG_BINARY value on the key itself.
 */
#include "lines98.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

std::string g_lastName;
std::string g_leadersPath = "leaders.dat";
std::string g_cgi = "http://sorcerersoft.com/cgi-sorcerersoft/l98subm.cgi";
std::string g_sndJump = "sound\\jump.wav";
std::string g_sndDestroy = "sound\\destroy.wav";
std::string g_sndMove = "sound\\move.wav";
std::string g_sndCant = "sound\\cantmove.wav";

bool         g_registered = false;
bool         g_proMode = false;
unsigned int g_proUserId = 0;
char         g_regName[128] = "";
char         g_regEmail[128] = "";
char         g_regCode[128] = "";

int g_todayDay = 0;
int g_firstRunDay = 0;
int g_runCount = 0;

int g_winX = 0;
int g_winY = 0;

static char s_tdsPath[260] = "";
static const char *kRegPath = "SOFTWARE\\SORCERER\\Lines98";

/* ------------------------------------------------------------------ */
/* Registry helpers (HKLM primary, HKCU fallback for unprivileged use) */
/* ------------------------------------------------------------------ */
static HKEY OpenConfigKey(bool write)
{
    HKEY key = NULL;

    if (write)
    {
        if (RegCreateKeyA(HKEY_LOCAL_MACHINE, kRegPath, &key) == ERROR_SUCCESS)
            return key;
        if (RegCreateKeyA(HKEY_CURRENT_USER, kRegPath, &key) == ERROR_SUCCESS)
            return key;
        return NULL;
    }

    /* Check HKLM first (interoperates directly with the original binary).
       If HKLM is not writable and HKCU has a key, prefer HKCU so our own
       saved settings are read back on unprivileged Windows installations. */
    HKEY testWrite = NULL;
    bool hklmWritable = (RegOpenKeyExA(HKEY_LOCAL_MACHINE, kRegPath, 0,
                                       KEY_READ | KEY_WRITE, &testWrite) == ERROR_SUCCESS);
    if (testWrite) RegCloseKey(testWrite);

    if (!hklmWritable)
    {
        if (RegOpenKeyA(HKEY_CURRENT_USER, kRegPath, &key) == ERROR_SUCCESS)
            return key;
    }
    if (RegOpenKeyA(HKEY_LOCAL_MACHINE, kRegPath, &key) == ERROR_SUCCESS)
        return key;
    if (RegOpenKeyA(HKEY_CURRENT_USER, kRegPath, &key) == ERROR_SUCCESS)
        return key;
    return NULL;
}

/* Original uses RegQueryValueA (subkey default value).  Also falls back
   to RegQueryValueExA so older reconstructions' values can still be read. */
static bool ReadRegStr(HKEY key, const char *name, char *out, int outSize)
{
    LONG len = (LONG)outSize;
    if (RegQueryValueA(key, name, out, &len) == ERROR_SUCCESS && len > 0 && out[0] != 0)
    {
        out[outSize - 1] = 0;
        return true;
    }
    DWORD size = (DWORD)outSize;
    DWORD type = 0;
    if (RegQueryValueExA(key, name, NULL, &type, (LPBYTE)out, &size) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ) && size > 0 && out[0] != 0)
    {
        out[outSize - 1] = 0;
        return true;
    }
    return false;
}

static void WriteRegStr(HKEY key, const char *name, const char *value)
{
    if (!value) value = "";
    RegSetValueA(key, name, REG_SZ, value, (DWORD)strlen(value));
}

static void InitTdsPath()
{
    char winDir[200];
    winDir[0] = 0;
    GetWindowsDirectoryA(winDir, sizeof(winDir));
    size_t len = strlen(winDir);
    if (len > 0 && winDir[len - 1] == '\\')
        winDir[len - 1] = 0;
    _snprintf(s_tdsPath, sizeof(s_tdsPath), "%s\\23118.tds", winDir);
    s_tdsPath[sizeof(s_tdsPath) - 1] = 0;
}

/* ------------------------------------------------------------------ */
/* Binary Data blob helpers (0x4063c0 / 0x406760)                      */
/* ------------------------------------------------------------------ */
struct BlobCursor
{
    unsigned char *buf;
    int pos;
    int cap;
};

static void BlobWrite(BlobCursor &c, const void *src, int n)
{
    if (n > 0 && c.pos + n <= c.cap)
        memcpy(c.buf + c.pos, src, n);
    c.pos += n;
}

static void BlobRead(BlobCursor &c, void *dst, int n)
{
    if (n > 0 && c.pos + n <= c.cap)
        memcpy(dst, c.buf + c.pos, n);
    c.pos += n;
}

void ResetConfigDefaults()
{
    g_skinPath = "lines98.skn";
    g_lastName.erase();
    g_leadersPath = "leaders.dat";
    g_cgi = "http://sorcerersoft.com/cgi-sorcerersoft/l98subm.cgi";
    g_sndJump = "sound\\jump.wav";
    g_sndDestroy = "sound\\destroy.wav";
    g_sndMove = "sound\\move.wav";
    g_sndCant = "sound\\cantmove.wav";

    g_winX = 0;
    g_winY = 0;
    g_gameType = 0;
    g_newBalls = 3;
    g_countdown = false;
    g_timeCoeff = 0;
    g_startTimeIdx = 0;
    g_turnTimer = 0;
    g_nextColorMode = 3;
    /* Original .data at 0x41161e: Jump=-100 (sound off), App/Exp/Move=+100 */
    g_speedJump = -100;
    g_speedAppearance = 100;
    g_speedExplosion = 100;
    g_speedMovement = 100;
    g_autoLoad = false;
    g_autoSave = false;

    InitDefaultMemSave();
}

/* 0x4067a0: Load language, config, 23118.tds and leaders */
void LoadConfig()
{
    /* 0x4067a0 loads lang.txt first, prompting if missing. */
    g_languageLoaded = LoadLanguageFile("lang.txt");
    if (!g_languageLoaded)
    {
        SelectLanguageFile(NULL);
        g_languageLoaded = LoadLanguageFile("lang.txt");
    }

    SYSTEMTIME st;
    GetSystemTime(&st);
    g_todayDay = (int)st.wDay + (int)st.wMonth * 30;
    g_firstRunDay = g_todayDay;
    g_runCount = 0;

    InitTdsPath();
    ResetConfigDefaults();

    HKEY key = OpenConfigKey(false);
    if (key)
    {
        char buf[1024];
        if (ReadRegStr(key, "Skin", buf, sizeof(buf)))        g_skinPath = buf;
        if (ReadRegStr(key, "SndMove", buf, sizeof(buf)))     g_sndMove = buf;
        if (ReadRegStr(key, "SndDestroy", buf, sizeof(buf)))  g_sndDestroy = buf;
        if (ReadRegStr(key, "SndJump", buf, sizeof(buf)))     g_sndJump = buf;
        if (ReadRegStr(key, "SndCant", buf, sizeof(buf)))     g_sndCant = buf;
        if (ReadRegStr(key, "LastName", buf, sizeof(buf)))    g_lastName = buf;
        if (ReadRegStr(key, "LeadersPath", buf, sizeof(buf))) g_leadersPath = buf;
        if (g_leadersPath.empty())                            g_leadersPath = "leaders.dat";
        if (ReadRegStr(key, "CGI", buf, sizeof(buf)))         g_cgi = buf;

        char verStr[8];
        memset(verStr, 0, sizeof(verStr));
        ReadRegStr(key, "Version", verStr, sizeof(verStr));
        /* Original 0x4067a0: verByte = ver[0]*10 + ver[2] - 0x10; '2' (0x32) for "5.0" */
        unsigned char verCode = (unsigned char)((unsigned char)verStr[0] * 10 +
                                                (unsigned char)verStr[2] - 0x10);

        unsigned char dataBuf[0x560];
        DWORD dataSize = sizeof(dataBuf);
        DWORD dataType = 0;
        if (RegQueryValueExA(key, "Data", NULL, &dataType, dataBuf, &dataSize) == ERROR_SUCCESS)
        {
            if (dataSize == 0x55f)
            {
                /* Legacy v4 Data blob upgrade path (0x4067a0 lines 1041-1072). */
                BlobCursor c = { dataBuf, 1, (int)dataSize };
                int autoSave = 0, autoLoad = 0;
                BlobRead(c, &g_winX, 4);
                BlobRead(c, &g_winY, 4);
                int maxScreen = GetSystemMetrics(SM_CXFULLSCREEN);
                if (g_winX > maxScreen || g_winY > maxScreen || g_winX < 0 || g_winY < 0)
                {
                    g_winX = 0;
                    g_winY = 0;
                }
                BlobRead(c, &g_nextColorMode, 4);
                c.pos += 4;
                BlobRead(c, &autoSave, 4);
                BlobRead(c, &autoLoad, 4);
                g_autoSave = (autoSave != 0);
                g_autoLoad = (autoLoad != 0);
                c.pos += 0x532;
                BlobRead(c, &g_speedJump, 2);
                BlobRead(c, &g_speedAppearance, 2);
                BlobRead(c, &g_speedMovement, 2);
                BlobRead(c, &g_speedExplosion, 2);
                BlobRead(c, &g_firstRunDay, 4);
                BlobRead(c, &g_firstRunDay, 4);
                BlobRead(c, &g_turnTimer, 4);

                g_newBalls = 3;
                g_nextColorMode = g_nextColorMode % 1000;
                g_memSave.newBalls = 3;
                g_countdown = false;
                g_memSave.gameTypeMode = (unsigned char)g_gameType;
            }
            else if (dataSize == 0x183)
            {
                /* Exact v5.0 387-byte (0x183) Data blob (0x4067a0 lines 1073-1119). */
                BlobCursor c = { dataBuf, 0, (int)dataSize };
                unsigned char gtByte = 0, nbByte = 3, stByte = 0, cfByte = 0, dummyByte = 0;
                int autoSave = 0, autoLoad = 0;

                BlobRead(c, &g_winX, 4);
                BlobRead(c, &g_winY, 4);
                int maxScreen = GetSystemMetrics(SM_CXFULLSCREEN);
                if (g_winX > maxScreen || g_winY > maxScreen || g_winX < 0 || g_winY < 0)
                {
                    g_winX = 0;
                    g_winY = 0;
                }
                BlobRead(c, &g_nextColorMode, 4);
                BlobRead(c, &g_memSave.score, 4);
                BlobRead(c, &g_memSave.turnTimer, 4);
                BlobRead(c, &g_memSave.rngSeed, 4);
                BlobRead(c, g_memSave.board, sizeof(g_memSave.board)); /* 0x144 = 324 */
                BlobRead(c, &g_memSave.elapsed, 4);
                BlobRead(c, &g_memSave.newBalls, 1);
                BlobRead(c, &g_memSave.gameTypeMode, 1);
                BlobRead(c, &g_memSave.coeff, 1);
                BlobRead(c, &g_memSave.startTime, 1);
                BlobRead(c, &g_memSave.loadCount, 1);
                BlobRead(c, &g_memSave.stepBackCount, 1);
                BlobRead(c, &dummyByte, 1); /* low byte of memSave.turnTimer in original */
                BlobRead(c, &gtByte, 1);
                BlobRead(c, &nbByte, 1);
                BlobRead(c, &stByte, 1);
                BlobRead(c, &cfByte, 1);
                BlobRead(c, &autoSave, 4);
                BlobRead(c, &autoLoad, 4);
                BlobRead(c, &g_speedJump, 2);
                BlobRead(c, &g_speedAppearance, 2);
                BlobRead(c, &g_speedMovement, 2);
                BlobRead(c, &g_speedExplosion, 2);
                BlobRead(c, &g_firstRunDay, 4);
                BlobRead(c, &g_turnTimer, 4);

                g_autoSave = (autoSave != 0);
                g_autoLoad = (autoLoad != 0);
                g_newBalls = (int)(signed char)nbByte;
                g_startTimeIdx = (int)(signed char)stByte;
                g_timeCoeff = (int)(signed char)cfByte;
                g_countdown = ((signed char)gtByte > 2);
                g_gameType = (int)((signed char)gtByte % 3);

                if (verCode != '2')
                {
                    g_speedJump = -100;
                    g_speedAppearance = 100;
                    g_speedExplosion = 100;
                    g_speedMovement = 100;
                }
            }
        }

        RegCloseKey(key);
    }

    /* 0x4067a0: read %WINDIR%\23118.tds (firstRunDay, runCount) if present */
    if (s_tdsPath[0])
    {
        FILE *f = fopen(s_tdsPath, "rb");
        if (f)
        {
            fread(&g_firstRunDay, 4, 1, f);
            fread(&g_runCount, 4, 1, f);
            fclose(f);
        }
    }
    ++g_runCount;

    if (g_newBalls < 3 || g_newBalls > 5) g_newBalls = 3;
    if (g_gameType < 0 || (g_gameType > 2 && g_gameType < 10)) g_gameType = 0;
    if (g_startTimeIdx < 0 || g_startTimeIdx > 2) g_startTimeIdx = 0;
    if (g_timeCoeff < 0 || g_timeCoeff > 2) g_timeCoeff = 0;
    if (g_nextColorMode < 0 || g_nextColorMode > 3) g_nextColorMode = 3;

    LoadLeaders();
}

/* 0x406400: Save config, in-memory auto-save and 23118.tds */
void SaveConfig()
{
    if (g_autoSave && g_gameActive)
        SaveGameToMemory();

    HKEY key = OpenConfigKey(true);
    if (key)
    {
        WriteRegStr(key, "Skin", g_skinPath.c_str());
        WriteRegStr(key, "SndMove", g_sndMove.c_str());
        WriteRegStr(key, "SndDestroy", g_sndDestroy.c_str());
        WriteRegStr(key, "SndJump", g_sndJump.c_str());
        WriteRegStr(key, "SndCant", g_sndCant.c_str());
        WriteRegStr(key, "LeadersPath", g_leadersPath.c_str());
        WriteRegStr(key, "CGI", g_cgi.c_str());
        WriteRegStr(key, "LastName", g_lastName.c_str());
        WriteRegStr(key, "Version", "5.0");

        if (g_hWnd && !IsIconic(g_hWnd))
        {
            RECT rc;
            if (GetWindowRect(g_hWnd, &rc))
            {
                g_winX = rc.left;
                g_winY = rc.top;
            }
        }

        unsigned char dataBuf[0x183];
        memset(dataBuf, 0, sizeof(dataBuf));
        BlobCursor c = { dataBuf, 0, (int)sizeof(dataBuf) };

        unsigned char gtByte = (unsigned char)((g_gameType % 3) + (g_countdown ? 3 : 0));
        unsigned char nbByte = (unsigned char)g_newBalls;
        unsigned char stByte = (unsigned char)g_startTimeIdx;
        unsigned char cfByte = (unsigned char)g_timeCoeff;
        unsigned char tmByte = (unsigned char)(g_memSave.turnTimer & 0xff);
        int autoSave = g_autoSave ? 1 : 0;
        int autoLoad = g_autoLoad ? 1 : 0;

        BlobWrite(c, &g_winX, 4);
        BlobWrite(c, &g_winY, 4);
        BlobWrite(c, &g_nextColorMode, 4);
        BlobWrite(c, &g_memSave.score, 4);
        BlobWrite(c, &g_memSave.turnTimer, 4);
        BlobWrite(c, &g_memSave.rngSeed, 4);
        BlobWrite(c, g_memSave.board, sizeof(g_memSave.board)); /* 324 bytes */
        BlobWrite(c, &g_memSave.elapsed, 4);
        BlobWrite(c, &g_memSave.newBalls, 1);
        BlobWrite(c, &g_memSave.gameTypeMode, 1);
        BlobWrite(c, &g_memSave.coeff, 1);
        BlobWrite(c, &g_memSave.startTime, 1);
        BlobWrite(c, &g_memSave.loadCount, 1);
        BlobWrite(c, &g_memSave.stepBackCount, 1);
        BlobWrite(c, &tmByte, 1);
        BlobWrite(c, &gtByte, 1);
        BlobWrite(c, &nbByte, 1);
        BlobWrite(c, &stByte, 1);
        BlobWrite(c, &cfByte, 1);
        BlobWrite(c, &autoSave, 4);
        BlobWrite(c, &autoLoad, 4);
        BlobWrite(c, &g_speedJump, 2);
        BlobWrite(c, &g_speedAppearance, 2);
        BlobWrite(c, &g_speedMovement, 2);
        BlobWrite(c, &g_speedExplosion, 2);
        BlobWrite(c, &g_firstRunDay, 4);
        BlobWrite(c, &g_turnTimer, 4);

        RegSetValueExA(key, "Data", 0, REG_BINARY, dataBuf, (DWORD)c.pos);
        RegCloseKey(key);
    }

    if (s_tdsPath[0])
    {
        FILE *f = fopen(s_tdsPath, "wb");
        if (f)
        {
            fwrite(&g_firstRunDay, 4, 1, f);
            fwrite(&g_runCount, 4, 1, f);
            fclose(f);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Latin name validation (0x401240)                                    */
/* ------------------------------------------------------------------ */
bool CheckLatinName(const char *name)
{
    if (!name) return true;
    bool bad = false;
    for (size_t i = 0; name[i]; ++i)
    {
        signed char c = (signed char)name[i];
        if (c != ' ' && (c < '0' || c > 'z'))
            bad = true;
    }
    if (bad)
    {
        MessageBoxA(g_hWnd, L(0x57), L(0), MB_ICONERROR);
        return false;
    }
    return true;
}

/* ------------------------------------------------------------------ */
/* Registration verification (0x4079c0 / 0x407e80 / 0x401000..0x401210)*/
/* ------------------------------------------------------------------ */
static void SetBit(unsigned char *bytePtr, int bit, bool val)
{
    unsigned char mask = (unsigned char)(1u << bit);
    if (val)
        *bytePtr |= mask;
    else
        *bytePtr &= (unsigned char)(~mask);
}

static bool GetBit(unsigned char b, int bit)
{
    return (b & (unsigned char)(1u << bit)) != 0;
}

/* 0x401210: decode base-32 character ('0'..'9' -> 0..9, 'A'..'V' -> 10..31) */
static int DecodeProChar(char c)
{
    if (c > '/')
    {
        if (c < ':') return c - 0x30;
        if (c < 'W') return c - 0x37;
    }
    return -1;
}

/* 0x401000: decode bit-permuted base-32 Pro code into outBuf (40 bits = 5 bytes) */
static bool DecodeProCode(const char *code, unsigned char *outBuf, int bitCount)
{
    int padded = bitCount;
    if (padded % 5 != 0)
        padded = padded - (padded % 5) + 5;

    size_t len = strlen(code);
    if ((int)len != padded / 5)
        return false;

    unsigned char tmp[12];
    memset(tmp, 0, sizeof(tmp));

    for (int ci = 0; ci < (int)len; ++ci)
    {
        int v = DecodeProChar(code[ci]);
        if (v < 0)
            return false;
        for (int b = 0; b < 5; ++b)
        {
            int pos = b + ci * 5;
            if ((pos % 2) == 0)
                pos = (padded - (padded % 2)) - pos;
            if (pos == padded)
                pos = 0;
            SetBit(&tmp[pos / 8], pos % 8, GetBit((unsigned char)v, b));
        }
    }

    for (int i = 0; i < bitCount; ++i)
        SetBit(&outBuf[i / 8], i % 8, GetBit(tmp[i / 8], i % 8));

    return true;
}

static void FormatUnsignedBase(unsigned int value, char *out, unsigned int base)
{
    char rev[40];
    int n = 0;
    do
    {
        unsigned int d = value % base;
        rev[n++] = (char)(d < 10 ? ('0' + d) : ('a' + (d - 10)));
        value /= base;
    } while (value != 0);

    for (int i = 0; i < n; ++i)
        out[i] = rev[n - 1 - i];
    out[n] = 0;
}

/* 0x4079c0 / 0x407e80: exact original verification logic */
bool IsRegistrationCodeValid(const char *code, const char *email)
{
    if (!code || !email)
        return false;

    size_t emailLen = strlen(email);
    if (emailLen <= 2)
        return false;

    unsigned int acc = 0x499602d2u;
    unsigned char proCheck = '{';
    signed char spaces = 0;

    for (size_t i = 0; i < emailLen; ++i)
    {
        signed char ch = (signed char)email[i];
        if (ch == ' ')
        {
            ++spaces;
        }
        else
        {
            int idx = (int)i - (int)spaces;
            int c = (int)ch;
            int term = ((c * idx + 20) * c * 10000 + 1) * idx;
            acc += (unsigned int)term;
            proCheck = (unsigned char)(proCheck +
                (unsigned char)(((unsigned char)((idx + 12) * ch) << 4) + (unsigned char)idx));
        }
    }

    char expected[64];
    char banned[64];
    FormatUnsignedBase(acc, expected, 9);
    FormatUnsignedBase(0xa560b247u, banned, 10);

    if (strcmp(expected, banned) == 0)
        return false;

    size_t expLen = strlen(expected);
    bool standardMatch = true;
    for (size_t k = 0; k < expLen; ++k)
    {
        if (code[k] == '\0' || code[k] != expected[k])
        {
            standardMatch = false;
            break;
        }
    }
    if (standardMatch)
        return true;

    unsigned char proBuf[8];
    memset(proBuf, 0, sizeof(proBuf));
    if (DecodeProCode(code, proBuf, 40) && proBuf[0] == proCheck)
    {
        g_proMode = true;
        memcpy(&g_proUserId, proBuf + 4, 4);
        return true;
    }

    return false;
}

bool IsRegistered()
{
    return g_registered;
}

/* 0x407d00 / 0x4081c0 */
bool LoadRegistration()
{
    g_registered = false;
    g_proMode = false;
    g_proUserId = 0;
    g_regName[0] = g_regEmail[0] = g_regCode[0] = 0;

    HKEY key = OpenConfigKey(false);
    if (!key)
        return false;

    ReadRegStr(key, "RegName", g_regName, sizeof(g_regName));
    ReadRegStr(key, "RegEmail", g_regEmail, sizeof(g_regEmail));
    ReadRegStr(key, "RegCode", g_regCode, sizeof(g_regCode));
    RegCloseKey(key);

    g_registered = IsRegistrationCodeValid(g_regCode, g_regEmail);
    return g_registered;
}

/* 0x407dc0: validate code and persist to registry; returns true on success */
bool SaveRegistration(const char *name, const char *email, const char *code)
{
    g_proMode = false;
    g_proUserId = 0;
    if (!IsRegistrationCodeValid(code, email))
        return false;

    HKEY key = OpenConfigKey(true);
    if (key)
    {
        WriteRegStr(key, "RegName", name ? name : "");
        WriteRegStr(key, "RegEmail", email ? email : "");
        WriteRegStr(key, "RegCode", code ? code : "");
        RegCloseKey(key);
    }

    lstrcpynA(g_regName, name ? name : "", sizeof(g_regName));
    lstrcpynA(g_regEmail, email ? email : "", sizeof(g_regEmail));
    lstrcpynA(g_regCode, code ? code : "", sizeof(g_regCode));
    g_registered = true;
    return true;
}
