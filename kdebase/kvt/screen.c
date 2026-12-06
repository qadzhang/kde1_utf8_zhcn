/*
 * This module is all new by Robert Nation
 * (nation@rocket.sanders.lockheed.com).
 *
 * As usual, the author accepts no responsibility for anything, nor does
 * he guarantee anything whatsoever.
 *
 * Design of this module was heavily influenced by the original xvt 
 * design of this module. See info relating to the original xvt elsewhere
 * in this package.
 */


//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11-28] scr_power_on：RIS 一并复位反显与光标可见性（终端模糊测试发现）
//   [2026-11-28] 颜色：属性字改为 9 位前景 + 9 位背景，支持 xterm 256 色调色板与 ANSI 亮色；
//                 scr_index 修正 xvt 笔误（direction = -1）并钳制行号（滚动区外会越界写）；
//                 粘贴支持括号粘贴模式（ESC[?2004h）
//   [2026-11-28] 屏幕缓冲改为「一字符一格」（KVT_CELL，宽字符两格，零宽字符附着在基底格上）：
//                 输入经流式 UTF-8 解码，列号即显示列——汉字不再按 3 列记账（见 screen.h）
//   [2026-11-29] 鼠标选区端点钳到字符网格内（vt_win 全幅、网格按行高截断，底部/右侧余量带里的点击
//                 算出 row == cheight，原来直接越界读写屏幕缓冲）；补充平面字符列号前进 2（与两格写入一致）；
//                 Linux 颜色模式下粗体 + ANSI 亮色（90–97）不再取未分配的调色板槽；screen.h 去重复定义块

#include <stdio.h>

/* [KDE1 Revival 2026] kvt 文本绘制经 Xft/fontconfig 输出（路线乙）：
   ASCII 与 UTF-8 多字节统一走 Xft（Xft 统一字体模型，见 xsetup.c 顶部说明）；
   用户用 -vt_font 显式指定核心字体时，退回「ASCII 走核心字体、多字节走 Xft」
   的原路线乙行为。 */
#include <X11/Xft/Xft.h>
extern XftFont *kvt_xftfont;
extern XftDraw *kvt_xftdraw;
/* [KDE1 Revival 2026] Xft 统一字体模型：单元基线度量、像素→XftColor 缓存、粗体变体
   （见 xsetup.c 顶部说明） */
extern int kvt_font_ascent, kvt_font_descent;
extern int kvt_core_font_forced;
int kvt_xft_color(unsigned long pixel, XftColor *out);
XftFont *kvt_xft_font_for(int rendition);
XftFont *kvt_xft_mbfont(XftFont *base);
XftFont *kvt_xft_narrow_font(XftFont *base, unsigned int cp, int *advance);	/* [2026-11-30] 单格字符的绘制字体与步进 */
extern int kvt_xft_ready(void);
extern Colormap colormap;
#include <sys/types.h>
#include <sys/ioctl.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <stdlib.h>
#include <memory.h>
#include <locale.h>
#include "rxvt.h"
#include "screen.h"
#include "command.h"
#include "xsetup.h"
#include "sbar.h"
#include "debug.h"

#define PROP_SIZE 1024	/* chunk size for retrieving the selection property */

/* needed for the qclipboard port (Matthias) */
extern void kvt_set_selection(char* s);
extern char* kvt_get_selection();


/* A few windows and GC's, etc */
extern Display	       *display;
extern Window	       vt_win;		/* vt100 window */
extern Window	       main_win;	/* parent window */
extern XFontStruct     *mainfont;

extern GC 	        gc;		/* GC for drawing text */
extern GC 	        rvgc;		/* GC for drawing text */
extern unsigned long	foreground;	/* foreground pixel value */
extern unsigned long	background;	/* background pixel value */
extern struct sbar_info sbar;

static int alloc_color( int color );
static void free_color( int color );

WindowInfo MyWinInfo;
ScreenInfo screens[NSCREENS];
ScreenInfo *cScreen = screens;

/* Data for save-screen */
int drow,dcol, save_row, save_col, save_charset_num;
char save_charset = 'B';

/* Stephan: a little bit hardcoded :) */
#ifndef COLOR
#define COLOR
#endif

#ifdef COLOR
#define RENDITION unsigned int
#else
#define RENDITION unsigned char
#endif
#define RENDSIZE sizeof(RENDITION)

/* This tells what's acutally on the screen */
KVT_CELL *displayed_text = NULL;
RENDITION *displayed_rend = NULL;

char charsets[2]={'B','B'};

int selanchor_row = -1000, selend_row = -1000;
int selanchor_col=0, selend_col=0;
int selstartx = 0,selstarty = 0;
int selection_screen = LOW;
int selected = SELECTION_CLEAR;
int select_mode = SELECTION_MODE_CHAR;	/* bmg */
int wordsel_left, wordsel_right;	/* bmg */
/* [KDE1 Revival 2026] 绘制循环的段缓冲：一段同属性的单元格，以及它对应的 UTF-8 文本
 * （每格最多 7 字节：码点 4 + 附着的零宽字符 3） */
static KVT_CELL *kvt_run_cells = NULL;
static unsigned char *kvt_run_utf8 = NULL;
static int kvt_run_cap = 0;
int current_screen = LOW;

/* this is a pointer to an array of size cwidth, with a 1 for any
 * location where there is a tab stop */
char *tabs = NULL;

/* file descriptor for child process */
extern int comm_fd;
void check_text(char *a);
int refresh_type = SLOW;

char *std_color_names[10] = 
{
  "",                  /* default foreground */
  "",                  /* default background */
  "#000000",
  "#ff0000",
  "#00ff00",
  "#ffff00",
  "#0000ff",
  "#ff00ff",
  "#00ffff",
  "#e0e0e0",
};

char *default_color_names[18] = 
{
  "",                  /* default foreground */
  "",                  /* default background */
  "#000000",
  "#cd0000",
  "#00cd00",
  "#cdcd00",
  "#0000cd",
  "#cd00cd",
  "#00cdcd",
  "#e5e5e5",
  "#4d4d4d",
  "#ff0000",
  "#00ff00",
  "#ffff00",
  "#0000ff",
  "#ff00ff",
  "#00ffff",
  "#ffffff"
};

 char *linux_color_names[18] = 
 {
   "",                  /* default foreground */
   "",                  /* default background */
   "#000000", 
   "#b21818", 
   "#18b218", 
   "#b26918", 
   "#1818b2", 
   "#b218b2", 
   "#18b2b2", 
   "#b2b2b2", 
   "#555555", 
   "#ff5555", 
   "#55ff55", 
   "#ffff55", 
   "#5555ff", 
   "#ff55ff", 
   "#55ffff", 
   "#ffffff" 
 }; 

#define STD_BOLD_COLOR (5)

int color_type = COLOR_TYPE_DEFAULT;
/* [KDE1 Revival 2026] 初始颜色名表与初始颜色类型（DEFAULT）保持一致。原实现把它初始化成只有 10 项的
 * std_color_names：用户不从菜单里另选颜色方案之前，「粗体 = 亮色」要取第 10–17 项，越界读到数组之外，
 * 粗体彩色文字（ls --color 的目录、vim 的语法高亮）显示出什么颜色全看内存里挨着的是谁。 */
char **color_names = default_color_names;
/* [KDE1 Revival 2026] 颜色表共 KVT_NCOLORS = 258 项：
 *   0/1    默认前景/背景（像素由 xsetup.c 直接填入，不经名字分配）
 *   2–17   上表第 2–17 项：ANSI 8 色及其亮色（随 color_type 换表）
 *   18–257 xterm 256 色调色板的 16–255 号（色名在 kvt_palette_name() 里按需生成，
 *          与 color_type 无关；调色板 0–15 号即上面的 2–17，不另占表项）
 * 调色板项按需分配（首次用到才 XAllocColor）。 */
char colors_loaded[KVT_NCOLORS] = {1,1};
unsigned long pixel_colors[KVT_NCOLORS];
int fore_color = 0;
int back_color = 1;

/* set default rstyle colors */
#define DEFAULT_RSTYLE (1 << 16)

int screenNum = 0, rstyle=DEFAULT_RSTYLE, save_rstyle = DEFAULT_RSTYLE, focus = 0;

extern Colormap	colormap;

/* Array of flags; flagged characters are part of a word. bmg */
char charclass[256];

/* check if a char is in the charclass. bmg */
#define ischarclass(a) (charclass[(a)])




/* Matthias */
void memset2(RENDITION* rend, RENDITION rstyle, int n){
  int i;
  for (i=0; i<n; i++){
    *rend++ = rstyle;
  }
}



/* ═══════════════════════════════════════════════════════════════════════════
 * [KDE1 Revival 2026] 字符单元格支持例程（数据模型见 screen.h 的 KVT_CELL 说明）
 * ┌─ What : 判断字符的显示宽度、流式解码 UTF-8、把单元格内容转回 UTF-8、光标与宽字符的
 * │        对齐、整行/整段填空格并清掉被切断的宽字符残半。
 * │ Why  : 屏幕缓冲从「一字节一格」改成「一字符一格」后，列号就是显示列——汉字占 2 列、
 * │        ASCII 占 1 列，与 wcwidth、与 less / vim / bash 的列算法一致；选区复制出来
 * │        必须是原样的 UTF-8（含零宽字符），粘贴到现代程序才不乱码。
 * │ Who  : scr_add_lines（输入）、screen_refresh（绘制）、kvt_selection_text（复制）、
 * │        各擦除/插入/删除/滚动例程。
 * │ When : 每处理一个输入字节；每画一段；每次复制；每次改动一段单元格。
 * │ Where: screen.c 内部（static）。
 * │ How  : 宽度：东亚宽字符/全角字符/常见表情 = 2，零宽字符（组合用记号、变体选择符、
 * │          零宽连接符）= 0，其余 = 1。
 * │        解码：标准 UTF-8 状态机。前导字节定长度，续字节必须是 10xxxxxx；过长编码、
 * │          代理区、超出 U+10FFFF、孤立续字节一律解成 U+FFFD。多字节序列可以跨两次输入
 * │          到达——状态留在解码器里等后续字节；若等来的是别的字节（含控制字符），先吐出
 * │          U+FFFD，再把那个字节重新解一次（resync）。
 * │        单元格 → UTF-8：跳过宽字符第二格；代理对合成一个码点；带上附着槽里的零宽字符。
 * ═══════════════════════════════════════════════════════════════════════════ */
struct kvt_range { unsigned int lo, hi; };
static const struct kvt_range kvt_wide_range[] = {
  {0x1100,0x115F},{0x2E80,0x303E},{0x3041,0x33FF},{0x3400,0x4DBF},{0x4E00,0x9FFF},
  {0xA000,0xA4CF},{0xA960,0xA97F},{0xAC00,0xD7A3},{0xF900,0xFAFF},{0xFE10,0xFE19},
  {0xFE30,0xFE6F},{0xFF00,0xFF60},{0xFFE0,0xFFE6},{0x1F300,0x1F64F},{0x1F680,0x1F6FF},
  {0x1F900,0x1F9FF},{0x20000,0x2FFFD},{0x30000,0x3FFFD}
};
static const struct kvt_range kvt_zero_range[] = {
  {0x0300,0x036F},{0x0483,0x0489},{0x0591,0x05BD},{0x0610,0x061A},{0x064B,0x065F},
  {0x0670,0x0670},{0x06D6,0x06DC},{0x093C,0x093C},{0x094D,0x094D},{0x0E31,0x0E31},
  {0x0E34,0x0E3A},{0x0E47,0x0E4E},{0x200B,0x200F},{0x2060,0x2064},{0x20D0,0x20F0},
  {0xFE00,0xFE0F},{0xFE20,0xFE2F},{0xFEFF,0xFEFF}
};

static int kvt_in_ranges(const struct kvt_range *t, int n, unsigned int cp)
{
  int i;
  for (i = 0; i < n; i++)
    if (cp >= t[i].lo && cp <= t[i].hi)
      return 1;
  return 0;
}

/* 字符占几列：2 = 宽字符，0 = 零宽（附着到前一个字符上），1 = 普通 */
static int kvt_char_width(unsigned int cp)
{
  if (cp < 0x300)
    return 1;
  if (kvt_in_ranges(kvt_zero_range, (int)(sizeof(kvt_zero_range) / sizeof(kvt_zero_range[0])), cp))
    return 0;
  if (kvt_in_ranges(kvt_wide_range, (int)(sizeof(kvt_wide_range) / sizeof(kvt_wide_range[0])), cp))
    return 2;
  return 1;
}

/* 这一格是不是宽字符的第二格 */
static int kvt_is_cont(KVT_CELL c)
{
  unsigned short u = KVT_BASE(c);
  return u == KVT_WIDE_CONT || (u >= 0xDC00 && u <= 0xDFFF);
}

/* 这一格是不是宽字符的第一格 */
static int kvt_is_wide_start(KVT_CELL c)
{
  unsigned short u = KVT_BASE(c);
  if (u == KVT_WIDE_CONT)
    return 0;
  return (u >= 0xD800 && u <= 0xDBFF) || kvt_char_width(u) == 2;
}

/* 流式 UTF-8 解码器的状态：已凑齐的部分码点、还差几个续字节、本序列总长度 */
static struct { unsigned int cp; int need; int len; } kvt_dec = { 0, 0, 0 };

/* 喂一个字节。返回 1 = 得到一个完整字符（*cp 是码点），0 = 多字节序列还没收全。
 * 非法序列解成 U+FFFD。若这个字节本身不是合法续字节、打断了一个进行中的序列，
 * *resync 置 1——调用方要把同一个字节再喂一次（它可能是新字符的开头，包括控制字符）。 */
static int kvt_utf8_feed(unsigned char b, unsigned int *cp, int *resync)
{
  *resync = 0;
  if (kvt_dec.need == 0)
    {
      if (b < 0x80)
	{
	  *cp = b;
	  return 1;
	}
      if (b >= 0xC2 && b <= 0xDF)
	{
	  kvt_dec.cp = b & 0x1F;
	  kvt_dec.need = 1;
	  kvt_dec.len = 2;
	}
      else if (b >= 0xE0 && b <= 0xEF)
	{
	  kvt_dec.cp = b & 0x0F;
	  kvt_dec.need = 2;
	  kvt_dec.len = 3;
	}
      else if (b >= 0xF0 && b <= 0xF4)
	{
	  kvt_dec.cp = b & 0x07;
	  kvt_dec.need = 3;
	  kvt_dec.len = 4;
	}
      else
	{
	  *cp = 0xFFFD;		/* 孤立续字节、过长编码、超出 U+10FFFF */
	  return 1;
	}
      return 0;
    }
  if ((b & 0xC0) != 0x80)
    {
      kvt_dec.need = 0;
      *cp = 0xFFFD;
      *resync = 1;
      return 1;
    }
  kvt_dec.cp = (kvt_dec.cp << 6) | (b & 0x3F);
  if (--kvt_dec.need > 0)
    return 0;
  *cp = kvt_dec.cp;
  /* 过长编码（码点小于该长度能表示的最小值）、UTF-16 代理区、超出上限：都是非法的 */
  if ((kvt_dec.len == 2 && *cp < 0x80) || (kvt_dec.len == 3 && *cp < 0x800)
      || (kvt_dec.len == 4 && *cp < 0x10000) || *cp > 0x10FFFF
      || (*cp >= 0xD800 && *cp <= 0xDFFF))
    *cp = 0xFFFD;
  return 1;
}

/* 码点 → UTF-8，返回写了几字节 */
static int kvt_utf8_put(unsigned char *out, unsigned int cp)
{
  if (cp < 0x80)
    {
      out[0] = (unsigned char)cp;
      return 1;
    }
  if (cp < 0x800)
    {
      out[0] = (unsigned char)(0xC0 | (cp >> 6));
      out[1] = (unsigned char)(0x80 | (cp & 0x3F));
      return 2;
    }
  if (cp < 0x10000)
    {
      out[0] = (unsigned char)(0xE0 | (cp >> 12));
      out[1] = (unsigned char)(0x80 | ((cp >> 6) & 0x3F));
      out[2] = (unsigned char)(0x80 | (cp & 0x3F));
      return 3;
    }
  out[0] = (unsigned char)(0xF0 | (cp >> 18));
  out[1] = (unsigned char)(0x80 | ((cp >> 12) & 0x3F));
  out[2] = (unsigned char)(0x80 | ((cp >> 6) & 0x3F));
  out[3] = (unsigned char)(0x80 | (cp & 0x3F));
  return 4;
}

/* 一段单元格 → UTF-8（跳过宽字符第二格；代理对合成一个码点；带上附着槽里的零宽字符）。返回字节数 */
static int kvt_cells_utf8(const KVT_CELL *cells, int n, unsigned char *out)
{
  int i, len = 0;
  unsigned int cp;
  for (i = 0; i < n; i++)
    {
      unsigned short u = KVT_BASE(cells[i]), m = KVT_COMB(cells[i]);
      if (u == KVT_WIDE_CONT)
	continue;
      if (u >= 0xD800 && u <= 0xDBFF && i + 1 < n)
	{
	  unsigned short lo = KVT_BASE(cells[i+1]);
	  if (lo >= 0xDC00 && lo <= 0xDFFF)
	    {
	      cp = 0x10000 + (((unsigned int)(u - 0xD800) << 10) | (unsigned int)(lo - 0xDC00));
	      len += kvt_utf8_put(out + len, cp);
	      if (m)
		len += kvt_utf8_put(out + len, m);
	      if (KVT_COMB(cells[i+1]))
		len += kvt_utf8_put(out + len, KVT_COMB(cells[i+1]));
	      i++;
	      continue;
	    }
	}
      len += kvt_utf8_put(out + len, u);
      if (m)
	len += kvt_utf8_put(out + len, m);
    }
  return len;
}

