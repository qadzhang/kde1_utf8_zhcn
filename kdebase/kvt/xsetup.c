/*  Copyright 1992 John Bovey, University of Kent at Canterbury.
 *
 *  You can do what you like with this source code as long as
 *  you don't try to make money out of it and you include an
 *  unaltered copy of this message (including the copyright).
 */
/*
 * This module has heavily modifiedby R. Nation
 * (nation@rocket.sanders.lockheed.com).
 * No additional restrictions are applied
 *
 * Additional modifications by Garrett D'Amore (garrett@netcom.com).
 * No additional restrictions are applied.
 *
 * As usual, the author accepts no responsibility for anything, nor does
 * he guarantee anything whatsoever.
 */

/* LICENSE changed: all authors including but not limited to John Bovey
 * aggreed to distribute their code under the terms of the GPL
 */


//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11] kvt：Xft 统一字体模型（惰性初始化、单元格度量、像素色缓存）
//   [2026-11-28] kvt：对外终端类型首选 xterm-256color（配合 256 色与 xterm 键序）；像素色缓存改为按需增长

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h> /* DF : for strcasecmp */
#include <string.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>

#include "rxvt.h"
#include "command.h"
#include "xsetup.h"
/* [KDE1 Revival 2026] kvt Xft 统一字体模型（路线乙）：
   What : 终端的全部文本（ASCII 与 UTF-8 多字节）统一经 Xft/fontconfig 绘制，
          网格单元的度量（列宽、行高、基线）取自同一个 Xft 字体。
   Why  : Qt1 的 QFont::handle() 恒返回核心 X 字体 id，kvt 据此拿字体画 ASCII；
          TQt3 启用 Xft 后 handle() 对 Xft 字体恒返回 0——于是「字体...」对话框选的
          字体、配置里的 defaultFont 全都不生效，终端永远退回 1999 年的点阵字体
          （6x13 一族），中文则另开一个「按点阵行高对齐」的等宽 Xft 字体凑合显示。
          把字体来源改为「TQt 字体 → 同族的 Xft 字体」后，设置即时生效、中西文同一
          套字体体系、抗锯齿渲染，与桌面上其它 TQt 程序一致。
   Who  : kvt_reinit_fonts()（main.C）负责按六档字号填充 kvt_xft_fonts[]；
          LoadNewFont()/extract_fonts_and_geometry() 选定当前档并重算单元度量；
          screen.c 的 scr_refresh() 绘制时取 kvt_xftfont 与 kvt_xft_color()。
   When : 启动、「字体...」选字体、字号菜单切换时。
   Where: 本文件 + main.C + screen.c。
   How  : 伪代码——
            选定字号 num：kvt_xftfont = kvt_xft_fonts[num]（可能为空）
            单元度量：行高 = ascent+descent；列宽 = 量一个 "M" 的步进
                      （与逐段紧排绘制时 Xft 实际使用的步进同源）
            兜底：用户用 -vt_font 显式指定核心字体 → 保持 1999 年核心字体渲染，
                  多字节仍走 Xft（按点阵行高对齐，即原路线乙行为）；
                  由 TQt 字体派生不出 Xft 字体 → 同样退回核心字体路径 */
#include <X11/Xft/Xft.h>

XftFont *kvt_xftfont = 0;			/* 当前档的 Xft 字体（也是 ASCII 的绘制字体） */
XftDraw *kvt_xftdraw = 0;			/* 绑定 vt_win 的 Xft 绘制目标 */
XftFont *kvt_xft_fonts[NUM_FONTS];		/* 六档字号：由 TQt 字体派生，main.C 填充 */
int kvt_core_font_forced = 0;			/* -vt_font 显式指定核心字体：不启用 Xft 统一模型 */
int kvt_font_ascent = 8, kvt_font_descent = 2;	/* 当前单元的基线上移量/下沉量 */
int kvt_xft_ready(void);	/* 以下函数实现见本文件尾部（依赖前部声明的全局量） */
void kvt_xft_pick_font(void);
void kvt_cell_metrics(int *fwidth, int *fheight);
void kvt_xft_color_reset(void);
XftFont *kvt_xft_mbfont(XftFont *base);
int kvt_xft_is_mono(Display *d, XftFont *f);
int kvt_xft_color(unsigned long pixel, XftColor *out);	/* 像素值 → 缓存的 XftColor（写出参数；成功返回 1） */
XftFont *kvt_xft_font_for(int rendition);	/* 按显示属性取常规/粗体 Xft 字体 */
#include "screen.h"
#include "sbar.h"
#include "debug.h"
#include "kvt_version.h"

#include <config.h>

#ifdef HAVE_NCURSES_H
/* #include <ncurses.h> */
#else
/* #include <curses.h> */
#endif
#ifdef HAVE_SETUPTERM
#ifndef setupterm
/* this is a hack to avoid complaining about term.h include. Anybody wants
 * to hack configure, so it detects *where* term.h is and include it here?
 */
extern int setupterm(const char *,int,int *);
#endif
#endif

#ifdef GREEK_KBD	
#include "grkelot.h"
#endif

/* Stephan: a little bit hardcoded :) */
#if !defined PRINT_PIPE
#define PRINT_PIPE
#endif


extern WindowInfo MyWinInfo;

/* some functions for further options. Matthias */ 
/* needed for vt_size option */ 
extern void kvt_set_fontnum(char *);
/* needed for no_menubar option */ 
extern void kvt_set_menubar(int);
/* needed for no_scrollbar option */ 
extern void kvt_set_scrollbar(int);
/* needed for font switching */ 
extern void kvt_set_size_increment(int, int);

extern void clean_exit( int r );


#define XVT_CLASS	"XTerm"

#define VT_EVENTS	(	ExposureMask |\
				ButtonPressMask |\
				ButtonReleaseMask |\
				Button1MotionMask |\
				Button3MotionMask \
			)

#define MW_EVENTS	(	KeyPressMask |\
				FocusChangeMask |\
				StructureNotifyMask |\
			        VisibilityChangeMask \
			)

#define SB_EVENTS	(	ExposureMask |\
				Button2MotionMask |\
				Button1MotionMask |\
				Button3MotionMask |\
				ButtonReleaseMask |\
				ButtonPressMask \
			)
#define SB_ARROW_EVENTS (	ExposureMask |\
				EnterWindowMask|\
				LeaveWindowMask |\
				ButtonPressMask \
			)

