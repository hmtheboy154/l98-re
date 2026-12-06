/*
 * Lines 98 v5.0 - reconstructed source
 *
 * Original: (c) 1997-2004 SORCERER Soft / SORCERERSOFT
 * Reverse engineered from lines98.exe (PE32, MSVC 6.0, 2004-02-08)
 *
 * This header holds the shared game state and the interfaces of the
 * reconstructed modules.  Original addresses are noted where known.
 */
#ifndef LINES98_H
#define LINES98_H

#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS

#include <windows.h>
#include <commdlg.h>
#include <string>
#include <vector>

/* Visual C++ 6.0 predates some of the Win64 integer typedefs. */
#if defined(_MSC_VER) && _MSC_VER < 1300
typedef long           LONG_PTR;
typedef unsigned long  ULONG_PTR;
typedef unsigned long  DWORD_PTR;
#endif

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif

/* ------------------------------------------------------------------ */
/* Menu / command identifiers (values taken from the original WndProc) */
/* ------------------------------------------------------------------ */
#define IDM_SAVE         0x0bcf
#define IDM_LOAD         0x0bd0
#define IDM_SKIN         0x038b
#define IDM_OPTIONS      0x0bb9
#define IDM_EXIT         0x0c27
#define IDM_NEWPARAM     0x0e62
#define IDM_NEW          0x0c1d
#define IDM_STEPBACK     0x0c36
#define IDM_SAVEGAME     0x0c1e
#define IDM_LOADGAME     0x0c1f
#define IDM_ENDGAME      0x007f
#define IDM_HELP         0x0ca1
#define IDM_HOWTO        0x0c24
#define IDM_ABOUT        0x0c23
#define IDM_LEADERS      0x0c25

/* ------------------------------------------------------------------ */
/* Resource identifiers                                                */
/* ------------------------------------------------------------------ */
#define IDR_MENU         100
#define IDR_ACCEL        101
#define IDI_ICON1        1
#define IDI_ICON2        2
#define IDI_ICON3        3
#define IDC_CURSOR       4

#define IDD_ABOUT        1001
#define IDD_NAME         1002
#define IDD_LEADERS      1003
#define IDD_REGISTER     1004
#define IDD_ENTERCODE    1005
#define IDD_OPTIONS      1006
#define IDD_NEWGAME      1007
#define IDD_MESSAGE      1008

/* ------------------------------------------------------------------ */
/* Board / game constants                                              */
/* ------------------------------------------------------------------ */
#define BOARD_W          9
#define BOARD_H          9
#define BOARD_CELLS      (BOARD_W * BOARD_H)
#define COLOR_COUNT      7
#define MAX_NEXT         5
#define EMPTY            (-1)
#define LEADER_MODES     6          /* (countdown ? 3 : 0) + game type */
#define LEADER_SLOTS     10

/* ------------------------------------------------------------------ */
/* Skin metrics (skin.ini)                                             */
/* ------------------------------------------------------------------ */
struct SkinMetrics
{
    int bkgW, bkgH;
    int ballW, ballH;
    int nextW, nextH;
    int timeW, timeH;
    int gtypeW, gtypeH;
    int hscoreW, hscoreH;
    int yscoreW, yscoreH;

    int ballX0, ballY0;         /* UpperLeftBall */
    int ballDX, ballDY;         /* BallSize + BetweenBalls */

    int yourScoreX, yourScoreY, yourScoreGap;
    int highScoreX, highScoreY, highScoreGap;

    int timeX, timeY, timeGap, timeComma;
    int gtypeX, gtypeY;

    int nextX[3], nextY[3];

    int ballFrames;
    int ballHint;
    std::vector<int> ballSelected;
    std::vector<int> ballAppearance;
    std::vector<int> ballDestruction;

    int delayJump, delayAppearance, delayDestruction, delayMove;

    std::string copyright1, copyright2, developer;
};

/* ------------------------------------------------------------------ */
/* Leader board entry (38-byte payload, 40-byte in-memory slot)        */
/* ------------------------------------------------------------------ */
struct LeaderEntry
{
    unsigned int   timeSeconds;  /* offset 0  */
    int            score;        /* offset 4  */
    char           name[20];     /* offset 8  */
    unsigned int   date;         /* offset 28 (packed) */
    unsigned char  unknown32;    /* offset 32 */
    unsigned char  mode;         /* offset 33 */
    unsigned short reserved;     /* offset 34 */
    unsigned short checksum;     /* offset 36 (in-memory only) */
};