/* 当前光标所在行在缓冲区里的起始下标 */
static int kvt_rowbase(void)
{
  return (cScreen->row+MyWinInfo.saved_lines)*(MyWinInfo.cwidth+1);
}

/* 光标不能停在宽字符的中间。dir > 0（向右移）：跳到下一个字符；否则退回这个宽字符的第一格 */
static void kvt_fix_cursor(int dir)
{
  int base = kvt_rowbase();
  if (cScreen->col > 0 && cScreen->col < MyWinInfo.cwidth &&
      kvt_is_cont(cScreen->text[base + cScreen->col]))
    {
      if (dir > 0 && cScreen->col + 1 < MyWinInfo.cwidth)
	cScreen->col++;
      else
	cScreen->col--;
    }
}

/* 把一行里的 [c0, c1] 格设为 v */
static void kvt_fill_cells(int base, int c0, int c1, KVT_CELL v)
{
  int k;
  for (k = c0; k <= c1; k++)
    cScreen->text[base + k] = v;
}

/* 收拾一行里宽字符的残半：没了开头的第二格、没了第二格的开头，都变回空格（row 指向该行第一格） */
static void kvt_repair_cells(KVT_CELL *row, int ncols)
{
  int k;
  for (k = 0; k < ncols; k++)
    {
      if (kvt_is_cont(row[k]))
	row[k] = ' ';
      else if (kvt_is_wide_start(row[k]) &&
	       (k + 1 >= ncols || !kvt_is_cont(row[k + 1])))
	row[k] = ' ';
    }
}

/* 改动过 [c0, c1] 之后收拾宽字符的残半：没了开头的第二格、没了第二格的开头，都变回空格 */
static void kvt_repair_row(int base, int c0, int c1)
{
  int k;
  if (c0 < 0)
    c0 = 0;
  if (c1 > MyWinInfo.cwidth - 1)
    c1 = MyWinInfo.cwidth - 1;
  for (k = c0; k <= c1; k++)
    {
      if (kvt_is_cont(cScreen->text[base + k]))
	cScreen->text[base + k] = ' ';
      else if (kvt_is_wide_start(cScreen->text[base + k]) &&
	       (k + 1 > MyWinInfo.cwidth - 1 || !kvt_is_cont(cScreen->text[base + k + 1])))
	cScreen->text[base + k] = ' ';
    }
}

/* 选词时判断一格算不算「词的一部分」：ASCII 按用户可配的字符类表，非 ASCII 与宽字符第二格都算 */
static int kvt_wordchar(KVT_CELL c)
{
  unsigned short u = KVT_BASE(c);
  if (u == KVT_WIDE_CONT || u >= 0x100)
    return 1;
  return ischarclass(u);
}

/* 绘制缓冲按列数分配（不够大时重分） */
static void kvt_run_alloc(int cwidth)
{
  if (cwidth + 1 > kvt_run_cap)
    {
      if (kvt_run_cells)
	free(kvt_run_cells);
      if (kvt_run_utf8)
	free(kvt_run_utf8);
      kvt_run_cap = cwidth + 16;
      kvt_run_cells = (KVT_CELL *)malloc((unsigned int)kvt_run_cap * sizeof(KVT_CELL));
      kvt_run_utf8 = (unsigned char *)malloc((unsigned int)kvt_run_cap * 8);
    }
}

/* 光标移到下一行行首（停在下边距则滚动）；返回移动后光标处的缓冲区下标 */
static int kvt_wrap_now(void)
{
  int x = (cScreen->row+MyWinInfo.saved_lines)*(MyWinInfo.cwidth+1) +MyWinInfo.cwidth;
  cScreen->text[x] = '\n';
  if (cScreen->row == cScreen->bmargin)
    screen_scroll(cScreen->tmargin,cScreen->bmargin,1);
  else if (cScreen->row < MyWinInfo.cheight - 1)
    cScreen->row++;
  cScreen->col = 0;
  cScreen->wrap_next = 0;
  return (cScreen->row+MyWinInfo.saved_lines)*(MyWinInfo.cwidth+1);
}

/* 在光标处放一个字符（码点）。
 * 伪代码：
 *   DEL → 忽略
 *   换行 / 回车 / 制表 → 与原来一样移动光标（制表后若停在宽字符中间，退回它的第一格）
 *   其它控制字符 → 忽略
 *   零宽字符 → 并进本行前一个字符所在格的附着槽（行首没有基底字符就丢弃）
 *   挂起的自动换行生效（wrap_next）→ 先折行
 *   宽字符而光标在最后一列（放不下）→ 最后一格留空格，折到下一行再写
 *   插入模式 → 先在光标处插入该字符宽度那么多个空格
 *   写入：码元（或代理对）进格，第二格标 KVT_WIDE_CONT；列号前进「宽度」
 *   被盖掉一半的旧宽字符：剩下的那一格变空格
 *   列号到行尾 → 停在最后一列，记下挂起的自动换行 */
static void kvt_put_char(unsigned int cp)
{
  int x, w, base;

  MyWinInfo.offset = 0;
  switch (cp)
    {
    case 127:
      break;
    case '\n':
      x = kvt_rowbase() + MyWinInfo.cwidth;
      cScreen->text[x] = '\0';
      cScreen->wrap_next = 0;
      if (cScreen->row == cScreen->bmargin)
	screen_scroll(cScreen->tmargin,cScreen->bmargin,1);
      else if (cScreen->row < MyWinInfo.cheight - 1)
	cScreen->row++;
      break;
    case '\r':
      cScreen->col = 0;
      cScreen->wrap_next = 0;
      x = kvt_rowbase() + MyWinInfo.cwidth;
      cScreen->text[x] = '\0'; /* Matthias */
      break;
    case '\t':
      if (cScreen->col < MyWinInfo.cwidth - 1)
	{
	  cScreen->col++;
	  while((tabs[cScreen->col] == 0)&&(cScreen->col < MyWinInfo.cwidth-1))
	    cScreen->col++;
	  kvt_fix_cursor(-1);
	}
      break;
    default:
      if (cp < ' ')
	break;
      w = kvt_char_width(cp);
      /* [KDE1 Revival 2026] 超出基本平面的码点（> 0xFFFF）在格子里是一对 UTF-16 代理项，必占两格：
         列号的前进量必须与写入的格数一致。kvt_char_width 对不在宽字符表里的补充平面字符
         （国旗 U+1F1E6–1F1FF、音乐符号 U+1D11E、筹码 U+1F0A0…）按 wcwidth 给 1，原来列号只前进 1，
         光标落在低代理格上，下一个字符又被「光标不能停在宽字符中间」的防御退回去盖掉高代理，
         整个字符被后一个字符吃掉。数据模型一格一个码元，补充平面字符只能是两格 */
      if (cp > 0xFFFF)
	w = 2;
      if (w == 0)
	{
	  if (cScreen->col > 0)
	    {
	      base = kvt_rowbase();
	      x = base + cScreen->col - 1;
	      if (kvt_is_cont(cScreen->text[x]) && x > base)
		x--;
	      if (KVT_COMB(cScreen->text[x]) == 0)
		cScreen->text[x] |= ((KVT_CELL)cp << 16);
	    }
	  break;
	}
      if (cScreen->wrap_next)
	kvt_wrap_now();
      base = kvt_rowbase();
      /* 防御：光标不该停在宽字符中间，万一停了就退回它的第一格 */
      if (cScreen->col > 0 && kvt_is_cont(cScreen->text[base + cScreen->col]))
	cScreen->col--;
      if (w == 2 && cScreen->col == MyWinInfo.cwidth - 1)
	{
	  x = base + cScreen->col;
	  cScreen->text[x] = ' ';
	  cScreen->rendition[x] = rstyle;
	  kvt_wrap_now();
	  base = kvt_rowbase();
	}
      if (cScreen->insert)
	scr_insert_delete_characters(w,INSERT);
      x = base + cScreen->col;
      if (cp > 0xFFFF)
	{
	  cScreen->text[x] = (KVT_CELL)(0xD800 + ((cp - 0x10000) >> 10));
	  cScreen->rendition[x++] = rstyle;
	  cScreen->text[x] = (KVT_CELL)(0xDC00 + ((cp - 0x10000) & 0x3FF));
	  cScreen->rendition[x++] = rstyle;
	}
      else
	{
	  cScreen->text[x] = (KVT_CELL)cp;
	  cScreen->rendition[x++] = rstyle;
	  if (w == 2)
	    {
	      cScreen->text[x] = KVT_WIDE_CONT;
	      cScreen->rendition[x++] = rstyle;
	    }
	}
      /* 被盖掉一半的旧宽字符：紧跟在我们写下的格之后若是个第二格，它的开头已经被盖掉 */
      if (x < base + MyWinInfo.cwidth && kvt_is_cont(cScreen->text[x]))
	cScreen->text[x] = ' ';
      cScreen->col += w;
      if(cScreen->col == MyWinInfo.cwidth)
	{
	  cScreen->col = MyWinInfo.cwidth -1;
	  cScreen->wrap_next = cScreen->wrap;
	}
    }
}

/* 控制字符打断了一个没收全的多字节字符：它不可能再完整，按替换符上屏 */
void scr_utf8_flush(void)
{
  if (kvt_dec.need)
    {
      kvt_dec.need = 0;
      kvt_put_char(0xFFFD);
    }
}

/***************************************************************************
 *  Perform any initialisation on the screen data structures.  
 *  Called just once
 *  at startup.  saved_lines is the number of saved lines.
 ***************************************************************************/
void screen_init(void)
{
  int i;
#ifdef DEBUG
  fprintf(stderr,"init");  
#endif

  for(i=0;i<NSCREENS;i++)
    {
      screens[i].text = NULL;
      screens[i].rendition = NULL;
      screens[i].row = 0;
      screens[i].col = 0;
      screens[i].charset = 0;
      screens[i].insert = 0;
      screens[i].wrap_next = 0;
      screens[i].wrap = 1;
      screens[i].decom = 0;
      screens[i].cursor_is_visible = 1;
    }
  fore_color = 0;
  back_color = 1;
  save_rstyle = rstyle = DEFAULT_RSTYLE;
  save_row = 0;
  save_col = 0;
  save_charset ='B';
  save_charset_num = 0;

  MyWinInfo.sline_top = 0;
  MyWinInfo.offset = 0;
  scrn_reset();
}

/**************************************************************************
 * set some additional characters that belog to a word. bmg 
 *************************************************************************/
void set_charclass(const char *s)
{
  int j;
  const unsigned char *i = (const unsigned char *) s;

  for (j=0; j<256; j++) {
    if (isalnum(j)) {
      charclass[j] = 1;
    } else {
      charclass[j] = 0;
    }
  }

  while(*i) {
    charclass[(int) *i] = 1;
    ++i;
  }
}

/**************************************************************************
 * initialize_color_mode. bmg
 *************************************************************************/
void init_color_mode(int mode)
{
  switch (mode) {
  case COLOR_TYPE_ANSI:
    color_type = COLOR_TYPE_ANSI;
    color_names = std_color_names;
    break;
  case COLOR_TYPE_DEFAULT:
    color_type = COLOR_TYPE_DEFAULT;
    color_names = default_color_names;
    break;
  case COLOR_TYPE_Linux:
    color_type = COLOR_TYPE_Linux;
    color_names = linux_color_names;
    if (!colors_loaded[STD_BOLD_COLOR]) {
      alloc_color(STD_BOLD_COLOR);
    }
    break;
  default:
    error("invalid colormode %d.", mode);
  }
}

/**************************************************************************
 * setup color_type. bmg
 *
 * extended for xterm-mode (Matthias)
 *************************************************************************/
void set_color_mode(int mode)
{
  int i;

  if (color_type == mode)
    return;

  for (i=2;i<18;i++){
    if (colors_loaded[i]){
      free_color(i);
    }
  }

  switch (mode) {
  case COLOR_TYPE_ANSI:
    color_type = COLOR_TYPE_ANSI;
    color_names = std_color_names;
    for (i=2; i<10; i++) {
      alloc_color(i);
    }
    break;
  case COLOR_TYPE_DEFAULT:
    color_type = COLOR_TYPE_DEFAULT;
    color_names = default_color_names;
    for (i=2; i<18; i++) 
      alloc_color(i);
    break;
  case COLOR_TYPE_Linux:
    color_type = COLOR_TYPE_Linux;
    color_names = linux_color_names;
    for (i=2; i<18; i++)
      alloc_color(i);
    if (colors_loaded[0] && !colors_loaded[STD_BOLD_COLOR]) {
      alloc_color(STD_BOLD_COLOR); /* foreground bold */
    }
    break;
  default:
    error("invalid colormode %d.", mode);
  }
}

int get_color_mode(void)
{
  return color_type;
}

/**************************************************************************
 *  Reset the screen - called whenever the screen needs to be repaired due
 *  to re-sizing or initialization.
 *************************************************************************/
void scrn_reset(void)
{
  static int previous_rows[NSCREENS] = {-1,-1};
  static int previous_cols[NSCREENS] = {-1,-1};
  KVT_CELL *new_screen;
  RENDITION *new_rend;
  int i,j,k,l,sl;

#ifdef DEBUG
  fprintf(stderr,"scrn_reset\n");
#endif
  if((previous_cols[0] == MyWinInfo.cwidth)&&
     (previous_cols[1] == MyWinInfo.cwidth)&&
     (previous_rows[0] == MyWinInfo.cheight + MyWinInfo.saved_lines)&&
     (previous_rows[1] == MyWinInfo.cheight))
    return;
#ifdef DEBUG
  fprintf(stderr,"scrn_reset continue\n");
#endif
  /* In case rows/columns are invalid */
  if(MyWinInfo.cwidth <= 0)
    MyWinInfo.cwidth = 80;
  if(MyWinInfo.cheight <= 0)
    MyWinInfo.cheight = 24;

  for(i=0;i<NSCREENS;i++)
    {
      screens[i].tmargin = 0;
      screens[i].bmargin = MyWinInfo.cheight -1;

      /* allocate correct amount of space for the screen + scroll-back
       * memory */
      if(i==1)
	sl = 0;
      else
	sl = MyWinInfo.saved_lines;
      new_screen = safemalloc((MyWinInfo.cheight+sl)*
			   (MyWinInfo.cwidth+1)*sizeof(KVT_CELL),"new_screen");
      new_rend = safemalloc((MyWinInfo.cheight+sl)*
			   (MyWinInfo.cwidth+1)*RENDSIZE,"new_rend");
      /* copy from old buffer to new buffer, as appropriate. */
      l = previous_rows[i];

      for(j=(MyWinInfo.cheight+sl-1);j>=0;j--)
	{
	  l--;
	  for(k=0;k<MyWinInfo.cwidth;k++)
	    {
	      if(k<previous_cols[i] && l>=0)
		{
		  new_screen[j*(MyWinInfo.cwidth+1)+k]=
		    screens[i].text[l*(previous_cols[i]+1)+k];
		  new_rend[j*(MyWinInfo.cwidth+1)+k]=
		    screens[i].rendition[l*(previous_cols[i]+1)+k];
		}
	      else
		{
		  /* In case there's nothing to copy .... */
		  new_screen[j*(MyWinInfo.cwidth+1)+k]=' ';
		  new_rend[j*(MyWinInfo.cwidth+1)+k]=DEFAULT_RSTYLE;
		}
	    }
    	  new_screen[j*(MyWinInfo.cwidth+1)+MyWinInfo.cwidth]=0;
	  new_rend[j*(MyWinInfo.cwidth+1)+MyWinInfo.cwidth]=DEFAULT_RSTYLE;  
	}
      if(screens[i].text != NULL)
	safefree(screens[i].text,"Screens.text","scrn_reset");
      if(screens[i].rendition != NULL)
	safefree(screens[i].rendition,"Screens.rend","scrn_reset");
      screens[i].text = new_screen;
      screens[i].rendition = new_rend;      
      /* [KDE1 Revival 2026] 列数变了之后按格搬运的旧内容里，宽字符可能被新的行首/行尾切开：
         逐行收拾残半（否则行首会多出半个字形，或行尾的字压到下一行） */
      for(j=0;j<(MyWinInfo.cheight+sl);j++)
	kvt_repair_cells(&new_screen[j*(MyWinInfo.cwidth+1)], MyWinInfo.cwidth);

      /* Make sure the cursor is on the screen */
      if(previous_rows[i] > 0)
	screens[i].row = MyWinInfo.cheight -
	  (previous_rows[i] - sl - screens[i].row);
      if(screens[i].row < 0)
	screens[i].row = 0;
      if(screens[i].row >= MyWinInfo.cheight)
	screens[i].row = MyWinInfo.cheight - 1;

      if(screens[i].col < 0)
	screens[i].col = 0;
      if(screens[i].col >= MyWinInfo.cwidth)
	screens[i].col = MyWinInfo.cwidth - 1;
    }
  if(previous_rows[0] > 0)
    MyWinInfo.sline_top -= (MyWinInfo.cheight + MyWinInfo.saved_lines - 
			    previous_rows[0]);
  if(MyWinInfo.sline_top < 0)
    MyWinInfo.sline_top = 0;
  if(MyWinInfo.sline_top > MyWinInfo.saved_lines)
    MyWinInfo.sline_top = MyWinInfo.saved_lines;

  previous_cols[0] = MyWinInfo.cwidth;
  previous_cols[1] = MyWinInfo.cwidth;
  previous_rows[0] = MyWinInfo.cheight + MyWinInfo.saved_lines;
  previous_rows[1] = MyWinInfo.cheight;


  if(displayed_text != NULL)
    safefree(displayed_text,"deisplay_text","scrn_reset");
  if(displayed_rend != NULL)
    safefree(displayed_rend,"displayed_rend","scrn_reset");
  displayed_text = safemalloc(MyWinInfo.cheight*(MyWinInfo.cwidth+1)*
			   sizeof(KVT_CELL),"displayed_text");
  displayed_rend = safemalloc(MyWinInfo.cheight*(MyWinInfo.cwidth+1)*
			   RENDSIZE,"displayed_rend");
  for(j=0;j<(MyWinInfo.cheight);j++)
    {
      for(k=0;k<=MyWinInfo.cwidth;k++)
	{
	  displayed_text[j*(MyWinInfo.cwidth+1) + k] = ' ';
	  displayed_rend[j*(MyWinInfo.cwidth+1) + k] = DEFAULT_RSTYLE;
	}
    }
  /* Make sure the cursor is on the screen */
  if(save_row >= MyWinInfo.cheight)
    save_row = MyWinInfo.cheight-1;
  if(save_col >= MyWinInfo.cwidth)
    save_col = MyWinInfo.cwidth-1;

  if(tabs != NULL)
    safefree(tabs,"tabs","scrn_reset");

  tabs = safemalloc(sizeof(char)*MyWinInfo.cwidth,"tabs");

  for(i=0;i<MyWinInfo.cwidth;i++)
    {
      if((i%8) == 0)
	tabs[i] = 1;
      else
	tabs[i] = 0;
    }
  kvt_run_alloc(MyWinInfo.cwidth);	/* [KDE1 Revival 2026] 绘制缓冲随列数分配 */

  tty_set_size(comm_fd,MyWinInfo.cwidth,MyWinInfo.cheight);
}

