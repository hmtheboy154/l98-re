/*
 * sound.cpp - WAV playback and sound-set files
 *
 * Original: 0x402180 (PlaySoundA wrapper), 0x4021a0 (sound dispatch),
 *           0x408f00 (select WAV), 0x409060 (select SSF).
 *
 * Individual sounds are enabled/disabled by the sign of the corresponding
 * 16-bit animation speed variable (positive = enabled, <= 0 = disabled).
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
#include <string>
#include <vector>

/* 0x402180 */
void PlaySoundRaw(const char *path, unsigned int flags)
{
    if (!path || !*path)
        return;
    PlaySoundA(path, NULL, (DWORD)(flags | SND_FILENAME));
}

/* 0x4021a0: 'c' = cant, 'd' = destroy, 'j' = jump, 'm' = move */
void PlayGameSound(char which, unsigned int flags)
{
    switch (which)
    {
    case 'c':
        PlaySoundRaw(g_sndCant.c_str(), flags);
        break;
    case 'd':
        PlaySoundRaw(g_sndDestroy.c_str(), flags);
        break;
    case 'j':
        PlaySoundRaw(g_sndJump.c_str(), flags);
        break;
    case 'm':
        PlaySoundRaw(g_sndMove.c_str(), flags);
        break;
    }
}

/* 0x408f00: Select WAV file dialog */
bool ChooseSoundFile(HWND owner, char *pathBuf, int bufSize)
{
    if (!pathBuf || bufSize <= 0)
        return false;

    char file[1024];
    lstrcpynA(file, pathBuf, sizeof(file));

    char initDir[1024];
    _snprintf(initDir, sizeof(initDir), "%s\\sound", g_baseDir);
    initDir[sizeof(initDir) - 1] = 0;

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner ? owner : g_hWnd;
    ofn.lpstrFilter = "WAVe Files (*.wav)\0*.wav\0All Files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof(file);
    ofn.lpstrInitialDir = g_baseDir[0] ? initDir : NULL;
    ofn.lpstrTitle = L(0x4c);
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrDefExt = "wav";

    BOOL ok = GetOpenFileNameA(&ofn);
    if (g_baseDir[0])
        SetCurrentDirectoryA(g_baseDir);

    if (!ok)
        return false;

    lstrcpynA(pathBuf, file, bufSize);
    return true;
}

/* 0x409060: Select Sound Set (*.ssf) file dialog */
bool ChooseSoundSetFile(HWND owner, char *pathBuf, int bufSize, bool save)
{
    if (!pathBuf || bufSize <= 0)
        return false;

    char file[1024];
    file[0] = 0;

    char initDir[1024];
    _snprintf(initDir, sizeof(initDir), "%s\\sound", g_baseDir);
    initDir[sizeof(initDir) - 1] = 0;

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner ? owner : g_hWnd;
    ofn.lpstrFilter = "Sound Set Files (*.ssf)\0*.ssf\0All Files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof(file);
    ofn.lpstrInitialDir = g_baseDir[0] ? initDir : NULL;
    ofn.lpstrTitle = L(save ? 0x47 : 0x48);
    ofn.Flags = save ? (OFN_PATHMUSTEXIST | OFN_HIDEREADONLY)
                     : (OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY);
    ofn.lpstrDefExt = "ssf";

    pathBuf[0] = 0;
    /* Original 0x409060 calls GetOpenFileNameA for both load and save.
       See patches/0004-fix-soundset-save-dialog.patch. */
    BOOL ok = GetOpenFileNameA(&ofn);
    if (g_baseDir[0])
        SetCurrentDirectoryA(g_baseDir);

    if (!ok)
        return false;

    lstrcpynA(pathBuf, file, bufSize);
    return true;
}

bool LoadSoundSetPaths(const char *path, std::string &jump, std::string &destroy,
                       std::string &move, std::string &cant)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;

    std::vector<std::string> lines;
    std::string line;
    while (std::getline(f, line))
    {
        while (!line.empty() &&
               (line[line.size() - 1] == '\r' || line[line.size() - 1] == '\n'))
            line.erase(line.size() - 1);
        lines.push_back(line);
    }

    if (lines.size() >= 1) jump    = lines[0];
    if (lines.size() >= 2) destroy = lines[1];
    if (lines.size() >= 3) move    = lines[2];
    if (lines.size() >= 4) cant    = lines[3];
    return !lines.empty();
}

bool SaveSoundSetPaths(const char *path, const std::string &jump, const std::string &destroy,
                       const std::string &move, const std::string &cant)
{
    FILE *f = fopen(path, "wt");
    if (!f) return false;
    fprintf(f, "%s\n", jump.c_str());
    fprintf(f, "%s\n", destroy.c_str());
    fprintf(f, "%s\n", move.c_str());
    fprintf(f, "%s\n", cant.c_str());
    fclose(f);
    return true;
}
