/* resource.h - resource and command identifiers */
#ifndef RESOURCE_H
#define RESOURCE_H

/* Menus / accelerators / icons / cursors */
#define IDR_MENU            100
#define IDR_ACCEL           101
#define IDI_MAINICON        12
#define IDI_ICON2           22
#define IDI_ICON3           32
#define IDC_URLHAND         123

/* Menu commands (values from the original WndProc 0x403ad0) */
#define IDM_SAVE            0x0bcf
#define IDM_LOAD            0x0bd0
#define IDM_SKIN            0x038b
#define IDM_OPTIONS         0x0bb9
#define IDM_EXIT            0x0c27
#define IDM_NEWPARAM        0x0e62
#define IDM_NEW             0x0c1d
#define IDM_STEPBACK        0x0c36
#define IDM_SAVEGAME        0x0c1e
#define IDM_LOADGAME        0x0c1f
#define IDM_ENDGAME         0x007f
#define IDM_HELP            0x0ca1
#define IDM_HOWTO           0x0c24
#define IDM_ABOUT           0x0c23
#define IDM_LEADERS         0x0c25

/* Dialogs (original resource IDs 0x3e9..0x3f0) */
#define IDD_ABOUT           1001
#define IDD_NAME            1002
#define IDD_LEADERS         1003
#define IDD_REGISTER        1004
#define IDD_ENTERCODE       1005
#define IDD_OPTIONS         1006
#define IDD_NEWGAME         1007
#define IDD_MESSAGE         1008

/* Common dialog buttons */
#define IDOK                1
#define IDCANCEL            2

/* About (1001) */
#define IDC_ABOUT_TITLE     1232
#define IDC_ABOUT_URL       12321
#define IDC_ABOUT_STATUS    100
#define IDC_ABOUT_ICON      12
#define IDC_ABOUT_COPY      911

/* Name (1002) */
#define IDC_NAME_EDIT       201
#define IDC_NAME_LABEL      501

/* Leaders (1003) */
#define IDC_LEADER_NAME0    500
#define IDC_LEADER_SCORE0   510
#define IDC_LEADER_TIME0    520

/* Options (1006) */
#define IDC_OPT_GROUP1      20
#define IDC_OPT_GROUP2      30
#define IDC_OPT_GROUP3      40
#define IDC_OPT_NEXT0       106
#define IDC_OPT_NEXT1       107
#define IDC_OPT_NEXT2       108
#define IDC_OPT_NEXT3       109
#define IDC_OPT_AUTOSAVE    110
#define IDC_OPT_AUTOLOAD    112
#define IDC_OPT_SPEED0      113
#define IDC_OPT_SPEED1      114
#define IDC_OPT_SPEED2      115
#define IDC_OPT_SPEED3      116
#define IDC_OPT_DELAY0      118
#define IDC_OPT_DELAY1      119
#define IDC_OPT_DELAY2      120
#define IDC_OPT_DELAY3      121
#define IDC_OPT_LABEL0      2010
#define IDC_OPT_LABEL1      2011
#define IDC_OPT_LABEL2      2012
#define IDC_OPT_LABEL3      2013
#define IDC_OPT_CHANGE0     2100
#define IDC_OPT_CHANGE1     2101
#define IDC_OPT_CHANGE2     2102
#define IDC_OPT_CHANGE3     2103
#define IDC_OPT_PLAY0       2200
#define IDC_OPT_PLAY1       2201
#define IDC_OPT_PLAY2       2202
#define IDC_OPT_PLAY3       2203
#define IDC_OPT_SNDLOAD     2205    /* 0x89d = Load Sound Set (L(0x48)) */
#define IDC_OPT_SNDSAVE     2206    /* 0x89e = Save Sound Set (L(0x47)) */
#define IDC_OPT_LANGUAGE    893

/* New game (1007) */
#define IDC_NG_TYPE0        101
#define IDC_NG_TYPE1        102
#define IDC_NG_TYPE2        103
#define IDC_NG_BALLS0       201
#define IDC_NG_BALLS1       202
#define IDC_NG_BALLS2       203
#define IDC_NG_TIMER        300
#define IDC_NG_TIMEREDIT    301
#define IDC_NG_COUNTDOWN    400
#define IDC_NG_COEFF0       501
#define IDC_NG_COEFF1       502
#define IDC_NG_COEFF2       503
#define IDC_NG_TIME0        601
#define IDC_NG_TIME1        602
#define IDC_NG_TIME2        603
#define IDC_NG_GROUP1       801
#define IDC_NG_GROUP2       901
#define IDC_NG_LABEL0       1001
#define IDC_NG_LABEL1       1101

/* Register reminder (1004) / Enter Code (1005) */
#define IDC_REG_TEXT        2002
#define IDC_REG_DAYS        400
#define IDC_REG_SECONDS     200
#define IDC_REG_ENTERCODE   321
#define IDC_REG_HELP        322
#define IDC_REG_REGISTER    323
#define IDC_REG_CONTINUE    1

#define IDC_CODE_NAME       1001
#define IDC_CODE_EMAIL      1002
#define IDC_CODE_CODE       1003
#define IDC_CODE_LABEL0     2003
#define IDC_CODE_LABEL1     2004
#define IDC_CODE_LABEL2     2005

/* Message / Confirm (1008) */
#define IDC_MSG_TEXT        101

#endif /* RESOURCE_H */