/*  External global variables that are initialised at startup. */
Display		*display;
Window		vt_win=0;		/* vt100 window */
Window		main_win;	/* parent window */
Colormap	colormap;
XFontStruct	*mainfont;	/* main font structure */
int		mainfontfid;	/* main font FID */
GC 		gc;		/* GC for drawing text */
GC 		rvgc;		/* GC for drawing text */
unsigned long	foreground;	/* foreground pixel value */
unsigned long	background;	/* background pixel value */

struct sbar_info sbar;

char		*xvt_name;	/* the name the program is run under */
char		*window_name;	/* window name for titles etc. */
char		*icon_name;	/* name to display in the icon */
int		screen;		/* the X screen number */
char            *terminal;	/* contents of the TERM variable */
XColor		background_color;
XColor		foreground_color;
extern unsigned long pixel_colors[KVT_NCOLORS];	/* [KDE1 Revival 2026] 原声明写成 10，与定义不符 */

char *fg_string_tmp = NULL;
char *bg_string_tmp = NULL;


extern KeySym SecureKeysym;
extern KeySym BigFontKeysym;
extern KeySym SmallFontKeysym;
extern KeySym PageUpKeysym;
extern KeySym PageDownKeysym;
#ifdef GREEK_KBD
extern KeySym GreekSwitchKeysym; 
extern int GreekMode;
#endif

/* [KDE1 Revival 2026] 对外声明的终端类型（putenv 给子进程的 TERM）。kvt 现在支持 xterm 的
 * 256 色调色板与 ANSI 亮色，键盘序列也对齐现代 xterm（F1–F4 = ESC O P…S、Home/End =
 * ESC O H/F、Insert/Delete = ESC[2~/ESC[3~），所以首选 xterm-256color，系统的 terminfo
 * 里没有这一项时退回 xterm。旧表里的 kvt-color / xterm-color 是早已过时的名字
 * （xterm-color 那一项连 Home/End 键都没定义），不再使用。 */
static char *termlist[] = {
    "xterm-256color",
    "xterm",
    0
};

XSizeHints sizehints = {
	PMinSize | PResizeInc | PBaseSize | PWinGravity,
	0, 0, 80, 24,	/* x, y, width and height */
	1, 1,		/* Min width and height */
	0, 0,		/* Max width and height */
	1, 1,		/* Width and height increments */
	{0, 0}, {0, 0},	/* Aspect ratio - not used */
	2 * MARGIN, 2 * MARGIN,		/* base size */
	NorthWestGravity                /* gravity */
};

int console = 0;

extern unsigned char mask;
int MetaHandling = ESCAPE;
int login_shell = 0;

char *display_name = NULL;
char *geom_string = "80x24";

#ifdef PRINT_PIPE
char *print_pipe = "lpr";
#endif

char *reg_fonts[NUM_FONTS]=
{"6x13", "5x7", "6x10", "7x13", "9x15", "10x20"};
int reg_font_handles[NUM_FONTS];

int font_num = DEFAULT_FONT;

/* cursor global, since it is needed several times below. (Matthias). */ 
Cursor cursor = 0;
Cursor mcursor = 0;	/* mouse accept cursor */
int cursor_mouse = 0;	/* use mouse cursor */

#define NORMAL_CURSOR	XC_xterm
#define MOUSE_CURSOR	XC_left_ptr



extern char *command;
int fat_sbar;
char iconic = 0;
#ifdef MAPALERT
int map_alert = 0 ;
#endif

static void create_xwindow(int,char **);
static void extract_fonts_and_geometry(char *,int,char *);
void extract_colors(char *, char *);
void extract_resources(void);

XErrorHandler RxvtErrorHandler(Display *, XErrorEvent *);


void set_geom_string(char *string)
{
  geom_string = string;
}

/*  Open the display, initialise the rDB resources database and create the
 *  window.  If title is non null then it is used as the window and icon title.
 *  iargc and iargv are the original argc, argv so the can be written to a
 *  COMMAND resource.
 */
