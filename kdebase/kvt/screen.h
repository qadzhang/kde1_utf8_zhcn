
/*
 * This module is all new by Robert Nation
 * (nation@rocket.sanders.lockheed.com).
 *
 * As usual, the author accepts no responsibility for anything, nor does
 * he guarantee anything whatsoever.
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef SCREEN_H
#define SCREEN_H

#if defined(__GNUC__) || defined(__STRICT_ANSI__)
#define  inline  /*nothing*/
#endif /*__GNUC__*/

#ifndef COLOR
#define COLOR
#endif

typedef struct _win_info
{
  /* window width and height in pixels */
  int pwidth,pheight;
  /* window width and height in characters */
  int cwidth, cheight;
  /* font width and height in pixels */
  int fwidth, fheight;
  /* total lines to save in scroll-back buffer */
  int saved_lines;
  /* how far back we are in the scroll back buffer */
  int offset;
  /* high water mark of saved scrolled lines */
  int sline_top;
} WindowInfo;

/* [KDE1 Revival 2026] 屏幕缓冲的单元格（布局见 struct screen 的 text 字段说明） */
typedef unsigned int KVT_CELL;
#define KVT_WIDE_CONT   0xFFFFu		/* 宽字符第二格的低 16 位：非字符码位，永不绘制 */
#define KVT_BASE(c)     ((unsigned short)((c) & 0xFFFFu))
#define KVT_COMB(c)     ((unsigned short)((c) >> 16))

typedef struct _screen_info
{
  /* All text including the scroll back buffer.
   * each line is a fixed length == cwidth+1
   * last character is 0 for non-wrapped lines,
   * 1 otherwise */
  /* [KDE1 Revival 2026] 屏幕缓冲的一个单元格（32 位）：
   *   低 16 位  该格字符的 UTF-16 码元。宽字符（汉字、全角符号、表情：占两格）的第一格存码元，
   *             第二格存 KVT_WIDE_CONT；超出基本平面的字符（4 字节 UTF-8 的表情等）本身就是
   *             一对 UTF-16 代理项，各占一格，不需要哨兵。
   *   高 16 位  附着在这个字符上的一个零宽字符（重音符、日文浊点、变体选择符…；0 = 没有）。
   *             它们不占列，但必须存下来：否则 NFD 形式的文本（macOS 的文件名惯用）复制出来
   *             就缺了重音符号。
   * 原实现是「一个字节一格」：一个汉字占 3 格，80 列的终端一行只放得下 26 个汉字，
   * less / vim / cat 看中文时全部提前折行，光标按列定位也对不上（光标位置探针实测：
   * 打印 2 个汉字后光标在第 7 列而不是第 5 列）。现在每格是一列，汉字占 2 格，
   * 与 wcwidth 和全屏程序的列算法一致。 */
  KVT_CELL *text;
  /* renditions, using flags defined later */
#ifdef COLOR
  unsigned int *rendition;
#else
  unsigned char *rendition;
#endif
  /* cursor position */
  int row,col;
  /* top and bottom scroll margins */
  int tmargin,bmargin;
  /* origin mode flag */
  int decom;
  /* auto-wrap flag */
  int wrap;
  /* need to wrap for next char? */
  int wrap_next;
  /* insert mode (vs. replace mode) */
  int insert;
  /* character set number (0,1) */
  int charset;
  int cursor_is_visible;		/* cursor visible? (Matthias)*/
} ScreenInfo;

#define NSCREENS 2

/* Screen refresh methods */
#define DONT_BOTHER 2     /* Window not visible at all! */
#define SLOW 1           /* No Bitblt */
#define FAST 0

/*  flags for scr_move()
 */
#define COL_RELATIVE	1	/* column movement is relative */
#define ROW_RELATIVE	2	/* row movement is relative */

/*  arguments to the screen delete functions
 */
#define END	0
#define START	1
#define ENTIRE	2

/* modes for scr_insert_delete_lines()
 */
#define INSERT -1
#define DELETE 1

/* modes for scr_move_up_down
 */
#define UP 1
#define DOWN -1

/*  rendition style flags.
 */
#define RS_NONE		0	/* Normal */
#define RS_BOLD		1	/* Bold face */
#define RS_ULINE	2	/* underline */
#define RS_CURSOR	4	/* cursor location */
#define RS_RVID		8	/* reverse video */
#define RS_GBFONT      16       /* UK character set */
#define RS_GRFONT      32       /* graphics character set */
#define RS_SELECTED    64       /* graphics character set */

/* [KDE1 Revival 2026] 显示属性字（RENDITION，32 位）的位布局。颜色本来就是按单元保存在
 * 属性字里的，只是 1999 年各给 8 位（前景 8–15、背景 16–23，色号 ≤ 17），容不下 xterm
 * 的 256 色调色板。新布局：
 *   位 0–6    属性标志（上面 7 个 RS_ 位）
 *   位 7–15   前景色号（9 位）
 *   位 16–24  背景色号（9 位）
 *   位 25     RS_DIRTY——只出现在 displayed_rend 里，标记「屏上这一格必须重画」；
 *             真实属性永远不会带它
 * 色号含义见 screen.c 的颜色表：0/1 = 默认前景/背景，2–17 = ANSI 8 色及其亮色，
 * 18–257 = xterm 256 色调色板的 16–255 号（调色板 0–15 即前面的 ANSI 16 色）。
 * DEFAULT_RSTYLE = (1 << 16) 恰好就是「前景 0 + 背景 1」，新布局下含义不变。 */