/************************************************************************
 * Restore power-on configuration
 * Clears screen, restores default fonts, etc.
 ************************************************************************/
void scr_power_on(void)
{
  int i,j,k;

#ifdef DEBUG
  fprintf(stderr,"Power On\n");
#endif
  fore_color = 0;
  back_color = 1;
  save_rstyle = rstyle = DEFAULT_RSTYLE;
  scr_change_screen(HIGH);
  scr_erase_screen(ENTIRE);
  scr_change_screen(LOW);
  scr_erase_screen(ENTIRE);
  XClearWindow(display,vt_win);
  for (i=0;i<NSCREENS;i++)
    {
      screens[i].tmargin = 0;
      screens[i].bmargin = MyWinInfo.cheight - 1;
      screens[i].row = 0;
      screens[i].col = 0;
      screens[i].wrap = 1;
      screens[i].decom = 0;
      screens[i].insert = 0;
      screens[i].charset = 0;
    }
  charsets[0]='B';
  charsets[1]='B';
  /* [KDE1 Revival 2026] RIS（ESC c，即 reset 命令的核心）必须把 DEC 私有模式一并复位——xterm 的做法。
   * 原实现只恢复颜色、字符集、边距、自动换行、原点模式与插入模式，反显（ESC[?5h）与
   * 光标隐藏（ESC[?25l）不在其列：终端被乱码切进反显之后，连 reset 命令都关不掉，
   * 只能再显式发 ESC[?5l（终端模糊测试实测，16 份语料有 8 份 reset 后画面仍不对）。 */
  scr_rev_vid(LOW);
  for (i=0;i<NSCREENS;i++)
    screens[i].cursor_is_visible = 1;
  /* [KDE1 Revival 2026] 挂起的自动换行（wrap_next：刚打满最后一列、下一个字符先折行）也属光标
   * 状态：不复位的话 RIS 之后第一个字符会落到第 2 行行首 */
  for (i=0;i<NSCREENS;i++)
    screens[i].wrap_next = 0;
  MyWinInfo.offset = 0;
  for(j=0;j<(MyWinInfo.cheight);j++)
    {
      for(k=0;k<=MyWinInfo.cwidth;k++)
	{
	  displayed_text[j*(MyWinInfo.cwidth+1) + k] = ' ';
	  displayed_rend[j*(MyWinInfo.cwidth+1) + k] = DEFAULT_RSTYLE;
	}
      displayed_text[j*(MyWinInfo.cwidth+1) +MyWinInfo.cwidth] = 0;
    }
  save_row = 0;
  save_col = 0;
  save_charset = 'B';
  save_charset_num = 0;
  scrn_reset();
  screen_refresh();
}


/* Matthias: */ 
void scr_cursor_visible (int mode)
{
   cScreen->cursor_is_visible = mode;
}


/*************************************************************************
 *  Handle a backspace
 ************************************************************************/
void scr_backspace(void)
{
#ifdef DEBUG
  check_text("backspace");
#endif
  if(selected)check_selection(cScreen->row,cScreen->col);
  if (cScreen->col == 0 && cScreen->row > 0) 
    {
      cScreen->row--;
      cScreen->col = MyWinInfo.cwidth - 1;
      kvt_fix_cursor(-1);	/* [KDE1 Revival 2026] 行尾若是宽字符，退到它的第一格 */
    }
  else if (cScreen->wrap_next ){
    /* Matthias */ 
    int x = (cScreen->row+MyWinInfo.saved_lines)*(MyWinInfo.cwidth+1);
    cScreen->text[x + MyWinInfo.cwidth] = '\0';
    cScreen->wrap_next = 0;
  }
  else
    scr_move(-1,0,COL_RELATIVE|ROW_RELATIVE);
}


/**************************************************************************
 *  Change between the alternate and the main screens
 **************************************************************************/
void scr_change_screen(int direction)
{
  int x,y,r,i,j;
  unsigned int t;

  MyWinInfo.offset = 0;
#ifdef DEBUG
  check_text("screen");
#endif
  if(current_screen == direction)
    return;
  
  current_screen = direction;
  /* swap screens */
  for(i=0;i< MyWinInfo.cheight;i++)
    {
      x = i*(MyWinInfo.cwidth+1);
      y = (i+MyWinInfo.saved_lines)*(MyWinInfo.cwidth+1);
      for(j=0;j < MyWinInfo.cwidth;j++)
	{
	  t = screens[0].text[y];
	  screens[0].text[y] = screens[1].text[x];
	  screens[1].text[x] = t;
	  t = screens[0].rendition[y];
	  screens[0].rendition[y] = screens[1].rendition[x];
	  screens[1].rendition[x] = t;
	  x++;
	  y++;
	}
    }
  r = screens[0].row;
  screens[0].row = screens[1].row;
  screens[1].row = r;
  r = screens[0].col;
  screens[0].col = screens[1].col;
  screens[1].col = r;

  r = screens[0].decom;
  screens[0].decom = screens[1].decom;
  screens[1].decom = r;

  r = screens[0].wrap;
  screens[0].wrap = screens[1].wrap;
  screens[1].wrap = r;
  r = screens[0].wrap_next;
  screens[0].wrap_next = screens[1].wrap_next;
  screens[1].wrap_next = r;
  r = screens[0].insert;
  screens[0].insert = screens[1].insert;
  screens[1].insert = r;
  r = screens[0].charset;
  screens[0].charset = screens[1].charset;
  screens[1].charset = r;
}

/**************************************************************************
 *  Change the rendition style.
 **************************************************************************/
void scr_change_rendition(int mode,int style)
{
#ifdef DEBUG
  check_text("change_rend");
#endif

  if(mode == 0)
    rstyle |= style;
  else
    {
      rstyle &= ~style;
      /* the next line seems to be buggy, so I commented it out. (Matthias) */ 
/*       rstyle = (rstyle & 0x0ff) | (fore_color <<8) | (back_color <<16);   */


      if(style == ~RS_NONE)
	{
	  /* the next two lines where commented out in rxvt-2.08. Why ?? (Matthias) */ 
	  /* guess I know why now. Matthias */ 
/*     	  fore_color = 0;     */
/*     	  back_color = 1;    */
	  rstyle = DEFAULT_RSTYLE;
	}
    }
  set_font_style(); 
}

/***************************************************************************
 *  Sets the rstyle parameter to reflect the selected font 
 **************************************************************************/
void set_font_style(void)
{
#ifdef DEBUG
  check_text("font_style");
#endif
  rstyle &= ~RS_GRFONT;
  rstyle &= ~RS_GBFONT;
  if(charsets[cScreen->charset] == 'A')
    rstyle |= RS_GBFONT;
  else if(charsets[cScreen->charset] == '0')
    rstyle |= RS_GRFONT;
}

/*************************************************************************
 *  Return the width and height of the screen.
 *************************************************************************/
void scr_get_size(int *width_p,int *height_p)
{

#ifdef DEBUG
  check_text("get_size");
#endif
  *width_p = MyWinInfo.cwidth;
  *height_p = MyWinInfo.cheight;
}


/**************************************************************************
 *  Indicate a change of keyboard focus.
 **************************************************************************/
void scr_focus(int is_in)
{
#ifdef DEBUG
  check_text("focus");
#endif

  focus = is_in;
}


/**************************************************************************
 *  Secure the keyboard
 **************************************************************************/
void scr_secure(void)
{
  static int state = 0;

#ifdef DEBUG
  check_text("secure");
#endif

  if(!state)
    {
      if(XGrabKeyboard(display,main_win,True,GrabModeAsync,
		       GrabModeAsync,CurrentTime) == GrabSuccess)
	{
	  /* enter reverse video */
	  /* no more needed. Matthias */ 
/* 	  tgc = rvgc; */
/* 	  rvgc = gc; */
/* 	  gc = tgc; */
/* 	  temp = pixel_colors[0]; */
/* 	  pixel_colors[0] = pixel_colors[1]; */
/* 	  pixel_colors[1] = temp; */
/* 	  XSetWindowBackground(display,vt_win,foreground); */
 	  state = 1; 
	}
      }
    else
      {
	XUngrabKeyboard(display,CurrentTime);
	  /* no more needed. Matthias */ 
/* 	tgc = rvgc; */
/* 	rvgc = gc; */
/* 	gc = tgc; */
/* 	temp = pixel_colors[0]; */
/* 	pixel_colors[0] = pixel_colors[1]; */
/* 	pixel_colors[1] = temp; */
/* 	XSetWindowBackground(display,vt_win,background); */
	state = 0;
      }  

  XClearWindow(display,vt_win);

  scr_refresh(0,0,MyWinInfo.pwidth,MyWinInfo.pheight);
}


void scr_add_lines(unsigned char *c,int nl_count,int n)
{
  int i,nl;
  unsigned int cp;
  int resync;

#ifdef DEBUG
  check_text("add_lines");
#endif

  if(selected)check_selection(cScreen->row,cScreen->col);

  nl = cScreen->row + nl_count - cScreen->bmargin;

  if((nl_count > 0)&&(nl>0))
    {
      if((cScreen->tmargin == 0)&&
	 (cScreen->bmargin == MyWinInfo.cheight - 1))
	{
	  screen_scroll(cScreen->tmargin,cScreen->bmargin,nl);
	  cScreen->row -= nl;
	  if(cScreen->row < -MyWinInfo.saved_lines)
	    cScreen->row = -MyWinInfo.saved_lines;
	}
    }
  if(cScreen->col >= MyWinInfo.cwidth)
    cScreen->col =  MyWinInfo.cwidth-1;

  /* [KDE1 Revival 2026] 逐字节喂给流式 UTF-8 解码器，每解出一个码点就放进一个单元格。
   * 伪代码：
   *   for 每个输入字节：
   *     解码器还没凑齐一个字符 → 继续等下一个字节
   *     解出一个码点 → 放到光标处（kvt_put_char）
   *     这个字节打断了一个非法的进行中序列（resync）→ 它自己再解一次、再放一次
   * （原实现把每个字节直接写进一格，见 screen.h 的 KVT_CELL 说明。） */
  for(i=0;i<n;i++)
    {
      if (!kvt_utf8_feed(c[i], &cp, &resync))
	continue;
      for (;;)
	{
	  kvt_put_char(cp);
	  if (!resync)
	    break;
	  if (!kvt_utf8_feed(c[i], &cp, &resync))
	    break;
	}
    }
}


/****************************************************************************
 * 
 * Scroll the text on the screen
 *  Scroll count lines from row1 to row2 inclusive.  row1 should be <= row2.
 *  scrolling is up for a +ve count and down for a -ve count.
 *
 *************************************************************************/
int screen_scroll(int row1,int row2,int count)
{
  int i;
  KVT_CELL *dest1,*source1;
  RENDITION *dest2,*source2;
  int line_cells = MyWinInfo.cwidth + 1;	/* [KDE1 Revival 2026] 一行 = cwidth 格 + 行尾折行标记 */

  selanchor_row -= count;
  selend_row -= count;

  if(count > 0)
    {
      /* if the line scrolls off the top of the screen, shift the entire scroll
       * back buffer too. */
      if((row1 == 0)&&(current_screen == LOW))
	{
	  row1 = -MyWinInfo.saved_lines;
	  MyWinInfo.sline_top += count;
	  if (MyWinInfo.sline_top > MyWinInfo.saved_lines)
	    MyWinInfo.sline_top = MyWinInfo.saved_lines;
	}

      if(row2 - row1 +1 < count)
	{
	  count = row2 - row1 +1;
	}
      dest1 =&cScreen->text[(row1+MyWinInfo.saved_lines)*line_cells];
      source1 = &cScreen->text[(row1+MyWinInfo.saved_lines+count)*line_cells];
      dest2 =&cScreen->rendition[(row1+MyWinInfo.saved_lines)*line_cells];
      source2 = &cScreen->rendition[(row1+MyWinInfo.saved_lines+count)*line_cells];
      /* Forward overlapping memcpy's are probably OK, but backwards
       * doesn't work with SunOS 4.1.3,
       * so this is OK, but for the next section, do it one line
       * at a time. */
      /* [KDE1 Revival 2026] 源区与目标区是重叠的（滚动行数少于区域行数时），memcpy 的行为按
       * C 标准是未定义的——「大概没事」只是碰上 glibc 把 memcpy 实现成 memmove。AddressSanitizer
       * 的 memcpy-param-overlap 检查一启动就报这里。改用为重叠区域而设的 memmove。 */
      if((row2-count-row1+1) > 0)
	{
	  memmove(dest1,source1,line_cells*(row2-count-row1+1)*sizeof(KVT_CELL));
	  dest1+=line_cells*(row2-count-row1+1);
	  memmove(dest2,source2,
		 line_cells*(row2-count-row1+1)*RENDSIZE);
	  dest2+=line_cells*(row2-count-row1+1);
	}

      /* copy blank lines in at the bottom（每格一个空格；行尾折行标记 = 0——那一格存的是滚走
         的旧内容的标记，必须显式清掉，否则空行会被当成「折行接续」） */
      for(i=0;i<count;i++)
	{
	  kvt_fill_cells((int)(dest1 - cScreen->text), 0, MyWinInfo.cwidth - 1, ' ');
	  dest1[MyWinInfo.cwidth] = 0;
	  dest1 += line_cells;
	}
      memset2(dest2,DEFAULT_RSTYLE,line_cells*count);
    }
  else
    {
      dest1 =&cScreen->text[(row2+MyWinInfo.saved_lines)*line_cells];
      source1 = &cScreen->text[(row2+MyWinInfo.saved_lines+count)*line_cells];
      dest2 =&cScreen->rendition[(row2+MyWinInfo.saved_lines)*line_cells];
      source2 = &cScreen->rendition[(row2+MyWinInfo.saved_lines+count)*line_cells];
      /* 整行连同折行标记一起搬（原实现只搬 cwidth 个字节，折行标记留在原来的物理行上） */
      for(i=row2;i>=row1-count;i--)
	{
	  memcpy(dest1,source1,line_cells*sizeof(KVT_CELL));
	  dest1 -= line_cells;
	  source1 -= line_cells;
	  memcpy(dest2,source2,line_cells*RENDSIZE);
	  dest2 -= line_cells;
	  source2 -= line_cells;
	}
      /* copy blank lines in at the top */
      for(;i>=row1;i--)
	{
	  kvt_fill_cells((int)(dest1 - cScreen->text), 0, MyWinInfo.cwidth - 1, ' ');
	  memset2(dest2,DEFAULT_RSTYLE,MyWinInfo.cwidth);
	  dest2 -= line_cells;
	  *(dest1+MyWinInfo.cwidth) = 0;
	  dest1 -= line_cells;
	}
    }
  return count;
}


/***************************************************************************
 *
 * Find a word for word-select-mode
 *
 *
 ***************************************************************************/
