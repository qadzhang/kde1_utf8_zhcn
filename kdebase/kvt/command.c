/* Copyright 1992 John Bovey, University of Kent at Canterbury.
 *
 *  You can do what you like with this source code as long as
 *  you don't try to make money out of it and you include an
 *  unaltered copy of this message (including the copyright).
 */
/*
 * This module has been very heavily modified by R. Nation
 * (nation@rocket.sanders.lockheed.com).
 * No additional restrictions are applied
 *
 * Additional modification by Garrett D'Amore (garrett@netcom.com) to
 * allow vt100 printing.  No additional restrictions are applied.
 *
 * atp	22/4/98	  bugfix to allow proper handling of a null character,
 * 		  which made kvt unusable with VMS. get_com_char needs
 * 		  to return an int, or else null will trigger end of buffer.
 * 
 * As usual, the author accepts no responsibility for anything, nor does
 * he guarantee anything whatsoever.
 */

/* LICENSE changed: all authors including but not limited to John Bovey
 * aggreed to distribute their code under the terms of the GPL
 */

/* define _GNU_SOURCE to get prototypes for getpt() and ptsname() */
#define _GNU_SOURCE

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11-28] ESC c：应用光标键与鼠标上报随 RIS 复位（终端模糊测试发现）
//   [2026-11-28] OSC（ESC ] …）以 ST（ESC \\）终止、ESC 取消字符串：原实现只认 BEL，
//                 ST 结尾的 OSC 会把其后所有输出吞进标题串，连 reset 都救不回（终端模糊测试发现）
//   [2026-11-28] 对齐现代 xterm：ANSI 亮色与 256 色/真彩色 SGR、SGR 鼠标、备用屏 1047/1048/1049、
//                 括号粘贴、F1–F4 与 Home/End/Insert/Delete 键序列；CSI 参数饱和计数；pty 置 IUTF8
//   [2026-11-29] 转义序列不再在 GUI 线程里等数据：序列完整（kvt_sequence_complete 空扫判定）才解析，
//                 半个序列留在缓冲区等下一块接上再从头解析（原来缓冲区一空就 select 最长 1 秒，
//                 ESC G T 1;2;3;4;999 可冻 17 分钟）；超过 KVT_SEQ_MAX 仍没到头的半个 OSC 改为默默跳到
//                 终止符（kvt_skip_osc_tail，大段 base64 不上屏）；pty 从属端全部关闭（read 返回 0/EIO）
//                 按挂断处理直接退出（原来带着 GCC_NULL 进 read_string 读到缓冲区之前，并在 POLLHUP 下空转）；
//                 send_string 对非阻塞 pty 的 EAGAIN/EIO：剩余字节排队、pty 可写时续发（原来死循环，窗口冻结 CPU 100%）
//   [2026-11-30] 超长 OSC 跳过模式漏了一块：半个 OSC 刚超限被丢弃的那次 kvt_fill_com_buf 调用里紧接着读入的下一块，
//                 原被当成正文上屏（OSC 52 / imgcat 超大负载的尾巴刷屏）；get_token 填充后重判 kvt_skip_osc

#include <stdarg.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <grp.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include <utime.h>
#include <ctype.h>
#include <errno.h>
#include <langinfo.h>
#include "debug.h"

#if defined (_HPUX_SOURCE)
/* #define _TERMIOS_INCLUDED */
#include <bsdtty.h>
#endif
/* sgis have /dev/ptmx [bmg] */
#ifdef __sgi__
#define SVR4
#endif

/* Solaris defines __SVR4 instead of SVR4 */
#ifdef __SVR4
#define SVR4
#endif

/* SCO OpenServer needs _SVID3 defined to pick up the definition of TCGETS */
#if defined (_SCO_DS)
#define _SVID3 1
#endif

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#ifdef HAVE_SYS_IOCTL_H
#include <sys/ioctl.h>
#endif

#ifdef HAVE_SYS_SELECT_H
#include <sys/select.h>
#endif   

#ifdef HAVE_SYS_STROPTS_H
#include <sys/stropts.h>
#define _NEW_TTY_CTRL
#endif

#ifdef HAVE_TERMIO_H
#ifndef HAVE_TERMIOS_H  /* Prefer new POSIX termios.h */
#include <termio.h>
#endif
#endif

#ifdef HAVE_TERMIOS_H
#include <termios.h>
#endif

#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <stdlib.h>

#include "rxvt.h"
#include "command.h"
#include "screen.h"
#include "xsetup.h"

#if !defined(HAVE_SETEUID)
#define seteuid(_eu) setresuid(-1, _eu, -1)
#endif

#if defined(VDISCRD) && !defined(VDISCARD)
#define	VDISCARD	VDISCRD
#endif

#if defined(VWERSE) && !defined(VWERASE)
#define	VWERASE		VWERSE
#endif

/* Stephan: a little bit hardcoded :) */
#if !defined PRINT_PIPE
#define PRINT_PIPE
#endif

#define MAX_REFRESH_PERIOD 10

/* for greek keyboard mapping */
#ifdef GREEK_KBD	
#include "grkelot.h"

static greek_mode_ON = False;
#endif

int size_set = 0;      /* flag set once the window size has been set */

int mouse_block = 0;	/* block mouse while in popup */
int mouse_rep = 0;	/* allow mouse reporting */

#define KBUFSIZE	256	/* size of keyboard mapping buffer */
#define COM_BUF_SIZE   2048	/* size of buffer used to read from command */
/* [KDE1 Revival 2026] 允许留在缓冲区里等后续数据的「半个转义序列」上限（字节）：超过即视为垃圾丢弃；
   若是 OSC（ESC ] 开头）则改为「跳过」模式默默读到终止符（kvt_skip_osc_tail，与原实现一致），其余序列
   丢弃后的内容按普通文本解析。xterm 的 OSC 52（剪贴板）负载上限是 100000 字节，取整留余量 */
#define KVT_SEQ_MAX    (100*1024)
#define STRING_MAX      512
#define ARGS_MAX         20     /* maximum # of args for esc sequences */

/*  Special character returned by get_com_char().
 */
#define GCC_NULL	0x100		/* Input buffer is empty */
#define ESC		033

/*  Flags used to control get_com_char();
 */
#define BUF_ONLY	1

/* Multiclick time
 */
#define MULTICLICK_TIME 500

/*  Global variables that are set up at the beginning and then not changed
 */
extern Display		*display;
extern Window		vt_win;
extern Window		main_win;
extern struct sbar_info sbar;

extern int login_shell;
extern int MetaHandling;
#ifdef MAPALERT
extern int map_alert;
KeySym AlertKeysym = XK_i;
#endif

extern void clean_exit( int r );
extern void cleanutent( void );
extern void makeutent( char *ttyname );

int comm_fd = -1;/* file descriptor connected to the command */
static int comm_pid;	/* process id if child */
static int x_fd;	/* file descriptor of the X server connection */
static int fd_width;	/* width of file descriptors being used */
static int app_cur_keys = 0;/* flag to set cursor keys in application mode */
static int app_kp_keys = 0; /* flag to set application keypad keys */
/* [KDE1 Revival 2026] 三个由程序经 ESC[?…h/l 切换的终端模式（RIS 一并复位）：
 *   sgr_mouse       1006：鼠标上报用 SGR 编码（ESC[<b;x;yM/m）。现代 xterm 系 terminfo 的
 *                   kmous 就是 ESC[<，不上报这种编码的话 ncurses 程序（mc/htop/nano/vim）
 *                   会把鼠标事件当成一串乱键；
 *   bracketed_paste 2004：粘贴内容两端加 ESC[200~ … ESC[201~（见 screen.c scr_paste_selection）；
 *   utf8_tty        本进程 locale 是 UTF-8：pty 行规程置 IUTF8，让行编辑（退格/杀行）按
 *                   UTF-8 字符而不是字节处理——fork 之前在父进程里判定，子进程里只读结果。 */
static int sgr_mouse = 0;
static int bracketed_paste = 0;
static int utf8_tty = 0;
static int seq_debug = -1;	/* KVT_SEQ_DEBUG=1：未识别的 CSI 序列报到标准错误（缺省静默） */
#if __GLIBC__ - 0 == 2 && __GLIBC_MINOR__ >= 1
char *ttynam;
#else
#ifndef SVR4
static char ptynam[25] = "/dev/ptyxx";
char ttynam[25] = "/dev/ttyxx";
#else
char *ttynam, *ptsname();
#endif
#endif
static Atom wm_del_win;
extern WindowInfo MyWinInfo;

extern int fat_sbar;
extern int console;

KeySym SecureKeysym = XK_s;
KeySym BigFontKeysym = XK_greater;
KeySym SmallFontKeysym = XK_less;
KeySym PageUpKeysym = XK_Prior;
KeySym PageDownKeysym = XK_Next;
#ifdef GREEK_KBD
KeySym GreekSwitchKeysym = XK_Mode_switch;
int GreekMode = GREEK_ELOT928;
#endif
unsigned int BackspaceSendsControlH = 0;
unsigned int KeySetSend = 0;

int refresh_nl_count=0;
int refresh_nl_limit = 1;
extern int refresh_type;

/* cursor key codes - note that up/down/left/right are currently unused */

keyset keys[] = {
	/* home	    end		up	    down	left	    right
	   insert   delete	backspace		name		  */

	{"\e[H",    "\e[F",	"\e[A",	    "\e[B",	"\e[D",	    "\e[C",
	 "\e[2~",   "\177",	"\010",			"KVT/XTerm/ANSI"},

	{"\e[7~",   "\e[8~",	"\e[A",	    "\e[B",	"\e[D",	    "\e[C",
	 "\e[2~",   "\177",	"\010",			"Color XTerm"},

	{"\e[1~",   "\e[4~",	"\e[A",	    "\e[B",	"\e[D",	    "\e[C",
	 "\e[2~",   "\e[3~",	"\177",			"Console"},

	{"\eO\200", "\eOe",	"\e[A",	    "\e[B",	"\e[D",	    "\e[C",
	 "\e[2~",   "\177",	"\010",			"Original XTerm"},

	{"\eOH",    "\eOF",	"\eOA",	    "\eOB",	"\eOD",	    "\eOC",
	 "\e[2~",   "\e[3~",	"\177",			"Original XTerm II"},

	{"\eOq",    "\eOp",	"\eOA",	    "\eOB",	"\eOD",	    "\eOC",
	 "\eOr",    "\177",	"\010",			"VT 100"},

	{0,	    0,		0,	    0,		0,	    0,
	 0,	    0,		0,			0}
};

/*  Terminal mode structures.
*/
static struct termios ttmode;
#ifndef __FreeBSD__
#ifndef CINTR
#ifndef _POSIX_VDISABLE
#define _POSIX_VDISABLE 0
#endif

#undef CTRL
#define CTRL(c) ((c) - '@')

#ifdef SVR4
#define CINTR 0177
#define CQUIT CTRL('U')
#define CERASE CTRL('H')
#else
#define CINTR CTRL('C')
#define CQUIT CTRL('\\')
#define CERASE 0177
#endif

#define CEOF CTRL('D')
#define CKILL CTRL('U')
#define CEOL _POSIX_VDISABLE
#define CEOL2 _POSIX_VDISABLE
#define CNSWTCH _POSIX_VDISABLE
#define CSTART CTRL('Q')
#define CSTOP CTRL('S')
#define CSUSP CTRL('Z');
#define CDSUSP _POSIX_VDISABLE
#define CRPRNT CTRL('R')
#define CFLUSH CTRL('O')
#define CWERASE CTRL('W')
#define CLNEXT CTRL('V')
#endif
#endif

#ifndef CEOL
#define CEOL _POSIX_VDISABLE
#endif

/*  Variables used for buffered command input.
 */
/* [KDE1 Revival 2026] 缓冲区在原 2048 字节的读块之外，再加一段容纳「跨块等待的半个转义序列」
   （见 kvt_fill_com_buf / kvt_sequence_complete） */
static unsigned char com_buf[COM_BUF_SIZE + KVT_SEQ_MAX];
static unsigned char *com_buf_next, *com_buf_top;
/* [KDE1 Revival 2026] 「超长 OSC 跳过」模式：半个 OSC 超过 KVT_SEQ_MAX 被丢弃后置位，之后到达的字节只找
   终止符（BEL / ST / CAN / SUB / 另起的 ESC），找到前一律不解析（见 kvt_skip_osc_tail） */
static int kvt_skip_osc = 0;
unsigned int mask = 0x00ff;

static void catch_child(int);
static void catch_sig(int);
int run_command(unsigned char *,unsigned char **);
static unsigned char *lookup_key(XEvent *,int *, unsigned char);
static unsigned int get_com_char(int);
/* get to handle.   Matthias */ 
int handle_X_event(XEvent event, unsigned char);
void process_string(int);
#ifdef PRINT_PIPE
void process_print_pipe(void);
#endif
void process_escape_sequence(void);
void process_csi_sequence(void);
void process_xterm_sequence(void);
void process_terminal_mode(int,int,int,int *);
void process_sgr_mode(int,int,int,int *);
static void process_escape_sequence_after(int c);	/* [KDE1 Revival 2026] OSC 被取消后重派发用，见定义处 */
int kvt_bracketed_paste(void);
int kvt_sgr_mouse(void);
struct stat ttyfd_stat;
int ttyfd;

