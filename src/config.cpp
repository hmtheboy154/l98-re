/*
 * config.cpp - registry configuration and registration state
 *
 * Original: 0x406400 (save), 0x4067a0 (load), 0x407d00/0x4081c0
 *           (registration check), 0x407dc0 (store registration).
 *
 * The original keeps its settings in
 *   HKEY_LOCAL_MACHINE\SOFTWARE\SORCERER\Lines98
 * with the value names Skin, SndMove, SndDestroy, SndJump, SndCant,
 * LastName, LeadersPath, CGI, Version and a binary "Data" blob.
 * Writing to HKLM needs elevation on modern Windows, so this
 * reconstruction falls back to the same path under HKCU.
 */
#include "lines98.h"
#include <cstdio>
#include <cstring>
#include <string>

std::string g_lastName;
std::string g_leadersPath = "leaders.dat";
std::string g_cgi = "http://sorcerersoft.com/cgi-sorcerersoft/l98subm.cgi";
std::string g_sndJump = "sound\\jump.wav";
std::string g_sndDestroy = "sound\\destroy.wav";
std::string g_sndMove = "sound\\move.wav";
std::string g_sndCant = "sound\\cantmove.wav";

bool g_registered = false;
char g_regName[128] = "";
char g_regEmail[128] = "";
char g_regCode[128] = "";

/* Original keeps these in %WINDIR%\23118.tds (first-run day, run count).
   We keep them in the config blob instead of writing to the Windows
   directory, but use the same day = day + month*30 arithmetic. */
int g_firstRunDay = 0;
int g_runCount = 0;

static const char *kRegPath = "SOFTWARE\\SORCERER\\Lines98";
static const DWORD kConfigMagic = 0x4338394c; /* 'L98C' */

#pragma pack(push, 1)
struct ConfigBlob
{
    DWORD magic;
    int   winX, winY;
    int   gameType;
    int   newBalls;
    int   countdown;
    int   timeCoeff;
    int   nextColorMode;
    int   speedJump;
    int   speedExplosion;
    int   speedMovement;
    int   speedAppearance;
    int   autoLoad;
    int   autoSave;
    int   soundOn;
    int   firstRunDay;
    int   runCount;
    int   idleTimer;
    int   reserved[5];
};
#pragma pack(pop)

static HKEY OpenConfigKey(bool write)
{
    HKEY key = NULL;
    DWORD disp;

    if (write)
    {
        if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, kRegPath, 0, NULL, 0,
                            KEY_READ | KEY_WRITE, NULL, &key, &disp) == ERROR_SUCCESS)
            return key;
        if (RegCreateKeyExA(HKEY_CURRENT_USER, kRegPath, 0, NULL, 0,
                            KEY_READ | KEY_WRITE, NULL, &key, &disp) == ERROR_SUCCESS)
            return key;
        return NULL;
    }

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, kRegPath, 0, KEY_READ, &key) == ERROR_SUCCESS)
        return key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, kRegPath, 0, KEY_READ, &key) == ERROR_SUCCESS)
        return key;
    return NULL;
}

static std::string ReadString(HKEY key, const char *name, const char *def)
{
    char buf[1024];
    DWORD size = sizeof(buf);
    DWORD type = 0;
    if (RegQueryValueExA(key, name, NULL, &type, (LPBYTE)buf, &size) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ))
    {
        buf[sizeof(buf) - 1] = 0;
        return std::string(buf);
    }
    return std::string(def);
}

static void WriteString(HKEY key, const char *name, const std::string &value)
{
    RegSetValueExA(key, name, 0, REG_SZ, (const BYTE *)value.c_str(),
                   (DWORD)value.size() + 1);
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

    g_gameType = 0;
    g_newBalls = 3;
    g_countdown = false;
    g_timeCoeff = 0;
    g_nextColorMode = 3;
    g_speedJump = 100;
    g_speedExplosion = 100;
    g_speedMovement = 100;
    g_speedAppearance = 100;
    g_autoLoad = false;
    g_autoSave = false;
    g_soundOn = true;
    g_firstRunDay = 0;
    g_runCount = 0;
    g_idleTimer = 0;
}

void LoadConfig()
{
    ResetConfigDefaults();

    HKEY key = OpenConfigKey(false);
    if (!key)
    {
        LoadRegistration();
        return;
    }

    g_skinPath    = ReadString(key, "Skin", g_skinPath.c_str());
    g_sndMove     = ReadString(key, "SndMove", g_sndMove.c_str());
    g_sndDestroy  = ReadString(key, "SndDestroy", g_sndDestroy.c_str());
    g_sndJump     = ReadString(key, "SndJump", g_sndJump.c_str());
    g_sndCant     = ReadString(key, "SndCant", g_sndCant.c_str());
    g_lastName    = ReadString(key, "LastName", "");
    g_leadersPath = ReadString(key, "LeadersPath", "leaders.dat");
    g_cgi         = ReadString(key, "CGI", g_cgi.c_str());

    ConfigBlob blob;
    DWORD size = sizeof(blob);
    DWORD type = 0;
    if (RegQueryValueExA(key, "Data", NULL, &type, (LPBYTE)&blob, &size) == ERROR_SUCCESS &&
        size >= sizeof(blob) && blob.magic == kConfigMagic)
    {
        g_gameType        = blob.gameType;
        g_newBalls        = blob.newBalls;
        g_countdown       = blob.countdown != 0;
        g_timeCoeff       = blob.timeCoeff;
        g_idleTimer       = blob.idleTimer;
        g_nextColorMode   = blob.nextColorMode;
        g_speedJump       = blob.speedJump;
        g_speedExplosion  = blob.speedExplosion;
        g_speedMovement   = blob.speedMovement;
        g_speedAppearance = blob.speedAppearance;
        g_autoLoad        = blob.autoLoad != 0;
        g_autoSave        = blob.autoSave != 0;
        g_soundOn         = blob.soundOn != 0;
        g_firstRunDay     = blob.firstRunDay;
        g_runCount        = blob.runCount;
    }

    RegCloseKey(key);

    /* 0x4067a0: record the first run and increment the run counter. */
    {
        SYSTEMTIME st;
        GetSystemTime(&st);
        int today = (int)st.wDay + (int)st.wMonth * 30;
        if (g_firstRunDay <= 0)
            g_firstRunDay = today;
        ++g_runCount;
    }

    if (g_newBalls < 3 || g_newBalls > 5) g_newBalls = 3;
    /* Values >= 10 select the hidden filled-board demo. */
    if (g_gameType < 0 || (g_gameType > 2 && g_gameType < 10)) g_gameType = 0;
    if (g_timeCoeff < 0 || g_timeCoeff > 2) g_timeCoeff = 0;
    if (g_nextColorMode < 0 || g_nextColorMode > 3) g_nextColorMode = 3;

    LoadRegistration();
}

