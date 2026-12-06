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
#define IDI_MAINICON     12
#define IDC_URLHAND      123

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
#define LEADER_MODES     6          /* (countdown ? 3 : 0) + gameType */
#define LEADER_SLOTS     10

/* Sprite mask slots (0x4013a0 / 0x401750 / 0x4018a0) */
#define MASK_BALLS       0
#define MASK_GTYPE       1
#define MASK_NEXT        2
#define MASK_TIME        3
#define MASK_YSCORE      4
#define MASK_HSCORE      5
#define MASK_COUNT       6

/* ------------------------------------------------------------------ */
/* Skin metrics (skin.ini, 0x4018a0)                                   */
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
    int ballHint;               /* 0-based frame index */
    std::vector<int> ballSelected;      /* 0-based (converted from 1-based ini) */
    std::vector<int> ballAppearance;    /* 0-based (converted from 1-based ini) */
    std::vector<int> ballDestruction;   /* 0-based (converted from 1-based ini) */

    int delayJump, delayAppearance, delayDestruction, delayMove;

    std::string copyrightText;  /* "CopyrightLine1\nCopyrightLine2" (DAT_00421224) */
    std::string developer;
};

/* ------------------------------------------------------------------ */
/* Leader board entry (exact 40-byte original struct at 0x41d758)      */
/* ------------------------------------------------------------------ */
#pragma pack(push, 1)
struct LeaderEntry
{
    unsigned int   timeSeconds;  /* offset 0  */
    unsigned int   score;        /* offset 4  */
    char           name[25];     /* offset 8..32 (null-terminated) */
    unsigned char  mode;         /* offset 33 (countdown*3 + gameType) */
    unsigned char  timerMod100;  /* offset 34 (turnTimer % 100) */
    unsigned char  newBalls;     /* offset 35 (3..5) */
    unsigned char  coeff;        /* offset 36 (0..2) */
    unsigned char  startTime;    /* offset 37 (0..2) */
    unsigned short padding;      /* offset 38..39 */
};
#pragma pack(pop)

/* ------------------------------------------------------------------ */
/* In-memory saved game slot (0x406260 / 0x4062f0 / registry Data)     */
/* ------------------------------------------------------------------ */
struct MemSavedGame
{
    int           score;         /* DAT_004211ac */
    int           turnTimer;     /* DAT_0041ec18 */
    unsigned int  rngSeed;       /* DAT_00421178 */
    int           board[BOARD_CELLS]; /* DAT_00411628 */
    int           elapsed;       /* DAT_0041e28c */
    unsigned char newBalls;      /* DAT_0041161c */
    unsigned char gameTypeMode;  /* DAT_0041e270 (gameType + countdown*3) */
    unsigned char coeff;         /* DAT_0041e26f */
    unsigned char startTime;     /* DAT_0041e26e */
    unsigned char loadCount;     /* DAT_0041e26d */
    unsigned char stepBackCount; /* DAT_0041e26c */
};

/* Last-turn undo snapshot (0x402ff0 / 0x403030) */
struct GameSnapshot
{
    bool         valid;          /* DAT_00414388 */
    int          board[BOARD_CELLS]; /* DAT_0041e0e0 */
    int          score;          /* DAT_0041e224 */
    unsigned int rngSeed;        /* DAT_00421170 */
};

/* ------------------------------------------------------------------ */
/* Shared state                                                        */
/* ------------------------------------------------------------------ */
extern HINSTANCE     g_hInst;
extern HWND          g_hWnd;
extern HDC           g_wndDC;    /* DAT_00417eb8 */
extern HDC           g_memDC;    /* DAT_00417eb4 */
extern HBITMAP       g_memBmp;   /* DAT_00417ea4 */
extern HDC           g_srcDC;    /* DAT_00417eac */
extern HDC           g_auxDC;    /* DAT_00417ea8 */
extern bool          g_running;
extern char          g_baseDir[1024]; /* DAT_00420d70 */

extern SkinMetrics   g_skin;

extern int           g_board[BOARD_CELLS];       /* DAT_0041d2ec: y*9+x, -1 or 0..6 */
extern int           g_mark[BOARD_CELLS];        /* DAT_0041d064 */

extern int           g_selX, g_selY;             /* DAT_00416c00 / DAT_00416bfc */
extern int           g_selColor;                 /* DAT_00416bf8 */
extern int           g_selFrame;                 /* DAT_00416bf4 */
extern bool          g_hasSelection;             /* DAT_00416c14 */

