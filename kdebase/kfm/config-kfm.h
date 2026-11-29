//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

// #define TORBENSDEBUG
// #define COOLOSDEBUG
void debugT( const char *msg , ...);
void debugC( const char *msg , ...);


#define ID_STRING_OPEN 1 /* Open */
#define ID_STRING_CD   2 /* Cd */
#define ID_STRING_NEW_VIEW 3 /* New View */
#define ID_STRING_COPY  4 /* Copy */
#define ID_STRING_DELETE 5 /* Delete */
#define ID_STRING_MOVE_TO_TRASH 6 /* Move to Trash */
#define ID_STRING_PASTE 7 /* Paste */
#define ID_STRING_OPEN_WITH 8 /* Open With */
#define ID_STRING_CUT 9 /* Cut */
#define ID_STRING_MOVE 10 /* Move */
#define ID_STRING_PROP 11 /* Properties */
#define ID_STRING_LINK 12 /* Link */
#define ID_STRING_TRASH 13 /* Empty Trash Bin*/
#define ID_STRING_ADD_TO_BOOMARKS 14
#define ID_STRING_SAVE_URL_PROPS 15 /* sven */
#define ID_STRING_SHOW_MENUBAR 16 /* sven */
#define ID_STRING_UP 17 /* sven */
#define ID_STRING_BACK 18 /* sven */
#define ID_STRING_FORWARD 19 /* sven */

// browser/tree window color defaults -- Bernd
#define HTML_DEFAULT_BG_COLOR white
#define HTML_DEFAULT_LNK_COLOR red
#define HTML_DEFAULT_TXT_COLOR black
#define HTML_DEFAULT_VLNK_COLOR magenta

// root window grid spacing defaults -- Bernd
// [KDE1 Revival 2026] 70 -> 88：图标窗实际高度 = 48px 图 + 5 + 字体
// ascent+descent + 4（KRootIcon::init），1999 年西文位图字体约 71px 恰好
// 塞进 70 网格；TQt3/Xft 现代中文字体（Noto CJK）ascent+descent 明显更大，
// 实测图标窗约 74px，70 网格下相邻图标互相压叠（真机截图 2026-09-04）。
// 88 = 74 + 余量，兼顾"布置图标"列优先装箱的行容量。
#define DEFAULT_GRID_WIDTH 88
#define DEFAULT_GRID_HEIGHT 88
#define DEFAULT_GRID_MAX 150
#define DEFAULT_GRID_MIN 50

// root window icon text transparency default -- stefan@space.twc.de
#define DEFAULT_ROOT_ICONS_STYLE 0
// show hidden files on desktop default
#define DEFAULT_SHOW_HIDDEN_ROOT_ICONS false
//CT root icons foreground/background defaults
#define DEFAULT_ICON_FG white
#define DEFAULT_ICON_BG black
//CT

// lets be modern .. -- Bernd
// [KDE1 Revival 2026] 弃硬编码西文字族（现代 fontconfig 无此名且缺 CJK 字形）
#define DEFAULT_VIEW_FONT ""
#define DEFAULT_VIEW_FIXED_FONT ""

// the default size of the kfm browswer windows
// these are optimized sizes displaying a maximum number
// of icons. -- Bernd
#define KFMGUI_HEIGHT 360
#define KFMGUI_WIDTH 540

// Default terminal for Open Terminal and for 'run in terminal'
#define DEFAULT_TERMINAL "konsole1"

// Default editor for "View Document/Frame Source"
#define DEFAULT_EDITOR "kedit"

// Default UserAgent string (e.g. Konqueror/1.1)
#define DEFAULT_USERAGENT_STRING QString("Konqueror/")+KDE_VERSION_STRING