#define RS_FLAG_MASK   0x0000007fu
#define RS_FG_SHIFT    7
#define RS_BG_SHIFT    16
#define RS_COLOR_MASK  0x000001ffu
#define RS_FG_MASK     (RS_COLOR_MASK << RS_FG_SHIFT)
#define RS_BG_MASK     (RS_COLOR_MASK << RS_BG_SHIFT)
#define RS_DIRTY       0x02000000u
#define KVT_NCOLORS    258

/* Cursor on/off statuses 
 */
#define ON 1
#define OFF 0

#define SEL_SET 1


/* [KDE1 Revival 2026] 屏幕缓冲的单元格（布局见 struct screen 的 text 字段说明） */
typedef unsigned int KVT_CELL;
#define KVT_WIDE_CONT   0xFFFFu		/* 宽字符第二格的低 16 位：非字符码位，永不绘制 */
#define KVT_BASE(c)     ((unsigned short)((c) & 0xFFFFu))
#define KVT_COMB(c)     ((unsigned short)((c) >> 16))

/* [KDE1 Revival 2026] 屏幕缓冲的单元格（布局见 struct screen 的 text 字段说明） */
typedef unsigned int KVT_CELL;
#define KVT_WIDE_CONT   0xFFFFu		/* 宽字符第二格的低 16 位：非字符码位，永不绘制 */
#define KVT_BASE(c)     ((unsigned short)((c) & 0xFFFFu))
#define KVT_COMB(c)     ((unsigned short)((c) >> 16))
#define SEL_CLR 0

#define SELDIR_POS 1
#define SELDIR_NEG -1

#define SELECTION_CLEAR 0
#define SELECTION_BEGIN 1
#define SELECTION_INIT 2
#define SELECTION_ONGOING 3
#define SELECTION_COMPLETE 4

/* Multiselect. bmg */
#define SELECTION_MODE_CHAR 0
#define SELECTION_MODE_WORD 1
#define SELECTION_MODE_LINE 2

#define SELECT_WORD_START 0
#define SELECT_WORD_EXPAND 1

/* support of Linux-Color-Model */

#define COLOR_TYPE_ANSI 0
#define COLOR_TYPE_Linux 1
#define COLOR_TYPE_DEFAULT 2

void screen_init(void);
void scrn_reset(void);
void scr_power_on(void);
void set_charclass(const char *s);
void init_color_mode(int mode);
void set_color_mode(int mode);
int get_color_mode(void);
void scr_cursor_visible (int); /* Matthias */ 
void scr_backspace(void);
void scr_change_screen(int);
void scr_change_rendition(int,int);
void scr_set_fg(int index);	/* 前景色号（颜色表下标，见 RS_FG_SHIFT 说明） */
void scr_set_bg(int index);	/* 背景色号 */
int scr_color_index(int palette);	/* xterm 调色板号 0–255 → 颜色表下标 */
int scr_nearest_color(int r,int g,int b);	/* RGB → 最接近的调色板号（0–255） */
void scr_get_size(int *,int *);
void scr_focus(int);
inline void scr_add_character(int c);
void scr_add_lines(unsigned char *c,int nl_count,int n);
void scr_utf8_flush(void);	/* 控制字符打断半个多字节字符时，把它作废成 U+FFFD（command.c 调用） */
void scr_utf8_flush(void);	/* 控制字符打断半个多字节字符时，把它作废成 U+FFFD（command.c 调用） */
void scr_utf8_flush(void);	/* 控制字符打断半个多字节字符时，把它作废成 U+FFFD（command.c 调用） */
void scr_move(int,int,int);
void scr_index(int);
void scr_save_cursor(void);
void scr_restore_cursor(void);
void scr_erase_line(int);
void scr_erase_char(int n);
void scr_erase_screen(int);
void scr_insert_delete_lines(int,int);
void scr_insert_delete_characters(int,int);
void scr_set_margins(int,int);
void scr_set_wrap(int);
void scr_set_decom(int);
void scr_set_insert(int);
void scr_move_to(int);
void scr_move_up_down(int);
void scr_make_selection(int);
void scr_copy_selection(void);
extern int kvt_bracketed_paste(void);
extern int kvt_sgr_mouse(void);
void scr_paste_selection();
void scr_clear_selection(void);
void scr_extend_selection(int,int);
void scr_start_selection(unsigned int, int, int); /* arguments changed. bmg */
void scr_report_position(void);
void scr_refresh(int,int,int,int);
void scr_set_charset(int set,unsigned char a);
void scr_choose_charset(int set);
void screen_refresh(void);
inline void check_selection(int row, int col);
void scr_secure(void);
void set_font_style(void);
int  screen_scroll(int row1,int row2,int count);
void scr_set_tab(int value);
void scr_E(void);
void scr_rev_vid(int mode);
void mouse_report(XButtonEvent *ev, int release);
int scr_has_focus(); /* Leon, needed for clipboard */
#endif /* SCREEN_H */