/* [KDE1 Revival 2026] 把鼠标事件算出的字符格行列钳到网格内。
 * ┌─ What : row → [0, cheight-1]；col → [0, cwidth]（col 允许等于 cwidth，表示「行的末尾之后」，
 * │         交给 scr_extend_selection 原有的 Matthias 列修正处理成行尾 / 下一行行首）
 * │  Why  : vt_win 是 main_win 的全幅窗口，而字符网格按 (height-2*MARGIN)/fheight 截断——窗口高度不是
 * │         行高整数倍时（最大化、切菜单栏、拖边框都会）底部留有余量带；余量带里的点击算出 row == cheight，
 * │         拖选时指针移出窗口还会算出负行列。这些值原来直接拿去索引屏幕缓冲：scr_word_selection 读
 * │         text[base+col] 越界读，scr_set_clr_sel 对 rendition 做 |= 越界读写（破坏相邻堆块），
 * │         kvt_selection_text 在边界检查之前先读 text[tx+a]。ASan 在「余量带内双击」「余量带内按下
 * │         再拖进文本区」「余量带内单击后 Ctrl+Shift+C」三种操作下都报 heap-buffer-overflow。
 * │  Who  : scr_start_selection（按下）、scr_extend_selection（拖动）。
 * │  When : 每次由鼠标坐标换算行列时。
 * │  How  : 行：小于 0 取 0，大于等于 cheight 取 cheight-1；列：小于 0 取 0，大于 cwidth 取 cwidth。
 * │         列钳到 0（而不是沿用 Matthias 的「上一行行尾」修正）是 xterm 的做法：拖出行左边缘
 * │         等于从本行行首开始选。 */
static void kvt_clamp_cell(int *row, int *col)
{
  if (*row < 0)
    *row = 0;
  if (*row >= MyWinInfo.cheight)
    *row = MyWinInfo.cheight - 1;
  if (*col < 0)
    *col = 0;
  if (*col > MyWinInfo.cwidth)
    *col = MyWinInfo.cwidth;
}

static void scr_word_selection(int row, int col)	/* bmg */
{
  int i;
  int base;

  base = (row+MyWinInfo.saved_lines-MyWinInfo.offset)*
  (MyWinInfo.cwidth+1);
  
  if (!kvt_wordchar(cScreen->text[base+col])) {
    selanchor_col = selend_col = col; 
  } else {
    if (col>0) {
      for (i=col-1;; --i) {
	if (i<0 || !kvt_wordchar(cScreen->text[base+i])) {
	  selanchor_col = i+1;
	  break;
	}
      }
    } else {
      selanchor_col = col;
    }
    
    if (col<MyWinInfo.cwidth) {
      for (i=col+1;; ++i) {
	if (i==MyWinInfo.cwidth || !kvt_wordchar(cScreen->text[base+i])) {
	  selend_col = i-1;
	  break;
	}
      }
    } else {
      selend_col = col;
    }
  }
  wordsel_right = selend_col;
  wordsel_left = selanchor_col;
}

/***************************************************************************
 *
 * Expand selection in word-select-mode
 *
 ***************************************************************************/

static void scr_word_expand(int row, int col)	/* bmg */
{
  int i, dir;
  int base;

  base = (row+MyWinInfo.saved_lines-MyWinInfo.offset)*
  (MyWinInfo.cwidth+1);

  dir = (selanchor_row>row ? -1 : 
	 (selanchor_row<row ? 1 :
	  (wordsel_left>col ? -1 : 
	   (wordsel_right<col ? 1 : 0))));
  
  if (!kvt_wordchar(cScreen->text[base+col])) {
    switch(dir) {
    case -1:
      selend_col = col;
      selanchor_col = wordsel_right;
      return;
    case 1:
      selend_col = col;
      selanchor_col = wordsel_left;
      return;
    }
  }

  switch (dir) {
  case -1:
    if (col>0) {
      for (i=col-1;; --i) {
	if (i<0 || !kvt_wordchar(cScreen->text[base+i])) {
	  selend_col = i+1;
	  break;
	}
      }
    } else {
      selend_col = col;
    }
    selanchor_col = wordsel_right;
    break;
  case 0:
    selanchor_col = wordsel_left;
    selend_col = wordsel_right;
    break;
  case 1:
    if (col<MyWinInfo.cwidth) {
      for (i=col+1;; ++i) {
	if (i==MyWinInfo.cwidth || !kvt_wordchar(cScreen->text[base+i])) {
	  selend_col = i-1;
	  break;
	}
      }
    } else {
      selend_col = col;
    }
    selanchor_col = wordsel_left;
  }
}

/*****************************************************************************
 *
 * If (row,col) is within a selected region of text, remove the selection
 *
 ****************************************************************************/
inline void  check_selection(int row, int col)
{
  int val,a,b,c,d;
#ifdef DEBUG
  check_text("selectiob");
#endif

  if(current_screen != selection_screen)
    return;

  val = (row - selanchor_row)*(row-selend_row);

  if(val < 0)
    scr_clear_selection();
  else if (val == 0)
    {
      /* We're on the same row as the start or end of selection */
      if((selanchor_row < selend_row)||
	 ((selanchor_row == selend_row)&&(selanchor_col < selend_col)))
	{
	  a = selanchor_row;
	  b = selend_row;
	  c = selanchor_col;
	  d = selend_col;
	}
      else
	{
	  a = selend_row;
	  b = selanchor_row;
	  c = selend_col;	     
	  d = selanchor_col;
	}
      if((row == a)&&(row == b))
	{
	  if((col >=c)&&(col <=d))
	    scr_clear_selection();
	}
      else if((row == a)&&(col >=c))
	scr_clear_selection();
      else if((row ==b)&&(col <=d))
	scr_clear_selection();
    }
  return;
}



/*************************************************************************
 *  Move the cursor to a new position.  The relative argument is a pair of
 *  flags that specify relative rather than absolute motion.
 *************************************************************************/
void scr_move(int x,int y,int relative)
{
  /* [KDE1 Revival 2026] 相对移动的方向：向右落在宽字符中间就跳过去，向左或绝对定位就退回第一格
     （下面的 x 会被挪用作缓冲区下标，先把方向记下来） */
  int kvt_dir = (relative & COL_RELATIVE) ? (x > 0 ? 1 : (x < 0 ? -1 : 0)) : 0;
  MyWinInfo.offset = 0;
  cScreen->col = (relative & COL_RELATIVE) ? cScreen->col + x : x;
  if (cScreen->col < 0)
    cScreen->col = 0;
  if (cScreen->col >= MyWinInfo.cwidth)
    cScreen->col = MyWinInfo.cwidth - 1;

  /* Matthias */ 
  if (cScreen->wrap_next){
    x = (cScreen->row+MyWinInfo.saved_lines)*(MyWinInfo.cwidth+1) + MyWinInfo.cwidth;
    cScreen->text[x] = '\0'; 
    cScreen->wrap_next = 0;
  }


  if (relative & ROW_RELATIVE) 
    {
      if (y > 0) 
	{
	  if((cScreen->row<=cScreen->bmargin)&&
	     (cScreen->row+y > cScreen->bmargin))
	    cScreen->row = cScreen->bmargin;
	  else
	    cScreen->row += y;
	}
      else if (y < 0) 
	{
	  if((cScreen->row>=cScreen->tmargin)&&
	     (cScreen->row+y<cScreen->tmargin))
	    cScreen->row = cScreen->tmargin;
	  else
	    cScreen->row += y;
	}
    }
  else
    {
      if (cScreen->decom) 
	{
	  cScreen->row = y + cScreen->tmargin;
	  if (cScreen->row > cScreen->bmargin)
	    cScreen->row = cScreen->bmargin;
	}
      else
	cScreen->row = y;
    }
  if (cScreen->row < 0)
    cScreen->row = 0;
  if (cScreen->row >= MyWinInfo.cheight)
    cScreen->row = MyWinInfo.cheight - 1;
  cScreen->wrap_next = 0;
  kvt_fix_cursor(kvt_dir);
}


/*************************************************************************
 *  Move the cursor down one line and scroll if necessary.
 *************************************************************************/
void scr_index(int direction)
{
  MyWinInfo.offset = 0;
#ifdef DEBUG
  check_text("index");
#endif

  /* Matthias */ 
  if (cScreen->wrap_next){
    int x;
    x = (cScreen->row+MyWinInfo.saved_lines)*(MyWinInfo.cwidth+1) + MyWinInfo.cwidth;
    cScreen->text[x] = '\0';
    cScreen->wrap_next = 0;
  }

  /* [KDE1 Revival 2026] 原代码两处缺陷：
   *   ① 第二个条件写的是 (direction = -1)——赋值而非比较（xvt 笔误）：光标在上边距且不在下边距时，
   *      ESC D（下移一行）会被当成「反向换行」把滚动区向下卷一行；
   *   ② 光标在滚动区之外时 row += direction 不钳制：设了 ESC[1;5r 后把光标放到末行再发 ESC D，
   *      row 变成 cheight，后续打印写到屏幕缓冲区之外（堆越界写）；行 0 同理会变成 -1。
   * 终端语义：只有停在下边距时下移才上卷、停在上边距时上移才下卷；其余情况移动一行。 */
  if ((cScreen->row == cScreen->bmargin)&&(direction == 1))
    {
      screen_scroll(cScreen->tmargin,cScreen->bmargin,1);
    }
  else if ((cScreen->row == cScreen->tmargin)&&(direction == -1))
    screen_scroll(cScreen->tmargin,cScreen->bmargin,-1);
  else
    cScreen->row += direction;
  if (cScreen->row < 0)
    cScreen->row = 0;
  if (cScreen->row >= MyWinInfo.cheight)
    cScreen->row = MyWinInfo.cheight - 1;
  cScreen->wrap_next = 0;
  kvt_fix_cursor(0);	/* [KDE1 Revival 2026] 换了行，同一列上可能是宽字符的第二格 */
  if(selected)check_selection(cScreen->row,cScreen->row);
}


/***************************************************************************
 *  Save the cursor position and rendition style.
 ****************************************************************************/
void scr_save_cursor(void)
{
  save_row = cScreen->row;
  save_col = cScreen->col;
  save_rstyle = rstyle;
  save_charset_num = cScreen->charset;
  save_charset = charsets[cScreen->charset];
}


/***************************************************************************
 *  Restore the cursor position and rendition style.
 ****************************************************************************/
void scr_restore_cursor(void)
{
  cScreen->row = save_row;
  cScreen->col = save_col;
/*   rstyle = (save_rstyle & 0x0ff) | (fore_color <<8) | (back_color <<16); */
  rstyle = save_rstyle; /* this is more reasonable. Matthias */ 
  cScreen->charset = save_charset_num;
  charsets[cScreen->charset] = save_charset;
  set_font_style();
  kvt_fix_cursor(0);	/* [KDE1 Revival 2026] 屏幕内容可能已变：别停在宽字符中间 */
}

/***************************************************************************
 *  erase part or the whole of a line
 ****************************************************************************/
void scr_erase_line(int mode)
{
  RENDITION *startrend;
  int base;
  
#ifdef DEBUG
  check_text("erase line");
#endif

  MyWinInfo.offset = 0;
  base = (cScreen->row+MyWinInfo.saved_lines)*(MyWinInfo.cwidth+1);
  startrend = &cScreen->rendition[base];

  /* Matthias */ 
  if (cScreen->wrap_next){
    cScreen->text[base + MyWinInfo.cwidth] = '\0';
    cScreen->wrap_next = 0;
  }

  switch (mode) 
    {
    case START :
#ifdef DEBUG
      check_text("erase line start");
#endif
      /* erase to start of line */
      kvt_fill_cells(base, 0, cScreen->col, ' ');
      memset2(startrend,DEFAULT_RSTYLE,(cScreen->col+1));
      kvt_repair_row(base, 0, cScreen->col+1);
      break;
    case END :
#ifdef DEBUG
      check_text("erase line end");
#endif
      /* erase to end of line */
      kvt_fill_cells(base, cScreen->col, MyWinInfo.cwidth - 1, ' ');
      memset2(startrend+cScreen->col, rstyle & ~RS_CURSOR,
	     (MyWinInfo.cwidth - cScreen->col));
      kvt_repair_row(base, cScreen->col, MyWinInfo.cwidth - 1);
      break;
    case ENTIRE :
#ifdef DEBUG
      check_text("erase line entire");
#endif
      kvt_fill_cells(base, 0, MyWinInfo.cwidth - 1, ' ');
      memset2(startrend,rstyle & ~RS_CURSOR,MyWinInfo.cwidth);
      break;
    default :
#ifdef DEBUG
      check_text("erase line none");
#endif
      return;
    }
#ifdef DEBUG
  check_text("erase line done");
#endif
  if(selected)check_selection(cScreen->row,cScreen->row);
  cScreen->wrap_next = 0;
}


void scr_erase_char(int n){
  RENDITION *startrend;
  int base;
  if (n < 1)
    return;
  MyWinInfo.offset = 0;
  
  base = kvt_rowbase();
  startrend = &cScreen->rendition[base + cScreen->col];

  if (n + cScreen->col > MyWinInfo.cwidth)
    n = MyWinInfo.cwidth - cScreen->col;
  
  kvt_fill_cells(base, cScreen->col, cScreen->col + n - 1, ' ');
  memset2(startrend, rstyle & ~RS_CURSOR, n);
  kvt_repair_row(base, cScreen->col, cScreen->col + n);	/* 多看一格：被切断的宽字符残半 */
}
 



/* ┌─ [KDE1 Revival 2026-11-30] 整屏擦除后强制全量重画
// │  What : 让下一次 screen_refresh 把每一格都当成「变过」重画，并把不属于任何格子的余量带
// │         （文字区右侧、下方，窗口尺寸不是格宽 / 行高整数倍时留下的窄条）擦成本底色
// │  Why  : 增量重画只重画「与上次画过的内容不同」的格子，余量带没有格子、永远不会被重画。
// │         原绘制法会让字形越过网格（两格宽的缺字符方框画在最后一列），墨迹落进右侧余量带后
// │         reset、clear 都擦不掉。现在字形已全部裁进格子，这里是第二道保险：ESC [ 2 J 是程序
// │         退回 shell、全屏程序退出时最常走的「干净起点」，它的结果必须是确定的整屏干净
// │  Who  : scr_erase_screen（擦除整屏、RIS、DECCOLM）
// │  When : 每次整屏擦除；How  : 伪代码：
// │            displayed_text 全部置 0（真实格子不会是 0）→ 重画时逐格都与「上次画的」不同
// │            网格右缘右侧整条、网格下缘下方整条各 XClearArea 一次（坐标超出窗口的部分由服务器裁掉） */
static void kvt_invalidate_display(void)
{
  memset(displayed_text, 0,
	 (size_t)MyWinInfo.cheight * (MyWinInfo.cwidth + 1) * sizeof(KVT_CELL));
  XClearArea(display, vt_win, MARGIN + MyWinInfo.cwidth * MyWinInfo.fwidth, 0, 4096, 4096, False);
  XClearArea(display, vt_win, 0, MARGIN + MyWinInfo.cheight * MyWinInfo.fheight, 4096, 4096, False);
}

/***************************************************************************
 *  erase part or the whole of the screen
 **************************************************************************/
void scr_erase_screen(int mode)
{
  int j,x,a,b,startr,startc,endr,endc;

#ifdef DEBUG
  check_text("erase screen");
#endif
  switch(mode)
    {
    case START:
      startr = 0;
      startc = 0;
      endr = cScreen->row;
      endc = cScreen->col;
      break;
    case END:
      startr = cScreen->row;
      startc = cScreen->col;
      endr = MyWinInfo.cheight -1;
      endc = MyWinInfo.cwidth -1;
      break;
    case ENTIRE:
      startr = 0;
      startc = 0;
      endr = MyWinInfo.cheight -1;
      endc = MyWinInfo.cwidth -1;
      break;
    default:
      startr = 0;
      startc = 0;
      endr = -1;
      endc = -1;
      break;
    }
  for(j=startr;j<=(endr);j++)
    {
      if(j == startr)
	a = startc;
      else
	a = 0;
      if(j==endr)
	b = endc;
      else
	b = MyWinInfo.cwidth-1;
      x=(j+MyWinInfo.saved_lines-MyWinInfo.offset)*
	(MyWinInfo.cwidth+1)+a;
      kvt_fill_cells(x - a, a, b, ' ');
      /* memset2(&cScreen->rendition[x],DEFAULT_RSTYLE,(b-a+1)); */
      memset2(&cScreen->rendition[x],rstyle & ~RS_CURSOR,(b-a+1));
      kvt_repair_row(x - a, a, b+1);
    }
  if (mode == ENTIRE)
    kvt_invalidate_display();		/* [2026-11-30] 整屏擦除 → 下一帧全量重画（含网格之外的余量带） */
}




/**************************************************************************
 *  Fill the screen with E's
 **************************************************************************/
void scr_E(void)
{
  int j,x;

#ifdef DEBUG
  check_text("E");
#endif
  for(j=0;j<(MyWinInfo.cheight);j++)
    {
      x=(j+MyWinInfo.saved_lines-MyWinInfo.offset)*
	(MyWinInfo.cwidth+1);
      kvt_fill_cells(x, 0, MyWinInfo.cwidth - 1, 'E');
      memset2(&cScreen->rendition[x],DEFAULT_RSTYLE,MyWinInfo.cwidth);
    }
} 



/**************************************************************************
 *  Insert or delete count lines and scroll
 *  if insdel = 1, then delete lines
 *                 scroll up the bottom of the screen to fill the gap
 *  if insdel = -1, then insert lines
 *                 scroll down the lower lines
 *  other values of insdel yield undefined results
 **************************************************************************/