int init_display(int argc,char **argv)
{
  XGCValues gcv;
  int i, len;
  char *display_string;
  char *terminal = NULL;
  display_name = getenv("DISPLAY");

  screen = DefaultScreen(display);
  colormap = DefaultColormap(display, screen);

  extract_resources();

  /* now get all the options */
  for(i=1;i<argc;i++) {
    if((strcmp(argv[i],"-vt_geometry")==0)&&(i+1<argc)) {
      geom_string = argv[++i];
#ifdef PRINT_PIPE
    } else if((strcmp(argv[i],"-print-pipe")==0)&&(i+1<argc)) {
      print_pipe = argv[++i];
#endif
    } else if((strcmp(argv[i],"-vt_fg")==0)&&(i+1<argc)) {
      fg_string_tmp = argv[++i];
    } else if((strcmp(argv[i],"-vt_bg")==0)&&(i+1<argc)) {
      bg_string_tmp = argv[++i];
    } else if((strcmp(argv[i],"-vt_font")==0)&&(i+1<argc)) {
      reg_fonts[DEFAULT_FONT] = argv[++i];
      reg_font_handles[DEFAULT_FONT] = 0;
      kvt_core_font_forced = 1;	/* [KDE1 Revival 2026] 显式指定核心字体 → 保持核心字体渲染 */
    } else if((strcmp(argv[i],"-vt_size")==0)&&(i+1<argc)) {
      kvt_set_fontnum (argv[++i]);
    } else if(strcmp(argv[i],"-no_menubar")==0) {
      kvt_set_menubar(0);
    } else if(strcmp(argv[i],"-no_scrollbar")==0) {
      kvt_set_scrollbar(0);
    } else if(strcmp(argv[i], "-linux")==0) {
      fg_string_tmp = "#b2b2b2";
      bg_string_tmp = "#000000";
      init_color_mode(COLOR_TYPE_Linux);
    } else if(strcmp(argv[i],"-C")==0) {
      console = 1;
    } else if((strcmp(argv[i],"-T")==0)&&(i+1<argc)) {
      window_name = argv[++i]; 
    } else if((strcmp(argv[i],"-tn")==0)&&(i+1<argc)) {
      ++i; 
      terminal = safemalloc(strlen(argv[i])+6, "terminal");
      sprintf(terminal, "TERM=%s", argv[i]);
      putenv(terminal);
    } else if((strcmp(argv[i],"-n")==0)&&(i+1<argc)) {
      icon_name = argv[++i]; 
    } else if(strcmp(argv[i],"-7")==0) {
      mask = 0x7f;
    } else if(strcmp(argv[i],"-8")==0) {
      mask = 0xff;
    } else if(strcmp(argv[i],"-ls")==0) {
      login_shell = 1;
    } else if(strcmp(argv[i],"-ls-")==0) {
      login_shell = 0;
    } else if((strncmp(argv[i],"-meta",5)==0) &&(i+1<argc)) {
	if(strcasecmp(argv[i+1],"escape")==0) {
	    MetaHandling = ESCAPE;
	} else if(strcasecmp(argv[i+1],"8thbit")==0) {
	    MetaHandling = BIT;
	} else {
	    MetaHandling = 0;
	}
	i++;
#ifdef GREEK_KBD
    } else if (strcmp(argv[i],"-grk9")==0) {
      GreekMode = GREEK_ELOT928;
    } else if (strcmp(argv[i],"-grk4")==0) {
      GreekMode = GREEK_IBM437;
#endif       
    } else if((strcmp(argv[i],"-pageup")==0)&&(i+1<argc)) {
      PageUpKeysym = XStringToKeysym(argv[++i]);	
    } else if((strcmp(argv[i],"-pagedown")==0)&&(i+1<argc)) {
      PageDownKeysym = XStringToKeysym(argv[++i]);
    } else if((strcmp(argv[i],"-sl")==0)&&(i+1<argc)) {
      sscanf(argv[++i],"%d\n",&MyWinInfo.saved_lines);
      if(MyWinInfo.saved_lines < 0 ) {
	MyWinInfo.saved_lines = 0;
      }
    } else if (strcmp(argv[i],"-no_font_hack")==0) {
	/* turn off font hack - done in main */
    } else {
      return(0);
    }
  }
  
  /* if no terminal has been set by -tn option, set one */ 
  if (!terminal) {
# ifdef HAVE_SETUPTERM
    char **ptr = termlist;
    int i;
    while(*ptr) {
    	if ((setupterm(*ptr, 1, &i)) != -1 && (i == 1)) {
	    terminal = safemalloc(strlen(*ptr)+6, "terminal");
	    sprintf(terminal, "TERM=%s", *ptr);
	    break;
	}
	ptr++;
    }
# else
    terminal = safemalloc(11, "terminal");
    sprintf(terminal, "TERM=xterm");
# endif
    putenv(terminal);
  }

  /* to make sure that the GCs are not changed */ 
  gc = 0;
  rvgc = 0;

  /* changed DEFAULT_FONT to font_num. (Matthias) */ 
  extract_fonts_and_geometry(reg_fonts[font_num], reg_font_handles[font_num],
	geom_string);
  extract_colors(fg_string_tmp, bg_string_tmp);

  create_xwindow(argc,argv);
  
  /*  Create the graphics contexts.
   */
  gcv.foreground = background;
  gcv.background = foreground;
  gcv.font = mainfont->fid;
  rvgc = XCreateGC(display,main_win,GCForeground|GCBackground|GCFont,&gcv);
  gcv.foreground = foreground;
  gcv.background = background;
  gc = XCreateGC(display,main_win,GCForeground|GCBackground|GCFont,&gcv);
  

  /*  Add a DISPLAY entry to the environment, incase we were started
   * with rxvt -display term:0.0
   */
  len = strlen(XDisplayString(display));
  display_string = safemalloc(len+10,"display_string");
  sprintf(display_string,"DISPLAY=%s",XDisplayString(display));
  putenv(display_string);

  /*  initialise the screen data structures.
   */
  screen_init();
  sbar_init();

  XSetErrorHandler((XErrorHandler)RxvtErrorHandler);
  return(1);
}

void adjust_cursor(int mode)
{
	if (mode) {
		cursor_mouse = 1;
		XDefineCursor(display,vt_win,mcursor);
	} else {
		cursor_mouse = 0;
		XDefineCursor(display,vt_win,cursor);
	}
}

/*  Extract the resource fields that are needed to open the window.
 */

/* new functions since this stuff must be setable from Qt. (Matthias) */ 
void extract_colors( char *fg_string, char *bg_string){
  /*  Do the foreground, and background colors.
   */
  XGCValues gcv;
  XSetWindowAttributes winattr;
  int baw = 0;
  
  /* changed this error handling to black-on-white defaults. Matthias. */ 

  if (XParseColor(display,colormap,fg_string,&foreground_color) == 0){
    error("invalid foreground color %s.",fg_string);
    baw = 1;
  }

  if (!baw && XParseColor(display,colormap,bg_string,&background_color) == 0){
    error("invalid background color %s.",bg_string);
    baw = 1;
  }

  if (!baw && XAllocColor(display,colormap,&foreground_color) == 0){
    error("can't allocate color %s.",fg_string);
    baw = 1;
  }
  else
    foreground = foreground_color.pixel;

  if (!baw && XAllocColor(display,colormap,&background_color) == 0){
    error("can't allocate color %s.",bg_string);
    baw = 1;
  }
  else
    background = background_color.pixel;

  if (baw){
    /* black-on-white default */ 
    error ("will use black-on-white instead\n");
    foreground = XBlackPixel(display, screen);
    background = XWhitePixel(display, screen);
  }
  


  pixel_colors[0] = foreground;
  pixel_colors[1] = background;

  /* take care about the cursor, too. (Matthias) */ 
  if (cursor){
    /* I have to create a new cursor here. Otherwise the
       recolering will need a window-leave/window-enter to
       become visible ... (Matthias) */
    cursor = XCreateFontCursor(display,NORMAL_CURSOR);
    XRecolorCursor(display,cursor,&foreground_color,&background_color);
    if (!cursor_mouse) XDefineCursor(display,vt_win,cursor);
  }
  if (mcursor){
    /* I have to create a new cursor here. Otherwise the
       recolering will need a window-leave/window-enter to
       become visible ... (Matthias) */
    mcursor = XCreateFontCursor(display,MOUSE_CURSOR);
    XRecolorCursor(display,mcursor,&foreground_color,&background_color);
    if (cursor_mouse) XDefineCursor(display,vt_win,mcursor);
  }

  /* change the GCs to the new colors. (Matthias) */
  if (gc && rvgc){
    gcv.foreground = background;
    gcv.background = foreground;
    XChangeGC(display,rvgc,GCForeground|GCBackground,&gcv);
    gcv.foreground = foreground;
    gcv.background = background;
    XChangeGC(display,gc,GCForeground|GCBackground,&gcv);
    
    /* don't forget the window attributres (Matthias) */ 
    winattr.background_pixel = background;
    XChangeWindowAttributes(display, vt_win, CWBackPixel, &winattr);
  }
  /* [KDE1 Revival 2026] 像素值已全部重新分配：Xft 颜色缓存随之失效 */
  kvt_xft_color_reset();
}



