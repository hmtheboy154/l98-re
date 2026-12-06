/*
 * leaders.cpp - high score table
 *
 * Original: 0x4073d0/0x407410 (6-bit alphabet), 0x407450 (24-bit checksum),
 *           0x407470/0x407490/0x4074c0 (22-byte involutive swap),
 *           0x407520 (decode record), 0x407680 (encode record),
 *           0x407790 (init table), 0x4077f0 (load file), 0x4078c0 (save file),
 *           0x407950/0x4079b0 (open/close file), 0x4091d0 (insert score).
 *
 * Byte-compatible leaders.dat record layout (45 raw bytes -> 60 chars + CRLF):
 *   bytes  0..37 : LeaderEntry bytes 0..37 (38 bytes)
 *   bytes 38..41 : uint32 g_proUserId (0 for standard edition)
 *   bytes 42..44 : 24-bit little-endian sum of bytes 0..41
 *   shuffle      : swap bytes[0..21] <-> bytes[23..44] (byte[22] unchanged)
 *   encoding     : 15 groups of 3 bytes -> 4 chars each (6-bit LE)
 *   alphabet     : 0='#', 1='$', 2..11='0'..'9', 12..37='A'..'Z', 38..63='a'..'z'
 */
#include "lines98.h"
#include <cstdio>
#include <cstring>
#include <string>

LeaderEntry g_leaders[LEADER_MODES][LEADER_SLOTS];

/* 0x4073d0 */
static char Encode6(unsigned char v)
{
    if (v == 0) return '#';
    if (v == 1) return '$';
    if (v >= 2 && v <= 11) return (char)(v + 0x2e);
    if (v >= 12 && v <= 37) return (char)(v + 0x35);
    if (v >= 38 && v <= 63) return (char)(v + 0x3b);
    return '\0';
}

/* 0x407410 */
static unsigned char Decode6(char c)
{
    if (c == '#') return 0;
    if (c == '$') return 1;
    if (c >= '0' && c <= '9') return (unsigned char)(c - 0x2e);
    if (c >= 'A' && c <= 'Z') return (unsigned char)(c - 0x35);
    if (c >= 'a' && c <= 'z') return (unsigned char)(c - 0x3b);
    return 0;
}

/* 0x407450: 24-bit sum of first 42 (0x2a) bytes */
static unsigned int Checksum24(const unsigned char *buf)
{
    unsigned int sum = 0;
    for (int i = 0; i < 42; ++i)
        sum += buf[i];
    return sum & 0xffffffu;
}

/* 0x4074c0: involutive swap of bytes 0..21 with bytes 23..44 */
static void Shuffle45(unsigned char buf[45])
{
    for (int i = 0; i < 22; ++i)
    {
        unsigned char tmp = buf[i];
        buf[i] = buf[i + 23];
        buf[i + 23] = tmp;
    }
}

/* 0x407680: encode one entry to 60 ASCII characters */
static void EncodeRecord(const LeaderEntry &e, char out[61])
{
    unsigned char buf[45];
    memset(buf, 0, sizeof(buf));
    memcpy(buf, &e, 38);
    memcpy(buf + 38, &g_proUserId, 4);

    unsigned int sum = Checksum24(buf);
    buf[42] = (unsigned char)(sum & 0xffu);
    buf[43] = (unsigned char)((sum >> 8) & 0xffu);
    buf[44] = (unsigned char)((sum >> 16) & 0xffu);

    Shuffle45(buf);

    int o = 0;
    for (int i = 0; i < 45; i += 3)
    {
        unsigned int v = (unsigned int)buf[i] |
                         ((unsigned int)buf[i + 1] << 8) |
                         ((unsigned int)buf[i + 2] << 16);
        out[o++] = Encode6((unsigned char)(v & 0x3fu));
        out[o++] = Encode6((unsigned char)((v >> 6) & 0x3fu));
        out[o++] = Encode6((unsigned char)((v >> 12) & 0x3fu));
        out[o++] = Encode6((unsigned char)((v >> 18) & 0x3fu));
    }
    out[60] = 0;
}