extern int           g_nextColor[MAX_NEXT];      /* DAT_0041e290 */
extern int           g_nextX[MAX_NEXT];          /* DAT_0041eca4 */
extern int           g_nextY[MAX_NEXT];          /* DAT_0041ec90 */
extern bool          g_hintsHidden;              /* DAT_00414370 */

extern int           g_newBalls;                 /* DAT_00411600: 3..5 */
extern int           g_gameType;                 /* DAT_0041d754: 0 Lines, 1 Squares, 2 Blocks, >=10 SameGame */
extern bool          g_countdown;                /* DAT_0041d05c */
extern int           g_timeCoeff;                /* DAT_0041e2b5: 0..2 (x1/x2/x3) */
extern int           g_startTimeIdx;             /* DAT_0041e2b4: 0=15m, 1=30m, 2=60m */
extern int           g_turnTimer;                /* DAT_0041ec1c: >0 enabled (sec), <=0 disabled */
extern int           g_timeLeft;                 /* DAT_0041d058: seconds, countdown mode */
extern unsigned int  g_startTick;                /* DAT_0041e288 */
extern int           g_elapsed;                  /* current/saved elapsed seconds */
extern int           g_lastTimeDrawn;            /* DAT_00416c18 */

extern int           g_score;                    /* DAT_004211a8 */
extern int           g_winX;                     /* DAT_004211a0 */
extern int           g_winY;                     /* DAT_004211a4 */

extern int           g_dialogPause;              /* DAT_00416e38: 0 normal, 1 paused, 2 resumed */
extern bool          g_gameActive;               /* DAT_00416e28 */

/* Signed 16-bit speeds: magnitude = speed %, sign >0 = sound enabled (0x41161e..0x411624) */
extern short         g_speedJump;                /* DAT_0041161e, default -100 */
extern short         g_speedAppearance;          /* DAT_00411620, default +100 (sign = Can't move sound) */
extern short         g_speedExplosion;           /* DAT_00411622, default +100 */
extern short         g_speedMovement;            /* DAT_00411624, default +100 */

extern int           g_nextColorMode;            /* DAT_00411618: 0 none,1 field,2 top,3 both */
extern bool          g_autoLoad;                 /* DAT_0042119c */
extern bool          g_autoSave;                 /* DAT_00421198 */

extern unsigned char g_stepBackCount;            /* DAT_0041e271 */
extern unsigned char g_loadCount;                /* DAT_0041e272 */

extern std::string   g_skinPath;                 /* DAT_0041f970 */
extern std::string   g_lastName;                 /* DAT_0041f570 */
extern std::string   g_leadersPath;              /* DAT_0041f170 */
extern std::string   g_cgi;                      /* DAT_0041ed70 */
extern std::string   g_sndJump;                  /* DAT_00420170 */
extern std::string   g_sndDestroy;               /* DAT_00420570 */
extern std::string   g_sndMove;                  /* DAT_00420970 */
extern std::string   g_sndCant;                  /* DAT_0041fd70 */

extern bool          g_registered;
extern bool          g_proMode;                  /* DAT_00421330 */
extern unsigned int  g_proUserId;                /* DAT_00421190 */
extern int           g_todayDay;                 /* DAT_0041e27c: day + month*30 */
extern int           g_firstRunDay;              /* DAT_0041e280: day + month*30 */
extern int           g_runCount;                 /* DAT_0041ec20 */
extern char          g_regName[128];             /* DAT_004211b0 */
extern char          g_regEmail[128];
extern char          g_regCode[128];

extern bool          g_languageLoaded;           /* DAT_00421194 */
extern int           g_langFileSize;             /* DAT_0041a6c0 */
extern std::vector<std::string> g_lang;

extern LeaderEntry   g_leaders[LEADER_MODES][LEADER_SLOTS]; /* DAT_0041d758 */
extern GameSnapshot  g_snapshot;
extern MemSavedGame  g_memSave;

/* ------------------------------------------------------------------ */
/* language.cpp                                                        */
/* ------------------------------------------------------------------ */
bool        LoadLanguageFile(const char *path);
const char *L(int index);
void        SelectLanguageFile(HWND owner);

/* ------------------------------------------------------------------ */
/* skin.cpp                                                            */
/* ------------------------------------------------------------------ */
bool  LoadSkin(const char *path);
void  FreeSkin();
bool  ExtractSkinArchive(const char *sknPath);
bool  ChooseSkinFile(HWND owner, char *outPath, int outSize);
void  UpdateJumpTimer();