static void extract_fonts_and_geometry(char *font_string, int font_id,
	char *geom_string)
{
  int x, y, width, height;
  int flags;

  /*  First get the font since we need it to set the size.
   */
  if (font_id) {
	mainfont = XQueryFont(display, font_id);
	mainfontfid = 1;
  } else {
	if ((mainfont = XLoadQueryFont(display,font_string)) == NULL) 
	    {
	      error("can't access font %s\n",font_string);
              
              if ((mainfont = XLoadQueryFont(display,"fixed")) == NULL) 
	          error("can't access fixed font\n");
              
              clean_exit(1);
             }

	mainfontfid = 0;
  }

  /* [KDE1 Revival 2026] Xft 统一字体模型：mainfont 仅作兜底，单元度量取自 Xft 字体 */
  kvt_xft_pick_font();
  kvt_cell_metrics(&sizehints.width_inc, &sizehints.height_inc);

/*   This is an rxvt bug. (Matthias ) */
/*   MyWinInfo.fwidth = XTextWidth(mainfont,"M",1); */
  /* better: */ 
  /* [KDE1 Revival 2026] 中文更正：列宽不再取自核心字体 max_bounds，而是 Xft 字体里 "M" 的实测步进
     （kvt_cell_metrics，见本文件尾部）；上面两行原注释保留备查。 */
  /* （核心字体路径的原度量已并入 kvt_cell_metrics；以下中文注释说明其来历） */

  /* use the size increments for the kvt-widget, too.
    (Matthias) */ 
  kvt_set_size_increment(sizehints.width_inc, sizehints.height_inc);


  flags = XParseGeometry(geom_string,&x,&y,&width,&height);
  if (flags & WidthValue) 
    {
      sizehints.width = width;
      sizehints.flags |= USSize;
    }
  if (flags & HeightValue) 
    {
      sizehints.height = height;
      sizehints.flags |= USSize;
    }

  MyWinInfo.fheight = sizehints.height_inc;
  MyWinInfo.fwidth = sizehints.width_inc;
  MyWinInfo.cwidth = sizehints.width;
  MyWinInfo.cheight = sizehints.height;
  MyWinInfo.pwidth = MyWinInfo.cwidth*MyWinInfo.fwidth;
  MyWinInfo.pheight = MyWinInfo.cheight*MyWinInfo.fheight;

  sizehints.width = sizehints.width * sizehints.width_inc +
    sizehints.base_width;
  sizehints.height = sizehints.height * sizehints.height_inc + 
    sizehints.base_height;
  sizehints.min_width = sizehints.width_inc + sizehints.base_width;
  sizehints.min_height = sizehints.height_inc + sizehints.base_height;
  if (flags & XValue) 
    {
      if (flags & XNegative)
	{
	  x = DisplayWidth(display,screen) + x - sizehints.width - 2;
	  sizehints.win_gravity = NorthEastGravity;
	}
      sizehints.x = x;
      sizehints.flags |= USPosition;
    }
  if (flags & YValue) 
    {
      if (flags & YNegative)
	{
	  y = DisplayHeight(display,screen) + y - sizehints.height - 2;
	  sizehints.win_gravity = SouthWestGravity;
	  if((flags&XValue)&&(flags&XNegative))
	    sizehints.win_gravity = SouthEastGravity;	
	}
      sizehints.y = y;
      sizehints.flags |= USPosition;
    }
}


/*  Open and map the window.
 */
XClassHint class;
static void create_xwindow(int argc,char **argv)
{
  XWMHints wmhints;
  
  /* cursor is now defined on top of this file. (Matthias) */
/*   Cursor cursor; */

  /* no longer needed. Matthias */   
/*   main_win = XCreateSimpleWindow(display,DefaultRootWindow(display), */
/* 				 sizehints.x,sizehints.y, */
/* 				 sizehints.width,sizehints.height, */
  /* 				 1,foreground,background); */
/*  XResizeWindow(display, main_win, sizehints.width, sizehints.height+3); */
  
  change_window_name(window_name);
  change_icon_name(icon_name);
  class.res_name = xvt_name;
  class.res_class = XVT_CLASS;
  wmhints.input = True;

   if(iconic) 
     wmhints.initial_state = IconicState; 
   else 
     wmhints.initial_state = NormalState; 
   wmhints.flags = InputHint | StateHint; 
   /* no longer needed. Matthias */ 
/*    XSetWMProperties(display,main_win,NULL,NULL,argv,argc,   */
/* 		    &sizehints,&wmhints,&class);   */


  XSelectInput(display,main_win,MW_EVENTS);
  
  /* we do no longer need a special vt_win. Matthias */ 
  /* vt_win = main_win; */ 
   vt_win = XCreateSimpleWindow(display,main_win,0,0, 
 			       sizehints.width, 
 			       sizehints.height,0,foreground,background); 
  cursor = XCreateFontCursor(display,NORMAL_CURSOR);
  mcursor = XCreateFontCursor(display,MOUSE_CURSOR);
  XRecolorCursor(display,cursor,&foreground_color,&background_color);
  XRecolorCursor(display,mcursor,&foreground_color,&background_color);
  if (cursor_mouse) XDefineCursor(display,vt_win,mcursor);
  else XDefineCursor(display,vt_win,cursor);
  XSelectInput(display,vt_win,VT_EVENTS);
  
  XMapWindow(display,vt_win);
}

/*  Redraw the whole window after an exposure or size change.
 */