/* ------------------------------------------------------------------ */
/* Shared state                                                        */
/* ------------------------------------------------------------------ */
extern HINSTANCE     g_hInst;
extern HWND          g_hWnd;
extern HDC           g_memDC;
extern HBITMAP       g_memBmp;
extern HDC           g_srcDC;
extern bool          g_running;

extern SkinMetrics   g_skin;

extern int           g_board[BOARD_CELLS];       /* y*9+x, EMPTY or 0..6 */
extern int           g_mark[BOARD_CELLS];

extern int           g_selX, g_selY;
extern int           g_selFrame;
extern bool          g_hasSelection;

extern int           g_nextColor[MAX_NEXT];
extern int           g_nextX[MAX_NEXT], g_nextY[MAX_NEXT];

extern int           g_newBalls;                 /* 3..5 */
extern int           g_gameType;                 /* 0 Lines, 1 Squares, 2 Blocks */
extern bool          g_countdown;
extern int           g_timeCoeff;                /* 0 = 15 min, 1 = 30, 2 = 60 */
extern int           g_idleTimer;                /* New Game "Timer" value */
extern int           g_timeLeft;                 /* seconds, countdown mode */
extern int           g_timeLimit;                /* seconds, countdown mode */
extern unsigned int  g_startTick;
extern int           g_elapsed;                  /* seconds since game start */

extern int           g_score;
extern int           g_highScore;
extern int           g_maxJumps;

extern bool          g_paused;
extern bool          g_gameActive;
extern bool          g_demoMode;                 /* gameType > 9 easter egg */

extern int           g_speedJump;                /* 100 = normal */
extern int           g_speedExplosion;
extern int           g_speedMovement;
extern int           g_speedAppearance;

extern int           g_nextColorMode;            /* 0 none,1 field,2 top,3 both */
extern bool          g_soundOn;
extern bool          g_autoLoad;
extern bool          g_autoSave;

extern std::string   g_skinPath;
extern std::string   g_lastName;
extern std::string   g_leadersPath;
extern std::string   g_cgi;
extern std::string   g_sndJump;
extern std::string   g_sndDestroy;
extern std::string   g_sndMove;
extern std::string   g_sndCant;

extern bool          g_registered;
extern int           g_firstRunDay;              /* day + month*30 */
extern int           g_runCount;
extern char          g_regName[128];
extern char          g_regEmail[128];
extern char          g_regCode[128];

extern bool          g_languageLoaded;
extern int           g_langFileSize;
extern std::vector<std::string> g_lang;

extern LeaderEntry   g_leaders[LEADER_MODES][LEADER_SLOTS];

/* Last-turn undo snapshot (FUN_00402ff0 / FUN_00403030) */
struct GameSnapshot
{
    bool valid;
    int  board[BOARD_CELLS];
    int  score;
    int  highScore;
    int  timeLeft;
    int  timeLimit;
    int  gameType;
    bool countdown;
    int  newBalls;
    int  elapsed;
};
extern GameSnapshot g_snapshot;

/* ------------------------------------------------------------------ */
/* language.cpp                                                        */
/* ------------------------------------------------------------------ */
bool  LoadLanguageFile(const char *path);
bool  EnsureLanguage();
const char *L(int index);
void  SelectLanguageFile(HWND owner);

/* ------------------------------------------------------------------ */
/* skin.cpp                                                            */
/* ------------------------------------------------------------------ */
bool  LoadSkin(const char *path);
void  FreeSkin();
bool  LoadSkinBitmaps(const char *bkg, const char *balls, const char *gtype,
                      const char *next, const char *time, const char *yscore,
                      const char *hscore);
bool  ExtractSkinArchive(const char *sknPath);
void  ChooseSkinFile(HWND owner);

/* ------------------------------------------------------------------ */
/* config.cpp                                                          */
/* ------------------------------------------------------------------ */
void  LoadConfig();
void  SaveConfig();
void  ResetConfigDefaults();
bool  IsRegistered();
void  LoadRegistration();
void  SaveRegistration(const char *name, const char *email, const char *code);