/* ------------------------------------------------------------------ */
/* config.cpp                                                          */
/* ------------------------------------------------------------------ */
void  LoadConfig();
void  SaveConfig();
void  ResetConfigDefaults();
bool  IsRegistered();
bool  LoadRegistration();
bool  SaveRegistration(const char *name, const char *email, const char *code);
bool  IsRegistrationCodeValid(const char *code, const char *email);
bool  CheckLatinName(const char *name);

/* ------------------------------------------------------------------ */
/* sound.cpp                                                           */
/* ------------------------------------------------------------------ */
void  PlaySoundRaw(const char *path, unsigned int flags);
void  PlayGameSound(char which, unsigned int flags);
bool  ChooseSoundFile(HWND owner, char *pathBuf, int bufSize);
bool  ChooseSoundSetFile(HWND owner, char *pathBuf, int bufSize, bool save);
bool  LoadSoundSetPaths(const char *path, std::string &jump, std::string &destroy,
                        std::string &move, std::string &cant);
bool  SaveSoundSetPaths(const char *path, const std::string &jump, const std::string &destroy,
                        const std::string &move, const std::string &cant);

/* ------------------------------------------------------------------ */
/* leaders.cpp                                                         */
/* ------------------------------------------------------------------ */
void  InitLeaders();
bool  LoadLeaders();
bool  SaveLeaders();
bool  InsertLeaderPending(int score, int seconds, int &outSlot);
void  SetLeaderName(int mode, int slot, const char *name);
int   GetHighScoreForMode(int mode);

/* ------------------------------------------------------------------ */
/* game.cpp                                                            */
/* ------------------------------------------------------------------ */
void          SeedRng(unsigned int seed);
unsigned int  GetRngState();
unsigned int  GetPreNextRngState();
void          SetPreNextRngState(unsigned int seed);
void          SetElapsedBase(int seconds);
int           GetElapsedSeconds();
void          ResetCountdownTick();
void          NewGame();
void          RestoreNextFromSeed(unsigned int seed);
bool          AddNextBalls();
void          GenerateNextColors();
bool          DetectAndClearLines();
bool          FindPath(int sx, int sy, int tx, int ty, std::vector<POINT> &path);
void          AnimateMove(const std::vector<POINT> &path);
void          AnimateAppearance();
void          AnimateDestruction(int bonus);
void          OnBoardClick(int px, int py);
void          StepBack();
void          SaveSnapshot();
void          SetStepBackEnabled(bool enabled);
void          CheckTurnTimer();
void          NoteGameAction();
void          EndGame();
void          TickGameClock();
int           CountEmptyCells();
bool          HasRoomForNextBalls();
bool          BoardCellEmpty(int x, int y);
int           RandomColor();
int           LeaderMode();

/* ------------------------------------------------------------------ */
/* savegame.cpp                                                        */
/* ------------------------------------------------------------------ */
void  InitDefaultMemSave();
bool  SaveGameToFile(const char *path);
bool  LoadGameFromFile(const char *path);
void  DoSaveGame(HWND owner);
void  DoLoadGame(HWND owner);
void  SaveGameToMemory();
bool  LoadGameFromMemory();
void  LoadGameEntry(const char *pathOrStar);

/* ------------------------------------------------------------------ */
/* render.cpp                                                          */
/* ------------------------------------------------------------------ */
bool  InitRenderer(HWND hwnd);
void  ShutdownRenderer();
void  FreeSkinBitmaps();
void  FreeSkinMasks();
bool  LoadSkinSprite(HBITMAP &outBmp, const char *spec, int cx, int cy, int maskSlot);
void  BlitSprite(int dx, int dy, int w, int h, int sx, int sy, int maskSlot);
void  DrawEverything();
void  DrawBoard();
void  DrawCell(int x, int y, int color, int frame);
void  EraseCell(int x, int y);
void  DrawSelectionFrame();
void  DrawScore();
void  DrawHighScore();
void  DrawTime(bool onlyIfChanged);
void  DrawGameType();
void  DrawNextPreview();
void  DrawHintOnField();
void  RenderBackground();
void  Present();
void  WaitScaled(int baseMs, int speed);
int   GetFrameExtraW();
int   GetFrameExtraH();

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
bool  ShowNameDialog(HWND owner, char *nameBuf, int bufSize);
bool  ShowConfirmDialog(HWND owner, int kind); /* 0=cancel game, 1=step back, 2=load */
bool  ShowRegisterFlow(HWND owner, bool &outRegisteredNow);

/* ------------------------------------------------------------------ */
/* helpers                                                             */
/* ------------------------------------------------------------------ */
std::string FormatClock(int seconds);

/* Debug trace (enabled with LINES98_DEBUG=1 in the environment). */
void DebugLog(const char *fmt, ...);

#endif /* LINES98_H */