#ifndef HAVE_GETDTABLESIZE
#define _NEW_TTY_CTRL
#include <sys/resource.h>
int static getdtablesize() 
{
  struct rlimit   rlp;
  getrlimit(RLIMIT_NOFILE, &rlp);
  return(rlp.rlim_cur);
}
#endif


/*  Catch a SIGCHLD signal and exit if the direct child has died.
 */
static void catch_child(int nonsense)
{
  if (wait((int *)NULL) == comm_pid) 
    {
      clean_exit(0);
    }
  /* reinstall the SIGCHLD-handler since we have more childs now,
     for example other kvts (Matthias) */ 
  signal(SIGCHLD,catch_child);
}

/*  Catch a fatal signal and tidy up before quitting
 */
static void catch_sig(int sig)
{
  signal(sig,SIG_DFL);
  clean_exit(-1);
  setuid(getuid());
  kill(getpid(),sig);
}

/*  Run the command in a subprocess and return a file descriptor for the
 *  master end of the pseudo-teletype pair with the command talking to
 *  the slave.
 */

/* Changed the argv0 and execlp stuff similar to rxvt-2.18. 
 * Command is ignored as parameter. Matthias */ 
 int run_command(unsigned char *command,unsigned char **argv)
{
  int ptyfd=-1;
  int uid, gid;
  int grantpty=1;
  unsigned char *s3, *s4;
  int i;
  int width, height;
#ifndef SVR4
  static char ptyc3[] = "pqrstuvwxyz";
  static char ptyc4[] = "0123456789abcdef";
 #endif

  /*  First find a master pty that we can open.  
   */

#if __GLIBC__ - 0 == 2 && __GLIBC_MINOR__ >= 1
  ptyfd = getpt();
  if (ptyfd < 0)
    {
      error("Can't open a pseudo teletype");
      return(-1);
    }
  if (grantpt(ptyfd) < 0 || unlockpt(ptyfd) < 0)
    {
      close(ptyfd);
      error("Can't grantpt/unlockpt a pseudo teletype");
      return(-1);
    }
  ttynam = ptsname(ptyfd);
  if (ttynam == 0)
    {
      close(ptyfd);
      error("Pseudo teletype has no name");
      return(-1);
    }
  fcntl(ptyfd,F_SETFL,O_NDELAY);
  grantpty = 0;
#else
#ifdef TIOCGPTN
  strcpy(ptynam,"/dev/ptmx");
  strcpy(ttynam,"/dev/pts/");
  ptyfd = open(ptynam,O_RDWR);
  if (ptyfd >= 0) // got the master pty
  { int ptyno;
    if (ioctl(ptyfd, TIOCGPTN, &ptyno) == 0)
    { struct stat sbuf;
      sprintf(ttynam,"/dev/pts/%d",ptyno);
      if (stat(ttynam,&sbuf) == 0 && S_ISCHR(sbuf.st_mode))
	grantpty = 0;
      else
	{
	  close(ptyfd);
	  ptyfd = -1;
	}
    }
    else
    {
      close(ptyfd);
      ptyfd = -1;
    }
  }     
#endif

if (ptyfd < 0)
  {
#if defined(SVR4) || defined(__NetBSD__) || defined(__FreeBSD__)
    ptyfd = open("/dev/ptmx",O_RDWR);
    if (ptyfd < 0) 
      {
	error("Can't open a pseudo teletype");
	return(-1);
      }
    grantpt(ptyfd);
    unlockpt(ptyfd);
    fcntl(ptyfd,F_SETFL,O_NDELAY);
    strcpy(ttynam, ptsname(ptyfd));
#else
    strcpy(ptynam, "/dev/ptyxx");
    strcpy(ttynam, "/dev/ttyxx");
    ptyfd = -1;
    for (s3 = ptyc3; *s3 != 0; s3++) 
      {
	for (s4 = ptyc4; *s4 != 0; s4++) 
	  {
	    ptynam[8] = ttynam[8] = *s3;
	    ptynam[9] = ttynam[9] = *s4;
	    if ((ptyfd = open(ptynam,O_RDWR)) >= 0) 
	      {
		if (geteuid() == 0 || access(ttynam,R_OK|W_OK) == 0)
		  break;
		else 
		  {
		    close(ptyfd);
		    ptyfd = -1;
		  }
	      }
	  }
	if (ptyfd >= 0)
	  break;
      }
    if (ptyfd < 0) 
      {
	error("Can't open a pseudo teletype");
	return(-1);
      }
    fcntl(ptyfd,F_SETFL,O_NDELAY);
#endif  
  }
#endif /* GLIBC */

  for (i = 1; i <= 15; i++)
    signal(i,catch_sig);
  signal(SIGCHLD,catch_child);
  lstat(ttynam,&ttyfd_stat);
  utime(ttynam,NULL);
    
  makeutent(&ttynam[5]);	/* stamp /etc/utmp */  

  comm_pid = fork();
  if (comm_pid < 0) 
    {
      error("Can't fork");
      return(-1);
    }
  if (comm_pid == 0) 
    {
      struct group *gr;
      
      if ((ttyfd = open(ttynam,O_RDWR)) < 0) 
	{
	  error("could not open slave tty %s",ttynam);
	  clean_exit(1);
	}
#ifdef SVR4
      ioctl(ttyfd,I_PUSH,"ptem");
      ioctl(ttyfd,I_PUSH,"ldterm");
#endif

      uid = getuid();
#ifndef SVR4
      if ((gr = getgrnam("tty")) != NULL)
	gid = gr->gr_gid;
      else
	gid = -1;

      if (grantpty)
	{
	  // regain root privileges
	  seteuid(0);
	  
	  fchown(ttyfd,uid,gid);
	  fchmod(ttyfd,0600);
	  
	  // drop root privileges again
	  seteuid(getuid());
	}

#endif
#ifdef TIOCCONS
     if (console) 
	{
	  int on = 1;
	  if (ioctl (ttyfd, TIOCCONS, (unsigned char *)&on) == -1)
	    fprintf(stderr, "kvt: cannot open console\n");
	}
#endif  /* TIOCCONS */
#if defined(_HPUX_SOURCE) || defined (__Lynx__)
      for (i = 0; i < sysconf(_SC_OPEN_MAX); i++)
	if (i != ttyfd)
	  close(i);
#else
      for (i = 0; i < getdtablesize(); i++)
	if (i != ttyfd)
	  close(i);
#endif

      dup(ttyfd);
      dup(ttyfd);
      dup(ttyfd);

      if (ttyfd > 2)
	close(ttyfd);
      
      if (setsid() < 0)
	perror("failed to set process group");
#if defined(TIOCSCTTY)
      ioctl(0, TIOCSCTTY, 0) ;
#endif
      {
	int pgrp = getpid();
	ioctl(0, TIOCSPGRP, (char *)&pgrp);
	setpgid(0,0);
	close(open(ttynam, O_WRONLY, 0));
	setpgid(0,0);
      }

      /* init of termios structure		*/
#if defined (__FreeBSD__) || (__NetBSD__) || defined(__bsdi__)
      ioctl(0,TIOCGETA,(char *)&ttmode);
#else
#   if defined (_HPUX_SOURCE) || defined(__Lynx__)
      tcgetattr(0, &ttmode);
#   else
      ioctl(0,TCGETS,(char *)&ttmode);
#   endif        
#endif
 
#if defined(_HPUX_SOURCE) || defined(__Lynx__)
      ttmode.c_iflag = BRKINT | IGNPAR | ICRNL| IXON;
      ttmode.c_lflag = ISIG|IEXTEN|ICANON|ECHO|ECHOE|ECHOK;
#else
      /* [KDE1 Revival 2026] UTF-8 locale 下置 IUTF8：没有它，行规程（canonical 模式：read、su、
       * passwd、cat、各种 REPL…）的退格只删一个字节——输入「中」再退格，剩下 2 个残字节
       * 送给程序，是断裂的非法 UTF-8。xterm/VTE/konsole 在 UTF-8 模式下都置这一位。 */
      ttmode.c_iflag = BRKINT | IGNPAR | ICRNL| IXON | IMAXBEL
	| (utf8_tty ? IUTF8 : 0);
      ttmode.c_lflag = ISIG|IEXTEN|ICANON|ECHO|ECHOE|ECHOK|ECHOCTL|ECHOKE;
#endif                                                       
      ttmode.c_oflag = OPOST | ONLCR ;
      ttmode.c_cflag = B9600 | CS8 | CREAD;

      ttmode.c_cc[VEOF] = CEOF;
#ifdef ALPHA
      (unsigned) ttmode.c_cc[VEOL] = CEOL;
#else
      ttmode.c_cc[VEOL] = CEOL; 
#endif
      ttmode.c_cc[VINTR] = CINTR;
      ttmode.c_cc[VQUIT] = CQUIT;
      /* [KDE1 Revival 2026] 行编辑的擦除符与 Backspace 键实际发的字节保持一致：用户在选项里选
       * 「Backspace (^H)」时擦除符也得是 ^H，否则 su / passwd / read 这类逐行输入的程序里
       * 退格键只会画出一个 ^H 而删不掉字符 */
      ttmode.c_cc[VERASE] = BackspaceSendsControlH ? CTRL('H') : CERASE;
      ttmode.c_cc[VKILL] = CKILL;
#if defined(_HPUX_SOURCE) || defined(__Lynx__)
      ttmode.c_cc[VSUSP] = CSWTCH;
#else
      ttmode.c_cc[VSUSP] = CSUSP;
#endif
#ifdef VDSUSP
      ttmode.c_cc[VDSUSP] = CDSUSP;
#endif
      ttmode.c_cc[VSTART] = CSTART;
      ttmode.c_cc[VSTOP] = CSTOP;
#ifdef VREPRINT
      ttmode.c_cc[VREPRINT] = CRPRNT;
#endif
#ifdef VDISCARD
      ttmode.c_cc[VDISCARD] = CFLUSH;
#endif
#ifdef VWERASE
      ttmode.c_cc[VWERASE] = CWERASE;
#endif
#ifdef VLNEXT
      ttmode.c_cc[VLNEXT] = CLNEXT;
#endif
#ifdef VSWTC
      ttmode.c_cc[VSWTC] = 0;
#endif                           

#ifdef VSWTCH
      ttmode.c_cc[VSWTCH] = 0;
#endif 
#if VMIN != VEOF
      ttmode.c_cc[VMIN] = 1;
#endif
#if VTIME != VEOL
      ttmode.c_cc[VTIME] = 0;
#endif

      if(mask == 0x7f)
	ttmode.c_cflag = B9600 | PARENB | CS7 | CREAD;
#if defined (__FreeBSD__) || (__NetBSD__) || defined(__bsdi__)
      ioctl(0,TIOCSETA,(char *)&ttmode);
#else
#   ifdef _HPUX_SOURCE
      tcsetattr(0, TCSANOW, &ttmode);
#   else
      ioctl(0,TCSETS,(char *)&ttmode);
#   endif        
#endif
      scr_get_size(&width,&height);
      tty_set_size(0,width,height);


 /* the stuff inspired from rxvt-2.18: */ 
	/* command interpreter path */
	if (argv != NULL)
	  {
	     setgid(getgid()); 
	     setuid(uid); 
	     execvp (argv [0], (char **) argv);
	     error ("can't execute \"%s\"", argv [0]);
	     clean_exit(1);
	  }
	else
	  {
	     const char *argv0, *shell;
	     char* base;

	     if ((shell = getenv ("SHELL")) == NULL || *shell == '\0')
	       shell = "/bin/sh";

	     base = strrchr (shell, '/');
	     argv0 = (base ? base + 1 : shell);
	     if (login_shell)
	       {
		  char * p = (char*) safemalloc((strlen (argv0)+2)*sizeof(char), argv0);
		  p [0] = '-';
		  strcpy (&p [1], argv0);
		  argv0 = p;
	       }
	     setgid(getgid()); 
	     setuid(uid);
	     execlp (shell, argv0, NULL);
	     error ("can't execute \"%s\"", shell);
	     clean_exit(1);
	  }

	/* originally rvxt-2.08:  (Matthias) */

/*       if(login_shell) */
/* 	{ */
/*           char *tmp; */
/* 	  strcpy(argv0,"-"); */
/*           if ((tmp = strrchr(argv[0], '/')) == NULL) */
/*             tmp = argv[0]; */
/*           else */
/*             tmp++; */
/* 	  strcat(argv0,tmp); */
/* 	  argv[0] = argv0; */
/* 	} */
/*       setgid(getgid()); */
/*       setuid(uid); */

/*       execvp(command,(char **)argv); */
/*       error("Couldn't execute %s",command); */
/*       clean_exit(1); */
    } 

  return(ptyfd);
}

/*  Tell the teletype handler what size the window is.  Called after a window
 *  size change.
 */