/* ------------------------------------------------------------------ */
/* sound.cpp                                                           */
/* ------------------------------------------------------------------ */
void  PlaySoundFile(const std::string &path, bool async = true);
void  LoadSoundSet(const char *path);
void  SaveSoundSet(const char *path);
void  SelectSoundSet(HWND owner, bool save);

/* ------------------------------------------------------------------ */
/* leaders.cpp                                                         */
/* ------------------------------------------------------------------ */
void  InitLeaders();
bool  LoadLeaders();
bool  SaveLeaders();
int   LeaderRank(int mode, int score);
void  InsertLeader(int mode, const char *name, int score, int seconds);

/* ------------------------------------------------------------------ */
/* game.cpp                                                            */
/* ------------------------------------------------------------------ */
void  NewGame(bool fillBoard);
void  AddNextBalls();
void  GenerateNextColors();
bool  DetectAndClearLines();
bool  FindPath(int sx, int sy, int tx, int ty, std::vector<POINT> &path);
void  AnimateMove(const std::vector<POINT> &path);
void  AnimateAppearance();
void  AnimateDestruction(int bonus);
void  OnBoardClick(int px, int py);
void  StepBack();
void  SaveSnapshot();
void  RestoreSnapshot();
void  CheckIdleTimer();
void  NoteGameAction();
void  ResetStepBack();
void  CheckGameOver();
void  EndGame();
void  TickGameClock();
void  UpdateElapsed();
int   CountEmptyCells();
bool  IsBoardFull();
bool  BoardCellEmpty(int x, int y);
int   RandomColor();

/* ------------------------------------------------------------------ */
/* savegame.cpp                                                        */
/* ------------------------------------------------------------------ */
bool  SaveGameToFile(const char *path);
bool  LoadGameFromFile(const char *path);
void  DoSaveGame(HWND owner);
void  DoLoadGame(HWND owner);
void  SaveGameToMemory();
bool  LoadGameFromMemory();

/* ------------------------------------------------------------------ */
/* render.cpp                                                          */
/* ------------------------------------------------------------------ */
bool  InitRenderer(HWND hwnd);
void  ShutdownRenderer();
void  DrawEverything();
void  DrawBoard();
void  DrawCell(int x, int y, int color, int frame);
void  EraseCell(int x, int y);
void  DrawSelectionFrame();
void  DrawScore();
void  DrawHighScore();
void  DrawTime();
void  DrawGameType();
void  DrawNextPreview();
void  DrawHintOnField();
void  Present();
void  WaitScaled(int baseMs, int speed);
void  RenderBackground();

/* ------------------------------------------------------------------ */
/* dialogs.cpp                                                         */
/* ------------------------------------------------------------------ */
BOOL CALLBACK AboutDlgProc(HWND, UINT, WPARAM, LPARAM);
BOOL CALLBACK NameDlgProc(HWND, UINT, WPARAM, LPARAM);
BOOL CALLBACK LeadersDlgProc(HWND, UINT, WPARAM, LPARAM);
BOOL CALLBACK RegisterDlgProc(HWND, UINT, WPARAM, LPARAM);
BOOL CALLBACK EnterCodeDlgProc(HWND, UINT, WPARAM, LPARAM);
BOOL CALLBACK OptionsDlgProc(HWND, UINT, WPARAM, LPARAM);
BOOL CALLBACK NewGameDlgProc(HWND, UINT, WPARAM, LPARAM);
BOOL CALLBACK MessageDlgProc(HWND, UINT, WPARAM, LPARAM);

void  ShowAbout(HWND owner);
void  ShowLeaders(HWND owner);
void  ShowOptions(HWND owner);
bool  ShowNewGameDialog(HWND owner);
bool  ShowRegisterReminder(HWND owner);
bool  ShowEnterCode(HWND owner);
void  ShowMessage(HWND owner, const char *text, bool confirm = false);

/* ------------------------------------------------------------------ */
/* helpers                                                             */
/* ------------------------------------------------------------------ */
std::string FormatClock(int seconds);
int         LeaderMode();
bool        IsRegistrationCodeValid(const char *name, const char *email,
                                    const char *code);

extern std::string g_dialogMessage;

/* Debug trace (enabled with LINES98_DEBUG=1 in the environment). */
void DebugLog(const char *fmt, ...);

#endif /* LINES98_H */