void resize_window(int width, int height)
{
  Window root;
  int x, y;
  extern int current_screen;
  static Bool first = True;
  unsigned int nw,nh, border_width, depth,prev_screen;
  XEvent dummy;
  static int old_width=-1,old_height=-1;
  if(width ==0)
    {
      while (XCheckTypedWindowEvent (display, main_win, ConfigureNotify, &dummy)); 
      XGetGeometry(display,main_win,&root,&x,&y,&width,&height,&border_width,
		   &depth);
    }
  nw = (width - 2*MARGIN )/MyWinInfo.fwidth;
  nh = (height - 2*MARGIN )/MyWinInfo.fheight;

  if((first)||(nw != MyWinInfo.cwidth)||(nh != MyWinInfo.cheight)||
     (old_width != width)||(old_height!=height))
    {
      old_width = width;
      old_height = height;
      prev_screen = current_screen;
      /* scrn_reset will only work if I'm on the low screen! */
      if(!first)
	{
	  scr_clear_selection();
	  scr_change_screen(LOW);
	}

      MyWinInfo.cheight = nh;
      MyWinInfo.cwidth = nw;
      MyWinInfo.pwidth = MyWinInfo.cwidth*MyWinInfo.fwidth;
      MyWinInfo.pheight = MyWinInfo.cheight*MyWinInfo.fheight;
      
      XResizeWindow(display,vt_win,width,height);
      XClearWindow(display,vt_win);
      XSync(display,0);  
      scrn_reset();
      if(!first)
	scr_change_screen(prev_screen);
    }
  first = False;
}

/* yet defined in main.C   (Matthias) */ 
/*  Change the window name displayed in the title bar. */
/* */
/* void change_window_name(char *str) */
/* { */
/*   XTextProperty name; */

/*     if (XStringListToTextProperty(&str,1,&name) == 0)  */
/*     { */
/*       error("cannot allocate window name"); */
/*       return; */
/*     } */
/*   XSetWMName(display,main_win,&name); */
/*   XFree(name.value); */
/* } */

/* yet defined in main.C   (Matthias) */ 
/* Change the icon name. */
/*  */
/* void */
/* change_icon_name(str) */
/* char *str; */
/* { */
/*   XTextProperty name; */
  
/*   if (XStringListToTextProperty(&str,1,&name) == 0)  */
/*     { */
/*       error("cannot allocate icon name"); */
/*       return; */
/*     } */
/*   XSetWMIconName(display,main_win,&name); */
/*   XFree(name.value); */
/* } */

/*  Print an error message.
 */
void error(char *fmt,...)
{
  va_list args;
  
  va_start(args,fmt);

  fprintf(stderr,"%s: ",xvt_name);
  vfprintf(stderr,fmt,args);
  va_end(args);
  fprintf(stderr,"\n");
}

XErrorHandler RxvtErrorHandler(Display *dpy, XErrorEvent *event)
{
  clean_exit(1);
  return 0;
}

/****************************************************************************
 * 
 * Switch to a new font
 *
 ***************************************************************************/

/* new function. Matthias. */ 
void LoadNewFont(){
  int w,h;
  if (mainfontfid > 0) {
	/* pre-allocated by main.C - queried by XQueryFont */
	XFreeFontInfo(NULL, mainfont, 1);
  } else {
	/* it was allocated by XLoadQueryFont */
	XFreeFont(display,mainfont);
  }
  if (reg_font_handles[font_num] > 0) {
	/* a font was pre-allocated */
	mainfont = XQueryFont(display,reg_font_handles[font_num]);
	mainfontfid = 1;
  } else {
	if ((mainfont = XLoadQueryFont(display,reg_fonts[font_num]))==NULL) 
	    {
	      error("can't access font %s\n",reg_fonts[font_num]);
	      mainfont = XLoadQueryFont(display,reg_fonts[DEFAULT_FONT]);
	    }
	mainfontfid = 0;
  }
  XSetFont(display,gc,mainfont->fid);
  XSetFont(display,rvgc,mainfont->fid);
  /* [KDE1 Revival 2026] Xft 统一字体模型：按新字号重选 Xft 字体并重算单元度量 */
  kvt_xft_pick_font();
  kvt_cell_metrics(&MyWinInfo.fwidth, &MyWinInfo.fheight);


  w = MyWinInfo.cwidth*MyWinInfo.fwidth + sizehints.base_width;
  h = MyWinInfo.cheight*MyWinInfo.fheight + sizehints.base_height;
  sizehints.width_inc = MyWinInfo.fwidth;
  sizehints.height_inc = MyWinInfo.fheight;

  /* use the size increments for the kvt-widget, too.
    (Matthias) */ 
  kvt_set_size_increment(sizehints.width_inc, sizehints.height_inc);

  sizehints.width = w;
  sizehints.height = h;
  sizehints.min_width = sizehints.width_inc + sizehints.base_width;
  sizehints.min_height = sizehints.height_inc + sizehints.base_height;
  sizehints.flags = PMinSize | PResizeInc | PBaseSize | PWinGravity;
/*   XSetWMNormalHints(display,main_win,&sizehints); */
  XResizeWindow(display, main_win, w, h);
  MyWinInfo.pwidth = MyWinInfo.cwidth*MyWinInfo.fwidth;
  MyWinInfo.pheight = MyWinInfo.cheight*MyWinInfo.fheight;
/*  XClearWindow(display,vt_win);*/
  XClearArea(display, vt_win, 0, 0, w, h, True);
  XSync(display,0); 
}

void NewFont(int direction)
{

  if(direction == BIGGER)
    {
      font_num++;
      if(font_num >= NUM_FONTS)
	{
	  font_num = NUM_FONTS-1;
	  return;
	}
    }

  if(direction == SMALLER)
    {
      font_num--;
      if(font_num <0)
	{
	  font_num = 0;
	  return;
	}
    }
  
  LoadNewFont();
}


/* ┌─ [KDE1 Revival 2026] Xft 统一字体模型（设计见本文件顶部说明）
 * What : 当前档字体的选定、单元度量、绘制目标、颜色缓存与粗体变体
 * How  : 伪代码——
 *   kvt_xft_pick_font：未强制核心字体时，kvt_xftfont = kvt_xft_fonts[font_num]
 *   kvt_cell_metrics：有 Xft 字体 → 行高 = ascent+descent，列宽 = "M" 的步进
 *                     否则 → 取核心字体 mainfont 的对应量（1999 年原逻辑）
 *   kvt_xft_ready    ：没有 Xft 字体时兜底开一个「按核心行高对齐的等宽字体」
 *                     （仅多字节经 Xft 的原路线乙行为）；绘制目标惰性绑定 vt_win
 *   kvt_xft_color    ：像素值 → XftColor，按像素值缓存（按需增长；换色时整体失效）
 *   kvt_xft_font_for ：RS_BOLD → 惰性打开同族粗体；打不开则回退常规体
 *                     （调用方据返回值是否等于常规体决定要不要双画加粗）
 *   kvt_xft_is_mono  ：量 "M" 与 "i" 的步进是否相等
 *   kvt_xft_mbfont   ：多字节段的字体选择（自带 CJK 字形则沿用 base，否则换等宽 CJK 字体） */
