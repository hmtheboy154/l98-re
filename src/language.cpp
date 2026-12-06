/*
 * language.cpp - language file handling
 *
 * Original: 0x4057c0 (load lang.txt), 0x405740 (next line),
 *           0x4058b0 (string pointer), 0x408a10 (select language file).
 *
 * The language file is a plain text file.  Lines beginning with ';' and
 * empty lines are skipped; every remaining line becomes one string.
 * '#' characters are translated to TAB (used by the menu labels to embed
 * the accelerator hint, e.g. "&Save...#Alt+S").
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
            /* Skip comments and blank lines, as the original does. */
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
    /* Original stores ftell() after reading lang.txt; the reminder uses
       this size as a version marker (0x968 selects the 2-second timer). */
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

void SelectLanguageFile(HWND owner)
{
    char file[MAX_PATH];
    file[0] = 0;

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner ? owner : g_hWnd;
    ofn.lpstrFilter = "Lines 98 Translation Files (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = "Select Language File";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrDefExt = "txt";

    if (!GetOpenFileNameA(&ofn))
        return;

    if (_stricmp(file, "lang.txt") != 0)
        CopyFileBytes(file, "lang.txt");

    /* Copy the matching help file if it exists. */
    std::string help = file;
    size_t dot = help.rfind('.');
    if (dot != std::string::npos)
    {
        help = help.substr(0, dot) + ".hlp";
        if (GetFileAttributesA(help.c_str()) != INVALID_FILE_ATTRIBUTES)
            CopyFileBytes(help.c_str(), "lines98.hlp");
    }
}

bool EnsureLanguage()
{
    if (LoadLanguageFile("lang.txt"))
        return true;

    SelectLanguageFile(NULL);
    return LoadLanguageFile("lang.txt");
}