void scr_insert_delete_lines(int count, int insdel)
{
#ifdef DEBUG
  check_text("ins del lines");
#endif

  if (cScreen->row > cScreen->bmargin)
    return;

  /* [KDE1 Revival 2026] 删行数超出到底边距的行数时，原实现直接什么都不做；按终端语义
   * （xterm 等）应把光标行到底边距全部删掉——否则 ESC[999M 这种「删到屏底」的惯用写法失效 */
  if ((insdel==DELETE)&&(count > cScreen->bmargin - cScreen->row + 1))
    count = cScreen->bmargin - cScreen->row + 1;

  if((insdel==INSERT)&&(count > cScreen->bmargin - cScreen->row + 1))
    count = cScreen->bmargin - cScreen->row + 1;  

  /* Matthias */ 
  if (cScreen->wrap_next){
    int x;
    x = (cScreen->row+MyWinInfo.saved_lines)*(MyWinInfo.cwidth+1) + MyWinInfo.cwidth;
    cScreen->text[x] = '\0';
    cScreen->wrap_next = 0;
  }

  MyWinInfo.offset = 0;
  screen_scroll(cScreen->row,cScreen->bmargin,insdel*count);
  cScreen->wrap_next = 0;
}


/***************************************************************************
 *  Insert or Delete count characters from the current position.
 *  if insdel == 1, delete chars
 *  if insdel == -1, insert chars
 ****************************************************************************/
void scr_insert_delete_characters(int count, int insdel)
{
  KVT_CELL *starttext,*endtext;
  RENDITION *startrend, *endrend;
  int base;

#ifdef DEBUG
  check_text("insert_del");
#endif
  if (count > MyWinInfo.cwidth - cScreen->col)
    count = MyWinInfo.cwidth - cScreen->col;
  if (count <= 0)
    return;
  
  MyWinInfo.offset = 0;
  if(selected)check_selection(cScreen->row,cScreen->col);

  base = kvt_rowbase();
  starttext = &cScreen->text[base + cScreen->col];
  startrend = &cScreen->rendition[base + cScreen->col];

  /* Matthias */ 
  cScreen->text[base + MyWinInfo.cwidth] = '\0';
  cScreen->wrap_next = 0;
  
  if(insdel == DELETE)
    {
      while(( *(starttext+count) != 0)&&(*starttext != 0))
	{
	  *starttext = *(starttext+count);
	  *startrend = *(startrend+count);
	  starttext++;
	  startrend++;
	}

      while( *starttext != 0)
	{
	  *starttext = ' ';
	  *startrend = DEFAULT_RSTYLE;
	  starttext++;
	  startrend++;
	}
    }
  else
    {
      /* INSERT count characters */
      /* find end of line */

      endtext=&cScreen->text[base + (MyWinInfo.cwidth-1)];
      *(endtext+1) = 0;
      endrend=&cScreen->rendition[base + (MyWinInfo.cwidth-1)];
      while(endtext - count >= starttext)
	{
	  *endtext = *(endtext-count);
	  *endrend = *(endrend-count);
	  endtext--;
	  endrend--;
	}
      while(endtext>=starttext)
	{
	  *endtext = ' ';
	  *endrend = DEFAULT_RSTYLE;
	  endtext--;
	  endrend--;
	}
    }
  cScreen->wrap_next = 0;

  /* [KDE1 Revival 2026] 整格搬动会把宽字符从中间切开：剩下的半边变回空格 */
  kvt_repair_row(base, cScreen->col, MyWinInfo.cwidth - 1);
}


/***************************************************************************
 *  Attempt to set the top and bottom scroll margins.
 ***************************************************************************/
void scr_set_margins(int top,int bottom)
{
  if (top < 0)
    top = 0;
  if (bottom >= MyWinInfo.cheight)
    bottom = MyWinInfo.cheight - 1;
  if (top > bottom)
    return;
  
  cScreen->tmargin = top;
  cScreen->bmargin = bottom;
  scr_move(0,0,0);
}


/***************************************************************************
 *  Set or unset automatic wrapping.
 ****************************************************************************/
void scr_set_wrap(int mode)
{
  cScreen->wrap = (mode == HIGH);
}


/***************************************************************************
 *  Set or unset margin origin mode.
 ****************************************************************************/
void scr_set_decom(int mode)
{
  cScreen->decom = (mode == HIGH);
  scr_move(0,0,0);
}


/***************************************************************************
 *  Set or unset automatic insert mode.
 ****************************************************************************/
void scr_set_insert(int mode)
{
  cScreen->insert = (mode == HIGH);
}


/***************************************************************************
 *  Move the display so that line represented by scrollbar value y is at the 
 *  top of the screen.
 ****************************************************************************/
void scr_move_to(int y)
{
  int lnum;

#ifdef DEBUG
  check_text("moveto");
#endif
  y = sbar.height - 1 - y;
  lnum = y * (MyWinInfo.cheight + MyWinInfo.sline_top - 1) / (sbar.height - 1);
  MyWinInfo.offset = lnum - MyWinInfo.cheight + 1;
  if (MyWinInfo.offset > MyWinInfo.sline_top)
    MyWinInfo.offset = MyWinInfo.sline_top;
  if (MyWinInfo.offset < 0)
    MyWinInfo.offset = 0;
}


/***************************************************************************
 *  Scroll the screen up a little less than a full window
 *  Direction = 1 for scroll up,
 *            =-1 for scroll down.
 ****************************************************************************/
void scr_move_up_down(int direction)
{
#ifdef DEBUG
  check_text("move up_donw");
#endif
  MyWinInfo.offset = MyWinInfo.offset + direction*MyWinInfo.cheight*0.8;
  if (MyWinInfo.offset > MyWinInfo.sline_top)
    MyWinInfo.offset = MyWinInfo.sline_top;
  if (MyWinInfo.offset < 0)
    MyWinInfo.offset = 0;  

  /* do some refreshing here (Matthias) */ 
/*  scr_refresh(0,0,MyWinInfo.pwidth,MyWinInfo.pheight);*/
  screen_refresh();
}

static unsigned char *kvt_selection_text(void);	/* [KDE1 Revival 2026] 选区 → 文本，定义见 scr_make_selection 之后 */


/***************************************************************************
 *  Make the selection currently delimited by the selection end markers.
 ***************************************************************************/
void scr_make_selection(int time)
{
  unsigned char *str;
  
  if((selected == SELECTION_BEGIN)||
     (selected == SELECTION_INIT))
    {
      scr_clear_selection();
      selanchor_col = (selstartx - MARGIN)/MyWinInfo.fwidth;
      selanchor_row = (selstarty - MARGIN)/MyWinInfo.fheight;
      selend_col = (selstartx - MARGIN)/MyWinInfo.fwidth;
      selend_row = (selstarty - MARGIN)/MyWinInfo.fheight;
      selected = SELECTION_COMPLETE;
      return;
    }
  
  if(selected != SELECTION_ONGOING)
    return;

  selected = SELECTION_COMPLETE;

  
  selection_screen = current_screen;
  str = kvt_selection_text();
  if (str)
    {
      kvt_set_selection(str);
      safefree(str, "schwachsinn", "sel_text" );
    }
}

/* [KDE1 Revival 2026] 把当前已完成的选区转成文本（malloc 副本；没有选区返回 NULL）。
 * ┌─ What : 按选区的两个端点（selanchor_… / selend_… 两组行列变量），从屏幕缓冲区里把选中的
 * │         字节抄出来。
 * │  Why  : 这段逻辑原在 scr_make_selection() 里、结果直接发布到剪贴板。现代终端的「复制」
 * │         （Ctrl+Shift+C、右键菜单的复制）要求选区还在时随时能再发布一次，所以拆成函数复用。
 * │  Who  : scr_make_selection()（鼠标松开）、scr_copy_selection()（键盘/菜单复制）。
 * │  When : 选区处于 SELECTION_COMPLETE 状态时。
 * │  Where: cScreen->text；换行折行的行尾补 '\n'，行尾空格去掉。
 * │  How  : 伪代码：
 * │           不是「已完成」状态 → 返回 NULL
 * │           确定起点行/列 ≤ 终点行/列
 * │           for 每一行：取该行的 [a, b] 列区间（首行从起点列起，末行到终点列止）
 * │             起点向左、终点向右扩张到 UTF-8 字符边界（见下）
 * │             越界 → 清除选区，返回 NULL
 * │             抄出这些字节；若是折行的行尾（行满且行尾标记非 0）→ 去掉尾部空格、补 '\n'
 * │           返回字符串
 * └──────────────────────────────────────────────────────────────────────────── */
static unsigned char *kvt_selection_text(void)
{
  unsigned char *str, *ptr;
  int i, total,j,a,b,tx;
  int start_row, start_col, end_row, end_col;
  int e, wrapped;

  if (selected != SELECTION_COMPLETE)
    return NULL;
  /* Set start_row, col and end_row, col to point to the 
   * selection endpoints. */
  if(((selend_col <= selanchor_col)&&(selend_row == selanchor_row))||
     (selend_row < selanchor_row))
    {
      start_row = selend_row;
      start_col = selend_col;
      end_row = selanchor_row;
      end_col = selanchor_col;
    }
  else
    {
      end_row = selend_row;
      end_col = selend_col;
      start_row = selanchor_row;
      start_col = selanchor_col;
    }

  /* [KDE1 Revival 2026] 每格最多 7 字节 UTF-8（码点 4 + 附着的零宽字符 3） */
  total = (end_row - start_row +1)*(MyWinInfo.cwidth+1);
  str = (unsigned char *)safemalloc(total * 8 + 1,"sel_text");

  ptr = str;
  /* save all points between start and end with selection flag */
  for(j=start_row; j <= end_row ;j++)
    {
      a=0;
      b = MyWinInfo.cwidth -1 ;
      if(j == start_row)
	  a = start_col;
      if(j == end_row)
	  b = end_col;

      tx=(j+MyWinInfo.saved_lines-MyWinInfo.offset)*(MyWinInfo.cwidth+1);

      /* [KDE1 Revival 2026] 边界检查提到读缓冲区之前：原来先读 text[tx+a] / text[tx+b] 再检查，
         端点行号越过网格（底部余量带里单击后 Ctrl+Shift+C）时这一次读已经越界 */
      if(((j < 0)||(j >= MyWinInfo.cheight))||
	 ((tx + a) < 0)||
	 ((tx+b)>=(MyWinInfo.saved_lines+MyWinInfo.cheight)*
	  (MyWinInfo.cwidth+1)))
	{
	  scr_clear_selection();
	  safefree(str, "sel_text", "kvt_selection_text" );
	  return NULL;
	}

      /* [KDE1 Revival 2026] 选区端点落在宽字符中间时并入整个字符：起点在第二格 → 退到第一格；
         终点在第一格 → 连第二格一起。选区按格取，天然切在 UTF-8 字符边界上（原来按字节存格时
         要在这里向两侧扩张续字节） */
      if (a > 0 && kvt_is_cont(cScreen->text[tx+a]))
	a--;
      if (b < MyWinInfo.cwidth - 1 && kvt_is_wide_start(cScreen->text[tx+b]))
	b++;
      /* 选到了行尾、而这一行不是折行接续的 → 去掉尾部空格、补一个换行 */
      wrapped = (b == (MyWinInfo.cwidth-1) && cScreen->text[tx + MyWinInfo.cwidth] != 0);
      e = b;
      if (b == (MyWinInfo.cwidth-1) && !wrapped)
	{
	  while (e >= a && KVT_BASE(cScreen->text[tx+e]) == ' ' && KVT_COMB(cScreen->text[tx+e]) == 0)
	    e--;
	}
      if (e >= a)
	ptr += kvt_cells_utf8(&cScreen->text[tx+a], e - a + 1, ptr);
      if (b == (MyWinInfo.cwidth-1) && !wrapped)
	*ptr++ = '\n';
    }  
  *ptr = 0;
  return str;
}

/* [KDE1 Revival 2026] 「复制」：把当前选区重新发布到剪贴板。选区在鼠标松开时已经发布过一次，
 * 这里是给键盘复制（Ctrl+Shift+C）与菜单复制用的；没有选区时不动剪贴板。 */
void scr_copy_selection(void)
{
  unsigned char *str = kvt_selection_text();
  if (str)
    {
      kvt_set_selection(str);
      safefree(str, "schwachsinn", "sel_text" );
    }
}




/***************************************************************************
 *  Request the current primary selection
 ***************************************************************************/
void scr_paste_selection()
{
  int i = 0;
  char* s = kvt_get_selection();
  if (!s)
    return;

  /* this is a hack for stupid clients like pine who seem to prefer \r over \n grrr...(Matthias) */
  for (;s[i];i++){
    if (s[i]=='\n')
      s[i]='\r';
  }

  /* [KDE1 Revival 2026] 括号粘贴模式（ESC[?2004h 开启，bash 5.1+ / vim 等默认启用）：粘贴内容
   * 两端包上 ESC[200~ … ESC[201~。应用程序据此把粘贴与键入区分开——多行文本不会被当成一串
   * 待执行命令逐行跑掉（往 shell 里粘贴一段带换行的文本时的安全护栏）。程序没开这个模式就
   * 照旧原样发送。 */
  if (kvt_bracketed_paste())
    {
      send_string((unsigned char *)"\033[200~", 6);
      send_string(s,strlen(s));
      send_string((unsigned char *)"\033[201~", 6);
    }
  else
    send_string(s,strlen(s));

  /* [KDE1 Revival 2026] kvt_get_selection 返回 strdup 副本——原实现每次
     粘贴泄漏一份选区拷贝（长期会话积累），用后释放 */
  free(s);
}


/***************************************************************************
 *  Clear the current selection.
 ***************************************************************************/
void scr_clear_selection(void)
{
  int j,x,i;

  selected = SELECTION_CLEAR;

  for(j = 0 ; j < MyWinInfo.saved_lines + MyWinInfo.cheight ;j++)
    {
      x=j*(MyWinInfo.cwidth+1);
      for(i = 0 ; i < (MyWinInfo.cwidth +1) ; i++)
	cScreen->rendition[x+i] &= ~RS_SELECTED;
    }  

  for(j = 0 ; j < MyWinInfo.cheight ;j++)
    {
      x=j*(MyWinInfo.cwidth+1);
      for(i = 0 ; i < (MyWinInfo.cwidth +1) ; i++)
	cScreen->rendition[x+i] &= ~RS_SELECTED;
    }  

  selanchor_row = selanchor_col = selend_row = selend_col = 0;
}

/***************************************************************************
 *  Mark selected points (used by scr_extend_selection)
 ****************************************************************************/
static void scr_set_clr_sel(int op_flg,int start_row,int start_col,
			    int end_row,int end_col)
{
  int j,tx,a,b,i; /*,c,d;*/
  /* [KDE1 Revival 2026] 防御：端点不在屏幕范围内（行号越过网格）的区间整段跳过，不碰缓冲区；
     列号钳到 [0, cwidth]（cwidth 是折行标志格，原本就在读写范围内） */
  if (end_row < 0 || start_row >= MyWinInfo.cheight)
    return;
  if (start_row < 0)
    start_row = 0;
  if (end_row >= MyWinInfo.cheight)
    end_row = MyWinInfo.cheight - 1;
  if (start_col < 0)
    start_col = 0;
  if (end_col > MyWinInfo.cwidth)
    end_col = MyWinInfo.cwidth;
  for(j=start_row; j <= end_row ;j++)
    {
      a=0;
      b = MyWinInfo.cwidth -1 ;
      if(j == start_row)
	a = start_col;
      if(j == end_row)
	b = end_col;

      tx=(j+MyWinInfo.saved_lines-MyWinInfo.offset)*
	(MyWinInfo.cwidth+1);
      for(i = a ; i <= b ; i++)
	{
	  if (op_flg == SEL_SET)
	    cScreen->rendition[tx+i] |= RS_SELECTED;
          else
	    cScreen->rendition[tx+i] &= ~RS_SELECTED;
	}
    }  
}

/***************************************************************************
 *  Extend the selection.
 ****************************************************************************/