static XftFont *kvt_xftbold = 0;		/* 当前常规体的粗体变体（惰性） */
static int kvt_xftbold_tried = 0;
static XftFont *kvt_xft_cjk = 0;		/* 常规体不含 CJK 字形时，多字节段改用的等宽字体（惰性） */
void kvt_xft_adv_reset(void);			/* 换字体时清步进缓存、关拉丁等宽字体（定义见本文件尾部） */

/* 字体是否等宽：量 "M" 与 "i" 的步进是否相等（都拿不到字形时视为等宽）。
 * 显式传入 Display：本函数在 kvt_reinit_fonts() 里被调用，那时全局 display 尚未赋值。 */
int kvt_xft_is_mono(Display *d, XftFont *f)
{
    XGlyphInfo em, ei;
    XftChar32 cm = XftCharIndex(d, f, 'M'), ci = XftCharIndex(d, f, 'i');
    if (!cm || !ci)
	return 1;
    XftGlyphExtents(d, f, &cm, 1, &em);
    XftGlyphExtents(d, f, &ci, 1, &ei);
    return em.xOff == ei.xOff;
}

void kvt_xft_pick_font(void)
{
    if (kvt_core_font_forced)
	return;
    kvt_xftfont = (font_num >= 0 && font_num < NUM_FONTS) ? kvt_xft_fonts[font_num] : 0;
    if (kvt_xftbold) {
	XftFontClose(display, kvt_xftbold);
	kvt_xftbold = 0;
    }
    kvt_xftbold_tried = 0;
    if (kvt_xft_cjk) {
	XftFontClose(display, kvt_xft_cjk);
	kvt_xft_cjk = 0;
    }
    kvt_xft_adv_reset();			/* [2026-11-30] 拉丁等宽字体与字形步进缓存随主字体一并作废 */
}

/* 多字节段该用哪个字体画：base 自带 CJK 字形就用 base（中西文同一字体）；
 * 否则换成一个按单元高度打开的等宽 CJK 字体（系统 monospace 在中文系统上
 * 即 Noto Sans Mono CJK）。打不开退回 base。 */
XftFont *kvt_xft_mbfont(XftFont *base)
{
    char pat[64];
    if (!base)
	return base;
    if (XftCharIndex(display, base, 0x4E2D) != 0	/* 中 */
	|| XftCharIndex(display, base, 0x65E5) != 0)	/* 日 */
	return base;
    if (!kvt_xft_cjk) {
	snprintf(pat, sizeof(pat), "monospace:lang=zh-cn:pixelsize=%d",
		 MyWinInfo.fheight > 0 ? MyWinInfo.fheight : 16);
	kvt_xft_cjk = XftFontOpenName(display, screen, pat);
    }
    return kvt_xft_cjk ? kvt_xft_cjk : base;
}

/* 当前的「真正绘制字体」是否为 Xft 统一模型（多字节兜底字体不算） */
static int kvt_xft_unified(void)
{
    return !kvt_core_font_forced && kvt_xftfont != 0;
}

void kvt_cell_metrics(int *fwidth, int *fheight)
{
    if (kvt_xft_unified()) {
	XGlyphInfo ext;
	kvt_font_ascent = kvt_xftfont->ascent;
	kvt_font_descent = kvt_xftfont->descent;
	*fwidth = kvt_xftfont->max_advance_width;
	/* 列宽取 "M" 的实际步进：逐段紧排绘制用的正是每个字形的步进，
	 * max_advance_width 是名义上限，个别字体二者差 1 像素会让整行渐进错位 */
	XftTextExtentsUtf8(display, kvt_xftfont, (XftChar8 *)"M", 1, &ext);
	if (ext.xOff > 0)
	    *fwidth = ext.xOff;
	if (*fwidth <= 0)
	    *fwidth = 8;
	*fheight = kvt_font_ascent + kvt_font_descent;
    } else {
	kvt_font_ascent = mainfont->ascent;
	kvt_font_descent = mainfont->descent;
	*fwidth = mainfont->max_bounds.width;
	*fheight = kvt_font_ascent + kvt_font_descent;
    }
}

int kvt_xft_ready(void)
{
    if ( !kvt_xftfont ) {
	char pat[64];
	snprintf(pat, sizeof(pat), "monospace:pixelsize=%d",
		 mainfont ? (mainfont->ascent + mainfont->descent) : 16);
	kvt_xftfont = XftFontOpenName(display, screen, pat);
    }
    if ( kvt_xftfont && !kvt_xftdraw && vt_win )
	kvt_xftdraw = XftDrawCreate(display, vt_win,
				    DefaultVisual(display, screen),
				    colormap);
    return kvt_xftfont && kvt_xftdraw;
}

XftFont *kvt_xft_font_for(int rendition)
{
    if (!(rendition & RS_BOLD))
	return kvt_xftfont;
    if (!kvt_xftbold_tried) {
	FcChar8 *fam = (FcChar8 *)"monospace";
	double size = 10.0;
	int slant = FC_SLANT_ROMAN;
	kvt_xftbold_tried = 1;
	/* 同族同字号同倾斜，只把字重换成粗体（fontconfig 找不到时返回空） */
	FcPatternGetString(kvt_xftfont->pattern, FC_FAMILY, 0, &fam);
	if (FcPatternGetDouble(kvt_xftfont->pattern, FC_SIZE, 0, &size) != FcResultMatch)
	    size = 10.0;
	FcPatternGetInteger(kvt_xftfont->pattern, FC_SLANT, 0, &slant);
	kvt_xftbold = XftFontOpen(display, screen,
				  XFT_FAMILY, XftTypeString, fam,
				  XFT_SIZE, XftTypeDouble, size,
				  XFT_WEIGHT, XftTypeInteger, XFT_WEIGHT_BOLD,
				  XFT_SLANT, XftTypeInteger, slant,
				  (void *)0);
    }
    return kvt_xftbold ? kvt_xftbold : kvt_xftfont;
}