/* 0x407520: decode 60 characters and insert into g_leaders if valid */
static bool DecodeAndInsertRecord(const char *in)
{
    unsigned char buf[45];
    int o = 0;
    for (int i = 0; i < 60; i += 4)
    {
        unsigned int v = (unsigned int)Decode6(in[i]) +
                         ((unsigned int)Decode6(in[i + 1]) * 0x40u) +
                         ((unsigned int)Decode6(in[i + 2]) * 0x1000u) +
                         ((unsigned int)Decode6(in[i + 3]) * 0x40000u);
        buf[o++] = (unsigned char)(v & 0xffu);
        buf[o++] = (unsigned char)((v >> 8) & 0xffu);
        buf[o++] = (unsigned char)((v >> 16) & 0xffu);
    }

    Shuffle45(buf);

    unsigned int storedSum = (unsigned int)buf[42] |
                             ((unsigned int)buf[43] << 8) |
                             ((unsigned int)buf[44] << 16);
    if (storedSum != Checksum24(buf))
        return false;

    LeaderEntry e;
    memset(&e, 0, sizeof(e));
    memcpy(&e, buf, 38);
    e.name[24] = 0;

    if (e.mode >= LEADER_MODES)
        return false;

    if (e.score > g_leaders[e.mode][LEADER_SLOTS - 1].score)
    {
        int slot = 0;
        while (slot < LEADER_SLOTS && e.score <= g_leaders[e.mode][slot].score)
            ++slot;

        if (slot < LEADER_SLOTS)
        {
            for (int k = LEADER_SLOTS - 2; k >= slot; --k)
                g_leaders[e.mode][k + 1] = g_leaders[e.mode][k];
            g_leaders[e.mode][slot] = e;
        }
    }
    return true;
}

/* 0x407790 */
void InitLeaders()
{
    for (int m = 0; m < LEADER_MODES; ++m)
    {
        for (int i = 0; i < LEADER_SLOTS; ++i)
        {
            memset(&g_leaders[m][i], 0, sizeof(LeaderEntry));
            g_leaders[m][i].timeSeconds = 60;
            g_leaders[m][i].score = 100;
            strcpy(g_leaders[m][i].name, "sorcerer");
            g_leaders[m][i].mode = (unsigned char)m;
        }
    }
}

/* 0x407950: open leaders.dat with sharing-violation retry */
static HANDLE OpenLeadersHandle(bool createIfMissing)
{
    HCURSOR oldCur = SetCursor(LoadCursorA(NULL, IDC_WAIT));
    HANDLE h = INVALID_HANDLE_VALUE;
    int retries = 0;
    for (;;)
    {
        h = CreateFileA(g_leadersPath.c_str(),
                        createIfMissing ? (GENERIC_READ | GENERIC_WRITE) : GENERIC_READ,
                        createIfMissing ? 0 : FILE_SHARE_READ,
                        NULL,
                        createIfMissing ? OPEN_ALWAYS : OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL,
                        NULL);
        if (h != INVALID_HANDLE_VALUE)
            break;
        if (GetLastError() != ERROR_SHARING_VIOLATION || ++retries > 100)
            break;
        Sleep(10);
    }
    SetCursor(oldCur ? oldCur : LoadCursorA(NULL, IDC_ARROW));
    return h;
}