void scr_extend_selection(int x,int y)
{
  /* int clr_start_row, clr_start_col,clr_end_row,clr_end_col; */
  /* int set_start_row, set_start_col,set_end_row,set_end_col; */
  int old_selend_row, old_selend_col;
  int old_direction,direction;
  
  if(selected == SELECTION_INIT)
    {
      scr_clear_selection();
      selanchor_col = selend_col = (selstartx - MARGIN)/MyWinInfo.fwidth;
      selanchor_row = selend_row = (selstarty - MARGIN)/MyWinInfo.fheight;
      selected = SELECTION_BEGIN;
    }
/*  if(selected == SELECTION_CLEAR) {
      scr_start_selection(x,y);
      return;
    }*/

  if(selected == SELECTION_COMPLETE)
    {
      selected = SELECTION_ONGOING;
    }
  if((selected != SELECTION_ONGOING)&&(selected != SELECTION_BEGIN))
    return;

  /* Remember old selection for virtual removal		*/
  old_selend_row = selend_row;
  old_selend_col = selend_col;
  
  /* Figure out where new selection is			*/

  selend_col = (x - MARGIN)/MyWinInfo.fwidth;
  selend_row = (y - MARGIN)/MyWinInfo.fheight;
  /* [KDE1 Revival 2026] 先钳到网格内再展开：scr_word_expand 直接按行列读 text[base+col]，而它原来
     跑在下面的行列修正之前——指针在底部余量带（row == cheight）或拖出窗口（负行列）时越界读。
     列钳到 cwidth 为止，下面的 Matthias 列修正照旧把它处理成行尾 / 下一行行首。 */
  kvt_clamp_cell(&selend_row, &selend_col);

  /* Handle `select a line'-mode and `select a word'-mode here. bmg */
  switch(select_mode) {
  case SELECTION_MODE_LINE:
    selend_col = MyWinInfo.cwidth-1;
    break;
  case SELECTION_MODE_WORD:
    scr_word_expand(selend_row, selend_col);
    break;
  }

  if(selend_col >= MyWinInfo.cwidth){
    /* Matthias: correct last column */ 
    if (selend_row < selanchor_row){
      selend_col = 0;
      selend_row++;
    }
    else
      selend_col = MyWinInfo.cwidth -1;
  }

  if(selend_row >= MyWinInfo.cheight)
    selend_row = MyWinInfo.cheight -1;
  if(selend_col < 0){
    /* Matthias: correct first column */
    /* [KDE1 Revival 2026] 上面的 kvt_clamp_cell 已把列号钳到 ≥ 0，这个分支现在不会再进入（保留原样） */
    if (selend_row > selanchor_row){
      selend_col = MyWinInfo.cwidth -1;
      selend_row--;
    }
    else 
      selend_col = 0;
  }
  if(selend_row < 0)
    selend_row = 0;

  if(((selend_col != selanchor_col)||
     (selend_row != selanchor_row))&&
     (selected == SELECTION_BEGIN))
    selected = SELECTION_ONGOING;

  /* If new selection is same as old selection just return	*/
  if ( (selend_row==old_selend_row) && (selend_col==old_selend_col) )
    return;

  /* determine direction of old selection				*/
  if(((old_selend_col <= selanchor_col)&&(old_selend_row == selanchor_row))||
     (old_selend_row < selanchor_row))
    old_direction = SELDIR_NEG ;
  else 
    old_direction = SELDIR_POS ;

  /* determine direction of new selection				*/
  if(((selend_col <= selanchor_col)&&(selend_row == selanchor_row))||
     (selend_row < selanchor_row))
    direction = SELDIR_NEG ;
  else
    direction = SELDIR_POS ;

  /* If old and new direction are different, clear old, set new		*/
  if (direction!=old_direction)
    {
      if (old_direction==SELDIR_NEG)
        {
          scr_set_clr_sel(SEL_CLR,old_selend_row,old_selend_col,
			  selanchor_row,selanchor_col);
          scr_set_clr_sel(SEL_SET,selanchor_row,selanchor_col,
			  selend_row,selend_col);
        }
      else
        {
          scr_set_clr_sel(SEL_CLR,selanchor_row,selanchor_col,
			  old_selend_row,old_selend_col);
          scr_set_clr_sel(SEL_SET,selend_row,selend_col,
			  selanchor_row,selanchor_col);
        }
    }
  else
    {
      if (old_direction==SELDIR_NEG)
        {
          if ( (old_selend_row < selend_row) ||
	      ((old_selend_row==selend_row)&&(old_selend_col<selend_col)) )
            {
              scr_set_clr_sel(SEL_CLR,old_selend_row,old_selend_col,
			      selend_row,selend_col);
              scr_set_clr_sel(SEL_SET,selend_row,selend_col,
			      selend_row,selend_col);
            }
          else
            {
              scr_set_clr_sel(SEL_SET,selend_row,selend_col,
			      old_selend_row,old_selend_col);
            }
        }
      else
        {
          if ( (selend_row < old_selend_row) ||
	      ((selend_row==old_selend_row)&&(selend_col<old_selend_col)) )
            {
              scr_set_clr_sel(SEL_CLR,selend_row,selend_col,
			      old_selend_row,old_selend_col);
              scr_set_clr_sel(SEL_SET,selend_row,selend_col,
			      selend_row,selend_col);
            }
          else
            {
              scr_set_clr_sel(SEL_SET,old_selend_row,old_selend_col,
			      selend_row,selend_col);
            }
        }
    }
}


/***************************************************************************
 *  start a selection using the specified unit.
 ***************************************************************************/
/* changed for multiclicks. bmg */

void scr_start_selection(unsigned int clicks, int x,int y)
{
  /* [KDE1 Revival 2026] 按下点换算成字符格并钳到网格内（见 kvt_clamp_cell）：单击时记下的也是钳制后
     该格的像素坐标——scr_extend_selection 的 INIT 分支与 scr_make_selection 都由它重新换算行列，
     原来按下的原始像素坐标记，余量带里按下的 row == cheight 会一路带进 scr_set_clr_sel 越界写 */
  int row = (y - MARGIN)/MyWinInfo.fheight;
  int col = (x - MARGIN)/MyWinInfo.fwidth;
  kvt_clamp_cell(&row, &col);
  if (col >= MyWinInfo.cwidth)
    col = MyWinInfo.cwidth - 1;	/* 按在右侧余量带 = 最后一列（锚点不落在折行标志格上） */

  switch (clicks) {
  case 1:
    selstartx = MARGIN + col*MyWinInfo.fwidth;
    selstarty = MARGIN + row*MyWinInfo.fheight;
    selected = SELECTION_INIT;
    select_mode = SELECTION_MODE_CHAR;
    break;
  case 2:
    scr_word_selection(row, col);
    scr_set_clr_sel(SEL_SET, selanchor_row, selanchor_col,
		    selend_row, selend_col);
    selected = SELECTION_ONGOING;
    select_mode = SELECTION_MODE_WORD;
    break;
  case 3:
    selanchor_row = row;
    selanchor_col = 0;
    selend_row = selanchor_row;
    selend_col = MyWinInfo.cwidth-1 ;
    scr_set_clr_sel(SEL_SET, selanchor_row, selanchor_col,
		    selend_row, selend_col);
    selected = SELECTION_ONGOING;
    select_mode = SELECTION_MODE_LINE;
    break;
  }
}


/***************************************************************************
 *  Report the current cursor position.
 ****************************************************************************/
void scr_report_position(void)
{
  cprintf("\033[%d;%dR",cScreen->row + 1,cScreen->col + 1);
}


/***************************************************************************
 *  Set a font
 ****************************************************************************/
void scr_set_charset(int set, unsigned char a)
{
  charsets[set] = a;
  set_font_style();
}


/***************************************************************************
 * choose a font
 **************************************************************************/
void scr_choose_charset(int set)
{
  cScreen->charset = set;
  set_font_style();
}

/**************************************************************************
 * Repaint the box delimited by row1 to row2 and col1 to col2 of the displayed
 * screen from the backup screen.
 *************************************************************************/
void scr_refresh(int x,int y,int width,int height)
{
  int r1,r2,c1,c2,j;
#ifdef DEBUG
  check_text("scr_refresh");  
#endif
  c1=(x - MARGIN)/MyWinInfo.fwidth;
  r1 =(y - MARGIN)/MyWinInfo.fheight;
  c2 = c1 + width/MyWinInfo.fwidth + 1;
  r2 = r1 + height/MyWinInfo.fheight + 1;

  if(r1 < 0) r1 = 0;
  if(c1 < 0) c1 = 0;
  if(r2 < 0) r2 = 0;
  if(c2 < 0) c2 = 0;

  if(c1 >= MyWinInfo.cwidth) c1 = MyWinInfo.cwidth-1;
  if(c2 >= MyWinInfo.cwidth) c2 = MyWinInfo.cwidth-1;

  if(r2 >= MyWinInfo.cheight) r2 = MyWinInfo.cheight-1;
  if(r1 >= MyWinInfo.cheight) r1 = MyWinInfo.cheight-1;

  /* hmmm, normal expose events give a blank spot on the screen,
   * but graphics expose gives garbage. */
  /* Oops! Even normal expose events don't always have blank
   * screen underneath! */
  for(j=r1;j<=r2;j++)
    {
      memset(&displayed_text[j*(MyWinInfo.cwidth+1)+c1],0,(c2-c1+1)*sizeof(KVT_CELL));
      memset2(&displayed_rend[j*(MyWinInfo.cwidth+1)+c1],
	     DEFAULT_RSTYLE,(c2-c1+1));
    }
}

/* ┌─ [KDE1 Revival 2026-11-30] 字符格子 → 屏幕像素：DEC 图形字符、制表符与方块元素、单格字符的定位
// │  What : (1) DEC 特殊图形字符集（ESC ( 0 / ESC ) 0 + SO 选中的字符）换成 Unicode 等价字符；
// │         (2) Unicode 制表符（U+2500–U+257F）与方块元素（U+2580–U+259F）不用字体画，直接用 Xlib 画满整格；
// │         (3) 每个窄字符落在自己的格子起点上，字体画出来不足或超过一格宽也不再带动后面的字偏移
// │  Why  : Xft 统一字体模型下这三类字符全画错了：
// │         · DEC 图形字符：1999 年靠专门的图形字体（低 32 个字形位）画，换 Xft 后没有对应字形，
// │           ncurses 类全屏程序（aptitude、htop、alsamixer、mc 的边框）的框线全成了缺字符方框；
// │         · 制表符、「…」「—」这类「东亚宽度：暧昧」的字符：主字体（中文系统上 fontconfig 的缺省等宽
// │           字体是 Noto Sans Mono CJK）把它们画成两格宽，而宽度模型（与 wcwidth 一致）和全屏程序
// │           都按 1 列算；原实现又把一段窄字符整串交给 Xft 紧排，Xft 按字体自己的步进排字，
// │           于是每过一个这种字符，后面的字就右移一格——一行里 3 个替换符右偏 20 多像素；
// │         · U+FFFD 在主字体里没有字形，缺字符方框两格宽，画在最后一列时越过网格画进余量带
// │           （那片像素不属于任何格子，之后永远不会被重画：reset 之后的清屏也留残影，
// │           终端模糊测试 24 份语料 1 份失败）
// │  Who  : screen_refresh 的 Xft 绘制分支
// │  When : 每次重画一段格子
// │  How  : 伪代码：
// │          取这一格要显示的码点：带 RS_GRFONT 且在 0x5f–0x7e → 查 DEC 表换成 Unicode
// │          （0x30 '0'、0x68 'h' 是 1999 年就有的扩展：整格实心 / 点阵，换成 █ 与 ▒）
// │          是制表符 / 方块元素 → kvt_draw_box：线画在格子中线上、从格边到格边，上下左右都与邻格相接
// │          是扫描线 ⎺ ⎻ ⎼ ⎽ → 同样自己画（系统字体没有这些字形）
// │          否则按宽 / 窄选字体（见 screen_refresh 的逐格绘制）
// └──────────────────────────────────────────────────────────────────────── */

/* DEC 特殊图形字符 0x5f–0x7e → Unicode（xterm、VTE 用的同一张表）。
   'h' 标准对应 U+2424（换行记号），这里换成 ▒：1999 年起 kvt 把 'h' 画成点阵块，保持不变 */
static const unsigned short kvt_dec_graph[32] = {
  0x00A0, 0x25C6, 0x2592, 0x2409, 0x240C, 0x240D, 0x240A, 0x00B0,
  0x00B1, 0x2592, 0x240B, 0x2518, 0x2510, 0x250C, 0x2514, 0x253C,
  0x23BA, 0x23BB, 0x2500, 0x23BC, 0x23BD, 0x251C, 0x2524, 0x2534,
  0x252C, 0x2502, 0x2264, 0x2265, 0x03C0, 0x2260, 0x00A3, 0x00B7
};

/* 带字符集属性的格子实际要显示的码点 */
static unsigned int kvt_shown_cp(int rendition, KVT_CELL c)
{
  unsigned int u = KVT_BASE(c);
  if (rendition & RS_GRFONT) {
    if (u >= 0x5f && u <= 0x7e)
      u = kvt_dec_graph[u - 0x5f];
    else if (u == '0')
      u = 0x2588;			/* 1999 年的扩展：图形字符集下的 '0' 是整格实心块 */
  }
  if ((rendition & RS_GBFONT) && u == '#')
    u = 0x036;				/* 1999 年的 UK 字符集替换，与原实现相同 */
  return u;
}

/* 是不是不用字体、由 kvt_draw_box 直接画的字符（制表符、方块元素，以及 DEC 图形字符集的扫描线 ⎺ ⎻ ⎼ ⎽） */
static int kvt_is_box(unsigned int u)
{
  return (u >= 0x2500 && u <= 0x259F) || (u >= 0x23BA && u <= 0x23BD);
}

/* 制表符在哪些方向上有线。位：1 = 上，2 = 下，4 = 右，8 = 左。
   不是制表符返回 0；斜线与半格线返回 -1（kvt_draw_box 另行处理） */
static int kvt_box_dirs(unsigned int u)
{
  /* 双线框按 3 个一组出现的 8 种形状，依次是：┌ ┐ └ ┘ ├ ┤ ┬ ┴ */
  static const unsigned char arms[8] = { 2 | 4, 2 | 8, 1 | 4, 1 | 8, 1 | 2 | 4, 1 | 2 | 8, 2 | 4 | 8, 1 | 4 | 8 };
  static const unsigned char round[4] = { 0, 1, 3, 2 };	/* 圆角 ╭ ╮ ╯ ╰ 对应 arms 的下标 */
  int i, j;
  if (u < 0x2500 || u > 0x257F)
    return 0;
  i = u - 0x2500;
  if (i < 4)
    return i < 2 ? 4 | 8 : 1 | 2;	/* ─ ━ │ ┃ */
  if (i < 12)
    return (i & 2) ? 1 | 2 : 4 | 8;	/* ⋀ ⋁ ⋂ ⋃ ┄ ┅ ┆ ┇：三重 / 四重虚线，按横竖画成实线 */
  if (i < 28)
    return arms[(i - 12) >> 2];	/* ┌ 族、┐ 族、└ 族、┘ 族（各 4 个粗细变体） */
  if (i < 60)
    return arms[4 + ((i - 28) >> 3)];	/* ├ 族、┤ 族、┬ 族、┴ 族（各 8 个） */
  if (i < 76)
    return 1 | 2 | 4 | 8;		/* ┼ 族、╋ */
  if (i < 80)
    return i < 78 ? 4 | 8 : 1 | 2;	/* ╌ ╍ ╎ ╏ */
  if (i < 109) {
    j = i - 80;			/* 双线框 */
    if (j < 2)
      return j == 0 ? 4 | 8 : 1 | 2;	/* ═ ║ */
    return j < 26 ? arms[(j - 2) / 3] : 1 | 2 | 4 | 8;
  }
  if (i < 113)
    return arms[round[i - 109]];	/* 圆角 ╭ ╮ ╯ ╰ */
  if (u >= 0x257C)
    return (u & 1) ? 1 | 2 : 4 | 8;	/* 轻重混合的线 ╼ ╾ 横、╽ ╿ 竖 */
  return -1;				/* 斜线 ╱ ╲ ╳、半格线 ╴ ╵ ╶ ╷ ╸ ╹ ╺ ╻ */
}

/* 点阵块 ░ ▒ ▓ 用的 2×2 位图（惰性创建）：下标 = u - 0x2591；每行按 8 位对齐，最低位是最左一列 */
static Pixmap kvt_shade_pixmap[3] = { None, None, None };

/* 用 Xlib 画一个制表符或方块元素，占满 (x, ytop) 起的一整格。
   伪代码：
     方块元素 → 按字符含义填矩形（整格、上 / 下 / 左 / 右半、下 k/8、左 k/8、上 k/8、四象限组合）；
                ░ ▒ ▓ → 画笔临时改成 2×2 点阵填充，画完恢复实心
     制表符   → 有线的方向：竖线在列中线、横线在行中线，从所在的格边画到中线（或对边），
                相邻两格的线头在格边相接；半格线只从中线画到一侧格边，斜线连格子的对角 */