void tty_set_size(int fd,int width,int height)
{
  struct winsize wsize;
  
  if(fd < 0)
    return;

  wsize.ws_row = (unsigned short)height;
  wsize.ws_col = (unsigned short)width;
  ioctl(fd,TIOCSWINSZ,(char *)&wsize);
}

/*  Initialise the command connection.  This should be called after the X
 *  server connection is established.
 */
void init_command(unsigned char *command,unsigned char **argv)
{
#ifdef GREEK_KBD
  greek_init(GreekMode);
  /*atexit(greek_end);  not necessary */
#endif          
  /*  Enable the delete window protocol.
   */

   /* [KDE1 Revival 2026] 子进程的 pty 行规程要不要按 UTF-8 处理（IUTF8），必须在 fork 之前
   * 判定：fork 之后的子进程里只允许调 async-signal-safe 的函数。 */
  {
    const char *codeset = nl_langinfo(CODESET);
    utf8_tty = (codeset && strcmp(codeset, "UTF-8") == 0);
  }
  if (seq_debug < 0)
    seq_debug = (getenv("KVT_SEQ_DEBUG") != NULL);

   wm_del_win = XInternAtom(display,"WM_DELETE_WINDOW",False); 
   XSetWMProtocols(display,main_win,&wm_del_win,1); 
  
  if ((comm_fd = run_command(command,argv)) < 0) 
    {
      error("Quitting");
      clean_exit(1);
    }

  x_fd = XConnectionNumber(display);
#if defined(_HPUX_SOURCE) || defined(__Lynx__)
  fd_width = sysconf(_SC_OPEN_MAX);
#else
  fd_width = getdtablesize();
#endif

  com_buf_next = com_buf_top = com_buf;
}

/*  Convert the keypress event into a string.
    Matthias: trick: used the composed character from Qt if usefull
 */
static unsigned char *lookup_key(XEvent *ev,int *pcount, unsigned char qt_c)
{
  KeySym keysym;
  static XComposeStatus compose = {NULL,0};
  int count;
  static unsigned char kbuf[KBUFSIZE];
  unsigned char *s, *c;
  int meta;

  count = XLookupString(&ev->xkey,kbuf,KBUFSIZE-1,&keysym,&compose); 
 
  if (count <= 1 && qt_c != '\0'){
    kbuf[0] = qt_c;
    count = 1;
  }

  kbuf[count] = (unsigned char)0;

  meta = ev->xkey.state & Mod1Mask;
  s = NULL;
  /* no longer needed. (Matthias) */
  if((keysym == SecureKeysym)&&((ev->xkey.state &Mod1Mask) == Mod1Mask))
    {
/*       scr_secure(); */
      count = 0;
    }

  else if((keysym == BigFontKeysym)&&((ev->xkey.state &Mod1Mask) == Mod1Mask))
    {
/*       NewFont(BIGGER); */
      count = 0;
    }
  else if((keysym==SmallFontKeysym)&&((ev->xkey.state &Mod1Mask) == Mod1Mask))
    {
/*       NewFont(SMALLER); */
      count = 0;
    }
  else

  if((keysym == PageUpKeysym)&&((ev->xkey.state &Mod1Mask) == Mod1Mask))
    {
      scr_move_up_down(UP);
      count = 0;
    }
  else if((keysym == PageDownKeysym)&&((ev->xkey.state &Mod1Mask) == Mod1Mask))
    {
      scr_move_up_down(DOWN);
      count = 0;
    }
  /* added ShiftMask here to be more like an xterm. (Matthias) */ 
  else if((keysym == PageUpKeysym)&&((ev->xkey.state &ShiftMask) == ShiftMask))
    {
      scr_move_up_down(UP);
      count = 0;
    }
  else if((keysym == PageDownKeysym)&&((ev->xkey.state &ShiftMask) == ShiftMask))
    {
      scr_move_up_down(DOWN);
      count = 0;
    }
#ifdef MAPALERT
  else if((keysym == AlertKeysym)&&((ev->xkey.state &Mod1Mask) == Mod1Mask))
    {
      map_alert = !map_alert;
      count = 0;
    }
#endif
#ifdef GREEK_KBD
  else if(keysym == GreekSwitchKeysym)
    {
      greek_mode_ON = !greek_mode_ON;
      if (greek_mode_ON)
        greek_reset();
      count = 0;
    }
#endif
  /* [KDE1 Revival 2026] 现代终端的复制/粘贴快捷键（1999 年的 kvt 只能鼠标中键粘贴）：
   *   Shift+Insert      粘贴      （xterm 的经典键，各终端通用）
   *   Ctrl+Shift+V      粘贴      （Konsole / gnome-terminal / xfce4-terminal 的默认键）
   *   Ctrl+Shift+C      复制选区  （同上；Ctrl+C 仍然是中断信号）
   * 这几个组合由 kvt 自己消费，不发给子进程。 */
  else if((keysym == XK_Insert
#if XlibSpecificationRelease >= 6
	   || keysym == XK_KP_Insert
#endif
	   ) && (ev->xkey.state & ShiftMask) && !(ev->xkey.state & ControlMask))
    {
      scr_paste_selection();
      count = 0;
    }
  else if((keysym == XK_V) && (ev->xkey.state & (ControlMask|ShiftMask)) == (ControlMask|ShiftMask))
    {
      scr_paste_selection();
      count = 0;
    }
  else if((keysym == XK_C) && (ev->xkey.state & (ControlMask|ShiftMask)) == (ControlMask|ShiftMask))
    {
      scr_copy_selection();
      count = 0;
    }
  else switch(keysym)
    {
      /* introduced BackSpace and Delete mapping (Matthias) */ 
    case XK_BackSpace :
      /* \010 = ^H (BS)  */
      /* \177 = ^? (Del) */
      strcpy(kbuf, BackspaceSendsControlH ? "\010" : "\177");
      count = 1;
      break;
    case XK_Delete :
#if XlibSpecificationRelease >= 6
    case XK_KP_Delete :
#endif
      /* strcpy(kbuf,"\033[3~"); */
      /* strcpy(kbuf, BackspaceSendsControlH ? "\177" : "\010"); */
      strcpy(kbuf, keys[KeySetSend].del);
      count = strlen(kbuf);
      break;

      
    case XK_Up :
#if XlibSpecificationRelease >= 6
    case XK_KP_Up :
#endif
      strcpy(kbuf,(app_cur_keys ? "\033OA" : "\033[A"));
      count = strlen(kbuf);
      break;
    case XK_Down :
#if XlibSpecificationRelease >= 6
    case XK_KP_Down :
#endif
      strcpy(kbuf,app_cur_keys ? "\033OB" : "\033[B");
      count = strlen(kbuf);
      break;
    case XK_Right :
      strcpy(kbuf,app_cur_keys ? "\033OC" : "\033[C");
      count = strlen(kbuf);
      break;
    case XK_Left :
      strcpy(kbuf,app_cur_keys ? "\033OD" : "\033[D");
      count = strlen(kbuf);
      break;
    case XK_KP_F1 :
      strcpy(kbuf,"\033OP");
      count = 3;
      break;
    case XK_KP_F2 :
      strcpy(kbuf,"\033OQ");
      count = 3;
      break;
    case XK_KP_F3 :
      strcpy(kbuf,"\033OR");
      count = 3;
      break;
    case XK_KP_F4 :
      strcpy(kbuf,"\033OS");
      count = 3;
      break;
    case XK_KP_0 :  
      strcpy(kbuf,app_kp_keys ? "\033Op" : "0");
      count = strlen(kbuf);
      break;
    case XK_KP_1 :
      strcpy(kbuf,app_kp_keys ? "\033Oq" : "1");
      count = strlen(kbuf);
      break;
    case XK_KP_2 :
      strcpy(kbuf,app_kp_keys ? "\033Or" : "2");
      count = strlen(kbuf);
      break;
    case XK_KP_3 :
      strcpy(kbuf,app_kp_keys ? "\033Os" : "3");
      count = strlen(kbuf);
      break;
    case XK_KP_4 :
      strcpy(kbuf,app_kp_keys ? "\033Ot" : "4");
      count = strlen(kbuf);
      break;
    case XK_KP_5 :
      strcpy(kbuf,app_kp_keys ? "\033Ou" : "5");
      count = strlen(kbuf);
      break;
    case XK_KP_6 :
      strcpy(kbuf,app_kp_keys ? "\033Ov" : "6");
      count = strlen(kbuf);
      break;
    case XK_KP_7 :
      strcpy(kbuf,app_kp_keys ? "\033Ow" : "7");
      count = strlen(kbuf);
      break;
    case XK_KP_8 :
      strcpy(kbuf,app_kp_keys ? "\033Ox" : "8");
      count = strlen(kbuf);
      break;
    case XK_KP_9 :
      strcpy(kbuf,app_kp_keys ? "\033Oy" : "9");
      count = strlen(kbuf);
      break;
    case XK_KP_Subtract :
      strcpy(kbuf,app_kp_keys ? "\033Om" : "-");
      count = strlen(kbuf);
      break;
    case XK_KP_Separator :
      strcpy(kbuf,app_kp_keys ? "\033Ol" : ",");
      count = strlen(kbuf);
      break;
    case XK_KP_Decimal :
      strcpy(kbuf,app_kp_keys ? "\033On" : ".");
      count = strlen(kbuf);
      break;
    case XK_KP_Enter :
      strcpy(kbuf,app_kp_keys ? "\033OM" : "\r");
      count = strlen(kbuf);
      break;
      /* changed home and end to more modern values (Matthias) */ 
    case XK_Home :
#if XlibSpecificationRelease >= 6
    case XK_KP_Home :
#endif
      /*strcpy(kbuf,"\033[H");*/
      strcpy(kbuf, keys[KeySetSend].home);
      count = strlen(kbuf);
      break;
    case XK_End :
#if XlibSpecificationRelease >= 6
    case XK_KP_End :
#endif
      /*strcpy(kbuf,"\033[F");*/
      strcpy(kbuf, keys[KeySetSend].end);
      count = strlen(kbuf);
      break;
          /* [KDE1 Revival 2026] F1–F4 改发 ESC O P…S：现代 xterm 的缺省键序列，terminfo 的 xterm /
           * xterm-256color 项里 kf1–kf4 也是它。原来的 ESC[11~…14~ 是 xterm 的 oldXtxFKeys 旧式写法，
           * 只对得上早已过时的 xterm-color 那类条目。 */
    case XK_F1 :
      strcpy(kbuf,"\033OP");
      count = 3;
      break;
    case XK_F2 :
      strcpy(kbuf,"\033OQ");
      count = 3;
      break;
    case XK_F3 :
      strcpy(kbuf,"\033OR");
      count = 3;
      break;
    case XK_F4 :
      strcpy(kbuf,"\033OS");
      count = 3;
      break;
    case XK_F5 :
      strcpy(kbuf,"\033[15~");
      count = 5;
      break;
    case XK_F6 :
      strcpy(kbuf,"\033[17~");
      count = 5;
      break;
    case XK_F7 :
      strcpy(kbuf,"\033[18~");
      count = 5;
      break;
    case XK_F8 :
      strcpy(kbuf,"\033[19~");
      count = 5;
      break;
    case XK_F9 :
      strcpy(kbuf,"\033[20~");
      count = 5;
      break;
    case XK_F10 :
      strcpy(kbuf,"\033[21~");
      count = 5;
      break;
    case XK_F11 :
      strcpy(kbuf,"\033[23~");
      count = 5;
      break;
    case XK_F12 :
      strcpy(kbuf,"\033[24~");
      count = 5;
      break;
    case XK_F13 :
      strcpy(kbuf,"\033[25~");
      count = 5;
      break;
    case XK_F14 :
      strcpy(kbuf,"\033[26~");
      count = 5;
      break;
    case XK_Help :
    case XK_F15 :
      strcpy(kbuf,"\033[28~");
      count = 5;
      break;
    case XK_Menu :
    case XK_F16 :
      strcpy(kbuf,"\033[29~");
      count = 5;
      break;
    case XK_F17 :
      strcpy(kbuf,"\033[31~");
      count = 5;
      break;
    case XK_F18 :
      strcpy(kbuf,"\033[32~");
      count = 5;
      break;
    case XK_F19 :
      strcpy(kbuf,"\033[33~");
      count = 5;
      break;
    case XK_F20 :
      strcpy(kbuf,"\033[34~");
      count = 5;
      break;
    case XK_Find :
      strcpy(kbuf,"\033[1~");
      count = 4;
      break;
    case XK_Insert :
#if XlibSpecificationRelease >= 6
    case XK_KP_Insert :
#endif
      /* strcpy(kbuf,"\033[2~"); */
      strcpy(kbuf, keys[KeySetSend].ins);
      count = strlen(kbuf);
      break;
    case XK_Execute :
      strcpy(kbuf,"\033[3~");
      count = 4;
      break;
    case XK_Select :
      strcpy(kbuf,"\033[4~");
      count = 4;
      break;
    case XK_Prior :
#if XlibSpecificationRelease >= 6
    case XK_KP_Prior :
#endif
      strcpy(kbuf,"\033[5~");
      count = 4;
      break;
    case XK_Next :
#if XlibSpecificationRelease >= 6
    case XK_KP_Next :
#endif
      strcpy(kbuf,"\033[6~");
      count = 4;
      break;
#ifdef GREEK_KBD
    default:
      if (greek_mode_ON)
        count = greek_xlat(kbuf, count);
#endif                
    }
  
  *pcount = count;

  /* if meta is pressed, precede message with ESC */
  /* used to set the 8th bit high, but this confuses things
   * for some non-english character sets */
  if((MetaHandling == ESCAPE) && meta &&(count > 0))
    {
      *pcount = count + 1;
      for(c = (kbuf + (count)); c > kbuf ; c--)
	{
	  *c = *(c-1);
	}
      *kbuf = 27;
      *(kbuf+count+1)=0;  
    }
  else if((MetaHandling == BIT) && meta &&(count > 0))
    {
      for(c = kbuf; c < kbuf+count ; c++)
	{
	  *c = *c | 0x80 ;
	}
      *(kbuf+count)=0;
    }
  else
    *(kbuf+count) = 0;
  return (kbuf);
}

