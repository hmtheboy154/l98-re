/*
 * leaders.cpp - high score table
 *
 * Original: 0x4073d0/0x407410 (6-bit alphabet), 0x407450 (checksum),
 *           0x4074c0 (byte pair shuffle), 0x407520 (decode one record),
 *           0x407680 (encode one record), 0x407790 (init table),
 *           0x4077f0 (load), 0x407950/0x4079b0 (open/close file),
 *           0x4078c0 (sort/save helper).
 *
 * File format: one record per line, 60 encoded characters + CRLF.
 * 60 chars = 15 groups of 4 chars; each group decodes to 3 bytes
 * (little endian, 6 bits per char).  The first 42 bytes are the record
 * payload, the last 3 bytes are a 24-bit sum of those 42 bytes.
 *
 * Alphabet: 0='#', 1='$', 2..11='0'..'9', 12..37='A'..'Z',
 *           38..63='a'..'z'.
 */
#include "lines98.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

LeaderEntry g_leaders[LEADER_MODES][LEADER_SLOTS];

static const char kAlphabet[] =
    "#$0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

static char Encode6(unsigned int v)
{
    return kAlphabet[v & 0x3f];
}

static unsigned int Decode6(char c)
{
    for (unsigned int i = 0; i < 64; ++i)
        if (kAlphabet[i] == c)
            return i;
    return 0;
}

static unsigned int Checksum24(const unsigned char *p, int n)
{
    unsigned int sum = 0;
    for (int i = 0; i < n; ++i)
        sum += p[i];
    return sum & 0xffffff;
}

static void EncodeRecord(const LeaderEntry &e, char out[61])
{
    unsigned char payload[42];
    memset(payload, 0, sizeof(payload));
    memcpy(payload, &e, 40);

    unsigned char all[45];
    memcpy(all, payload, 42);
    unsigned int sum = Checksum24(payload, 42);
    all[42] = (unsigned char)(sum & 0xff);
    all[43] = (unsigned char)((sum >> 8) & 0xff);
    all[44] = (unsigned char)((sum >> 16) & 0xff);

    int o = 0;
    for (int i = 0; i < 45; i += 3)
    {
        unsigned int v = all[i] | (all[i + 1] << 8) | (all[i + 2] << 16);
        out[o++] = Encode6(v);
        out[o++] = Encode6(v >> 6);
        out[o++] = Encode6(v >> 12);
        out[o++] = Encode6(v >> 18);
    }
    out[60] = 0;
}

static bool DecodeRecord(const char *in, LeaderEntry &e)
{
    if (strlen(in) < 60) return false;

    unsigned char all[45];
    int o = 0;
    for (int i = 0; i < 60; i += 4)
    {
        unsigned int v = Decode6(in[i]) |
                         (Decode6(in[i + 1]) << 6) |
                         (Decode6(in[i + 2]) << 12) |
                         (Decode6(in[i + 3]) << 18);
        all[o++] = (unsigned char)(v & 0xff);
        all[o++] = (unsigned char)((v >> 8) & 0xff);
        all[o++] = (unsigned char)((v >> 16) & 0xff);
    }

    unsigned int sum = all[42] | (all[43] << 8) | (all[44] << 16);
    if (sum != Checksum24(all, 42))
        return false;

    memset(&e, 0, sizeof(e));
    memcpy(&e, all, 40);
    e.name[19] = 0;
    return true;
}

void InitLeaders()
{
    for (int m = 0; m < LEADER_MODES; ++m)
    {
        for (int i = 0; i < LEADER_SLOTS; ++i)
        {
            memset(&g_leaders[m][i], 0, sizeof(LeaderEntry));
            strcpy(g_leaders[m][i].name, "sorcerer");
            g_leaders[m][i].score = 100;
            g_leaders[m][i].timeSeconds = 60;
            g_leaders[m][i].mode = (unsigned char)m;
        }
    }
}

bool LoadLeaders()
{
    InitLeaders();

    std::ifstream f(g_leadersPath.c_str(), std::ios::binary);
    if (!f) return false;

    std::string line;
    bool any = false;
    while (std::getline(f, line))
    {
        while (!line.empty() &&
               (line[line.size() - 1] == '\r' || line[line.size() - 1] == '\n'))
            line.erase(line.size() - 1);
        if (line.size() < 60) continue;

        LeaderEntry e;
        if (!DecodeRecord(line.c_str(), e)) continue;
        if (e.mode >= LEADER_MODES) continue;

        /* Insert in descending score order. */
        int slot = LEADER_SLOTS;
        for (int i = 0; i < LEADER_SLOTS; ++i)
        {
            if (e.score > g_leaders[e.mode][i].score)
            {
                slot = i;
                break;
            }
        }
        if (slot < LEADER_SLOTS)
        {
            for (int i = LEADER_SLOTS - 1; i > slot; --i)
                g_leaders[e.mode][i] = g_leaders[e.mode][i - 1];
            g_leaders[e.mode][slot] = e;
        }
        any = true;
    }
    return any;
}

bool SaveLeaders()
{
    std::ofstream f(g_leadersPath.c_str(), std::ios::binary | std::ios::trunc);
    if (!f) return false;

    for (int m = 0; m < LEADER_MODES; ++m)
    {
        for (int i = 0; i < LEADER_SLOTS; ++i)
        {
            char line[61];
            EncodeRecord(g_leaders[m][i], line);
            f.write(line, 60);
            f.write("\r\n", 2);
        }
    }
    return f.good();
}

int LeaderRank(int mode, int score)
{
    if (mode < 0 || mode >= LEADER_MODES) return LEADER_SLOTS;
    for (int i = 0; i < LEADER_SLOTS; ++i)
        if (score > g_leaders[mode][i].score)
            return i;
    return LEADER_SLOTS;
}

void InsertLeader(int mode, const char *name, int score, int seconds)
{
    if (mode < 0 || mode >= LEADER_MODES) return;

    int slot = LeaderRank(mode, score);
    if (slot >= LEADER_SLOTS) return;

    for (int i = LEADER_SLOTS - 1; i > slot; --i)
        g_leaders[mode][i] = g_leaders[mode][i - 1];

    LeaderEntry &e = g_leaders[mode][slot];
    memset(&e, 0, sizeof(e));
    e.timeSeconds = (unsigned int)(seconds < 0 ? 0 : seconds);
    e.score = score;
    strncpy(e.name, name ? name : "", sizeof(e.name) - 1);
    e.name[sizeof(e.name) - 1] = 0;
    e.mode = (unsigned char)mode;

    SYSTEMTIME st;
    GetLocalTime(&st);
    e.date = ((unsigned int)st.wYear << 16) | ((unsigned int)st.wMonth << 8) | st.wDay;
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
