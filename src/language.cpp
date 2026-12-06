/*
 * language.cpp - language file handling
 *
 * Original: 0x405740 (next line), 0x4057c0 (load lang.txt),
 *           0x4058b0 (string pointer), 0x408a10 (select language file).
 *
 * The language file is a plain text file.  Lines beginning with ';' and
 * empty lines are skipped; every remaining line becomes one indexed string.
 * '#' characters are translated to TAB (used by menu labels to embed
 * accelerator hints, e.g. "&Save...#Alt+S").
 */
#include "lines98.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>

std::vector<std::string> g_lang;
bool g_languageLoaded = false;
int  g_langFileSize = 0;

static bool ReadTextFile(const char *path, std::string &out)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

static bool WriteTextFile(const char *path, const std::string &data)
{
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(data.c_str(), (std::streamsize)data.size());
    return f.good();
}

bool LoadLanguageFile(const char *path)
{
    std::string text;
    if (!path || !*path || !ReadTextFile(path, text))
        return false;

    std::vector<std::string> lines;
    std::string cur;

    for (size_t i = 0; i <= text.size(); ++i)
    {
        char c = (i < text.size()) ? text[i] : '\n';
        if (c == '\r') continue;
        if (c == '\n')
        {
            if (!cur.empty() && cur[0] != ';')
            {
                for (size_t k = 0; k < cur.size(); ++k)
                    if (cur[k] == '#') cur[k] = '\t';
                lines.push_back(cur);
            }
            cur.erase();
        }
        else
        {
            cur += c;
        }
    }

    if (lines.empty())
        return false;

    g_lang.swap(lines);
    g_languageLoaded = true;
    /* Original stores ftell() after reading lang.txt (DAT_0041a6c0).
       russian.txt is exactly 2408 (0x968) bytes, which selects the
       2-second countdown and no-expiry special case in RegisterDlgProc. */
    g_langFileSize = (int)text.size();
    return true;
}

const char *L(int index)
{
    if (index < 0 || index >= (int)g_lang.size())
        return "";
    return g_lang[index].c_str();
}

static bool CopyFileBytes(const char *src, const char *dst)
{
    std::string data;
    if (!ReadTextFile(src, data)) return false;
    return WriteTextFile(dst, data);
}

/* 0x408a10: Select Language File dialog and copy to lang.txt / lines98.hlp */
void SelectLanguageFile(HWND owner)
{
    char savedDir[1024];
    savedDir[0] = 0;
    GetCurrentDirectoryA(sizeof(savedDir), savedDir);

    char file[1024];
    lstrcpynA(file, "english.txt", sizeof(file));

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner ? owner : g_hWnd;
    ofn.lpstrFilter = "Lines 98 Translation Files (*.txt)\0*.txt\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof(file);
    ofn.lpstrInitialDir = g_baseDir[0] ? g_baseDir : NULL;
    ofn.lpstrTitle = "Select Language File";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrDefExt = "txt";

    if (!GetOpenFileNameA(&ofn))
    {
        if (savedDir[0]) SetCurrentDirectoryA(savedDir);
        return;
    }

    if (savedDir[0])
        SetCurrentDirectoryA(savedDir);

    /* Compare tail of path against "lang.txt" (0x408a10). */
    size_t len = strlen(file);
    bool isLangTxt = (len >= 8 && _stricmp(file + len - 8, "lang.txt") == 0);
    if (!isLangTxt)
    {
        CopyFileBytes(file, "lang.txt");

        /* Copy matching .hlp file, falling back to english.hlp (0x408a10). */
        std::string help = file;
        size_t dot = help.rfind('.');
        if (dot != std::string::npos)
            help = help.substr(0, dot) + ".hlp";
        else
            help += ".hlp";

        if (!CopyFileBytes(help.c_str(), "lines98.hlp"))
            CopyFileBytes("english.hlp", "lines98.hlp");
    }
}