static void kvt_draw_box(unsigned int u, int x, int ytop, GC g)
{
  int w = MyWinInfo.fwidth, h = MyWinInfo.fheight;
  int xm = x + w / 2, ym = ytop + h / 2;
  int hw = w - w / 2, hh = h - h / 2;	/* 左 / 上部分的宽高（奇数像素多出的 1 像素归左 / 上） */
  static const unsigned char quad[10] = {	/* 四象限：1 左上 2 右上 4 左下 8 右下 */
    4, 8, 1, 1 | 4 | 8, 1 | 8, 1 | 2 | 4, 1 | 2 | 8, 2, 2 | 4, 2 | 4 | 8
  };					/* ▖ ▗ ▘ ▙ ▚ ▛ ▜ ▝ ▞ ▟ */
  static const char shade[3][2] = { { 0x01, 0x00 }, { 0x01, 0x02 }, { 0x03, 0x01 } };	/* ░ ▒ ▓ */
  int d, k, W, H;

  if (u < 0x2500) {				/* ⎺ ⎻ ⎼ ⎽：离格顶 1/8、3/8、7/8 处与底边的横线（系统字体里没有这些字形） */
    int y = ytop + ((u == 0x23BA) ? h / 8 : (u == 0x23BB) ? h * 3 / 8 : (u == 0x23BC) ? h * 7 / 8 : h - 1);
    XDrawLine(display, vt_win, g, x, y, x + w - 1, y);
    return;
  }
  if (u >= 0x2580) {
    if (u >= 0x2596) {			/* 四象限组合 */
      d = quad[u - 0x2596];
      if (d & 1) XFillRectangle(display, vt_win, g, x, ytop, hw, hh);
      if (d & 2) XFillRectangle(display, vt_win, g, x + hw, ytop, w - hw, hh);
      if (d & 4) XFillRectangle(display, vt_win, g, x, ytop + hh, hw, h - hh);
      if (d & 8) XFillRectangle(display, vt_win, g, x + hw, ytop + hh, w - hw, h - hh);
    } else if (u <= 0x2593) {		/* ░ ▒ ▓ */
      k = u - 0x2591;
      if (kvt_shade_pixmap[k] == None)
	kvt_shade_pixmap[k] = XCreateBitmapFromData(display, vt_win, shade[k], 2, 2);
      XSetStipple(display, g, kvt_shade_pixmap[k]);
      XSetFillStyle(display, g, FillStippled);
      XFillRectangle(display, vt_win, g, x, ytop, w, h);
      XSetFillStyle(display, g, FillSolid);
    } else if (u == 0x2588)
      XFillRectangle(display, vt_win, g, x, ytop, w, h);
    else if (u == 0x2580)
      XFillRectangle(display, vt_win, g, x, ytop, w, hh);
    else if (u == 0x2584)
      XFillRectangle(display, vt_win, g, x, ytop + hh, w, h - hh);
    else if (u == 0x258C)
      XFillRectangle(display, vt_win, g, x, ytop, hw, h);
    else if (u == 0x2590)
      XFillRectangle(display, vt_win, g, x + hw, ytop, w - hw, h);
    else if (u <= 0x2587) {		/* ▁▂▃▄▅▆▇：下 k/8 */
      H = h * (u - 0x2580) / 8;
      XFillRectangle(display, vt_win, g, x, ytop + h - H, w, H);
    } else if (u <= 0x258F) {		/* ▉▊▋▍▎▏：左 k/8 */
      W = (u == 0x2589) ? w * 7 / 8 : w * (16 - (u - 0x2580)) / 8;
      XFillRectangle(display, vt_win, g, x, ytop, W, h);
    } else {				/* ▔ ▕：上 k/8 */
      H = (u == 0x2594) ? h / 8 : h * 7 / 8;
      XFillRectangle(display, vt_win, g, x, ytop, w, H);
    }
    return;
  }
  if (u == 0x2571 || u == 0x2572 || u == 0x2573) {
    if (u != 0x2572)
      XDrawLine(display, vt_win, g, x, ytop + h - 1, x + w - 1, ytop);	/* ╱ */
    if (u != 0x2571)
      XDrawLine(display, vt_win, g, x, ytop, x + w - 1, ytop + h - 1);	/* ╲ */
    return;
  }
  d = kvt_box_dirs(u);
  if (d < 0) {				/* 半格线：只从中线画到一侧格边 */
    static const unsigned char side[4] = { 8, 1, 4, 2 };	/* ╴ ╵ ╶ ╷：左 上 右 下（名称里的方位 = 线所在的那半格） */
    d = side[(u - 0x2574) & 3];
  }
  if (d & 1)
    XDrawLine(display, vt_win, g, xm, ytop, xm, ym);
  if (d & 2)
    XDrawLine(display, vt_win, g, xm, ym, xm, ytop + h - 1);
  if (d & 8)
    XDrawLine(display, vt_win, g, x, ym, xm, ym);
  if (d & 4)
    XDrawLine(display, vt_win, g, xm, ym, x + w - 1, ym);
}


/**************************************************************************
 * Actually draws to the X window 
 * For X related speed-ups, this is a good place to fiddle.
 * The arrays displayed_text and displayed_rend contain what I 
 * believe is currently shown on the screen. The arrays in cScreen contain
 * what should be displayed. This routine can decide how to refresh the
 * screen. Calls in command.c decide when to screen_refresh.
 **************************************************************************/
void screen_refresh()
{
  /* extern int font_num; */
  char force_next,fn;
  int j,k,x1,y1,x,n,k0,xrow,x2,xrow2,k1;
#ifdef USE_XCOPYAREA
  int l,trow,trow2,count,j0;
#endif
  int rval, fore, back;
  unsigned long newgcm = 0;
  XGCValues newgcv;

  GC thisGC;
  int xcursor = 0;
  int xcursor2;			/* [KDE1 Revival 2026] 光标落在宽字符上时，它的第二格 */
  static int d_xcursor = 0;
  int outline = False;
#ifdef DEBUG
  check_text("screen_refresh");  
#endif


  /* Window is not visible at all, don't update */
  if(refresh_type == DONT_BOTHER)
    return;

  /* take care about the scrollbar, too (Matthias) */
  sbar_show(MyWinInfo.cheight+MyWinInfo.sline_top-1,MyWinInfo.offset,
	    MyWinInfo.offset + MyWinInfo.cheight -1);

   /* 光标旧位置标记为「必须重画」：RS_DIRTY 是真实属性不可能带的位（原实现用 255，位布局改动后
      那是合法属性值了） */
   if(d_xcursor < (MyWinInfo.cheight*(MyWinInfo.cwidth+1))) 
     displayed_rend[d_xcursor] = RS_DIRTY | DEFAULT_RSTYLE;

#ifdef USE_XCOPYAREA
  if((refresh_type != SLOW))
    {
      fprintf(stderr, "should not happen with kvt\n");
      /* scroll using bitblt whereever possible.  */
      /* a dirty approximation will ignore the rendition field here, and
       * fix it up later. */
      for(j=0;j<MyWinInfo.cheight;j++)
	displayed_text[j*(MyWinInfo.cwidth+1)+MyWinInfo.cwidth] = 0;  
      for(j=0;j<MyWinInfo.cheight;j++)
	{
	  xrow=(j+MyWinInfo.saved_lines-MyWinInfo.offset)*(MyWinInfo.cwidth+1);
	  xrow2 = j*(MyWinInfo.cwidth+1);
	  if(memcmp(&displayed_text[xrow2], &cScreen->text[xrow], (MyWinInfo.cwidth+1)*sizeof(KVT_CELL))!=0)
	    {
	      /* look for a similar line */
	      for(k=0;k<MyWinInfo.cheight;k++)
		{
		  xrow=(j+MyWinInfo.saved_lines-MyWinInfo.offset)*
		    (MyWinInfo.cwidth+1);
		  xrow2 = k*(MyWinInfo.cwidth+1);
		  
		  j0=j;
		  if(memcmp(&displayed_text[xrow2], &(cScreen->text[xrow]), (MyWinInfo.cwidth+1)*sizeof(KVT_CELL))==0)
		    {
		      trow = xrow + MyWinInfo.cwidth+1;
		      trow2 = xrow2 + MyWinInfo.cwidth+1;
		      count = 1;
		      j++;
		      while((j<MyWinInfo.cheight)&&
			    (memcmp(&displayed_text[trow2], &(cScreen->text[trow]), (MyWinInfo.cwidth+1)*sizeof(KVT_CELL))==0))
			{
			  trow += MyWinInfo.cwidth+1;
			  trow2 += MyWinInfo.cwidth+1;		      
			  count++;
			  j++;
			}
		      j--;
		      XCopyArea(display,vt_win,vt_win,gc,
				MARGIN,k*MyWinInfo.fheight+MARGIN,
				MyWinInfo.pwidth,
				count*MyWinInfo.fheight,
				MARGIN,j0*MyWinInfo.fheight+MARGIN);

		      /* Forward overlapping memcpy's are probably OK, 
		       * but backwards doesn't work on SunOS 4.1.3 */
		      k *=  (MyWinInfo.cwidth+1);
		      j0 *=  (MyWinInfo.cwidth+1);
		      if(k>j0)
			{
			  for(l = 0; l< count;l++)
			    {
			      memcpy(&displayed_text[j0], &displayed_text[k],
					     (MyWinInfo.cwidth+1)*sizeof(KVT_CELL));
			      memcpy(&displayed_rend[j0], &displayed_rend[k],
				     (MyWinInfo.cwidth+1)*RENDSIZE);
			      k += MyWinInfo.cwidth+1;
			      j0 += MyWinInfo.cwidth+1;
			    }
			}
		      else
			{
			  k += (count-1)*(MyWinInfo.cwidth+1);
			  j0 += (count-1)*(MyWinInfo.cwidth+1);
			  for(l = count-1; l>=0;l--)
			    {
			      memcpy(&displayed_text[j0], &displayed_text[k],
					     (MyWinInfo.cwidth+1)*sizeof(KVT_CELL));
			      memcpy(&displayed_rend[j0], &displayed_rend[k],
				     (MyWinInfo.cwidth+1)*RENDSIZE);
			      k -= MyWinInfo.cwidth+1;
			      j0 -= MyWinInfo.cwidth+1;
			    }
			}
		      k=MyWinInfo.cheight;
		    }
		}
	    }
	}
    }
#endif

  xcursor = (cScreen->row + MyWinInfo.saved_lines)*(MyWinInfo.cwidth+1) 
    + cScreen->col;
  /* [KDE1 Revival 2026] 光标落在宽字符上：两格一起标 RS_CURSOR。绘制按「属性相同的连续格」
     分段，只标第一格的话宽字符会被切成两个窄段，第二格的白底再盖掉半个字形 */
  xcursor2 = (cScreen->col + 1 < MyWinInfo.cwidth &&
	      kvt_is_wide_start(cScreen->text[xcursor])) ? xcursor + 1 : xcursor;
  if (cScreen->cursor_is_visible) /* Matthias */  
    {
      cScreen->rendition[xcursor] |= RS_CURSOR;
      cScreen->rendition[xcursor2] |= RS_CURSOR;
    }
  d_xcursor = (cScreen->row + MyWinInfo.offset);
  if(d_xcursor >= MyWinInfo.cheight)
    {
      d_xcursor = 0;
      cScreen->rendition[xcursor] &= ~RS_CURSOR;
      cScreen->rendition[xcursor2] &= ~RS_CURSOR;
    }
  d_xcursor = d_xcursor * (MyWinInfo.cwidth+1)  + cScreen->col;


  /* For a first cut, do it one character at a time */
  for(j=0;j<(MyWinInfo.cheight);j++)
    {
      xrow=(j+MyWinInfo.saved_lines-MyWinInfo.offset)*(MyWinInfo.cwidth+1);
      xrow2 = j*(MyWinInfo.cwidth+1);
      y1 = j*MyWinInfo.fheight + MARGIN + kvt_font_ascent;
      force_next = 0;
      for(k=0;k<MyWinInfo.cwidth;k++)
	{	
	  x=xrow+k;
	  x2 = xrow2+k;
	  fn = force_next;
	  force_next = 0;
	  /* replaced force_next with fn here to fix screen garbage. Mathias */ 
	  if(fn ||(displayed_text[x2]!=cScreen->text[x])||
	     (displayed_rend[x2]!=cScreen->rendition[x]))
	    {
	      if(displayed_rend[x2] & RS_BOLD)
		{
		  force_next = 1;
		}

	      rval = cScreen->rendition[x];
	      kvt_run_cells[0] = cScreen->text[x];
	      displayed_text[x2]= cScreen->text[x];
	      displayed_rend[x2]= cScreen->rendition[x];
	      x++;
	      k0=k+1;
	      k1 = k+2;
	      n=1;


	      while((k0<MyWinInfo.cwidth)&&
		    ((displayed_text[xrow2+k0]!=cScreen->text[x])||
		     (((k0+1)<MyWinInfo.cwidth)&&
		      (displayed_text[xrow2+k0+1]!= cScreen->text[x+1]))||
		     (cScreen->rendition[x] != displayed_rend[xrow2+k0]))&&
		    (cScreen->rendition[x]==rval))
		{
		  displayed_text[xrow2+k0]= cScreen->text[x];
		  displayed_rend[xrow2+k0++]= cScreen->rendition[x];
		  kvt_run_cells[n++] = cScreen->text[x++];
		  if(displayed_rend[x2++] & RS_BOLD)
		    {
		      force_next = 1;
		    }
		}

	      outline = False;
	      thisGC = gc;
	      
	      /* [KDE1 Revival 2026] 色号取自 9 位字段（布局见 screen.h） */
	      fore = ( rval >> RS_FG_SHIFT ) & RS_COLOR_MASK;
	      back = ( rval >> RS_BG_SHIFT ) & RS_COLOR_MASK;
	      
	      rval = rval & RS_FLAG_MASK;
	      if(rval != 0)
		{
		  if((rval & RS_RVID)&&(rval & RS_SELECTED))
		    {
		      rval &= ~RS_RVID;
		      rval &= ~RS_SELECTED;
		    }
		  
		  if((!focus)&&(rval & RS_CURSOR))
		    {
		      outline = True;
		      rval &= ~RS_CURSOR;
		    }

		  if((rval & RS_CURSOR)&&(rval &(RS_RVID|RS_SELECTED)))
		    {
		      rval &= ~RS_CURSOR;
		      rval &= ~RS_RVID;
		      rval &= ~RS_SELECTED;
		    }

		  if (rval & (RS_RVID | RS_SELECTED | RS_CURSOR)) 
		    thisGC = rvgc;

		  /* [KDE1 Revival 2026] 字符集替换只动每格的低 16 位（只对 ASCII 生效）。
		     [2026-11-30] 图形字符集（DEC 特殊图形）换成 Unicode 等价字符（kvt_shown_cp）：1999 年是把
		     0x5f–0x7e 折到 0x00–0x1f 去索引专门的图形字体，Xft 字体里这些码位没有字形，画出来全是
		     缺字符方框——ncurses 类全屏程序的框线因此全坏 */
		  if (rval & (RS_GBFONT | RS_GRFONT)) {
		      for (x = 0; x < n; x++)
			kvt_run_cells[x] = (kvt_run_cells[x] & 0xFFFF0000u) | kvt_shown_cp(rval, kvt_run_cells[x]);
		  }
		}
#ifdef COLOR
	      
	      if (rval & (RS_RVID | RS_SELECTED | RS_CURSOR)) {
		switch (color_type){
		case COLOR_TYPE_Linux:
		  /* [KDE1 Revival 2026] 亮色变体只对 ANSI 8 色（2–9）存在；调色板色保持原色 */
		  if (rval & RS_BOLD)
		    newgcv.foreground = pixel_colors[(back >= 2 && back <= 9) ? back+8 : (back == 1 ? 0 : back)];
		  else 
		    newgcv.foreground = pixel_colors[back];
		  newgcv.background = pixel_colors[fore];
		  break;
		case COLOR_TYPE_ANSI:
		  newgcv.foreground = pixel_colors[back];
		  newgcv.background = pixel_colors[fore];
		  break;
		default: /* COLOR_TYPE_DEFAULT */
		  newgcv.foreground = pixel_colors[back];
		  newgcv.background = pixel_colors[(fore >= 3 && fore <= 9) ? fore+8 : fore];
		  break;
		}
		  
	      } else {

		switch (color_type){
		case COLOR_TYPE_Linux:
		  if (rval & RS_BOLD){
		    if (fore >= 18) {
		      newgcv.foreground = pixel_colors[fore];
		    } else if (fore >= 10) {
		      /* [KDE1 Revival 2026] 10–17 已是 ANSI 亮色（SGR 90–97），没有再亮一档的变体：
			 原实现落到 pixel_colors[fore+8]（18–25 号调色板槽），这些槽只在真正用到
			 256 色时才分配，未分配时像素值 0——粗体亮色文字画成像素 0（通常是黑） */
		      newgcv.foreground = pixel_colors[fore];
		    } else if (fore >= 2) {
		      newgcv.foreground = pixel_colors[fore+8];
		    } else {
		      newgcv.foreground = pixel_colors[STD_BOLD_COLOR];
		    }
		  } else {
		    newgcv.foreground = pixel_colors[fore];
		  }
		  newgcv.background = pixel_colors[back];
		  break;
		case COLOR_TYPE_ANSI:
		  newgcv.foreground = pixel_colors[fore];
		  newgcv.background = pixel_colors[back];
		  break;
		default: /* COLOR_TYPE_DEFAULT */
		  newgcv.foreground = pixel_colors[(fore >= 3 && fore <= 9) ? fore+8 : fore];
		  newgcv.background = pixel_colors[back];
		  break;
		}
	      }

	      newgcm = GCBackground | GCForeground;
	      XChangeGC(display,thisGC,newgcm,&newgcv);
#endif
	      x1 = k*MyWinInfo.fwidth + MARGIN;
	      
	      /* [KDE1 Revival 2026] 文本绘制（Xft 统一字体模型，见 xsetup.c 顶部说明）。
	         屏幕缓冲一字符一格（KVT_CELL）：连续同属性的格聚成一段；整段背景一次画满
	         （n × 列宽，保持网格对齐）；字形逐格定位——ASCII 并成一片紧排（等宽字体的步进 =
	         列宽），宽字符画在它两格的起点上，其余窄字符各画在自己的格子起点上（字体由
	         kvt_xft_narrow_font 选，比格子宽的字形裁进格子）。这样无论 CJK 回退字体的字形宽一点
	         还是窄一点，后面的字符都不会偏离网格；制表符与方块元素不用字体，由 kvt_draw_box 画。
	         · 统一模型（缺省）：全部文本经 Xft，颜色取像素缓存，粗体用真正的粗体
	           字体（fontconfig 找不到同族粗体时回退双画加粗）
	         · 核心字体路径（-vt_font 显式指定）：ASCII 段用 XDrawImageString 画核心
	           字体，含非 ASCII 的段仍经 Xft */
	      {
		  XftColor *xfg = 0, *xbg = 0;
		  XftColor kvt_cfg, kvt_cbg;
		  XGCValues ugcv;
		  int has_mb = 0, i0, len8;
		  for (x = 0; x < n; x++) {
		    if (KVT_BASE(kvt_run_cells[x]) >= 0x80 || KVT_COMB(kvt_run_cells[x])) { has_mb = 1; break; }
		  }
		  if (kvt_xft_ready() && (!kvt_core_font_forced || has_mb)) {
		      /* 从画笔读回本段的前后景像素（Xlib 本地读取，无往返），按像素值取缓存 */
		      XGetGCValues(display, thisGC, GCForeground | GCBackground, &ugcv);
		      /* 写出参数：缓存按需增长，不返回会被 realloc 弄悬空的指针 */
		      if (kvt_xft_color(ugcv.foreground, &kvt_cfg) && kvt_xft_color(ugcv.background, &kvt_cbg)) {
			  xfg = &kvt_cfg;
			  xbg = &kvt_cbg;
		      }
		  }
		  if (xfg && xbg) {
		      int want_bold = (rval & RS_BOLD) && color_type != COLOR_TYPE_Linux;
		      XftFont *xf = kvt_xft_font_for(rval);	/* RS_BOLD → 粗体变体（没有则仍是常规体） */
		      int real_bold = xf != kvt_xftfont;		/* 真的拿到了粗体变体 */
		      int grid_right = MARGIN + MyWinInfo.cwidth * MyWinInfo.fwidth;
		      XftDrawRect(kvt_xftdraw, xbg, x1,
				  y1 - kvt_font_ascent,
				  n*MyWinInfo.fwidth, MyWinInfo.fheight);
		      /* [2026-11-30] 逐格绘制（缘由见本文件 kvt_draw_box 上方）。伪代码：
		         · 宽字符第二格 → 跳过（已随第一格画过）
		         · 制表符 / 方块元素 → kvt_draw_box
		         · 宽字符 → 换成含 CJK 字形的字体，画在它两格的起点上（两格同在本段才并成一片）
		         · ASCII 且没附着零宽字符 → 与后面连续的同类并成一片紧排
		         · 其余窄字符 → 一格一片，字体与步进由 kvt_xft_narrow_font 给出
		         片的右缘超出网格右缘 → 收到网格右缘；字形步进比片宽 → 裁进片内 */
		      for (i0 = 0; i0 < n; ) {
			  unsigned int u = KVT_BASE(kvt_run_cells[i0]);
			  int gx = x1 + i0*MyWinInfo.fwidth;
			  int ncell, adv, gw, clip = 0;
			  XftFont *pf;
			  XRectangle rc;
			  if (kvt_is_cont(kvt_run_cells[i0])) {
			      i0++;
			      continue;
			  }
			  if (kvt_is_box(u)) {
			      kvt_draw_box(u, gx, y1 - kvt_font_ascent, thisGC);
			      i0++;
			      continue;
			  }
			  if (kvt_is_wide_start(kvt_run_cells[i0])) {
			      ncell = (i0 + 1 < n && kvt_is_cont(kvt_run_cells[i0 + 1])) ? 2 : 1;
			      pf = kvt_xft_mbfont(xf);	/* 字体不含 CJK 字形时换成等宽 CJK 字体 */
			      adv = 2*MyWinInfo.fwidth;
			  } else if (u < 0x80 && !KVT_COMB(kvt_run_cells[i0])) {
			      ncell = 1;
			      while (i0 + ncell < n && !kvt_is_wide_start(kvt_run_cells[i0 + ncell]) &&
				     KVT_BASE(kvt_run_cells[i0 + ncell]) < 0x80 && !KVT_COMB(kvt_run_cells[i0 + ncell]))
				ncell++;
			      pf = xf;
			      adv = MyWinInfo.fwidth;
			  } else {
			      ncell = 1;
			      pf = kvt_xft_narrow_font(xf, u, &adv);
			  }
			  gw = ncell*MyWinInfo.fwidth;
			  if (gx + gw > grid_right)
			      gw = grid_right - gx;
			  len8 = kvt_cells_utf8(&kvt_run_cells[i0], ncell, kvt_run_utf8);
			  if (len8 > 0) {
			      /* 字形步进比片宽，或者这一片贴着网格右缘（加粗双画多出的 1 像素、字形的出格部分
			         都不能再往右出网格）：裁在自己的格子范围内 */
			      if (adv > gw || gx + ncell*MyWinInfo.fwidth >= grid_right) {
				  rc.x = gx; rc.y = 0; rc.width = gw; rc.height = 32767;
				  clip = 1;
			      }
			      if (clip)
				  XftDrawSetClipRectangles(kvt_xftdraw, 0, 0, &rc, 1);
			      XftDrawStringUtf8(kvt_xftdraw, xfg, pf, gx, y1, kvt_run_utf8, len8);
			      if (want_bold && !(real_bold && pf == xf))	/* 用的不是真正的粗体变体：双画近似加粗 */
				XftDrawStringUtf8(kvt_xftdraw, xfg, pf, gx + 1, y1, kvt_run_utf8, len8);
			      if (clip)
				  XftDrawSetClip(kvt_xftdraw, None);	/* 撤销裁剪 */
			  }
			  i0 += ncell;
		      }
		  } else {
		      len8 = kvt_cells_utf8(kvt_run_cells, n, kvt_run_utf8);
		      XDrawImageString(display,vt_win,thisGC,x1,y1,(char *)kvt_run_utf8,len8);
		      if (rval & RS_BOLD && color_type != COLOR_TYPE_Linux)
			XDrawString(display,vt_win,thisGC,x1+1,y1,(char *)kvt_run_utf8,len8);
		  }
	      }
	      if(rval != 0) {
		  
		/* On the smallest font, underline overwrites the next row */
		if ((rval & RS_ULINE)&&(kvt_font_descent > 1))
		  XDrawLine(display,vt_win,thisGC,x1,y1+1,
			    x1+n*MyWinInfo.fwidth-1,y1+1);
	      }
#ifdef COLOR
	      if(newgcm != 0)
		{
		  if(thisGC == rvgc)
		    {
		      newgcv.foreground = pixel_colors[1];
		      newgcv.background = pixel_colors[0];
		    }
		  else
		    {
		      newgcv.foreground = pixel_colors[0];
		      newgcv.background = pixel_colors[1];
		    }
		  XChangeGC(display,thisGC,newgcm,&newgcv);
		  newgcm = 0;
		}
#endif
	      if(outline)
		{
		  XDrawRectangle(display,vt_win,thisGC,x1,
				 y1-kvt_font_ascent,
				 MyWinInfo.fwidth-1,MyWinInfo.fheight-1);
		}
	      if(k0-1>k)k=k0-1;
	    }
	}
    }
  if (cScreen->cursor_is_visible)  /* Matthias */
    {
      cScreen->rendition[xcursor] &= ~RS_CURSOR;
      cScreen->rendition[xcursor2] &= ~RS_CURSOR;	/* [KDE1 Revival 2026] 宽字符的第二格一并撤标 */
    }
}

