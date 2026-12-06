/*
 * sound.cpp - WAV playback and sound-set files
 *
 * Original: 0x402180 (play), 0x4021a0 (sound dispatch),
 *           0x408f00/0x409060 (sound set file dialogs).
 *
 * A sound set (*.ssf) is four lines:
 *   jump.wav
 *   destroy.wav
 *   move.wav
 *   cantmove.wav
 */
#include "lines98.h"
#include <mmsystem.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

void PlaySoundFile(const std::string &path, bool async)
{
    if (!g_soundOn || path.empty())
        return;

    DWORD flags = SND_FILENAME | SND_NODEFAULT;
    flags |= async ? SND_ASYNC : SND_SYNC;
    PlaySoundA(path.c_str(), NULL, flags);
}

static std::vector<std::string> ReadLines(const char *path)
{
    std::vector<std::string> out;
    std::ifstream f(path, std::ios::binary);
    if (!f) return out;

    std::string line;
    while (std::getline(f, line))
    {
        while (!line.empty() &&
               (line[line.size() - 1] == '\r' || line[line.size() - 1] == '\n'))
            line.erase(line.size() - 1);
        if (!line.empty())
            out.push_back(line);
    }
    return out;
}

void LoadSoundSet(const char *path)
{
    std::vector<std::string> lines = ReadLines(path);
    if (lines.size() >= 1) g_sndJump = lines[0];
    if (lines.size() >= 2) g_sndDestroy = lines[1];
    if (lines.size() >= 3) g_sndMove = lines[2];
    if (lines.size() >= 4) g_sndCant = lines[3];
    SaveConfig();
}

void SaveSoundSet(const char *path)
{
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return;
    f << g_sndJump << "\r\n";
    f << g_sndDestroy << "\r\n";
    f << g_sndMove << "\r\n";
    f << g_sndCant << "\r\n";
}

void SelectSoundSet(HWND owner, bool save)
{
    char file[MAX_PATH];
    file[0] = 0;

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner ? owner : g_hWnd;
    ofn.lpstrFilter = "Sound Set (*.ssf)\0*.ssf\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L(save ? 0x47 : 0x48);
    ofn.lpstrDefExt = "ssf";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_HIDEREADONLY |
                (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);

    BOOL ok = save ? GetSaveFileNameA(&ofn) : GetOpenFileNameA(&ofn);
    if (!ok) return;

    if (save) SaveSoundSet(file);
    else      LoadSoundSet(file);
}