/*  Return the next input character after first passing any keyboard input
 *  to the command.  If flags & BUF_ONLY is true then only buffered 
 *  characters are returned and once the buffer is empty the special value 
 *  GCC_NULL is returned.  GCC_NULL is defined as 0x100, so the return value
 *  has to be int. Otherwise NUL will falsely trigger the end of buffer 
 *  condition, and stop output. (VMS does this).
 */

/* made this global since we use it in handle_X_event, too. Matthias */
static int refreshed = 0;

/* [KDE1 Revival 2026] 从 pty 读一块数据，接在缓冲区里尚未消费的字节之后；返回新读到的字节数。
 * ┌─ What : 把 [com_buf_next, com_buf_top) 这段没消费的字节（跨块等待的半个转义序列）挪到缓冲区
 * │         开头，再把新数据读进它后面的空间；每次最多读 COM_BUF_SIZE 字节、读到缓冲区至少半满为止
 * │         （与原 get_com_char 里的读循环一致）。
 * │  Why  : 原来 get_com_char 一读就重置 com_buf_next/com_buf_top，缓冲区里留着半个序列时没法把
 * │         后续数据接上；现在「半个序列 + 后续数据」必须连成一段才能从头解析（见 kvt_sequence_complete）。
 * │         半个序列超过 KVT_SEQ_MAX 仍没到头：OSC（ESC ] 开头）转「跳过」模式续读到终止符（kvt_skip_osc_tail，
 * │         与原实现「默默读完」一致，imgcat / OSC 52 的大段 base64 不会吐到屏幕上）；其余当垃圾丢弃，
 * │         其后内容按文本解析。
 * │  Who  : get_com_char 的阻塞分支（get_token 开头缓冲区为空时）；get_token 开头缓冲区里留着半个序列时。
 * │  When : 读通知到达、需要更多字节时。
 * │  Where: command.c 内部。
 * │  How  : 伪代码：先让「保留段」落在缓冲区开头——未消费段 > 0 且不在开头 → memmove 到开头；
 * │         未消费段 == 0 → 读写指针都回到开头（否则每读完一块，写指针就停在这块的末尾，下一块从那里
 * │         继续写，几十块后爬出缓冲区）；未消费段 > KVT_SEQ_MAX → 是 OSC 则置跳过模式，整段丢弃；
 * │         可读空间 = min(COM_BUF_SIZE, 容量 - 保留段)；循环 read 直到剩余空间 ≤ COM_BUF_SIZE/2 或 read 返回
 * │         EAGAIN（暂时没数据）；read 返回 0/EIO = pty 挂断 → clean_exit(0)；返回读到的字节数 */
static int kvt_fill_com_buf(void)
{
  int count, total, got = 0;
  int keep = (int)(com_buf_top - com_buf_next);

  /* 不变量：从这里起 com_buf_top == com_buf + keep，下面按「容量 - keep」算可读空间才成立 */
  if (keep > 0)
    {
      if (com_buf_next != com_buf)
	{
	  memmove(com_buf, com_buf_next, (size_t)keep);
	  com_buf_next = com_buf;
	  com_buf_top = com_buf + keep;
	}
    }
  else
    com_buf_next = com_buf_top = com_buf;
  if (keep > KVT_SEQ_MAX)
    {
      /* [KDE1 Revival 2026] 超限的是 OSC（ESC ] 开头：imgcat / OSC 52 的大段 base64 之类）→ 不把尾巴当文本吐到
         屏幕上，改走「跳到终止符」模式续读（kvt_skip_osc_tail）；原实现本来就是默默读到终止符为止。
         丢弃后两个指针都要回到缓冲区开头：只动 com_buf_next 的话，下面的 read 会从原来的 com_buf_top
         （已经在缓冲区末尾）继续往后写 2048 字节，越界写进相邻的全局变量（ASan global-buffer-overflow） */
      kvt_skip_osc = (keep >= 2 && com_buf[0] == ESC && com_buf[1] == ']');
      com_buf_next = com_buf_top = com_buf;
      keep = 0;
    }
  total = COM_BUF_SIZE;
  if (total > (int)sizeof(com_buf) - keep)
    total = (int)sizeof(com_buf) - keep;
  while (total > COM_BUF_SIZE/2)
    {
      count = (int)read(comm_fd, com_buf_top, (size_t)total);
      if (count > 0)
	{
	  com_buf_top += count;
	  total -= count;
	  got += count;
	  continue;
	}
      if (count < 0 && errno == EINTR)
	continue;
      /* [KDE1 Revival 2026] read 返回 0 或 EIO：pty 从属端已经没有任何进程持有（子进程关掉了全部 pty 描述符，
         或已退出）——这是终端的挂断，与 xterm 一致直接退出（原代码 get_token 里也有「case EOF: clean_exit(0)」
         的意图，但 get_com_char 的返回值被掩成 8 位，永远到不了那里）。原实现把它当成「没数据」：get_token 带着
         GCC_NULL 进 read_string，读指针被退到缓冲区之前读一字节（ASan global-buffer-overflow）；而且 POLLHUP 让
         读通知不停地触发，GUI 线程空转。pty 在从属端被打开之前 read 只会返回 EAGAIN，不会误判 */
      if (count == 0 || (errno != EAGAIN && errno != EWOULDBLOCK))
	{
	  clean_exit(0);
	  break;
	}
      break;				/* EAGAIN：暂时没有数据 */
    }
  return got;
}

/* [KDE1 Revival 2026] 「超长 OSC 跳过」模式：把 OSC 剩余的串内容丢到终止符为止。
 * ┌─ What : 缓冲区里没有待处理字节就先读一块；然后从头扫描，丢弃到下面任一情况为止——
 * │         BEL / CAN / SUB → 丢弃它，结束跳过模式；ESC \（ST）→ 丢弃两字节，结束跳过模式；
 * │         ESC + 其它字节 → OSC 取消，不丢这个 ESC，结束跳过模式（get_token 从它起正常解析另一个
 * │         转义序列——与 process_xterm_sequence 的取消规则相同）；ESC 后一字节还没到 → 留着 ESC 等下一块。
 * │  Why  : 超过 KVT_SEQ_MAX 的半个 OSC 已经被 kvt_fill_com_buf 丢掉了开头，之后的字节若按普通文本解析，
 * │         大段 base64 的尾巴会刷满屏幕；原实现是默默读到终止符为止，这里保持同样的效果。
 * │  Who  : get_token 开头（kvt_skip_osc 置位期间每次读通知）。
 * │  When : kvt_skip_osc 为真时，先于一切解析。
 * │  Where: command.c 内部。
 * │  How  : 伪代码：先读一块（非阻塞；跳过模式下留下的至多一个 ESC 会先挪到开头），没读到任何字节 → 返回「还要等」；
 * │           逐字节扫描：BEL/CAN/SUB → 消费并结束；ESC → 看下一字节（没到 → 保留 ESC、返回等；'\\' → 消费并结束；
 *                                                            其它 → 不消费、结束，交给正常解析）；其它 → 丢弃 */
static int kvt_skip_osc_tail(void)
{
  unsigned char *p, *end;

  kvt_fill_com_buf();			/* 非阻塞读：每次读通知都把新到的字节接进来（剩下的 ESC 会被挪到缓冲区开头） */
  if (com_buf_next >= com_buf_top)
    return -1;
  p = com_buf_next;
  end = com_buf_top;
  while (p < end)
    {
      if (*p == 7 || *p == 0x18 || *p == 0x1a)
	{
	  com_buf_next = p + 1;
	  kvt_skip_osc = 0;
	  return 0;
	}
      if (*p == ESC)
	{
	  if (p + 1 >= end)
	    {
	      com_buf_next = p;		/* ESC 后一字节还没到：留着，下一块再判 */
	      return -1;
	    }
	  if (p[1] == '\\')
	    com_buf_next = p + 2;	/* ST：OSC 结束 */
	  else
	    com_buf_next = p;		/* OSC 被取消：从这个 ESC 起正常解析 */
	  kvt_skip_osc = 0;
	  return 0;
	}
      p++;
    }
  com_buf_next = end;			/* 整块都在 OSC 串里：全部丢弃 */
  return -1;
}

static unsigned int get_com_char(int flags)
{
  fd_set in_fdset;
  int retval;
  unsigned char val;
  struct itimerval value;
/*   static int refreshed = 0; */

  /* If there have been a lot of new lines, then update the screen */
  /* What the heck I'll cheat and only refresh less than every page-full.
   * the number of pages between refreshes is refresh_nl_limit, which
   * is incremented here because we must be doing flat-out scrolling. */
  /* refreshing should be correct for small scrolls, because of the 
   * time-out */
  if(refresh_nl_count > refresh_nl_limit*MyWinInfo.cheight)
    {
      if(refresh_nl_limit < MAX_REFRESH_PERIOD)
	refresh_nl_limit++;
      refresh_nl_count = 0;
      refreshed = 1;
      screen_refresh();
    }

  /* If we have characters already read in. return one */
  if (com_buf_next < com_buf_top)
    {
      refreshed = 0;
      return((unsigned int) (*com_buf_next++ & mask) );
    }
  /* Nothing to read, either return now or continue and wait */

  if (flags & BUF_ONLY) {
    refresh_nl_count = 0;
    refresh_nl_limit = 1; 
    if(!refreshed)
      screen_refresh();
    refreshed = 1;
    /* scrollbar movements are done in screen_refresh now (Matthias) */
    /*	  sbar_show(MyWinInfo.cheight+MyWinInfo.sline_top-1,MyWinInfo.offset,
	  MyWinInfo.offset + MyWinInfo.cheight -1); */
    XFlush(display);
    return ((unsigned int) GCC_NULL); 
  }

/*   for (;;)  */
/*     { */
       /* process any X events that are pending */ 
/*       while(XPending(display)) */
/* 	{ */
 /* 	  refreshed = 0;	   */
/* 	  get_X_event(); */
/* 	} */

       /* Nothing to do! */ 
       FD_ZERO(&in_fdset); 
       FD_SET(comm_fd,&in_fdset); 


       /* select handling slightly changed. Yet the "main" select (with blocking)
	  is inside the Qt event loop. Important. Matthias */

/*         value.it_value.tv_usec = 1000;   */
/*         value.it_value.tv_sec = 0;   */
/*         if(!refreshed)   */
/* 	  retval = select(fd_width,&in_fdset,NULL,NULL,&value.it_value);  */
/*         else   */
/* 	  retval = select(fd_width,&in_fdset,NULL,NULL,NULL);  */


/*        if (!refreshed){ */
/* 	 value.it_value.tv_usec = 1000;   */
/* 	 value.it_value.tv_sec = 0;   */
/*        } */
/*        else { */
/* 	 value.it_value.tv_usec = 0;   */
/* 	 value.it_value.tv_sec = 0;   */
/*        } */
       if (!refreshed){
	 value.it_value.tv_usec = 0;  
	 value.it_value.tv_sec = 1;  
       }
       else {
	 value.it_value.tv_usec = 0;  
	 value.it_value.tv_sec = 1;  
       }
       retval = select(fd_width,&in_fdset,NULL,NULL,&value.it_value); 


     /* See if we can read from the application */
       if(FD_ISSET(comm_fd,&in_fdset))
	{
	  /* [KDE1 Revival 2026] 读循环挪进 kvt_fill_com_buf：新数据接在未消费的半个序列之后，
	     不再重置 com_buf_next / com_buf_top（读法与原循环相同） */
	  if (kvt_fill_com_buf() > 0)
	    {
	      val = *com_buf_next++;
	      refreshed = 0;
	      return((unsigned int) (val & mask));
	    }
	}
      /* If the select statement timed out, we better update the screen */
       if(retval == 0 ) 
	 {
	  refresh_nl_count = 0;
	  refresh_nl_limit = 1; 
	  if(!refreshed)
	    screen_refresh();
	  refreshed = 1;
/* scrollbar movements are done in screen_refresh now (Matthias) */
/*	  sbar_show(MyWinInfo.cheight+MyWinInfo.sline_top-1,MyWinInfo.offset,
		    MyWinInfo.offset + MyWinInfo.cheight -1); */
	  XFlush(display);
	}

      return (unsigned int) GCC_NULL;
}