/**************************************************************************
 * If value == 1, sets a new tab stop at the current location
 * If value == 0, cleats any tab stops at the current location
 * If value == -1, clears all tabs
 *************************************************************************/
void scr_set_tab(int value)
{
  int i;

#ifdef DEBUG
  check_text("set_tab");  
#endif

  if(value < 0)
    {
      for(i=0;i<MyWinInfo.cwidth;i++)
	tabs[i] = 0;
    }
  else
    {
      if(cScreen->col < MyWinInfo.cwidth)
	{
	  tabs[cScreen->col] = value;
	}
    }
}

/***************************************************************************
 * Does some simple checking about the integrity of the screen data structures
 ***************************************************************************/
#ifdef DEBUG
void check_text(char *a)
{
  int i;
  static char *previous = "a";

  fprintf(stderr,"%s\n",a);
  for(i=0; i< (MyWinInfo.cheight + MyWinInfo.saved_lines);i++)
    if(cScreen->text[i*(MyWinInfo.cwidth+1)+MyWinInfo.cwidth] != 0)
      {
	fprintf(stderr,"%s: %s Help! violation on row %d\n",a,previous,i);
	exit(0);
      }
  check_all_mem("check_text",a);
  previous = a;


  
}
#endif


/******************************************************************************
 * Toggle reverse video settings 
 *****************************************************************************/
void scr_rev_vid(int mode)
{
  static int current = LOW;
  GC t;
#ifdef DEBUG
  check_text("rev_vid");  
#endif

  if(current == mode)
    return;
  else
    {
      /* switch modes */
      t = rvgc;
      rvgc = gc;
      gc = t;
      if(mode == HIGH)
	XSetWindowBackground(display,vt_win,foreground);
      else
	XSetWindowBackground(display,vt_win,background);
      XClearWindow(display,vt_win);

      scr_refresh(0,0,MyWinInfo.pwidth,MyWinInfo.pheight);
    }
  current = mode;
}

/***************************************************************************
 * Free a color. [bmg]
 **************************************************************************/
void free_color(int color)
{
  XFreeColors(display, colormap, &pixel_colors[color], 1, 0);
    colors_loaded[color] = 0;
}

/* [KDE1 Revival 2026] xterm 256 色调色板。
 * ┌─ What : ① 取调色板某号的 RGB；② 调色板号 → 颜色表下标；③ 真彩色按「最接近的调色板号」
 * │          归并；④ 调色板项的色名（#rrggbb，按需生成，返回常驻指针）。
 * │ Why  : kvt 的颜色按单元存在属性字里，但表里只有 ANSI 16 色。现代命令行程序
 * │         （ls --color 的 256 色主题、vim/htop/mc 配色）普遍发 ESC[38;5;Nm（调色板）
 * │         与 ESC[38;2;R;G;Bm（真彩色）。调色板色直接入表；真彩色在属性字里放不下
 * │         24 位，按最接近的调色板色显示——256 色终端面对真彩色程序的标准退化方式。
 * │ Who  : command.c 的 SGR 处理。
 * │ When : 收到带扩展颜色的 SGR 时（①③③每次调用现算；④首次调用后常驻）。
 * │ Where: 调色板号 < 16 即 ANSI 16 色 → 表下标 2 + 号；号 ≥ 16 → 表下标 18 + 号 - 16。
 * │ How  : 调色板定义与 xterm 一致：
 * │           0–15    ANSI 16 色标准值（只用于算距离；显示用用户配置的 2–17 项）
 * │           16–231  6×6×6 色立方体，分量取 {0,0x5f,0x87,0xaf,0xd7,0xff}
 * │           232–255 灰阶，8 + 10×(号-232)
 * │         最近色：256 号逐个算 RGB 平方距离取最小（256 次整数乘加，可忽略）。
 * └────────────────────────────────────────────────────────────────────────── */
static const unsigned char kvt_ansi16_rgb[16][3] = {
  {0,0,0},{128,0,0},{0,128,0},{128,128,0},{0,0,128},{128,0,128},{0,128,128},{192,192,192},
  {128,128,128},{255,0,0},{0,255,0},{255,255,0},{0,0,255},{255,0,255},{0,255,255},{255,255,255}
};
static const int kvt_cube_level[6] = {0,0x5f,0x87,0xaf,0xd7,0xff};

static void kvt_palette_rgb(int n, int *r, int *g, int *b)
{
  int i;
  if (n < 16)
    {
      *r = kvt_ansi16_rgb[n][0]; *g = kvt_ansi16_rgb[n][1]; *b = kvt_ansi16_rgb[n][2];
      return;
    }
  if (n < 232)
    {
      i = n - 16;
      *r = kvt_cube_level[i / 36]; *g = kvt_cube_level[(i / 6) % 6]; *b = kvt_cube_level[i % 6];
      return;
    }
  *r = *g = *b = 8 + 10 * (n - 232);
}

int scr_color_index(int palette)
{
  if (palette < 0)
    palette = 0;
  if (palette > 255)
    palette = 255;
  return palette < 16 ? 2 + palette : 18 + palette - 16;
}

int scr_nearest_color(int r, int g, int b)
{
  int n, pr, pg, pb, d, best = 0, bestd = 0x7fffffff;
  if (r < 0) r = 0; if (r > 255) r = 255;
  if (g < 0) g = 0; if (g > 255) g = 255;
  if (b < 0) b = 0; if (b > 255) b = 255;
  for (n = 0; n < 256; n++)
    {
      kvt_palette_rgb(n, &pr, &pg, &pb);
      d = (r - pr) * (r - pr) + (g - pg) * (g - pg) + (b - pb) * (b - pb);
      if (d < bestd)
	{
	  bestd = d;
	  best = n;
	}
    }
  return best;
}

static const char *kvt_palette_name(int index)
{
  static char names[240][8];
  static int inited = 0;
  int i, r, g, b;
  if (!inited)
    {
      for (i = 0; i < 240; i++)
	{
	  kvt_palette_rgb(i + 16, &r, &g, &b);
	  sprintf(names[i], "#%02x%02x%02x", r, g, b);
	}
      inited = 1;
    }
  return names[index - 18];
}

/* 颜色表某一项的色名。调色板项（≥ 18）与颜色类型无关；ANSI 颜色类型的表只到 9 项，
 * 它的「亮色」10–17 借用默认表的亮色 */
static const char *kvt_color_name(int color)
{
  if (color >= 18)
    return kvt_palette_name(color);
  if (color >= 10 && color_type == COLOR_TYPE_ANSI)
    return default_color_names[color];
  return color_names[color];
}

/***************************************************************************
 * Allocate a color. [bmg]
 **************************************************************************/
int alloc_color(int color)
{
  XColor new_color;
  const char *name = kvt_color_name(color);

  if (XParseColor(display, colormap, name, &new_color) == 0) {
    if (color < 18)		/* 调色板项分配失败只保持原色，不报错刷屏 */
      error("invalid color %s", name);
    return(0);
  } else if (XAllocColor(display, colormap, &new_color) == 0) {
    if (color < 18)
      error("can't allocate color %s", name);
    return(0);
  } else {
    pixel_colors[color] = new_color.pixel;
    colors_loaded[color] = 1;
    return(1);
  }
}

/* [KDE1 Revival 2026] 设置前景/背景色号（颜色表下标，布局见 screen.h）。
 * 伪代码：
 *   色号非法（越界；「默认背景」不能当前景，「默认前景」不能当背景）→ 返回
 *   该色尚未分配 → 分配；失败则返回（保持原色）
 *   把色号写进 rstyle 的对应字段
 *   选的是 ANSI 8 色且当前颜色类型带亮色表 → 顺带把它的亮色变体也分配好
 *   （绘制时「粗体/反显 = 亮色」要用到，原实现同样在这里预分配）。
 * 原实现 scr_fore_color/scr_back_color 以 SGR 码为参数、只认 30–47，并用 8 位字段拼位；
 * 现在由 command.c 先把 SGR 码（含 90–107、38/48;5;N、38/48;2;R;G;B）解析成色号再调这里。 */
static int kvt_color_ready(int index)
{
  if (index < 0 || index >= KVT_NCOLORS)
    return 0;
  if (!colors_loaded[index] && !alloc_color(index))
    return 0;
  return 1;
}

static void kvt_alloc_bright(int index)
{
  if (index >= 2 && index <= 9 && color_type != COLOR_TYPE_ANSI &&
      !colors_loaded[index + 8])
    alloc_color(index + 8);
}

void scr_set_fg(int index)
{
  if (index == 1 || !kvt_color_ready(index))
    return;
  fore_color = index;
  rstyle = (rstyle & ~RS_FG_MASK) | (index << RS_FG_SHIFT);
  kvt_alloc_bright(index);
}

void scr_set_bg(int index)
{
  if (index < 1 || !kvt_color_ready(index))
    return;
  back_color = index;
  rstyle = (rstyle & ~RS_BG_MASK) | (index << RS_BG_SHIFT);
  kvt_alloc_bright(index);
}

/***************************************************************************
 * Report mouse event to application
 **************************************************************************/
#define ButtonNumber(x) ((x) == AnyButton ? 3 : ((x) - Button1))
#define KeyState(x) ((((x)&(ShiftMask|ControlMask))+(((x)&Mod1Mask)?2:0))<<2)

void mouse_report (XButtonEvent * ev, int release)
{
   int y = (ev->y - MARGIN)/MyWinInfo.fheight;
   int x = (ev->x - MARGIN)/MyWinInfo.fwidth;
   /* [KDE1 Revival 2026] SGR 鼠标编码（程序以 ESC[?1006h 开启）：ESC[<b;x;yM（按下）/
    * ESC[<b;x;ym（松开）。b 的低 2 位是 0 起的按键号，位 2/3/4（4/8/16）是 Shift/Alt/Ctrl——
    * 与下面 X10 编码的首字节减 32 是同一个数；滚轮上/下是 64/65。坐标是 1 起的十进制，
    * 不像 X10 那样受单字节上限 223 的限制。 */
   int code = ButtonNumber (ev->button) + KeyState (ev->state);
   if (ev->button == Button4)
     code = 64 + KeyState (ev->state);
   else if (ev->button == Button5)
     code = 65 + KeyState (ev->state);
   if (kvt_sgr_mouse ())
     {
       cprintf ("\033[<%d;%d;%d%c", code, x + 1, y + 1, release ? 'm' : 'M');
       return;
     }
   cprintf ("\033[M%c%c%c",
              ((release > 0) ? '#' : (040 + code)),
              (041 + x),
              (041 + y));
}

/****************************************************************************
 * Say whether this window is currently in focus
 ***************************************************************************/
int scr_has_focus()
{
   return focus;
}