/* ┌─ [KDE1 Revival 2026-11-30] 单格字符的绘制字体与字形步进
// │  What : 一个占 1 格的字符该用哪个字体画、在该字体里的步进是多少像素
// │  Why  : 列宽取自主字体的 "M" 步进，但主字体里别的字符步进未必等于列宽。中文系统上 fontconfig 的
// │         缺省等宽字体是 Noto Sans Mono CJK，在它里面：希腊字母 9 像素（列宽 7）；「…」「—」、
// │         箭头、制表符这些「东亚宽度：暧昧」的字符是整格宽（2 列）；U+FFFD 根本没有字形，缺字符
// │         方框也是整格宽。而宽度模型（kvt_char_width，与 wcwidth 一致）算它们 1 列，全屏程序也按
// │         1 列排版。现代终端（VTE）的做法：宽度不变，给这类字符换一个把它们画成单格宽的字体
// │  Who  : screen.c 画窄字符的每一格时调用（kvt_xft_draw_piece）
// │  When : 首次遇到某个「码点 + 字体」组合时量一次步进，之后走缓存；换字体时缓存整体作废
// │  How  : 伪代码：
// │          查缓存（码点 + 字体 → 有没有字形、步进多少）：
// │            主字体有这个字形，且步进 == 列宽          → 用主字体
// │            否则取「拉丁等宽字体」（惰性打开，见 kvt_xft_latin_font）→ 它有这个字形 → 用它
// │            都不行                                        → 仍用主字体（调用方按步进把字形裁进格子）
// └──────────────────────────────────────────────────────────────────────── */
static XftFont *kvt_xft_latin = 0;		/* 主字体画不成单格宽时，窄字符改用的拉丁等宽字体（惰性） */
static int kvt_xft_latin_tried = 0;

struct kvt_adv_entry {
    unsigned int cp;			/* 码点（格子里的基本码元；合成后的码点不进缓存） */
    XftFont *font;
    unsigned char adv;			/* 步进（像素）；0 表示空位 */
    unsigned char exists;		/* 字体里有没有这个字形 */
};
#define KVT_ADV_SIZE 2048			/* 2 的幂：下标取哈希的低若干位 */
static struct kvt_adv_entry kvt_adv_tab[KVT_ADV_SIZE];

/* 量一个码点在某字体里的步进（没有字形时量到的是缺字符方框的步进），结果进缓存 */
static struct kvt_adv_entry *kvt_adv_lookup(XftFont *f, unsigned int cp)
{
    unsigned char u8[4];
    int n = 0;
    unsigned h = (cp * 2654435761u) & (KVT_ADV_SIZE - 1);
    struct kvt_adv_entry *e = &kvt_adv_tab[h];
    XGlyphInfo g;