/****************************************************************************
 * Receive and process an X event
 **************************************************************************/

/* get to handle.   Matthias */ 
int handle_X_event(XEvent event, unsigned char qt_c)
{
  /* no longer needed. Matthias */ 
/*   XEvent event; */
  unsigned char *s;
  int count;
  Window root, child;
  int root_x, root_y, x, y;
  unsigned int mods;
  static Time buttonpress_time=0;
  static unsigned int clicks=1;

  /* this was set in get_com_char originally. Matthias */ 
  refreshed = 0;

  /* no longer needed. Matthias */ 
/*   XNextEvent(display,&event); */
  switch(event.type)
    {
    case KeyPress:
      s = lookup_key(&event,&count, qt_c);
      send_string(s,count);
      return 0;
    case ClientMessage:
      if (event.xclient.format == 32 && event.xclient.data.l[0] == wm_del_win)
	clean_exit(0);
      return 0;
    case MappingNotify:
      XRefreshKeyboardMapping(&event.xmapping);
      return 0;
    case GraphicsExpose:
    case Expose:
      if (!size_set) 
	{	      
	  /*  Force a window resize if an exposure event
	   *  arrives before the first resize event.
	   */
	  resize_window(0,0);
	  size_set = 1;
	}
      if(event.xany.window==vt_win)
	{
	  scr_refresh(event.xexpose.x,event.xexpose.y,
		      event.xexpose.width,event.xexpose.height);
	  return 0;
	}
      /* no longer needed */
/*       else  */
/* 	{ */
/* 	  while(XCheckTypedWindowEvent (display, event.xany.window, Expose, */
/* 					&dummy)); */
/* 	  while(XCheckTypedWindowEvent (display, event.xany.window,  */
/* 					GraphicsExpose, &dummy)); */

/* 	} */
      return 0;
    case VisibilityNotify:
      /* Here's my conclusiion:
       * If the window is completely onobscured, use bitblt's
       * to scroll. Even then, they're only used when doing partial
       * screen scrolling. When partially obscured, we have to fill
       * in the GraphicsExpose parts, which means that after each refresh,
       * we need to wait for the graphics expose or Noexpose events, 
       * which ought to make things real slow! */
      if(event.xvisibility.state == VisibilityUnobscured)
	{
  	  scr_refresh(0,0,MyWinInfo.cwidth,MyWinInfo.cheight); 
/* 	  refresh_type = FAST; */
	  /* use slow here. FAST seems to be buggy sometimes. (Matthias) */ 
	  refresh_type = SLOW;
	}
      else if(event.xvisibility.state == VisibilityPartiallyObscured)
	{
	  refresh_type = SLOW;
  	  scr_refresh(0,0,MyWinInfo.cwidth,MyWinInfo.cheight);  
	}
      else
	{
	  refresh_type = DONT_BOTHER;
	}
      break;

    case FocusIn:
      scr_focus(1);
      return 0;
    case FocusOut:
      scr_focus(0);
      return 0;
    case ConfigureNotify:
      resize_window(0,0);
      size_set = 1;
      return 0;
    case ButtonPress:
      if (event.xany.window == vt_win)
	{
	    if (mouse_rep && ((event.xbutton.state & ShiftMask) == 0)
		&& !mouse_block) {
		mouse_report (&(event.xbutton), 0);
		return 1;
	    } else {
	      switch (event.xbutton.button)
		{
		case Button1 :
		  /* recognize multiclick. bmg */
		    if (event.xbutton.time-buttonpress_time < MULTICLICK_TIME) {
		    clicks++;
		  } else {
		    clicks = 1;
		  }

		    /* don't react two times on the same event */
		    /* Matthias */
		    if (event.xbutton.time == buttonpress_time)
			clicks--;
		  buttonpress_time = event.xbutton.time;

		  scr_start_selection(clicks, event.xbutton.x,event.xbutton.y);
		  return 0;
		  /* deactivated since Button3 is for popupmenu. Matthias */ 
		  /* case Button3 : */
		  /* scr_extend_selection(event.xbutton.x,event.xbutton.y); */

		  /* Scroll up */
		case Button4:
		    MyWinInfo.offset += 3;
		    
		    /* check to make sure we aren't at the top already */
		    if (MyWinInfo.offset > MyWinInfo.sline_top)
			{
			    MyWinInfo.offset = MyWinInfo.sline_top;
			}
		    screen_refresh();
		    return 0;

		    /* Scroll down */
		case Button5:
		    MyWinInfo.offset -= 3;

		    /* check to make sure we aren't at the bottom already */
		    if (MyWinInfo.offset < 0)
			{
			    MyWinInfo.offset = 0;
			}
		    screen_refresh();
		    return 0;
		default:
		  return 0;
		}
	    }
	}
      return 0;
    case ButtonRelease:
      if (event.xany.window == vt_win)
	{
	    if (mouse_rep && ((event.xbutton.state & ShiftMask) == 0)
		&& !mouse_block) {
		mouse_report (&(event.xbutton), 1);
		return 1;
	    } else {
	      switch (event.xbutton.button)
		{
		case Button1:
		  /* no longer needed bmg */
		  /* case Button3: */

		  scr_make_selection(event.xbutton.time);
		  return 0;
		case Button2:
		    if ((event.xbutton.state & Mod1Mask) == 0)
			scr_paste_selection();
		  return 0;
		}
	    }
	}
      return 0;
    case MotionNotify:

      if (event.xany.window == vt_win && 
	  ((event.xbutton.state & Button1Mask) == Button1Mask)
	   && !(event.xbutton.state & Button2Mask))
	{
	  while(XCheckTypedWindowEvent(display, vt_win, MotionNotify, &event));
	  XQueryPointer(display,vt_win,&root,&child,
			&root_x,&root_y,&x,&y,&mods);
	  scr_extend_selection(x,y);
	  return 0;
	}
      return 0;
    default:
      return 0;
    }

    return 0;
}




/* [KDE1 Revival 2026] 发往子进程的「待发队列」与 pty 可写监视。
 * ┌─ What : send_string 写 pty 遇 EAGAIN（tty 输入队列满）时不再原地重试，把剩余字节排进队列、
 * │         打开 QSocketNotifier::Write（main.C 的 kvt_watch_pty_write），pty 可写时由 kVt::pty_writable
 * │         调 kvt_flush_pending 续发；队列空了就关监视。
 * │  Why  : comm_fd 以 O_NDELAY 打开，原实现对 write 返回 -1 既不 break 也不等待——往暂时不读 stdin 的
 * │         子进程粘贴大段带换行的文本（shell 正忙、vim 里 :!sleep、ssh 网络停顿）或 raw 模式程序不读时，
 * │         tty 输入队列（4096 字节）满后 write 恒返回 EAGAIN，GUI 线程在 while 里死循环：窗口冻结、
 * │         CPU 100%、无法取消（实测 100 KB 多行文本粘到 sh -c 'sleep 60' 即复现）。子进程退出后 write
 * │         返回 EIO，同样死循环。xterm 的做法就是把发不出去的数据缓存起来、等 pty 可写再发。
 * │  Who  : send_string（键盘、粘贴、鼠标上报、cprintf 应答）→ kvt_pending_append / kvt_flush_pending。
 * │  When : 每次 send_string；pty 可写（事件循环回调）；队列上限 8 MB，超过即丢弃并报错一次。
 * │  Where: command.c（本处）；监视对象在 main.C main() 里创建。
 * │  How  : 伪代码：
 * │           发送(buf, n)：队列非空 → 追加到队列后尝试冲刷（保持顺序），返回
 * │                            否则直接写；写满（EAGAIN / 返回 0）→ 剩余入队、开监视；EINTR 重试；
 * │                            其它错误（EIO 等）→ 丢弃；写完返回
 * │           冲刷()：循环写队列头部；EAGAIN 停；致命错误整队丢弃；剩余前移；按「队列是否非空」开关监视 */
static unsigned char *kvt_pending = NULL;
static int kvt_pending_len = 0;
static int kvt_pending_cap = 0;
#define KVT_PENDING_MAX	(8*1024*1024)

extern void kvt_watch_pty_write(int on);	/* main.C */
void kvt_flush_pending(void);

static void kvt_pending_append(const unsigned char *p, int n)
{
  if (n <= 0)
    return;
  if (kvt_pending_len + n > KVT_PENDING_MAX)
    {
      static int reported = 0;
      if (!reported)
	{
	  error("pty output queue full, dropping %d bytes", n);
	  reported = 1;
	}
      return;
    }
  if (kvt_pending_len + n > kvt_pending_cap)
    {
      int cap = kvt_pending_cap ? kvt_pending_cap : 4096;
      unsigned char *nb;
      while (cap < kvt_pending_len + n)
	cap *= 2;
      nb = (unsigned char *)realloc(kvt_pending, (size_t)cap);
      if (!nb)
	{
	  error("out of memory, dropping %d bytes for the pty", n);
	  return;
	}
      kvt_pending = nb;
      kvt_pending_cap = cap;
    }
  memcpy(kvt_pending + kvt_pending_len, p, (size_t)n);
  kvt_pending_len += n;
}