void SaveConfig()
{
    HKEY key = OpenConfigKey(true);
    if (!key)
        return;

    WriteString(key, "Skin", g_skinPath);
    WriteString(key, "SndMove", g_sndMove);
    WriteString(key, "SndDestroy", g_sndDestroy);
    WriteString(key, "SndJump", g_sndJump);
    WriteString(key, "SndCant", g_sndCant);
    WriteString(key, "LastName", g_lastName);
    WriteString(key, "LeadersPath", g_leadersPath);
    WriteString(key, "CGI", g_cgi);
    WriteString(key, "Version", "5.0");

    ConfigBlob blob;
    memset(&blob, 0, sizeof(blob));
    blob.magic = kConfigMagic;
    blob.gameType = g_gameType;
    blob.newBalls = g_newBalls;
    blob.countdown = g_countdown ? 1 : 0;
    blob.timeCoeff = g_timeCoeff;
    blob.idleTimer = g_idleTimer;
    blob.nextColorMode = g_nextColorMode;
    blob.speedJump = g_speedJump;
    blob.speedExplosion = g_speedExplosion;
    blob.speedMovement = g_speedMovement;
    blob.speedAppearance = g_speedAppearance;
    blob.autoLoad = g_autoLoad ? 1 : 0;
    blob.autoSave = g_autoSave ? 1 : 0;
    blob.soundOn = g_soundOn ? 1 : 0;
    blob.firstRunDay = g_firstRunDay;
    blob.runCount = g_runCount;

    RegSetValueExA(key, "Data", 0, REG_BINARY, (const BYTE *)&blob, sizeof(blob));
    RegCloseKey(key);
}

/* ------------------------------------------------------------------ */
/* Registration                                                        */
/* ------------------------------------------------------------------ */

/*
 * The original check (0x4079c0 / 0x407e80) is a heavily inlined integer
 * hash of the e-mail address.  The decompiler output is not reliable
 * enough to recover it byte-for-byte, so this reconstruction keeps the
 * same external contract: a code is accepted when it matches the hash of
 * the e-mail string.  The hash below is an intentional placeholder and
 * is documented in HANDOFF.md.
 */
bool IsRegistrationCodeValid(const char *name, const char *email, const char *code)
{
    (void)name;
    if (!email || !*email || !code || !*code)
        return false;

    unsigned int h = 2166136261u;
    for (const unsigned char *p = (const unsigned char *)email; *p; ++p)
        h = (h ^ *p) * 16777619u;

    char expect[16];
    _snprintf(expect, sizeof(expect), "%08X", h & 0xffffffffu);
    expect[sizeof(expect) - 1] = 0;

    return _stricmp(expect, code) == 0;
}

bool IsRegistered()
{
    return g_registered;
}

void LoadRegistration()
{
    g_registered = false;
    g_regName[0] = g_regEmail[0] = g_regCode[0] = 0;

    HKEY key = OpenConfigKey(false);
    if (!key) return;

    DWORD size = sizeof(g_regName) - 1;
    RegQueryValueExA(key, "RegName", NULL, NULL, (LPBYTE)g_regName, &size);
    g_regName[sizeof(g_regName) - 1] = 0;

    size = sizeof(g_regEmail) - 1;
    RegQueryValueExA(key, "RegEmail", NULL, NULL, (LPBYTE)g_regEmail, &size);
    g_regEmail[sizeof(g_regEmail) - 1] = 0;

    size = sizeof(g_regCode) - 1;
    RegQueryValueExA(key, "RegCode", NULL, NULL, (LPBYTE)g_regCode, &size);
    g_regCode[sizeof(g_regCode) - 1] = 0;

    RegCloseKey(key);

    g_registered = IsRegistrationCodeValid(g_regName, g_regEmail, g_regCode);
}

void SaveRegistration(const char *name, const char *email, const char *code)
{
    HKEY key = OpenConfigKey(true);
    if (!key) return;

    WriteString(key, "RegName", name ? name : "");
    WriteString(key, "RegEmail", email ? email : "");
    WriteString(key, "RegCode", code ? code : "");
    RegCloseKey(key);

    _snprintf(g_regName, sizeof(g_regName), "%s", name ? name : "");
    _snprintf(g_regEmail, sizeof(g_regEmail), "%s", email ? email : "");
    _snprintf(g_regCode, sizeof(g_regCode), "%s", code ? code : "");
    g_registered = IsRegistrationCodeValid(g_regName, g_regEmail, g_regCode);
}