/* 0x4077f0 */
bool LoadLeaders()
{
    InitLeaders();

    HANDLE h = OpenLeadersHandle(false);
    if (h == INVALID_HANDLE_VALUE)
        return false;

    char rec[64];
    DWORD got = 0;
    bool any = false;

    if (ReadFile(h, rec, 60, &got, NULL))
    {
        while (got == 60)
        {
            if (DecodeAndInsertRecord(rec))
                any = true;

            /* Skip CR/LF and any control bytes (<= 0x13), matching 0x4077f0. */
            char ch = 0;
            if (!ReadFile(h, &ch, 1, &got, NULL) || got != 1)
                break;
            while (ch <= 0x13)
            {
                if (!ReadFile(h, &ch, 1, &got, NULL) || got != 1)
                    break;
            }
            if (got != 1)
                break;
            SetFilePointer(h, -1, NULL, FILE_CURRENT);
            if (!ReadFile(h, rec, 60, &got, NULL))
                break;
        }
    }

    CloseHandle(h);
    return any;
}

/* 0x4078c0: write non-default records (score != 100) as 60 chars + CRLF */
bool SaveLeaders()
{
    HANDLE h = OpenLeadersHandle(true);
    if (h == INVALID_HANDLE_VALUE)
        return false;

    SetFilePointer(h, 0, NULL, FILE_BEGIN);
    SetEndOfFile(h);

    for (int m = 0; m < LEADER_MODES; ++m)
    {
        for (int i = 0; i < LEADER_SLOTS; ++i)
        {
            /* 0x407680 skips default placeholder entries with score == 100. */
            if (g_leaders[m][i].score == 100)
                continue;

            char out[62];
            EncodeRecord(g_leaders[m][i], out);
            out[60] = '\r';
            out[61] = '\n';
            DWORD written = 0;
            WriteFile(h, out, 62, &written, NULL);
        }
    }

    CloseHandle(h);
    return true;
}

/* 0x4091d0: check eligibility and insert score into table (name filled later) */
bool InsertLeaderPending(int score, int seconds, int &outSlot)
{
    outSlot = -1;
    if (g_loadCount >= 2 || g_stepBackCount >= 4)
        return false;

    int mode = LeaderMode();
    if (mode < 0 || mode >= LEADER_MODES)
        return false;

    unsigned int uScore = (unsigned int)(score < 0 ? 0 : score);
    if (uScore <= g_leaders[mode][LEADER_SLOTS - 1].score)
        return false;

    int slot = 0;
    while (slot < LEADER_SLOTS && uScore <= g_leaders[mode][slot].score)
        ++slot;
    if (slot >= LEADER_SLOTS)
        return false;

    for (int k = LEADER_SLOTS - 2; k >= slot; --k)
        g_leaders[mode][k + 1] = g_leaders[mode][k];

    LeaderEntry &e = g_leaders[mode][slot];
    memset(&e, 0, sizeof(e));
    e.timeSeconds = (unsigned int)(seconds < 0 ? 0 : seconds);
    e.score = uScore;
    e.mode = (unsigned char)mode;
    e.timerMod100 = (unsigned char)(g_turnTimer % 100);
    e.newBalls = (unsigned char)g_newBalls;
    e.coeff = (unsigned char)g_timeCoeff;
    e.startTime = (unsigned char)g_startTimeIdx;

    outSlot = slot;
    return true;
}

void SetLeaderName(int mode, int slot, const char *name)
{
    if (mode < 0 || mode >= LEADER_MODES || slot < 0 || slot >= LEADER_SLOTS)
        return;
    memset(g_leaders[mode][slot].name, 0, sizeof(g_leaders[mode][slot].name));
    if (name)
        lstrcpynA(g_leaders[mode][slot].name, name, sizeof(g_leaders[mode][slot].name));
}

int GetHighScoreForMode(int mode)
{
    if (mode < 0 || mode >= LEADER_MODES)
        return 100;
    return (int)g_leaders[mode][0].score;
}

std::string FormatClock(int seconds)
{
    if (seconds < 0) seconds = 0;
    char buf[32];
    _snprintf(buf, sizeof(buf), "%d:%02d:%02d",
              seconds / 3600, (seconds % 3600) / 60, seconds % 60);
    buf[sizeof(buf) - 1] = 0;
    return std::string(buf);
}