void kvt_flush_pending(void)
{
  int off = 0;

  if (kvt_pending_len <= 0)
    {
      kvt_watch_pty_write(0);
      return;
    }
  while (off < kvt_pending_len)
    {
      int w = (int)write(comm_fd, kvt_pending + off, (size_t)(kvt_pending_len - off));
      if (w > 0)
	{
	  off += w;
	  continue;
	}
      if (w < 0 && errno == EINTR)
	continue;
      if (w < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
	{
	  /* EIO 等：子进程已关闭 pty 这一端，队列里的内容没有去处了 */
	  off = kvt_pending_len;
	  break;
	}
      break;			/* EAGAIN / 0：等下一次可写 */
    }
  if (off > 0)
    {
      memmove(kvt_pending, kvt_pending + off, (size_t)(kvt_pending_len - off));
      kvt_pending_len -= off;
    }
  kvt_watch_pty_write(kvt_pending_len > 0);
}

/*  Send count characters directly to the command.
 */
void send_string(unsigned char *buf,int count)
{
  int i;

  if (count <= 0)
    return;

  /* 队列里还有没发完的：新内容接在后面一起发（先到的先到） */
  if (kvt_pending_len > 0)
    {
      kvt_pending_append(buf, count);
      kvt_flush_pending();
      return;
    }

  i = 0;
  while(i < count)
    {
      int w = (int)write(comm_fd, buf + i, (size_t)(count - i));
      if(w > 0)
	{
	  i += w;
	  continue;
	}
      if (w < 0 && errno == EINTR)
	continue;
      if (w < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
	break;			/* EIO 等：子进程已关闭 pty，丢弃 */
      /* EAGAIN（或返回 0 = 流控停止）：剩余字节排队，等 pty 可写再发 */
      kvt_pending_append(buf + i, count - i);
      kvt_watch_pty_write(1);
      return;
    }
}




/*  Send printf formatted output to the command.  Only used for small ammounts
 *  of data.
 */
void cprintf(unsigned char *fmt,...)
{
  va_list args;
  static unsigned char buf[1024];
  
  va_start(args,fmt);
  

  vsprintf(buf,fmt,args);
  va_end(args);
  send_string(buf,strlen(buf));
}

/***************************************************************************
 * Read a text string from the input buffer 
 **************************************************************************/
void read_string()
{
  unsigned char *ptr,c;
  int nl_count = 0;

  /* point to the start of the string */
  com_buf_next--;
  ptr = com_buf_next;

  while(com_buf_next < com_buf_top)
    {
      c = *com_buf_next;
      if(c>=' ' || c == '\n' || c == '\r' || c == '\t') 
	{
	  com_buf_next++;
	  if(c == '\n')
	    nl_count++;

	  /* should have MyWinInfo.cheight instead of 4 */
	  /*	  if(nl_count > 4)*/
	  if(refresh_nl_count + nl_count  > refresh_nl_limit*MyWinInfo.cheight)
	    {
	      refresh_nl_count += nl_count;
	      scr_add_lines(ptr,nl_count,com_buf_next - ptr);
	      return;
	    }
	}
      else
	{
	  refresh_nl_count += nl_count;
	  scr_add_lines(ptr,nl_count,com_buf_next - ptr);
	  return;
	}	
    }
  refresh_nl_count += nl_count;
  scr_add_lines(ptr,nl_count,com_buf_next - ptr);

  return;
}


/* [KDE1 Revival 2026] 判断缓冲区里从 com_buf_next 起（刚读走的 ESC 之后）的转义序列是否已经完整到达。
 * ┌─ What : 按各解析器（process_escape_sequence_after / process_csi_sequence / process_xterm_sequence /
 * │         process_robs_sequence / process_print_pipe）的读法逐字节向前「空扫」，不消费字节、无副作用，
 * │         回答「解析器读完这个序列所需的字节都在缓冲区里了吗」。
 * │  Why  : 解析器内部原来用 get_com_char(0) 读后续字节，缓冲区一空就在 GUI 线程里 select 最长 1 秒：
 * │         程序停在半个序列上（ESC G T 1;2;3;4;N 要再读 N 个字节：实测 N=5 冻 6 秒，N=999 冻 17 分钟），
 * │         任何 CSI / OSC 跨块到达都顿一下。现在 get_token 只在序列完整时才调用解析器：不完整就把 ESC
 * │         退回缓冲区，下一块到达后接在后面从头解析——解析器永远不必等。解析器在读完 final 字节之前
 * │         没有副作用（CSI 中间夹的 C0 也只在真正解析时执行一次），所以「空扫一遍再从头解析」与
 * │         一次读完结果相同。
 * │  Who  : get_token 的 ESC 分支。
 * │  When : 每次读到 ESC 之后、调用 process_escape_sequence 之前。
 * │  Where: 只看 com_buf[com_buf_next, com_buf_top)。
 * │  How  : 伪代码（状态机；字节先 & mask，与 get_com_char 的返回值一致；任何一步缓冲区用尽 → 返回 0）：
 * │           ESC 之后的那一字节：'[' → CSI；']' → OSC；'(' ')' '#' → 再读 1 字节即完整；'G' → ROBS；
 * │                              其它 → 完整；又是 ESC → 前一个序列作废，留在「ESC 之后」再等一字节
 * │                              （ESC ESC c 必须扫成 3 字节的完整序列，解析器才会执行里面的 reset）
 * │           CSI：CAN/SUB → 完整；ESC → 回到「ESC 之后」；C0 → 跳过；数字 → 记进首个参数（饱和计数同解析器）；
 * │                紧跟 '[' 的私有前缀 < = > ? → 跳过；其它 0x20–0x3F → 首个参数到此为止，继续；
 * │                ≥ 0x40 是 final：'i' 且首个参数 == 5 → 进入打印块；否则 → 完整
 * │           打印块（ESC [ 5 i）：按 process_print_pipe 的匹配法找 4 字节终止符 ESC [ 4 i
 * │                （已匹配前缀遇到不符字节就清零、该字节不重新当开头），匹配满 4 字节 → 完整
 * │           OSC：BEL / CAN / SUB → 完整；ESC → 再读 1 字节：'\\' → 完整，否则回到「ESC 之后」
 * │                以这字节另起序列继续扫（这字节也是 ESC 就照上条规则再等一字节）；
 * │                其它字节 → 继续
 * │           ROBS：读 1 字节 c1；然后读参数：数字与 '-' 累值（'-' 同时翻转负号标志，与解析器同式），
 * │                ';' 结束本参数继续，其它字节结束参数并结束序列，参数最多 999 个；
 * │                结束后 c1 == 'T' 且参数 ≥ 5 个 → 再读 min(末参数, 999) 字节才完整（末参数 ≤ 0 则不读）
 * └──────────────────────────────────────────────────────────────────────────── */
enum { KVT_ST_ESC, KVT_ST_ONE, KVT_ST_CSI, KVT_ST_PRINT, KVT_ST_OSC, KVT_ST_OSC_ESC,
       KVT_ST_ROBS_C1, KVT_ST_ROBS_ARGS, KVT_ST_ROBS_TEXT };

/* ESC 之后的那一个字节决定序列种类；返回后续状态，-1 = 序列到此为止 */
static int kvt_esc_next_state(int c)
{
  switch (c) {
  case '[': return KVT_ST_CSI;
  case ']': return KVT_ST_OSC;
  case '(': case ')': case '#': return KVT_ST_ONE;
  case 'G': return KVT_ST_ROBS_C1;
  default: return -1;
  }
}

static int kvt_sequence_complete(void)
{
  unsigned char *p = com_buf_next, *end = com_buf_top;
  int state = KVT_ST_ESC, c, c1 = 0;
  int first_open = 1, csi_first = 0;	/* CSI 首个参数 */
  long first = 0;
  int pm = 0;				/* 打印块终止符已匹配的字节数 */
  int nargs = 0, negative = 0, remaining = 0;	/* ROBS 参数 */
  long val = 0, last = 0;
  static const char print_end[4] = "\033[4i";

#define KVT_SCAN_NEXT() (c = (p < end) ? (int)(*p++ & mask) : -1)
  for (;;)
    {
      if (KVT_SCAN_NEXT() < 0)
	return 0;			/* 缓冲区用尽：半个序列 */
      switch (state)
	{
	case KVT_ST_ESC:
	case KVT_ST_OSC_ESC:
	  if (state == KVT_ST_OSC_ESC && c == '\\')
	    return 1;			/* ST：OSC 结束 */
	  /* [KDE1 Revival 2026-11-30] ESC 后面又是 ESC：前一个序列到此作废，这个 ESC 才是下一个序列的
	     开头（DEC / ECMA-48 的取消规则，xterm 同）——所以序列还没到头，要等它后面的字节 */
	  if (c == ESC)
	    {
	      state = KVT_ST_ESC;
	      continue;
	    }
	  state = kvt_esc_next_state(c);
	  if (state < 0)
	    return 1;
	  if (state == KVT_ST_CSI)
	    {
	      first = 0;
	      first_open = 1;
	      csi_first = 1;
	    }
	  else if (state == KVT_ST_ROBS_C1)
	    {
	      nargs = 0;
	      negative = 0;
	      val = 0;
	    }
	  continue;

	case KVT_ST_ONE:
	  return 1;

	case KVT_ST_CSI:
	  if (csi_first)
	    {
	      csi_first = 0;
	      if (c >= '<' && c <= '?')
		continue;		/* 紧跟 '[' 的私有前缀：解析器不记参数 */
	    }
	  if (c == 0x18 || c == 0x1a)
	    return 1;			/* CAN/SUB：解析器取消序列 */
	  if (c == ESC)
	    {
	      state = KVT_ST_ESC;	/* 解析器另起一个转义序列 */
	      continue;
	    }
	  if (c >= '0' && c <= '9')
	    {
	      if (first_open)
		first = (first > 6553) ? 65535 : first * 10 + (c - '0');
	      continue;
	    }
	  if (c < ' ')
	    continue;			/* C0：解析器执行后继续读，不记参数 */
	  first_open = 0;
	  if (c >= 0x40)			/* final 字节 */
	    {
	      if (c == 'i' && first == 5)
		{
		  state = KVT_ST_PRINT;	/* ESC [ 5 i：开始打印块 */
		  pm = 0;
		  continue;
		}
	      return 1;
	    }
	  continue;			/* 0x20–0x3F：参数分隔 / 中间字节 */

	case KVT_ST_PRINT:
	  if (c == (int)(unsigned char)print_end[pm])
	    {
	      if (++pm == 4)
		return 1;
	      continue;
	    }
	  pm = 0;
	  continue;

	case KVT_ST_OSC:
	  if (c == 7 || c == 0x18 || c == 0x1a)
	    return 1;			/* BEL 结束 / CAN、SUB 取消 */
	  if (c == ESC)
	    state = KVT_ST_OSC_ESC;
	  continue;

	case KVT_ST_ROBS_C1:
	  c1 = c;
	  state = KVT_ST_ROBS_ARGS;
	  continue;

	case KVT_ST_ROBS_ARGS:
	  if ((c >= '0' && c <= '9') || c == '-')
	    {
	      if (c == '-')
		negative = 1 - negative;
	      if (val < 100000000000000000L)
		val = val * 10 + (c - '0');
	      continue;
	    }
	  last = negative ? -val : val;
	  nargs++;
	  val = 0;
	  if (c == ';' && nargs < 999)
	    continue;
	  if (c1 == 'T' && nargs >= 5 && last > 0)
	    {
	      remaining = (last > 999) ? 999 : (int)last;
	      if (remaining > 0)
		{
		  state = KVT_ST_ROBS_TEXT;
		  continue;
		}
	    }
	  return 1;

	case KVT_ST_ROBS_TEXT:
	  if (--remaining <= 0)
	    return 1;
	  continue;
	}
    }
#undef KVT_SCAN_NEXT
}

/***************************************************************************
 * Read and process output from the application
 ***************************************************************************/
void get_token()
{
   unsigned int c;	/* magic token GCC_NULL is 0x100 so need an int*/


   /* somewhat changed. Matthias */
   /* Wait for something to do! */

   /* [KDE1 Revival 2026] 上一块尾部留着半个转义序列（见下方 ESC 分支与 kvt_sequence_complete）：
      先把新到的数据接在它后面再重新解析；没有新数据就直接回去等下一次通知。
      「超长 OSC 跳过」模式（见 kvt_skip_osc_tail）优先：丢弃到终止符为止，剩下的字节照常解析。
      伪代码：
        若已在跳过模式 → 跳到终止符，没到头就回去等通知
        否则若缓冲区里留着半个序列 → 续读一块；没读到新字节就回去等通知
        续读这一步里标志可能刚翻转（见下）→ 再判一次跳过模式，是则跳到终止符，没到头就回去等通知
        照常取字符解析 */
   if (kvt_skip_osc)
     {
       if (kvt_skip_osc_tail() < 0)
	 return;
     }
   else if (com_buf_next < com_buf_top && kvt_fill_com_buf() <= 0)
     return;
   /* [KDE1 Revival 2026] 标志可能在 kvt_fill_com_buf 内翻转：留着的那半个序列这次刚好超过 KVT_SEQ_MAX，
      kvt_fill_com_buf 把它丢弃并置 kvt_skip_osc，接着又在同一次调用里读了下一块——若不在这里重判，
      这一块（OSC 串的后续内容）会被当成正文上屏（超大 OSC 52 / imgcat 负载的尾巴刷满屏幕）。
      填充过程中刚进入跳过模式的，这一块也交给 kvt_skip_osc_tail 丢弃 */
   if (kvt_skip_osc)
     {
       if (kvt_skip_osc_tail() < 0)
	 return;
     }

   c = get_com_char(0);
   /* [KDE1 Revival 2026] 缓冲区本来是空的、select 又被信号打断（EINTR）而没读到数据：没有东西可解析，直接回去
      等下一次通知。原来会带着 GCC_NULL（0x100 ≥ ' '）进 read_string()，它一进来就把读指针退一格——
      轻则屏幕上多出一个上一块末尾的字节，重则退到缓冲区之前读一字节（ASan global-buffer-overflow） */
   if (c == (unsigned int) GCC_NULL)
     return;
   do {
     /* Got a character. Figure out what to do with it. */
      if(c>=' ' || c == '\n' || c == '\r' || c == '\t')
	read_string();
      else
	{
	  scr_utf8_flush();	/* [KDE1 Revival 2026] 控制字符打断了一个没收全的多字节字符：按 U+FFFD 上屏 */
	  switch(c)
	    {
	    case 0:         /* NUL does nothing */
	      break;
	    case EOF:
	      clean_exit(0);
	      break;
	    case 5:
	      cprintf("\033[?1;2c");/* I'm a VT100 w/ advanced video options */
	      break;
	    case 0xb:
	      scr_index(1);
	      break;
	    case 0xc:
	      scr_index(1);
	      break;
	    case ESC:
	      scr_utf8_flush();	/* [KDE1 Revival 2026] 半个多字节字符不可能再完整：按替换符上屏 */
	      /* [KDE1 Revival 2026] 序列没到头（缓冲区里没有解析器读完它所需的全部字节）：不让解析器去等——
	         做一遍块结束的刷新整理，把 ESC 退回缓冲区，等下一块到达后从头解析整个序列
	         （见 kvt_sequence_complete） */
	      if (!kvt_sequence_complete())
		{
		  /* 空扫不消费字节：先假装缓冲区已读尽，借 get_com_char(BUF_ONLY) 做块结束的
		     刷新整理（它只在缓冲区非空时才会消费字节），再把 ESC 退回 */
		  unsigned char *after_esc = com_buf_next;
		  com_buf_next = com_buf_top;
		  (void)get_com_char(BUF_ONLY);
		  com_buf_next = after_esc - 1;
		  return;
		}
	      process_escape_sequence();
	      break;
	    case '\b' :
	      scr_backspace();
	      break;
	    case '\007' :	/* bell */
#ifdef MAPALERT
	      if (map_alert) XMapWindow(display,main_win);
#endif
	      XBell(display,0);
	      break;
	    case '\016':
	      scr_choose_charset(1);
	      break;
	    case '\017':
	      scr_choose_charset(0);
	      break;
	    }
	}
      c = get_com_char(1);
   }while(c != (unsigned int) GCC_NULL);
}


#ifdef PRINT_PIPE
void process_print_pipe()
{
  extern char *print_pipe;
  int c = 0;
  int pid, roura[2];
  char escape_seq [4] = "\033[4i";
  char rev_escape_seq [4] = "i4[\033";
  int index = 0;
  FILE *pipe_file=NULL;

  /* ****************** new part **************************** */
  if(pipe(roura)==-1){
    perror("kvt:pipe");
    return;
    }
  pid=fork();
  if(pid<0){
    perror("kvt:fork");
    return;
    }
  if(pid==0){
    if(close(0)==-1 || dup(roura[0])==-1 || close(roura[0])==-1 || close(roura[1])==-1){
      perror("kvt:child:dup");
      exit(1);
      }
    if(execlp(print_pipe,print_pipe,0)==-1){
      perror("kvt:exec");
      exit(1);
      }
    }
  else{
    if(close(roura[0])==-1)
      perror("kvt:close");
    if((pipe_file=fdopen(roura[1],"w"))==NULL)
      perror("kvt:fdopen");
    }        
  /* ********************* end ************************** */

  if (pipe_file == NULL)
    {
    fprintf (stderr, "rxvt: can't open printer pipe!\n");
    return ;
    }
  while (1)
    {
    c = get_com_char(0);
    
    if (c == escape_seq [index])
      index++;
    else 
      if (index)
        for (/*no init'ln*/; index > 0; index--)
          fputc (rev_escape_seq [index-1], pipe_file);
    
    if (index == 4) 
      {
      /* *********** some changes ************ */

      /*fflush (pipe_file);   --fclose flushes too */
      fclose (pipe_file);
      /* waitpid(pid,&stat,WUNTRACED); */
      return ;
      }

    if (index == 0) fputc (c, pipe_file);
    }
}

#endif
  
/* ┌─ [KDE1 Revival 2026-11-30] 刚读到一个 ESC，它后面紧跟的又是 ESC：连续的 ESC 一律作废前一个序列，
// │  最后那个 ESC 才是真正的序列开头。读到非 ESC 的字节交给转义序列处理。
// │  What : 「ESC ESC x」按「ESC x」执行
// │  Why  : 语料末尾留着一个没写完的 ESC、后面紧接 reset（ESC c）时，原来把第二个 ESC 当成
// │        「ESC 之后的那一个字节」直接丢弃，随后的 c 成了普通字符——整个 reset 丢失，终端
// │        被乱码留下的反显、滚动区、边距状态全都救不回（终端模糊测试第 20 份语料，24 份里 1 份）。
// │        同一解析器在 CSI、OSC 里遇 ESC 都是「另起序列、不丢这个 ESC」，这里必须同一规则
// │  Who  : process_escape_sequence（主循环 ESC 分支）、process_xterm_sequence（OSC 被 ESC 取消）
// │  When : ESC 的下一个字节也是 ESC 时
// │  How  : 伪代码：循环 { 读下一个字节 } 只要它还是 ESC；第一个非 ESC 字节 → process_escape_sequence_after。
// │        kvt_sequence_complete 保证走到这里时「ESC ESC」之后至少还有一个字节，不会读空 */
static void kvt_escape_after_esc(void)
{
  int c;
  do
    c = get_com_char(0);
  while (c == ESC);
  process_escape_sequence_after(c);
}

void process_escape_sequence()
{
  int c = get_com_char(0);
  if (c == ESC)
    kvt_escape_after_esc();
  else
    process_escape_sequence_after(c);
}

/* [KDE1 Revival 2026] 处理「ESC 之后已读到的那一个字节」。从 OSC 字符串里被取消出来时，
 * ESC 后面的字节已经被 OSC 的读取循环读走了，不能再走 process_escape_sequence() 重读——
 * 那样会吞掉序列的第二个字节（ESC c 会变成只读到一个 c 之后的字符）。 */
static void process_escape_sequence_after(int c)
{
  int a;

  switch(c)
    {
    case '[':
      process_csi_sequence();
      break;
    case ']':
      process_xterm_sequence();
      break;
    case '(':
      scr_set_charset(0,get_com_char(0));
      break;
    case ')':
      scr_set_charset(1,get_com_char(0));
      break;
    case '7':
      scr_save_cursor();
      break;
    case '8' :
      scr_restore_cursor();
      break;
    case '=' :
      app_kp_keys = 1;
      break;
    case '>' :
      app_kp_keys = 0;
      break;
    case 'D' :
      scr_index(1);
      break;
    case 'E':
      scr_add_lines("\n\r",1,2);
      break;
    case 'M' :
      scr_index(-1);
      break;
    case 'Z' :
      /* cprintf("\033[?6c"); */	/* I am a VT102 */
      cprintf("\033[?1;2c");	/* changed to vt100 (Matthias) */ 
      break;
    case 'c' :                  /* restore power-on values */
      scr_power_on();
      /* [KDE1 Revival 2026] 应用光标键（ESC[?1h）与鼠标上报（ESC[?1000h）也属「开机默认值」，
       * 随 RIS 一并复位（两个标志在本文件，scr_power_on 够不着） */
      app_cur_keys = 0;
      mouse_rep = 0;
      adjust_cursor(mouse_rep);
            /* [KDE1 Revival 2026] 同理：应用小键盘（ESC=）、SGR 鼠标编码、括号粘贴 */
            app_kp_keys = 0;
            sgr_mouse = 0;
            bracketed_paste = 0;
      break;
    case '#':                /* set character size */
      a=get_com_char(0);
      if(a=='8')
	scr_E();
      break;
    case 'H' :               /* horizontal tab set */
      scr_set_tab(1);
      break;
    case 'G' :
      process_robs_sequence();
    default:
      return;
    }
} 


void process_csi_sequence()
{
  int c,n,i,nargs,private=0;
  int arg[ARGS_MAX];
  extern char *display_name;

  arg[0]=0;
  arg[1]=0;

  c = get_com_char(0);
    if (c >= '<' && c <= '?') 
    {
      private = c;
      c = get_com_char(0);
    }

  /*  read any numerical arguments
   *  [KDE1 Revival 2026] 循环重排：序列中间夹着的 C0 控制字符按终端语义「执行后继续解析本序列」
   *  （换行/回车/退格/制表照常生效，其余忽略），CAN/SUB 取消序列。原实现把控制字符当成可打印
   *  字符塞进屏幕并丢弃整个序列。控制字符必须在「记下参数」之前处理：否则 ESC[\n5;5H 会先记下
   *  换行前那个空参数 0，序列被读成 ESC[0;5;5H（光标落到第 1 行）。参数饱和计数：任意长的数字串
   *  不再使 int 溢出（有符号溢出是未定义行为，回绕成负数会一路传进光标/滚动计算）。
   *  伪代码：
   *    循环 {
   *      c 是 C0 控制字符（不是 ESC）→ CAN/SUB：取消序列；换行/回车/退格/制表：执行；读下一个字节，继续
   *      读一串数字 → 记一个参数（缺省 0）
   *      c 是 ESC            → 另起一个转义序列，本序列作废
   *      c 是 ';' 或中间字节 → 读下一个字节，继续读下一个参数
   *      c 是参数后面的控制字符 → 回到循环开头处理
   *      否则（final 字节，或数据读尽）→ 跳出循环
   *    }
   */
  i = 0;
  for (;;)
    {
      if (c != ESC && c < ' ')
	{
	  if (c == 0x18 || c == 0x1a)
	    return;
	  if (c == '\b')
	    scr_backspace();
	  else if (c == '\n' || c == '\r' || c == '\t')
	    scr_add_lines((unsigned char *)&c,0,1);
	  c = get_com_char(0);
	  continue;
	}
      n = 0;
      while (c >= '0' && c <= '9') 
	{
	  n = (n > 6553) ? 65535 : n * 10 + c - '0';
	  c = get_com_char(0);
	}
      if (i < ARGS_MAX)
	arg[i++] = n;
      if (c < '@')
	{
	  if (c == ESC)
	    {
	      process_escape_sequence();
	      return;
	    }
	  if (c >= ' ')
	    c = get_com_char(0);
	  else
	    continue;
	}
      if (!(c < '@'))
	break;
    }
  nargs = i;
  switch (c) 
    {
#ifdef PRINT_PIPE
    case 'i':   /* start print_pipe */
      if (arg[0] == 5) process_print_pipe();
      break;
#endif
    case 'A':	/* cursor up */
      scr_move(0,((arg[0] == 0) ? -1 : -arg[0]),ROW_RELATIVE | COL_RELATIVE);
      break;
    case 'B' :	/* cursor down */
      scr_move(0,((arg[0] == 0) ? 1 : arg[0]),ROW_RELATIVE | COL_RELATIVE);
      break; 
   case 'C' :	/* cursor forward */
      scr_move(((arg[0] == 0) ? 1 : arg[0]),0,ROW_RELATIVE | COL_RELATIVE);
      break;
    case 'D' :	/* cursor back */
      scr_move(((arg[0] == 0) ? -1 : -arg[0]),0,ROW_RELATIVE | COL_RELATIVE);
      break;

      /* the next are from me (Matthias) */ 
    case 'G' :	/* move to col */
      scr_move(((arg[0] == 0) ? 1 : arg[0]-1),0,ROW_RELATIVE);
      break;
    case 'd' :	/* move to row */
      scr_move(0, ((arg[0] == 0) ? 1 : arg[0]-1),COL_RELATIVE);
      break;


    case 'f' :
    case 'H' :	/* position cursor */
      if(nargs==0)
	scr_move(0,0,0);
      else if (nargs == 1)
	scr_move(0,((arg[0]==0)? 0 : (arg[0]-1)),0);
      else 
	scr_move(arg[1] - 1,arg[0] - 1,0);
      break;
    case 'J' :
      scr_erase_screen(arg[0]);
      break;
    case 'K' :
      scr_erase_line(arg[0]);
      break;
    case 'L' :
      scr_insert_delete_lines( (arg[0]==0) ? 1 : arg[0],INSERT);
      break;
    case 'M' :
      scr_insert_delete_lines( (arg[0]==0) ? 1 : arg[0],DELETE);
      break;
    case 'P' :
      scr_insert_delete_characters( (arg[0]==0) ? 1 : arg[0],DELETE);
      break;
    case '@' :
      scr_insert_delete_characters( (arg[0]==0) ? 1 : arg[0],INSERT);
      break;
    case 'c' :
      /* cprintf("\033[?6c");*/	/* I am a VT102 */ 
      cprintf("\033[?1;2c");	/* changed to vt100 (Matthias) */
      break;
    case 's' :		/* 保存光标位置（ANSI.SYS / SCO / xterm 的 ESC[s） */
      if (private == 0)
	{
	  scr_save_cursor();
	  break;
	}
      /* 带私有前缀的形式（ESC[?s）沿用下面的模式设置路径 */
      /* FALLTHROUGH */
    case 'h' :
    case 'l' :
      process_terminal_mode(c,private,nargs,arg);
      break;
    case 'u' :		/* 恢复光标位置（ESC[u） */
      scr_restore_cursor();
      break;
    case 'm' :
      process_sgr_mode(c,private,nargs,arg);
      break;
    case 'n' :		/* request for information */
      switch (arg[0]) 
	{
	case 6 :
	  scr_report_position();
	  break;
        case 7 :
          /* [KDE1 Revival 2026] 原代码把 DISPLAY 的值当格式串（cprintf(display_name)）：
	     值里带 % 就会按格式解析不存在的参数——改成普通字符串参数 */
          cprintf("%s", display_name);
          break;
	}
      break;
    case 'r' :		/* set top and bottom margins */
      /* what's this about? something to do with vi on ESIX systems */
      if (private == '?') break;
      if (nargs < 2 || arg[0] >= arg[1])
	scr_set_margins(0,10000);
      else
	scr_set_margins(arg[0] - 1,arg[1] - 1);
      break;
    case 'g' :                  /* tab clear */
      if((nargs == 1)&&(arg[0] == 3))
	/* clear all tabs stops */
	scr_set_tab(-1);
      else if ((nargs == 0)||((nargs == 1)&&(arg[0] == 0)))
	scr_set_tab(0);
      break;
    case 'X' :
      /* Matthias */
      scr_erase_char(arg[0]);
      break;
    default:
      /* [KDE1 Revival 2026] 未识别的序列静默忽略（xterm 的做法）。现代程序常发 kvt 不支持的
       * 模式（焦点上报、窗口操作 ESC[…t、元键模式…），原来每个都往标准错误打一行，
       * less/vim 一起动就刷屏。排查时设 KVT_SEQ_DEBUG=1 打开。 */
      if (seq_debug)
      fprintf(stderr, "kvt: unknown CSI-sequence '%c'\n", c);
    }
}



/* [KDE1 Revival 2026] 两个模式开关的查询函数（实现在 screen.c 的代码要用，标志在本文件）：
 * 括号粘贴模式 → scr_paste_selection；SGR 鼠标编码 → mouse_report */
int kvt_bracketed_paste(void)
{
  return bracketed_paste;
}

int kvt_sgr_mouse(void)
{
  return sgr_mouse;
}

/* [KDE1 Revival 2026] OSC（ESC ] Ps ; Pt <终止符>）：kvt 只处理设置窗口/图标标题的 0/1/2 号，
 * 其余 OSC（改调色板 OSC 4、设置颜色 OSC 10/11、剪贴板 OSC 52…）读完即丢。
 * ┌─ What : 读序号与串内容，按序号设置标题/图标名。
 * │  Why  : 原实现只认 BEL 为终止符。ECMA-48 规定的终止符是 ST（ESC \），xterm 后来才加了
 * │         BEL 这种简写；tmux 与大量现代 TUI 发的都是 ST 结尾的 OSC。对原实现来说
 * │         「ESC \」只是串里的两个普通字符，字符串始终没结束——其后的所有输出（包括
 * │         ESC c、clear、任何文字）全被吞进标题串，直到流里再出现一个 BEL 字节为止。
 * │         终端模糊测试 24 份语料 14 份命中：reset 命令都救不回，只能关窗口。
 * │  Who  : get_token() 遇到 ESC ] 时调用。
 * │  When : 子进程输出里出现 OSC。
 * │  Where: 字节取自 get_com_char()；序号 0 同时设窗口名与图标名，1 设图标名，2 设窗口名。
 * │  How  : 伪代码：
 * │           读序号（十进制数字串，饱和计数）→ 读并丢弃序号后的一个分隔符「;」
 * │           逐字节读串内容，直到出现下面任一情况：
 * │             BEL                 → 结束，执行
 * │             CAN / SUB           → 取消，不执行（ECMA-48：二者取消进行中的控制序列）
 * │             ESC                 → 再读一字节：
 * │                                    '\'        → 结束，执行（这就是 ST）
 * │                                    数据读尽  → 结束，执行
 * │                                    其它      → 取消本 OSC（不执行），并把这个转义序列
 * │                                                照常处理（process_escape_sequence_after）——
 * │                                                这是 DEC 解析器的规则，也是 reset 能救回终端的前提
 * │             数据读尽（GCC_NULL） → 结束，执行
 * │             其它 C0 控制字符     → 忽略
 * │             可打印 / ≥0x80       → 存入串（满 STRING_MAX 后只丢不存，仍继续读到终止符）
 * └──────────────────────────────────────────────────────────────────────────── */
void process_xterm_sequence()
{
  unsigned char string[STRING_MAX+1];
  int c,n,i,arg;

  c = get_com_char(0);
  n = 0;
  while (c >= '0' && c <= '9')
    {
      n = (n > 6553) ? 65535 : n * 10 + c - '0';
      c = get_com_char(0);
    }
  arg = n;
  if (c == ';')			/* 序号后的分隔符 */
    c = get_com_char(0);
  i = 0;
  for (;;)
    {
      if (c == 7 || c == GCC_NULL)
	break;			/* 结束：执行 */
      if (c == 0x18 || c == 0x1a)
	return;			/* 取消：不执行 */
      if (c == ESC)
	{
	  c = get_com_char(0);
	  if (c == '\\' || c == GCC_NULL)
	    break;		/* ST，或数据读尽：执行 */
	  if (c == ESC)
	    kvt_escape_after_esc();	/* [2026-11-30] ESC 后又是 ESC：从这个 ESC 起另起序列 */
	  else
	    process_escape_sequence_after(c);	/* 取消本 OSC，转义序列照常处理 */
	  return;
	}
      if (c >= ' ')
	{
	  if (i < STRING_MAX)
	    string[i++] = c;
	}
      c = get_com_char(0);
    }
  string[i] = 0;
  switch (arg)
    {
    case 0 :
      change_window_name(string);
      change_icon_name(string);
      break;
    case 1 :
      change_icon_name(string);
      break;
    case 2 :
      change_window_name(string);
      break;
    }
}


void process_terminal_mode(int c,int private,int nargs,int *arg)
{
  int mode;
  mode = (c == 'h') ? HIGH : LOW;
  if (private == '?') 
    {
      switch (arg[0]) 
	{
	case 1 :
	  app_cur_keys = (mode == HIGH);
	  break;
	case 3:
	  /* [KDE1 Revival 2026] DECCOLM（132/80 列模式）：与 xterm 的缺省行为（allowColumnMode 关）一致，
	   * 不改窗口大小——程序无权替用户改窗口尺寸与字体；只做该模式的其余动作：边距复位到整屏、
	   * 清屏、光标归位。
	   * 原实现在这里按列数直接 XResizeWindow(main_win) 并 XSetWMNormalHints：main_win 是 TQt 布局
	   * 管着的子窗口，绕过 TQt 改它的尺寸，之后 TQt 重新排版时两者打架——实测发一遍
	   * ESC[?3h、ESC[?3l 再切回来，文字区从 566×488 变成 564×484，行数 24 → 23，
	   * 而且它算尺寸时没算滚动条与边框线，列数也对不上（终端模糊测试发现）。 */
	  scr_change_screen(LOW);
	  scr_erase_screen(ENTIRE);
	  scr_set_margins(0, MyWinInfo.cheight - 1);
	  scr_move(0,0,0);
	  break;
	case 4:                 /* Smooth scrolling is N/A */
	                        /* Could switch to single line scroll after */
	                        /* receiving this, but why bother? */
	  break;
	case 5:
	  /* reverse video */
	  scr_rev_vid(mode);
	  break; /* this took me hours to find .... Matthias */ 
	case 6 :
	  scr_set_decom(mode);
	  break;
	case 7 :
	  scr_set_wrap(mode);
	  break;
	case 8:                 /* auto repeat is N/A */
	  break;
	 case 25:		/* visible/invisible cursor */
	   scr_cursor_visible(mode); /* Matthias */ 
	   break;
	case 47 :		/* switch to main screen */
	  scr_change_screen(mode);
	  break;
	case 1000:		/* X11 mouse reporting */
	  mouse_rep = mode;
	  /* adjust mouse cursor to use */
	  adjust_cursor(mode);
	  break;
	case 1002 :
	case 1003 :
	  /* [KDE1 Revival 2026] 1002（按键事件追踪）/1003（全部事件追踪）同样开启鼠标上报——
	   * kvt 只上报按下与松开，不报拖动，对程序而言只是收不到拖动事件，好过完全收不到。
	   * 1001（高亮追踪）是早被废弃的编码，不认。 */
	  mouse_rep = mode;
	  adjust_cursor(mode);
	  break;
	case 1006 :
	  /* [KDE1 Revival 2026] SGR 鼠标编码（ESC[<b;x;yM/m），见 screen.c mouse_report */
	  sgr_mouse = (mode == HIGH);
	  break;
	case 2004 :
	  /* [KDE1 Revival 2026] 括号粘贴模式（见 screen.c scr_paste_selection） */
	  bracketed_paste = (mode == HIGH);
	  break;
	case 1047 :
	case 1048 :
	case 1049 :
	  /* [KDE1 Revival 2026] 备用屏的 xterm 写法（terminfo xterm* 的 smcup/rmcup 就是 1049）：
	   *   1047  切到备用屏；切回时把备用屏清空
	   *   1048  保存/恢复光标（等同 ESC 7 / ESC 8）
	   *   1049  = 1048 + 切备用屏 + 清屏；切回时恢复光标
	   * less / vim / mutt 进出走的就是这组序列。 */
	  if (mode == HIGH)
	    {
	      if (arg[0] != 47)
		scr_save_cursor();
	      if (arg[0] != 1048)
		{
		  scr_change_screen(HIGH);
		  scr_erase_screen(ENTIRE);
		  scr_move(0,0,0);
		}
	    }
	  else
	    {
	      if (arg[0] != 1048)
		scr_change_screen(LOW);
	      if (arg[0] != 47)
		scr_restore_cursor();
	    }
	  break;
	case 12 :		/* 光标闪烁 */
	case 1004 :		/* 焦点事件上报 */
	case 1034 :		/* 元键送 8 位 */
	case 7727 :		/* 应用 Esc 键 */
	  /* 程序常发而 kvt 无需动作的模式：一律忽略（点名只为可读） */
	  break;
	}
    }
  else if (private == 0) 
    {
      if(arg[0]==4)
	scr_set_insert(mode);
    }
}


/* [KDE1 Revival 2026] SGR（ESC[…m）字符显示属性。
 * ┌─ What : 逐个参数设置粗体/下划线/反显与前景/背景色。
 * │  Why  : 原实现只认 0/1/4/7/22/24/27 与 30–47，且每遇到一个不认识的码就往标准输出
 * │         printf 一行；38/48（扩展颜色）完全不认——ESC[38;2;255;0;0m 里表示绿色分量的 0
 * │         被当成「SGR 0 全部复位」。现代命令行程序的彩色输出（ls --color 的 256 色主题、
 * │         vim/htop 配色、亮色提示符）离不开 90–107 与 38/48。
 * │  Who  : process_csi_sequence() 遇到 final 字节 'm' 时调用。
 * │  When : 子进程输出里出现 SGR。
 * │  Where: 颜色经 scr_set_fg/scr_set_bg 写进 rstyle（色号见 screen.c 颜色表）；属性经
 * │         scr_change_rendition。
 * │  How  : 伪代码：
 * │           private 非 0（ESC[>…m 是 modifyOtherKeys 请求）→ 直接返回
 * │           逐个参数 code：
 * │             0 全部复位（含颜色）  1 粗体  4 下划线  7 反显
 * │             22 取消粗体  24 取消下划线  27 取消反显
 * │             39 默认前景  49 默认背景
 * │             30–37 / 90–97     前景 = ANSI 基本色 / 亮色
 * │             40–47 / 100–107   背景同上
 * │             38 / 48 / 58      扩展颜色，看下一个参数：
 * │                   5 → 再下一个是调色板号 N → scr_color_index(N)；参数指针前进 2
 * │                   2 → 其后 3 个是 R;G;B（xterm 的分号写法；带色彩空间号的 4 分量写法只出现在
 * │                       冒号分隔的 38:2:… 形式里）→ 就近归到调色板色；参数指针前进 4
 * │                   其它 → 子参数不完整：其后的参数已不可信，整条 SGR 到此为止
 * │                 58 是下划线颜色：kvt 的下划线不分色，只把它的子参数吃掉
 * │             5 / 25  闪烁：硬件不支持，忽略
 * │             其它（斜体 3/23、删除线 9、字体选择 10–19…）忽略——不打印、不改任何状态
 * └──────────────────────────────────────────────────────────────────────────── */
void process_sgr_mode(int c,int private,int nargs,int *arg)
{
  int i, k, idx;

  if (private)
    return;
  for (i = 0; i < nargs; i++)
    {
      k = arg[i];
      if (k >= 30 && k <= 37)
	{
	  scr_set_fg(2 + k - 30);
	  continue;
	}
      if (k >= 90 && k <= 97)
	{
	  scr_set_fg(10 + k - 90);
	  continue;
	}
      if (k >= 40 && k <= 47)
	{
	  scr_set_bg(2 + k - 40);
	  continue;
	}
      if (k >= 100 && k <= 107)
	{
	  scr_set_bg(10 + k - 100);
	  continue;
	}
      if (k == 38 || k == 48 || k == 58)
	{
	  if (i + 1 < nargs && arg[i+1] == 5 && i + 2 < nargs)
	    {
	      idx = scr_color_index(arg[i+2]);
	      if (k == 38)
		scr_set_fg(idx);
	      else if (k == 48)
		scr_set_bg(idx);
	      i += 2;
	    }
	  else if (i + 1 < nargs && arg[i+1] == 2 && i + 4 < nargs)
	    {
	      idx = scr_color_index(scr_nearest_color(arg[i+2], arg[i+3], arg[i+4]));
	      if (k == 38)
		scr_set_fg(idx);
	      else if (k == 48)
		scr_set_bg(idx);
	      i += 4;
	    }
	  else
	    break;
	  continue;
	}
      switch (k)
	{
	case 0 :
	  scr_change_rendition(1,~RS_NONE);
	  break;
	case 1 :
	  scr_change_rendition(0,RS_BOLD);
	  break;
	case 4 :
	  scr_change_rendition(0,RS_ULINE);
	  break;
	case 7 :
	  scr_change_rendition(0,RS_RVID);
	  break;
	case 22 :
	  scr_change_rendition(1,RS_BOLD);
	  break;
	case 24 :
	  scr_change_rendition(1,RS_ULINE);
	  break;
	case 27 :
	  scr_change_rendition(1,RS_RVID);
	  break;
	case 39 :
	  scr_set_fg(0);
	  break;
	case 49 :
	  scr_set_bg(1);
	  break;
	default :
	  break;
	}
    }
}

void process_robs_sequence(void)
{
  unsigned char key,c,c1;
  int done,i,nargs,negative;
  long args[1000];
  unsigned char text[1000];

  (void)key;

  nargs = 0;
  done = 0;
  args[nargs] = 0;
  negative = 0;
  c1 = get_com_char(0);
  while((!done)&&(nargs < 999))
    {
      while(isdigit(c = get_com_char(0))||(c == '-'))
	{
	  if(c == '-')
	    negative = 1-negative;
	  args[nargs] = args[nargs]*10+(c-'0');
	}
      if(negative)args[nargs] = -args[nargs];
      if(c!= ';')
	done = 1;
      nargs++;
      args[nargs] = 0;
    }
  i=0;
  if((c1 == 'T')&&(nargs>=5))
    {
      while((i<args[nargs-1])&&(i<999))
	text[i++] = get_com_char(0);
    }
  text[i] = 0;

}



#ifdef NO_SETSID
setsid()
{
  if (setpgrp(0,0) < 0) return(-1);
  return(0);
}
#endif