    if (e->adv && e->cp == cp && e->font == f)
	return e;
    if (cp < 0x80) {
	u8[n++] = (unsigned char)cp;
    } else if (cp < 0x800) {
	u8[n++] = (unsigned char)(0xC0 | (cp >> 6));
	u8[n++] = (unsigned char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
	u8[n++] = (unsigned char)(0xE0 | (cp >> 12));
	u8[n++] = (unsigned char)(0x80 | ((cp >> 6) & 0x3F));
	u8[n++] = (unsigned char)(0x80 | (cp & 0x3F));
    } else {
	u8[n++] = (unsigned char)(0xF0 | (cp >> 18));
	u8[n++] = (unsigned char)(0x80 | ((cp >> 12) & 0x3F));
	u8[n++] = (unsigned char)(0x80 | ((cp >> 6) & 0x3F));
	u8[n++] = (unsigned char)(0x80 | (cp & 0x3F));
    }
    XftTextExtentsUtf8(display, f, u8, n, &g);
    e->cp = cp;
    e->font = f;
    e->adv = (g.xOff > 0 && g.xOff < 255) ? (unsigned char)g.xOff : 255;
    e->exists = (XftCharIndex(display, f, cp) != 0);
    return e;
}

/* 拉丁等宽字体：主字体把某些单格字符画成两格宽时，窄字符改用的字体（惰性打开，打不开返回空）。
   ┌─ What : 从 fontconfig 的等宽候选里挑一个把「“」（U+201C）画成与 "M" 同宽的字体，字号取 "M" 步进 == 列宽的
   │  Why  : 不能只开泛型名「monospace」——中文系统上 fontconfig 把它（加 lang=en 也一样）固定解析到
   │        Noto Sans Mono CJK，等于没换字体：全角标点居中在两格宽的字形里，被裁进一格后正好裁没了
   │        （实测「“」整个不见，「·」「…」「→」只剩左半截）。fontconfig 的候选列表按系统语言排序，
   │        CJK 字体排在前面、拉丁等宽字体（DejaVu / Liberation / Noto Sans Mono…）在后面，所以要逐个看
   │  When : 首次需要时的那一次；How  : 伪代码：
   │          对 p in 附近的几个像素字号：
   │            候选 = fontconfig 对「等宽 + 该字号」的排序列表；逐个取字族（跳过主字体自己）：
   │              打开 → 量 "M" 与「“」的步进：不相同（全角字形）→ 关掉，看下一个
   │              相同 → 打分：步进 == 列宽最好；字高不超过行高太多；同分取字号大的 → 留着得分最高的 */
static XftFont *kvt_xft_latin_font(void)
{
    if (!kvt_xft_latin_tried) {
	int fw = MyWinInfo.fwidth, fh = MyWinInfo.fheight;
	int best_score = 0x7fffffff, p, p0;
	FcChar8 *base_fam = 0;
	kvt_xft_latin_tried = 1;
	if (kvt_xftfont)
	    FcPatternGetString(kvt_xftfont->pattern, FC_FAMILY, 0, &base_fam);
	p0 = (fw * 5 + 2) / 3;		/* 西文等宽字体的步进约 0.6 倍像素字号：从最接近的字号向两侧各试一个 */
	for (p = p0 - 1; p <= p0 + 1; p++) {
	    FcPattern *pat;
	    FcFontSet *set;
	    FcResult res = FcResultMatch;
	    int i, tried = 0;
	    if (p < 6)
		continue;
	    pat = FcPatternBuild(NULL, FC_FAMILY, FcTypeString, "monospace",
				 FC_PIXEL_SIZE, FcTypeDouble, (double)p,
				 FC_SPACING, FcTypeInteger, FC_MONO, (void *)0);
	    if (!pat)
		break;
	    FcConfigSubstitute(NULL, pat, FcMatchPattern);
	    FcDefaultSubstitute(pat);
	    set = FcFontSort(NULL, pat, FcTrue, NULL, &res);
	    if (!set) {
		FcPatternDestroy(pat);
		break;
	    }
	    for (i = 0; i < set->nfont && tried < 16; i++) {
		FcChar8 *fam = 0;
		XftFont *f;
		XGlyphInfo gm, gi, gq;
		int adv, score;
		if (FcPatternGetString(set->fonts[i], FC_FAMILY, 0, &fam) != FcResultMatch)
		    continue;
		if (base_fam && !strcmp((const char *)fam, (const char *)base_fam))
		    continue;			/* 主字体自己（中文系统上泛型名解析到的就是它） */
		f = XftFontOpen(display, screen, XFT_FAMILY, XftTypeString, (char *)fam,
				XFT_PIXEL_SIZE, XftTypeDouble, (double)p, (void *)0);
		if (!f)
		    continue;
		tried++;
		XftTextExtentsUtf8(display, f, (XftChar8 *)"M", 1, &gm);
		XftTextExtentsUtf8(display, f, (XftChar8 *)"i", 1, &gi);
		XftTextExtentsUtf8(display, f, (XftChar8 *)"\xe2\x80\x9c", 3, &gq);	/* “ */
		adv = gm.xOff;
		if (adv <= 0 || gi.xOff != adv			/* 比例字体（fontconfig 排在后面的兜底候选） */
		    || gq.xOff != adv) {				/* 全角字形：这个字体不合用 */
		    XftFontClose(display, f);
		    continue;
		}
		/* 评分：步进等于列宽最好；偏 1 像素加 1000，偏宽（画不进格子）再多 500；字高超出格子太多
		   再加 300。同分保留先到的——fontconfig 的排序本身就把质量更好的字体排在前面 */
		score = (adv == fw) ? 0 : (adv > fw ? 1500 : 1000) + (adv > fw ? adv - fw : fw - adv);
		if (f->ascent + f->descent > fh + 2)
		    score += 300;
		if (score < best_score) {
		    if (kvt_xft_latin)
			XftFontClose(display, kvt_xft_latin);
		    kvt_xft_latin = f;
		    best_score = score;
		} else {
		    XftFontClose(display, f);
		}
	    }
	    FcFontSetDestroy(set);
	    FcPatternDestroy(pat);
	}
    }
    return kvt_xft_latin;
}

XftFont *kvt_xft_narrow_font(XftFont *base, unsigned int cp, int *advance)
{
    struct kvt_adv_entry *e = kvt_adv_lookup(base, cp);
    if (e->exists && e->adv == MyWinInfo.fwidth) {
	*advance = e->adv;
	return base;
    }
    {
	XftFont *lat = kvt_xft_latin_font();
	if (lat && lat != base) {
	    struct kvt_adv_entry *e2 = kvt_adv_lookup(lat, cp);
	    if (e2->exists) {
		*advance = e2->adv;
		return lat;
	    }
	}
    }
    *advance = e->adv;
    return base;
}

/* 换字体（档位切换、字体对话框）：拉丁等宽字体与步进缓存一并作废 */
void kvt_xft_adv_reset(void)
{
    memset(kvt_adv_tab, 0, sizeof(kvt_adv_tab));
    if (kvt_xft_latin) {
	XftFontClose(display, kvt_xft_latin);
	kvt_xft_latin = 0;
    }
    kvt_xft_latin_tried = 0;
}

/* 像素值 → XftColor 的缓存：终端里出现的颜色有限（ANSI 16 色 + 自定义前后景 + 256 色调色板里
 * 实际用到的项），换色时整体失效。每次绘制都向服务器查询并分配一次太慢（整屏重绘要成百上千次），
 * 故按像素值缓存。
 * [KDE1 Revival 2026] 原实现是 64 项的定长数组，满了就让调用方退回核心字体路径——256 色调色板下
 * 会把画面画成两种字体混排。现改为按需增长（翻倍），并改成「写出参数」：定长数组时返回的是数组内
 * 指针，数组一旦 realloc 这些指针就悬空了。 */
struct kvt_xclr_entry {
    unsigned long pixel;
    XftColor color;
    int valid;
};
static struct kvt_xclr_entry *kvt_xclr = 0;
static int kvt_xclr_n = 0, kvt_xclr_cap = 0;

void kvt_xft_color_reset(void)
{
    int i;
    Visual *vis = DefaultVisual(display, screen);
    for (i = 0; i < kvt_xclr_n; i++) {
	if (kvt_xclr[i].valid) {
	    XftColorFree(display, vis, colormap, &kvt_xclr[i].color);
	    kvt_xclr[i].valid = 0;
	}
    }
    kvt_xclr_n = 0;			/* 已分配的容量留着复用 */
}

/* 伪代码：
 *     在已缓存的项里按像素值找 → 找到：写出，返回 1
 *     缓存满了 → 容量翻倍（首次 64）后 realloc
 *     XQueryColor 取该像素的 RGB → XftColorAllocValue 得到 XftColor
 *     成功：入缓存，写出，返回 1；失败：返回 0（调用方退回核心字体路径） */
int kvt_xft_color(unsigned long pixel, XftColor *out)
{
    int i;
    Visual *vis = DefaultVisual(display, screen);
    XColor c;
    XRenderColor rc;
    for (i = 0; i < kvt_xclr_n; i++)
	if (kvt_xclr[i].valid && kvt_xclr[i].pixel == pixel) {
	    *out = kvt_xclr[i].color;
	    return 1;
	}
    if (kvt_xclr_n == kvt_xclr_cap) {
	struct kvt_xclr_entry *grown;
	kvt_xclr_cap = kvt_xclr_cap ? kvt_xclr_cap * 2 : 64;
	grown = (struct kvt_xclr_entry *)realloc(kvt_xclr, sizeof(struct kvt_xclr_entry) * kvt_xclr_cap);
	if (!grown)
	    return 0;
	kvt_xclr = grown;
    }
    i = kvt_xclr_n;
    c.pixel = pixel;
    XQueryColor(display, colormap, &c);
    rc.red = c.red;
    rc.green = c.green;
    rc.blue = c.blue;
    rc.alpha = 0xffff;
    if (!XftColorAllocValue(display, vis, colormap, &rc, &kvt_xclr[i].color))
	return 0;
    kvt_xclr[i].pixel = pixel;
    kvt_xclr[i].valid = 1;
    kvt_xclr_n++;
    *out = kvt_xclr[i].color;
    return 1;
}
