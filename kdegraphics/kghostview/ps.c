/*
 * ps.c -- Postscript scanning and copying routines.
 * Copyright (C) 1992  Timothy O. Theisen
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 *
 *   Author: Tim Theisen           Systems Programmer
 * Internet: tim@cs.wisc.edu       Department of Computer Sciences
 *     UUCP: uwvax!tim             University of Wisconsin-Madison
 *    Phone: (608)262-0438         1210 West Dayton Street
 *      FAX: (608)262-9777         Madison, WI   53706
 */

/* 18/3/98 Jake Hamby patch */

/*
 * 98/03/17: Jake Hamby (jehamby@lightside.com):
 * Added support for compressed/gzipped Postscript and PDF files.
 * Compressed files are gunzipped to a temporary file, and PDF files are
 * scanned by calling Ghostscript to generate a fake DSC file.
 * This is based on code from GV 3.5.8, which is available at:
 *    http://wwwthep.physik.uni-mainz.de/~plass/gv/
 */
 
/* GV by 	Johannes Plass
 *			Department of Physics
 *			Johannes Gutenberg University
 *			Mainz, Germany
 *		
 *			<plass@thep.physik.uni-mainz.de>
 */
 
/* end of patch */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <stdlib.h>
#include <stdio.h>
#ifndef SEEK_SET
#define SEEK_SET 0
#endif
#ifndef BUFSIZ
#define BUFSIZ 1024
#endif
#include <ctype.h>
#include <X11/Xos.h>		/* #includes the appropriate <string.h> */
#include "ps.h"
/* [KDE1 Revival 2026-12] 运行外部命令（fork / execvp / waitpid / open）与 mkstemp 所需 */
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/wait.h>

#ifdef BSD4_2
#define memset(a,b,c) bzero(a,c)
#endif

/* length calculates string length at compile time */
/* can only be used with character constants */
#define length(a) (sizeof(a)-1)
#define iscomment(a, b)	(strncmp(a, b, length(b)) == 0)
#define DSCcomment(a) (a[0] == '%' && a[1] == '%')

	/* list of standard paper sizes from Adobe's PPD. */

struct documentmedia papersizes[] = {
    {"Letter",		 612,  792,},
    {"LetterSmall",	 612,  792,},
    {"Tabloid",		 792, 1224,},
    {"Ledger",		1224,  792,},
    {"Legal",		 612, 1008,},
    {"Statement",	 396,  612,},
    {"Executive",	 540,  720,},
    {"A3",		 842, 1190,},
    {"A4",		 595,  842,},
    {"A4Small",		 595,  842,},
    {"A5",		 420,  595,},
    {"B4",		 729, 1032,},
    {"B5",		 516,  729,},
    {"Folio",		 612,  936,},
    {"Quarto",		 610,  780,},
    {"10x14",		 720, 1008,},
    {NULL,		   0,    0}
};


static char *readline();
static char *gettextline();
static char *gettext();
static int  blank();

/* ┌─ [KDE1 Revival 2026-12] 取 DSC 注释行里的一个词
// │  What : sscanf 取一个 %s；取不到时把 text 置成空串并返回 0
// │  Why  : 头部与页内的各条注释（%%Pages: / %%BoundingBox: / %%Orientation: / %%PageOrder: /
// │         %%PageOrientation: / %%PageBoundingBox:）原来都不查 sscanf 的返回值——注释后面是空的
// │         （"%%BoundingBox:" 换行）就拿没初始化的栈缓冲去 strcmp，按垃圾值决定状态
// │  Who  : psscan 的各处注释解析
// │  When : 每遇到一行带词的 DSC 注释
// │  How  : 伪代码：sscanf 取到一个词 → 返回 1；否则 text[0] = 0（调用方后面的比较自然全部落空），返回 0 */
static int
scan_word(const char *line, char *text)
{
    if (sscanf(line, "%s", text) == 1) return 1;
    text[0] = '\0';
    return 0;
}

/* ┌─ [KDE1 Revival 2026-12] Begin…/End… 段的最大嵌套层数（见 readline）
// │  Why  : readline 遇到 %%BeginDocument: / %%BeginData: / %%BeginBinary: 这类行时递归读到底，
// │         嵌套多深就压多深栈。构造一个文件，每行都是 %%BeginDocument: 而没有 End，四千来行
// │         就把 8 MB 的栈压穿了。真实文档的嵌套不超过个位数，64 层足够 */
#define PS_MAX_NESTING 64

/* ┌─ [KDE1 Revival 2026-12] %%Pages: 声明的页数最多预先分配多少页
// │  Why  : 页数只是预分配提示（后面逐页增长）。声明成负数时按无符号解释成 40 多亿，
// │         calloc 必然失败，程序就「内存耗尽」退出；离谱的大数同样白占几百 GB 的地址空间。
// │         超过这个数就不预分配，交给逐页增长 */
#define PS_MAX_PREALLOC_PAGES 100000u

/*
 *	psscan -- scan the PostScript file for document structuring comments.
 *
 *	This scanner is designed to retrieve the information necessary for
 *	the ghostview previewer.  It will scan files that conform to any
 *	version (1.0, 2.0, 2.1, or 3.0) of the document structuring conventions.
 *	It does not really care which version of comments the file contains.
 *	(The comments are largely upward compatible.)  It will scan a number
 *	of non-conforming documents.  (You could have part of the document
 *	conform to V2.0 and the rest conform to V3.0.  It would be similar
 *	to the DC-2 1/2+, it would look funny but it can still fly.)
 *
 *	This routine returns a pointer to the document structure.
 *	The structure contains the information relevant to previewing.
 *      These include EPSF flag (to tell if the file is a encapsulated figure),
 *      Page Media (for the Page Size), Bounding Box (to minimize backing
 *      pixmap size or determine window size for encapsulated PostScript), 
 *      Orientation of Paper (for default transformation matrix), and
 *      Page Order.  The title and CreationDate are also retrieved to
 *      help identify the document.
 *
 *      The following comments are examined:
 *
 *      Header section: 
 *      Must start with %!PS-Adobe-.  Version numbers ignored.
 *
 *      %!PS-Adobe-* [EPSF-*]
 *      %%BoundingBox: <int> <int> <int> <int>|(atend)
 *      %%CreationDate: <textline>
 *      %%Orientation: Portrait|Landscape|(atend)
 *      %%Pages: <uint> [<int>]|(atend)
 *      %%PageOrder: Ascend|Descend|Special|(atend)
 *      %%Title: <textline>
 *      %%DocumentMedia: <text> <real> <real> <real> <text> <text>
 *      %%DocumentPaperSizes: <text>
 *      %%EndComments
 *
 *      Note: Either the 3.0 or 2.0 syntax for %%Pages is accepted.
 *            Also either the 2.0 %%DocumentPaperSizes or the 3.0
 *            %%DocumentMedia comments are accepted as well.
 *
 *      The header section ends either explicitly with %%EndComments or
 *      implicitly with any line that does not begin with %X where X is
 *      a not whitespace character.
 *
 *      If the file is encapsulated PostScript the optional Preview section
 *      is next:
 *
 *      %%BeginPreview
 *      %%EndPreview
 *
 *      This section explicitly begins and ends with the above comments.
 *
 *      Next the Defaults section for version 3 page defaults:
 *
 *      %%BeginDefaults
 *      %%PageBoundingBox: <int> <int> <int> <int>
 *      %%PageOrientation: Portrait|Landscape
 *      %%PageMedia: <text>
 *      %%EndDefaults
 *
 *      This section explicitly begins and ends with the above comments.
 *
 *      The prolog section either explicitly starts with %%BeginProlog or
 *      implicitly with any nonblank line.
 *
 *      %%BeginProlog
 *      %%EndProlog
 *
 *      The Prolog should end with %%EndProlog, however the proglog implicitly
 *      ends when %%BeginSetup, %%Page, %%Trailer or %%EOF are encountered.
 *
 *      The Setup section is where the version 2 page defaults are found.
 *      This section either explicitly begins with %%BeginSetup or implicitly
 *      with any nonblank line after the Prolog.
 *
 *      %%BeginSetup
 *      %%PageBoundingBox: <int> <int> <int> <int>
 *      %%PageOrientation: Portrait|Landscape
 *      %%PaperSize: <text>
 *      %%EndSetup
 *
 *      The Setup should end with %%EndSetup, however the setup implicitly
 *      ends when %%Page, %%Trailer or %%EOF are encountered.
 *
 *      Next each page starts explicitly with %%Page and ends implicitly with
 *      %%Page or %%Trailer or %%EOF.  The following comments are recognized:
 *
 *      %%Page: <text> <uint>
 *      %%PageBoundingBox: <int> <int> <int> <int>|(atend)
 *      %%PageOrientation: Portrait|Landscape
 *      %%PageMedia: <text>
 *      %%PaperSize: <text>
 *
 *      The tralier section start explicitly with %%Trailer and end with %%EOF.
 *      The following comment are examined with the proper (atend) notation
 *      was used in the header:
 *
 *      %%Trailer
 *      %%BoundingBox: <int> <int> <int> <int>|(atend)
 *      %%Orientation: Portrait|Landscape|(atend)
 *      %%Pages: <uint> [<int>]|(atend)
 *      %%PageOrder: Ascend|Descend|Special|(atend)
 *      %%EOF
 *
 *
 *  + A DC-3 received severe damage to one of its wings.  The wing was a total
 *    loss.  There was no replacement readily available, so the mechanic
 *    installed a wing from a DC-2.
 */
 
/* Jake Hamby patch 18/3/98 */
/* Following text added */
 
#include <sys/stat.h>
int
file_fileIsNotUseful(fn)
  char *fn;
{
  struct stat s;
  int r=0;
  if (!fn || stat(fn,&s)  || (S_ISDIR(s.st_mode)) || s.st_size==0) r=1;
  return(r);
}

char *
file_getTmpFilename(tmpprefix)
   char *tmpprefix;
{
  /* ┌─ [KDE1 Revival 2026-12] 临时文件名改用 mkstemp 取
  // │  What : 在「前缀」后面接 6 个随机字符，创建这个文件，返回它的名字
  // │  Why  : 原来是「前缀 + 当前秒数」，名字可以预测：/tmp 里别人先一步放一个同名符号链接，
  // │         gzip 的输出（或 ghostscript 的输出文件）就会顺着链接写进别的文件
  // │  When : psscan 需要解压文件 / 生成 DSC 文件时
  // │  How  : 伪代码：malloc(前缀长度 + 7) → 前缀 + "XXXXXX" → mkstemp → 关掉描述符，只留名字。
  // │          mkstemp 建出来的文件属主是本用户、权限 0600；之后由子进程重新打开写入。
  // │          建不出来（临时目录不可写）返回空，调用方按「无法处理这个文件」处理 */
  char *buf = malloc(strlen(tmpprefix) + 7);
  int fd;

  if (buf == NULL) {
    fprintf(stderr, "Fatal Error: Dynamic memory exhausted.\n");
    exit(-1);
  }
  sprintf(buf, "%sXXXXXX", tmpprefix);
  fd = mkstemp(buf);
  if (fd < 0) {
    free(buf);
    return NULL;
  }
  close(fd);
  return buf;
}

/* ┌─ [KDE1 Revival 2026-12] 运行一个外部命令（不经 shell）
// │  What : 按 argv 调用程序并等它结束；stdout_to 给定时把子进程的标准输出重定向到这个文件
// │  Why  : psscan 处理 PDF 与 gzip 压缩的 PostScript 时，原来用 system() 执行拼出来的命令行，
// │         文件名没有加引号：路径里有空格就打不开；文件名里带 ; ` $( ) 之类，打开一个名字
// │         经过构造的文档就是任意命令执行；文件名很长时还会撑爆命令行缓冲区。
// │         直接按参数数组调用程序，这些问题一并消失
// │  Who  : psscan（解压、PDF 转 DSC）
// │  When : 打开 PDF / .ps.gz 文档时
// │  How  : 伪代码：
// │            fork；子进程：stdout_to 给定 → 打开它（新建 / 截断）并 dup2 到标准输出；
// │                                   标准输入接 /dev/null；execvp(argv[0])，失败 _exit(127)
// │            父进程：waitpid（被信号打断就重试）→ 返回子进程退出码。
// │            收不到退出码（子进程已被别处回收）返回 0，由调用方检查输出文件是否可用 */
static int
run_command(char *const argv[], const char *stdout_to)
{
  pid_t pid = fork();
  int status = 0;

  if (pid < 0) return -1;
  if (pid == 0) {
      if (stdout_to) {
	  int fd = open(stdout_to, O_WRONLY | O_CREAT | O_TRUNC, 0600);

	  if (fd < 0 || dup2(fd, 1) < 0) _exit(127);
	  if (fd != 1) close(fd);
      }
      {
	  int nullfd = open("/dev/null", O_RDONLY);

	  if (nullfd >= 0) {
	      dup2(nullfd, 0);
	      if (nullfd != 0) close(nullfd);
	  }
      }
      execvp(argv[0], argv);
      _exit(127);
  }
  if (waitpid(pid, &status, 0) < 0)
      return 0;
  return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* ┌─ [KDE1 Revival 2026-12] 把 PDF 的若干页转成 PostScript 写到 out
// │  What : 对 pages 里的页号（1 起、按输出顺序）逐段调用 ghostscript 的 ps2write 设备，
// │        生成的 PostScript 依次追加到 out
// │  Why  : kghostview 显示 PDF 靠 pdf2dsc 转出的 DSC，打印选页照抄这份 DSC 的对应段——拼出来的
// │         PostScript 在 setup 段里按路径打开原 PDF（runpdfbegin），送到 CUPS 那边的 ghostscript
// │         时被 -dSAFER 拒绝，任务出错。现代 ghostscript 自带 ps2write，按 -dFirstPage /
// │         -dLastPage 取页直接产出独立的 PostScript，打印系统不用再回去读 PDF
// │  Who  : KGhostview::printToPrinter / printToFile（文档来自 PDF 时）
// │  When : 打印 PDF 且不是整份原样送出时
// │  How  : 伪代码：
// │            从 pages 里切出一段「连续递增」的页号 [first, last]（倒序的页号各自成段，保证输出顺序）
// │            → 建临时文件 → gs -q -dNOPAUSE -dBATCH -dSAFER -dFirstPage -dLastPage
// │                -sDEVICE=ps2write -sOutputFile=<临时文件> <PDF>
// │            → 退出码为 0 且临时文件非空 → 把临时文件抄到 out；任何一步出错都记为失败
// │            → 删临时文件；下一段。返回 0 表示全部成功 */
int
ps_pdf_to_ps(const char *pdf, const int *pages, unsigned int npages,
	     const char *tmpprefix, FILE *out)
{
  unsigned int k = 0;
  int ok = 1;

  if (pdf == NULL || out == NULL || (npages > 0 && pages == NULL)) return -1;

  while (k < npages) {
      unsigned int last = k;
      int first_page, last_page, failed;
      char *tmpname, *opt_out;
      char opt_first[32], opt_last[32];
      char *argv[12];
      FILE *tmp;
      char buf[BUFSIZ];
      size_t n;

      while (last + 1 < npages && pages[last + 1] == pages[last] + 1) last++;
      first_page = pages[k] > 0 ? pages[k] : 1;
      last_page = pages[last] > 0 ? pages[last] : 1;

      tmpname = file_getTmpFilename(tmpprefix);
      if (tmpname == NULL) return -1;
      opt_out = (char *) malloc(strlen(tmpname) + 16);
      if (opt_out == NULL) {
	  unlink(tmpname);
	  free(tmpname);
	  return -1;
      }
      sprintf(opt_first, "-dFirstPage=%d", first_page);
      sprintf(opt_last, "-dLastPage=%d", last_page);
      sprintf(opt_out, "-sOutputFile=%s", tmpname);
      argv[0] = "gs"; argv[1] = "-q"; argv[2] = "-dNOPAUSE"; argv[3] = "-dBATCH";
      argv[4] = "-dSAFER"; argv[5] = opt_first; argv[6] = opt_last;
      argv[7] = "-sDEVICE=ps2write"; argv[8] = opt_out; argv[9] = (char *) pdf;
      argv[10] = NULL;

      failed = run_command(argv, NULL) != 0 || file_fileIsNotUseful(tmpname);
      if (!failed) {
	  tmp = fopen(tmpname, "r");
	  if (tmp == NULL) {
	      failed = 1;
	  } else {
	      while ((n = fread(buf, sizeof (char), sizeof buf, tmp)) > 0) {
		  if (fwrite(buf, sizeof (char), n, out) != n) {
		      failed = 1;
		      break;
		  }
	      }
	      if (ferror(tmp)) failed = 1;
	      fclose(tmp);
	  }
      }
      if (failed) {
	  fprintf(stderr, "kghostview: ghostscript 转换 PDF 第 %d 到 %d 页失败：%s\n",
		  first_page, last_page, pdf);
	  ok = 0;
      }
      unlink(tmpname);
      free(opt_out);
      free(tmpname);
      k = last + 1;
  }
  return ok ? 0 : -1;
}

/* end of patch */

struct document *
/* Jake Hamby patch 18/3/98 */
/* psscan(file)
    FILE *file;*/
/* [KDE1 Revival 2026-12] 最后两个参数原先是两条「printf 格式的 shell 命令」，非空表示要尝试这种转换；
   现在命令直接在函数里按参数数组给出（见 run_command），这两个参数只作开关：非 0 才尝试 */
psscan(FILE **fileP, const char *filename, const char *tmpprefix, 
        char **filename_dscP, int try_pdf, 
        char **filename_uncP, int try_uncompress)
{
	FILE *file; /* Added in patch */
/* end of patch */
    struct document *doc;
    int bb_set = NONE;
    int pages_set = NONE;
    int page_order_set = NONE;
    int orientation_set = NONE;
    int page_bb_set = NONE;
    int page_media_set = NONE;
    int preread;		/* flag which tells the readline isn't needed */
    int i;
    unsigned int maxpages = 0;
    unsigned int nextpage = 1;	/* Next expected page */
    unsigned int thispage;
    int ignore = 0;		/* whether to ignore page ordinals */
    char *label;
    char line[PSLINELENGTH];	/* 255 characters + 1 newline + 1 NULL */
    char text[PSLINELENGTH];	/* Temporary storage for text */
    long position;		/* Position of the current line */
    long beginsection;		/* Position of the beginning of the section */
    unsigned int line_len; 	/* Length of the current line */
    unsigned int section_len;	/* Place to accumulate the section length */
    char *next_char;		/* 1st char after text returned by gettext() */
    char *cp;
    struct documentmedia *dmp;
    
/* Jake Hamby patch */
/* Following code added */

if (try_uncompress) {
	char b[2];
	if (!(fread(b, sizeof(char),2, *fileP) == 2)
	|| b[0] != '\037' || (b[1] != '\235' && b[1] != '\213')) {
		rewind(*fileP);
		try_uncompress=0;
	}
}
if (try_uncompress) {
	struct document *retval = NULL;
	FILE *tmpfile = (FILE*)NULL;
	char *filename_unc;
	/* [KDE1 Revival 2026-12] gzip -dc <文件>，标准输出重定向到临时文件（原来是拼 shell 命令交给 system()） */
	char *gzip_argv[4];
	filename_unc = file_getTmpFilename(tmpprefix);
	if (!filename_unc) return NULL;
	gzip_argv[0] = "gzip"; gzip_argv[1] = "-dc";
	gzip_argv[2] = (char *) filename; gzip_argv[3] = NULL;
	if (run_command(gzip_argv, filename_unc) || file_fileIsNotUseful(filename_unc)) {
		unc_exec_failed:
		fprintf(stderr, "uncompressing failed\n");
		if (tmpfile) fclose(tmpfile);
		unlink(filename_unc);
		unc_ok:
		free(filename_unc);
		return(retval);
	}
	tmpfile = fopen(filename_unc, "r");
	if (!tmpfile) goto unc_exec_failed;
	fclose(*fileP);
	*fileP = tmpfile;
	retval = psscan(fileP,filename_unc,tmpprefix,filename_dscP,try_pdf,NULL,0);
	/* [KDE1 Revival 2026-12] 调用方没要这个名字时不要去写空指针（接口允许传 0） */
	if (filename_uncP) *filename_uncP = strdup(filename_unc);
	goto unc_ok;
}

file = *fileP;

/*end of patch */

    rewind(file);
    if (readline(line, sizeof line, file, &position, &line_len) == NULL) {
	fprintf(stderr, "Warning: empty file.\n");
	return(NULL);
    }

    /* Header comments */

    if (iscomment(line,"%!PS-Adobe-")) {
	doc = (struct document *) malloc(sizeof(struct document));
	if (doc == NULL) {
	    fprintf(stderr, "Fatal Error: Dynamic memory exhausted.\n");
	    exit(-1);
	}
	memset(doc, 0, sizeof(struct document));

/* Jake Hamby patch 18/3/98 */

	/* [KDE1 Revival 2026-12] 取不到版本字时置空：原来 sscanf 失败后拿没初始化的 text 去比较 */
	if (sscanf(line, "%*s %s", text) != 1)
	    text[0] = '\0';
	/*doc->epsf = iscomment(text, "EPSF-");*/
	doc->epsf = iscomment(text, "EPSF"); /* Hamby - This line changed */
	doc->beginheader = position;
	section_len = line_len;
/* Start of added code section */
} else if (iscomment(line,"%PDF-") && try_pdf) {
	struct document *retval = NULL;
	FILE *tmpfile = (FILE*)NULL;
	char *filename_dsc;
	char s[1024];
	/* [KDE1 Revival 2026-12] gs -dNODISPLAY -dQUIET -sPDFname=<文件> -sDSCname=<输出> pdf2dsc.ps -c quit
	   （原来是拼 shell 命令交给 system()；参数里带着文件名，不能再走 shell）。
	   两个选项串按文件名的长度分配：原来是 512 字节的栈缓冲，路径一长就溢出 */
	/* ┌─ [KDE1 Revival 2026-12] 追加 --permit-file-read=<PDF> --permit-file-write=<DSC>
	// │  What : 给转换用的 ghostscript 放行「读原 PDF、写临时 DSC」这两个路径
	// │  Why  : ghostscript 9.50 起 -dSAFER 是缺省行规：pdf2dsc.ps 里的 (PDFname) (r) file 与
	// │         (DSCname) (w) file 都被拒（/invalidfileaccess），转换一律失败，PDF 只能当「不分页的
	// │         整文件」显示——没有页表、不能跳页、不能做页标记。2026-12 实测 Debian 12 的 10.00.0 如此
	// │  How  : 不关 SAFER（防止文档借解释器读写别处），只按路径逐个放行。旧版 ghostscript
	// │         不认这个长选项会直接失败，退路与原先相同：整文件显示 */
	char *gs_argv[11];
	char *opt_in = NULL, *opt_out = NULL, *opt_read = NULL, *opt_write = NULL;
	filename_dsc=file_getTmpFilename(tmpprefix);
	if (!filename_dsc) return NULL;
	opt_in = (char *) malloc(strlen(filename) + 16);
	opt_out = (char *) malloc(strlen(filename_dsc) + 16);
	opt_read = (char *) malloc(strlen(filename) + 24);
	opt_write = (char *) malloc(strlen(filename_dsc) + 24);
	if (!opt_in || !opt_out || !opt_read || !opt_write) {
	    free(opt_in); free(opt_out); free(opt_read); free(opt_write);
	    unlink(filename_dsc);
	    free(filename_dsc);
	    return NULL;
	}
	sprintf(opt_in, "-sPDFname=%s", filename);
	sprintf(opt_out, "-sDSCname=%s", filename_dsc);
	sprintf(opt_read, "--permit-file-read=%s", filename);
	sprintf(opt_write, "--permit-file-write=%s", filename_dsc);
	gs_argv[0] = "gs"; gs_argv[1] = "-dNODISPLAY"; gs_argv[2] = "-dQUIET";
	gs_argv[3] = opt_in; gs_argv[4] = opt_out;
	gs_argv[5] = opt_read; gs_argv[6] = opt_write;
	gs_argv[7] = "pdf2dsc.ps";
	gs_argv[8] = "-c"; gs_argv[9] = "quit"; gs_argv[10] = NULL;
	if (run_command(gs_argv, NULL) || file_fileIsNotUseful(filename_dsc)) {
		scan_exec_failed:
		snprintf(s, sizeof s, "kghostview: 无法把 PDF 转成页表（ghostscript 的 pdf2dsc 失败），"
			"只能按整文件显示：\n%s", filename);
		scan_failed:
		fprintf(stderr, "%s\n", s);
		if (tmpfile) fclose(tmpfile);
		unlink(filename_dsc);
		scan_ok:
		free(opt_in); free(opt_out);
		free(opt_read); free(opt_write);
		free(filename_dsc);
		return(retval);
	}
	tmpfile = fopen(filename_dsc, "r");
	if (!tmpfile) goto scan_exec_failed;
	fclose(*fileP);
	*fileP = tmpfile;
	retval = psscan(fileP,filename_dsc,tmpprefix,filename_dscP,try_pdf,NULL,0);
	if (!retval) {
		snprintf(s, sizeof s, "kghostview: 扫描 pdf2dsc 生成的页表文件失败，只能按整文件显示：\n%s",
			filename_dsc);
		goto scan_failed;
	}
	/* [KDE1 Revival 2026-12] 记下原 PDF：转出的 DSC 在 setup 段里按路径打开它，显示用的
	   ghostscript 也要对它放行（见 KPSWidget::startInterpreter），打印选页靠它调 ps2write */
	retval->pdffile = strdup(filename);
	if (filename_dscP) *filename_dscP = strdup(filename_dsc);
	goto scan_ok;
/* end of added code section */
/* end of patch */
	} else {
	return(NULL);
    }

    preread = 0;
    while (preread || readline(line, sizeof line, file, &position, &line_len)) {
	if (!preread) section_len += line_len;
	preread = 0;
	if (line[0] != '%' ||
	    iscomment(line+1, "%EndComments") ||
	    line[1] == ' ' || line[1] == '\t' || line[1] == '\n' ||
	    !isprint(line[1])) {
	    break;
	} else if (line[1] != '%') {
	    /* Do nothing */
	} else if (doc->title == NULL && iscomment(line+2, "Title:")) {
	    doc->title = gettextline(line+length("%%Title:"));
	} else if (doc->date == NULL && iscomment(line+2, "CreationDate:")) {
	    doc->date = gettextline(line+length("%%CreationDate:"));
	} else if (bb_set == NONE && iscomment(line+2, "BoundingBox:")) {
	    scan_word(line+length("%%BoundingBox:"), text);
	    if (strcmp(text, "(atend)") == 0) {
		bb_set = ATEND;
	    } else {
		if (sscanf(line+length("%%BoundingBox:"), "%d %d %d %d",
			   &(doc->boundingbox[LLX]),
			   &(doc->boundingbox[LLY]),
			   &(doc->boundingbox[URX]),
			   &(doc->boundingbox[URY])) == 4)
		    bb_set = 1;
		else {
		    float fllx, flly, furx, fury;
		    if (sscanf(line+length("%%BoundingBox:"), "%f %f %f %f",
			       &fllx, &flly, &furx, &fury) == 4) {
			bb_set = 1;
			doc->boundingbox[LLX] = fllx;
			doc->boundingbox[LLY] = flly;
			doc->boundingbox[URX] = furx;
			doc->boundingbox[URY] = fury;
			if (fllx < doc->boundingbox[LLX])
			    doc->boundingbox[LLX]--;
			if (flly < doc->boundingbox[LLY])
			    doc->boundingbox[LLY]--;
			if (furx > doc->boundingbox[URX])
			    doc->boundingbox[URX]++;
			if (fury > doc->boundingbox[URY])
			    doc->boundingbox[URY]++;
		    }
		}
	    }
	} else if (orientation_set == NONE &&
		   iscomment(line+2, "Orientation:")) {
	    scan_word(line+length("%%Orientation:"), text);
	    if (strcmp(text, "(atend)") == 0) {
		orientation_set = ATEND;
	    } else if (strcmp(text, "Portrait") == 0) {
		doc->orientation = PORTRAIT;
		orientation_set = 1;
	    } else if (strcmp(text, "Landscape") == 0) {
		doc->orientation = LANDSCAPE;
		orientation_set = 1;
	    }
	} else if (page_order_set == NONE && iscomment(line+2, "PageOrder:")) {
	    scan_word(line+length("%%PageOrder:"), text);
	    if (strcmp(text, "(atend)") == 0) {
		page_order_set = ATEND;
	    } else if (strcmp(text, "Ascend") == 0) {
		doc->pageorder = ASCEND;
		page_order_set = 1;
	    } else if (strcmp(text, "Descend") == 0) {
		doc->pageorder = DESCEND;
		page_order_set = 1;
	    } else if (strcmp(text, "Special") == 0) {
		doc->pageorder = SPECIAL;
		page_order_set = 1;
	    }
	} else if (pages_set == NONE && iscomment(line+2, "Pages:")) {
	    scan_word(line+length("%%Pages:"), text);
	    if (strcmp(text, "(atend)") == 0) {
		pages_set = ATEND;
	    } else {
		int declared_pages = 0;	/* [KDE1 Revival 2026-12] 声明的页数按带符号数读 */
		switch (sscanf(line+length("%%Pages:"), "%d %d",
			       &declared_pages, &i)) {
		    case 2:
			if (page_order_set == NONE) {
			    if (i == -1) {
				doc->pageorder = DESCEND;
				page_order_set = 1;
			    } else if (i == 0) {
				doc->pageorder = SPECIAL;
				page_order_set = 1;
			    } else if (i == 1) {
				doc->pageorder = ASCEND;
				page_order_set = 1;
			    }
			}
		    case 1:
			/* ┌─ [KDE1 Revival 2026-12] 页数只是预分配的提示（后面逐页增长）
			// │  Why  : 原来 maxpages 是无符号数，"%%Pages: -1" 读进来变成 40 多亿，下面的 calloc
			// │         必然失败，程序就以「内存耗尽」退出；离谱的大数也是白占地址空间
			// │  How  : 伪代码：声明值在 (0, 上限] 内 → 预分配这么多页，失败就退回逐页增长；其余一律逐页增长 */
			if (declared_pages > 0
			    && (unsigned int) declared_pages <= PS_MAX_PREALLOC_PAGES) {
			    maxpages = declared_pages;
			    doc->pages = (struct page *) calloc(maxpages,
							   sizeof(struct page));
			    if (doc->pages == NULL) {
				fprintf(stderr,
				    "kghostview: 预分配 %u 页的页表失败，改为逐页增长\n",
				    maxpages);
				maxpages = 0;
			    }
			}
		}
	    }
	} else if (doc->nummedia == NONE &&
		   iscomment(line+2, "DocumentMedia:")) {
	    float w, h;
	    doc->media = (struct documentmedia *)
			 malloc(sizeof (struct documentmedia));
	    if (doc->media == NULL) {
		fprintf(stderr, "Fatal Error: Dynamic memory exhausted.\n");
		exit(-1);
	    }
	    doc->media[0].name = gettext(line+length("%%DocumentMedia:"),
					 &next_char);
	    /* [KDE1 Revival 2026-12] 宽高先清零：刚 malloc 的结构体里是随机值，这一行没给出宽高时
	       原来拿随机值当纸张尺寸，下面的判断也就不可信 */
	    doc->media[0].width = doc->media[0].height = 0;
	    if (doc->media[0].name != NULL) {
		if (sscanf(next_char, "%f %f", &w, &h) == 2) {
		    doc->media[0].width = w + 0.5;
		    doc->media[0].height = h + 0.5;
		}
		if (doc->media[0].width != 0 && doc->media[0].height != 0)
		    doc->nummedia = 1;
		else
		    free(doc->media[0].name);
	    }
	    preread=1;
	    while (readline(line, sizeof line, file, &position, &line_len) &&
		   DSCcomment(line) && iscomment(line+2, "+")) {
		section_len += line_len;
		doc->media = (struct documentmedia *)
			     realloc(doc->media,
				     (doc->nummedia+1)*
				     sizeof (struct documentmedia));
		if (doc->media == NULL) {
		    fprintf(stderr, "Fatal Error: Dynamic memory exhausted.\n");
		    exit(-1);
		}
		doc->media[doc->nummedia].name = gettext(line+length("%%+"),
							 &next_char);
		/* [KDE1 Revival 2026-12] 上一项无效时留在这一格里的宽高要先清掉，否则这一项
		   没给出宽高也会沿用上一项的尺寸被当成有效 */
		doc->media[doc->nummedia].width = doc->media[doc->nummedia].height = 0;
		if (doc->media[doc->nummedia].name != NULL) {
		    if (sscanf(next_char, "%f %f", &w, &h) == 2) {
			doc->media[doc->nummedia].width = w + 0.5;
			doc->media[doc->nummedia].height = h + 0.5;
		    }
		    if (doc->media[doc->nummedia].width != 0 &&
			doc->media[doc->nummedia].height != 0) doc->nummedia++;
		    else
			free(doc->media[doc->nummedia].name);
		}
	    }
	    section_len += line_len;
	    if (doc->nummedia != 0) doc->default_page_media = doc->media;
	} else if (doc->nummedia == NONE &&
		   iscomment(line+2, "DocumentPaperSizes:")) {

	    doc->media = (struct documentmedia *)
			 malloc(sizeof (struct documentmedia));
	    if (doc->media == NULL) {
		fprintf(stderr, "Fatal Error: Dynamic memory exhausted.\n");
		exit(-1);
	    }
	    doc->media[0].name = gettext(line+length("%%DocumentPaperSizes:"),
					 &next_char);
	    if (doc->media[0].name != NULL) {
		doc->media[0].width = 0;
		doc->media[0].height = 0;
		for (dmp=papersizes; dmp->name != NULL; dmp++) {
		    /* Note: Paper size comment uses down cased paper size
		     * name.  Case insensitive compares are only used for
		     * PaperSize comments.
		     */
		    if (strcasecmp(doc->media[0].name, dmp->name) == 0) {
			free(doc->media[0].name);
			doc->media[0].name =
				(char *)malloc(strlen(dmp->name)+1);
			if (doc->media[0].name == NULL) {
			    fprintf(stderr,
				    "Fatal Error: Dynamic memory exhausted.\n");
			    exit(-1);
			}
			strcpy(doc->media[0].name, dmp->name);
			doc->media[0].width = dmp->width;
			doc->media[0].height = dmp->height;
			break;
		    }
		}
		if (doc->media[0].width != 0 && doc->media[0].height != 0)
		    doc->nummedia = 1;
		else
		    free(doc->media[0].name);
	    }
	    while ( (cp = gettext(next_char, &next_char)) ) {
		doc->media = (struct documentmedia *)
			     realloc(doc->media,
				     (doc->nummedia+1)*
				     sizeof (struct documentmedia));
		if (doc->media == NULL) {
		    fprintf(stderr, "Fatal Error: Dynamic memory exhausted.\n");
		    exit(-1);
		}
		doc->media[doc->nummedia].name = cp;
		doc->media[doc->nummedia].width = 0;
		doc->media[doc->nummedia].height = 0;
		for (dmp=papersizes; dmp->name != NULL; dmp++) {
		    /* Note: Paper size comment uses down cased paper size
		     * name.  Case insensitive compares are only used for
		     * PaperSize comments.
		     */
		    /* [KDE1 Revival 2026-12] 名称为空（这一行没有文字）时不比较 */
		    if (doc->media[doc->nummedia].name != NULL &&
			strcasecmp(doc->media[doc->nummedia].name,
			       dmp->name) == 0) {
			free(doc->media[doc->nummedia].name);
			doc->media[doc->nummedia].name =
				(char *)malloc(strlen(dmp->name)+1);
			if (doc->media[doc->nummedia].name == NULL) {
			    fprintf(stderr,
				    "Fatal Error: Dynamic memory exhausted.\n");
			    exit(-1);
			}
			strcpy(doc->media[doc->nummedia].name, dmp->name);
			/* [KDE1 Revival 2026-12] 原来这里还有一句 name = dmp->name：把刚拷贝的那份丢掉，
			   改指向纸张尺寸表里的静态字符串——释放文档时 free() 它，破坏全局数据 */
			doc->media[doc->nummedia].width = dmp->width;
			doc->media[doc->nummedia].height = dmp->height;
			break;
		    }
		}
		if (doc->media[doc->nummedia].width != 0 &&
		    doc->media[doc->nummedia].height != 0) doc->nummedia++;
		else
		    free(doc->media[doc->nummedia].name);
	    }
	    preread=1;
	    while (readline(line, sizeof line, file, &position, &line_len) &&
		   DSCcomment(line) && iscomment(line+2, "+")) {
		section_len += line_len;
		next_char = line + length("%%+");
		while ( (cp = gettext(next_char, &next_char)) ) {
		    doc->media = (struct documentmedia *)
				 realloc(doc->media,
					 (doc->nummedia+1)*
					 sizeof (struct documentmedia));
		    if (doc->media == NULL) {
			fprintf(stderr,
				"Fatal Error: Dynamic memory exhausted.\n");
			exit(-1);
		    }
		    doc->media[doc->nummedia].name = cp;
		    doc->media[doc->nummedia].width = 0;
		    doc->media[doc->nummedia].height = 0;
		    for (dmp=papersizes; dmp->name != NULL; dmp++) {
			/* Note: Paper size comment uses down cased paper size
			 * name.  Case insensitive compares are only used for
			 * PaperSize comments.
			 */
			if (strcasecmp(doc->media[doc->nummedia].name,
				   dmp->name) == 0) {
			    doc->media[doc->nummedia].width = dmp->width;
			    doc->media[doc->nummedia].height = dmp->height;
			    break;
			}
		    }
		    if (doc->media[doc->nummedia].width != 0 &&
			doc->media[doc->nummedia].height != 0) doc->nummedia++;
		    else
			free(doc->media[doc->nummedia].name);
		}
	    }
	    section_len += line_len;
	    if (doc->nummedia != 0) doc->default_page_media = doc->media;
	}
    }

    if (DSCcomment(line) && iscomment(line+2, "EndComments")) {
	readline(line, sizeof line, file, &position, &line_len);
	section_len += line_len;
    }
    doc->endheader = position;
    doc->lenheader = section_len - line_len;

    /* Optional Preview comments for encapsulated PostScript files */ 

    beginsection = position;
    section_len = line_len;
    while (blank(line) &&
	   readline(line, sizeof line, file, &position, &line_len)) {
	section_len += line_len;
    }

    if (doc->epsf && DSCcomment(line) && iscomment(line+2, "BeginPreview")) {
	doc->beginpreview = beginsection;
	beginsection = 0;
	while (readline(line, sizeof line, file, &position, &line_len) &&
	       !(DSCcomment(line) && iscomment(line+2, "EndPreview"))) {
	    section_len += line_len;
	}
	section_len += line_len;
	readline(line, sizeof line, file, &position, &line_len);
	section_len += line_len;
	doc->endpreview = position;
	doc->lenpreview = section_len - line_len;
    }

    /* Page Defaults for Version 3.0 files */

    if (beginsection == 0) {
	beginsection = position;
	section_len = line_len;
    }
    while (blank(line) &&
	   readline(line, sizeof line, file, &position, &line_len)) {
	section_len += line_len;
    }

    if (DSCcomment(line) && iscomment(line+2, "BeginDefaults")) {
	doc->begindefaults = beginsection;
	beginsection = 0;
	while (readline(line, sizeof line, file, &position, &line_len) &&
	       !(DSCcomment(line) && iscomment(line+2, "EndDefaults"))) {
	    section_len += line_len;
	    if (!DSCcomment(line)) {
		/* Do nothing */
	    } else if (doc->default_page_orientation == NONE &&
		iscomment(line+2, "PageOrientation:")) {
		scan_word(line+length("%%PageOrientation:"), text);
		if (strcmp(text, "Portrait") == 0) {
		    doc->default_page_orientation = PORTRAIT;
		} else if (strcmp(text, "Landscape") == 0) {
		    doc->default_page_orientation = LANDSCAPE;
		}
	    } else if (page_media_set == NONE &&
		       iscomment(line+2, "PageMedia:")) {
		cp = gettext(line+length("%%PageMedia:"), NULL);
		for (dmp = doc->media, i=0; i<doc->nummedia; i++, dmp++) {
		    if (strcmp(cp, dmp->name) == 0) {
			doc->default_page_media = dmp;
			page_media_set = 1;
			break;
		    }
		}
		free(cp);
	    } else if (page_bb_set == NONE &&
		       iscomment(line+2, "PageBoundingBox:")) {
		if (sscanf(line+length("%%PageBoundingBox:"), "%d %d %d %d",
			   &(doc->default_page_boundingbox[LLX]),
			   &(doc->default_page_boundingbox[LLY]),
			   &(doc->default_page_boundingbox[URX]),
			   &(doc->default_page_boundingbox[URY])) == 4)
		    page_bb_set = 1;
		else {
		    float fllx, flly, furx, fury;
		    if (sscanf(line+length("%%PageBoundingBox:"), "%f %f %f %f",
			       &fllx, &flly, &furx, &fury) == 4) {
			page_bb_set = 1;
			doc->default_page_boundingbox[LLX] = fllx;
			doc->default_page_boundingbox[LLY] = flly;
			doc->default_page_boundingbox[URX] = furx;
			doc->default_page_boundingbox[URY] = fury;
			if (fllx < doc->default_page_boundingbox[LLX])
			    doc->default_page_boundingbox[LLX]--;
			if (flly < doc->default_page_boundingbox[LLY])
			    doc->default_page_boundingbox[LLY]--;
			if (furx > doc->default_page_boundingbox[URX])
			    doc->default_page_boundingbox[URX]++;
			if (fury > doc->default_page_boundingbox[URY])
			    doc->default_page_boundingbox[URY]++;
		    }
		}
	    }
	}
	section_len += line_len;
	readline(line, sizeof line, file, &position, &line_len);
	section_len += line_len;
	doc->enddefaults = position;
	doc->lendefaults = section_len - line_len;
    }

    /* Document Prolog */

    if (beginsection == 0) {
	beginsection = position;
	section_len = line_len;
    }
    while (blank(line) &&
	   readline(line, sizeof line, file, &position, &line_len)) {
	section_len += line_len;
    }

    if (!(DSCcomment(line) &&
	  (iscomment(line+2, "BeginSetup") ||
	   iscomment(line+2, "Page:") ||
	   iscomment(line+2, "Trailer") ||
	   iscomment(line+2, "EOF")))) {
	doc->beginprolog = beginsection;
	beginsection = 0;
	preread = 1;

	while ((preread ||
		readline(line, sizeof line, file, &position, &line_len)) &&
	       !(DSCcomment(line) &&
	         (iscomment(line+2, "EndProlog") ||
	          iscomment(line+2, "BeginSetup") ||
	          iscomment(line+2, "Page:") ||
	          iscomment(line+2, "Trailer") ||
	          iscomment(line+2, "EOF")))) {
	    if (!preread) section_len += line_len;
	    preread = 0;
	}
	section_len += line_len;
	if (DSCcomment(line) && iscomment(line+2, "EndProlog")) {
	    readline(line, sizeof line, file, &position, &line_len);
	    section_len += line_len;
	}
	doc->endprolog = position;
	doc->lenprolog = section_len - line_len;
    }

    /* Document Setup,  Page Defaults found here for Version 2 files */

    if (beginsection == 0) {
	beginsection = position;
	section_len = line_len;
    }
    while (blank(line) &&
	   readline(line, sizeof line, file, &position, &line_len)) {
	section_len += line_len;
    }

    if (!(DSCcomment(line) &&
	  (iscomment(line+2, "Page:") ||
	   iscomment(line+2, "Trailer") ||
	   iscomment(line+2, "EOF")))) {
	doc->beginsetup = beginsection;
	beginsection = 0;
	preread = 1;
	while ((preread ||
		readline(line, sizeof line, file, &position, &line_len)) &&
	       !(DSCcomment(line) &&
	         (iscomment(line+2, "EndSetup") ||
	          iscomment(line+2, "Page:") ||
	          iscomment(line+2, "Trailer") ||
	          iscomment(line+2, "EOF")))) {
	    if (!preread) section_len += line_len;
	    preread = 0;
	    if (!DSCcomment(line)) {
		/* Do nothing */
	    } else if (doc->default_page_orientation == NONE &&
		iscomment(line+2, "PageOrientation:")) {
		scan_word(line+length("%%PageOrientation:"), text);
		if (strcmp(text, "Portrait") == 0) {
		    doc->default_page_orientation = PORTRAIT;
		} else if (strcmp(text, "Landscape") == 0) {
		    doc->default_page_orientation = LANDSCAPE;
		}
	    } else if (page_media_set == NONE &&
		       iscomment(line+2, "PaperSize:")) {
		cp = gettext(line+length("%%PaperSize:"), NULL);
		for (dmp = doc->media, i=0; i<doc->nummedia; i++, dmp++) {
		    /* Note: Paper size comment uses down cased paper size
		     * name.  Case insensitive compares are only used for
		     * PaperSize comments.
		     */
		    if (strcasecmp(cp, dmp->name) == 0) {
			doc->default_page_media = dmp;
			page_media_set = 1;
			break;
		    }
		}
		free(cp);
	    } else if (page_bb_set == NONE &&
		       iscomment(line+2, "PageBoundingBox:")) {
		if (sscanf(line+length("%%PageBoundingBox:"), "%d %d %d %d",
			   &(doc->default_page_boundingbox[LLX]),
			   &(doc->default_page_boundingbox[LLY]),
			   &(doc->default_page_boundingbox[URX]),
			   &(doc->default_page_boundingbox[URY])) == 4)
		    page_bb_set = 1;
		else {
		    float fllx, flly, furx, fury;
		    if (sscanf(line+length("%%PageBoundingBox:"), "%f %f %f %f",
			       &fllx, &flly, &furx, &fury) == 4) {
			page_bb_set = 1;
			doc->default_page_boundingbox[LLX] = fllx;
			doc->default_page_boundingbox[LLY] = flly;
			doc->default_page_boundingbox[URX] = furx;
			doc->default_page_boundingbox[URY] = fury;
			if (fllx < doc->default_page_boundingbox[LLX])
			    doc->default_page_boundingbox[LLX]--;
			if (flly < doc->default_page_boundingbox[LLY])
			    doc->default_page_boundingbox[LLY]--;
			if (furx > doc->default_page_boundingbox[URX])
			    doc->default_page_boundingbox[URX]++;
			if (fury > doc->default_page_boundingbox[URY])
			    doc->default_page_boundingbox[URY]++;
		    }
		}
	    }
	}
	section_len += line_len;
	if (DSCcomment(line) && iscomment(line+2, "EndSetup")) {
	    readline(line, sizeof line, file, &position, &line_len);
	    section_len += line_len;
	}
	doc->endsetup = position;
	doc->lensetup = section_len - line_len;
    }

    /* Individual Pages */

    if (beginsection == 0) {
	beginsection = position;
	section_len = line_len;
    }
    while (blank(line) &&
	   readline(line, sizeof line, file, &position, &line_len)) {
	section_len += line_len;
    }

newpage:
    while (DSCcomment(line) && iscomment(line+2, "Page:")) {
	if (maxpages == 0) {
	    maxpages = 1;
	    doc->pages = (struct page *) calloc(maxpages, sizeof(struct page));
	    if (doc->pages == NULL) {
		fprintf(stderr,
			"Fatal Error: Dynamic memory exhausted.\n");
		exit(-1);
	    }
	}
	label = gettext(line+length("%%Page:"), &next_char);
	if (sscanf(next_char, "%d", &thispage) != 1) thispage = 0;
	/* ┌─ [KDE1 Revival 2026-12] 没有页标签的 "%%Page:" 行
	// │  What : gettext 取不到文字时返回空指针，这里改用页序号当标签
	// │  Why  : 空标签会原样存进页表，界面对页标签做 strlen / strcmp（判断标签是否可用、往页表里填字）
	// │         时就是空指针解引用——"%%Page:" 后面漏了标签的文件，一打开就崩溃
	// │  When : 扫描到每个 %%Page 行
	// │  How  : 伪代码：label 为空 → 分配一小块内存，把页序号排进去当标签 */
	if (label == NULL) {
	    label = (char *) malloc(32);
	    if (label == NULL) {
		fprintf(stderr, "kghostview: 内存不足，无法分配页标签\n");
		exit(-1);
	    }
	    sprintf(label, "%u", thispage);
	}
	if (nextpage == 1) {
	    ignore = thispage != 1;
	}
	if (!ignore && thispage != nextpage) {
	    free(label);
	    doc->numpages--;
	    goto continuepage;
	}
	nextpage++;
	if (doc->numpages == maxpages) {
	    maxpages++;
	    doc->pages = (struct page *)
			 realloc(doc->pages, maxpages*sizeof (struct page));
	    if (doc->pages == NULL) {
		fprintf(stderr, "Fatal Error: Dynamic memory exhausted.\n");
		exit(-1);
	    }
	}
	memset(&(doc->pages[doc->numpages]), 0, sizeof(struct page));
	page_bb_set = NONE;
	doc->pages[doc->numpages].label = label;
	if (beginsection) {
	    doc->pages[doc->numpages].begin = beginsection;
	    beginsection = 0;
	} else {
	    doc->pages[doc->numpages].begin = position;
	    section_len = line_len;
	}
continuepage:
	while (readline(line, sizeof line, file, &position, &line_len) &&
	       !(DSCcomment(line) &&
	         (iscomment(line+2, "Page:") ||
	          iscomment(line+2, "Trailer") ||
	          iscomment(line+2, "EOF")))) {
	    section_len += line_len;
	    if (!DSCcomment(line)) {
		/* Do nothing */
	    } else if (doc->pages[doc->numpages].orientation == NONE &&
		iscomment(line+2, "PageOrientation:")) {
		scan_word(line+length("%%PageOrientation:"), text);
		if (strcmp(text, "Portrait") == 0) {
		    doc->pages[doc->numpages].orientation = PORTRAIT;
		} else if (strcmp(text, "Landscape") == 0) {
		    doc->pages[doc->numpages].orientation = LANDSCAPE;
		}
	    } else if (doc->pages[doc->numpages].media == NULL &&
		       iscomment(line+2, "PageMedia:")) {
		cp = gettext(line+length("%%PageMedia:"), NULL);
		for (dmp = doc->media, i=0; i<doc->nummedia; i++, dmp++) {
		    if (strcmp(cp, dmp->name) == 0) {
			doc->pages[doc->numpages].media = dmp;
			break;
		    }
		}
		free(cp);
	    } else if (doc->pages[doc->numpages].media == NULL &&
		       iscomment(line+2, "PaperSize:")) {
		cp = gettext(line+length("%%PaperSize:"), NULL);
		for (dmp = doc->media, i=0; i<doc->nummedia; i++, dmp++) {
		    /* Note: Paper size comment uses down cased paper size
		     * name.  Case insensitive compares are only used for
		     * PaperSize comments.
		     */
		    if (strcasecmp(cp, dmp->name) == 0) {
			doc->pages[doc->numpages].media = dmp;
			break;
		    }
		}
		free(cp);
	    } else if ((page_bb_set == NONE || page_bb_set == ATEND) &&
		       iscomment(line+2, "PageBoundingBox:")) {
		scan_word(line+length("%%PageBoundingBox:"), text);
		if (strcmp(text, "(atend)") == 0) {
		    page_bb_set = ATEND;
		} else {
		    if (sscanf(line+length("%%PageBoundingBox:"), "%d %d %d %d",
			    &(doc->pages[doc->numpages].boundingbox[LLX]),
			    &(doc->pages[doc->numpages].boundingbox[LLY]),
			    &(doc->pages[doc->numpages].boundingbox[URX]),
			    &(doc->pages[doc->numpages].boundingbox[URY])) == 4)
			if (page_bb_set == NONE) page_bb_set = 1;
		    else {
			float fllx, flly, furx, fury;
			if (sscanf(line+length("%%PageBoundingBox:"),
				   "%f %f %f %f",
				   &fllx, &flly, &furx, &fury) == 4) {
			    if (page_bb_set == NONE) page_bb_set = 1;
			    doc->pages[doc->numpages].boundingbox[LLX] = fllx;
			    doc->pages[doc->numpages].boundingbox[LLY] = flly;
			    doc->pages[doc->numpages].boundingbox[URX] = furx;
			    doc->pages[doc->numpages].boundingbox[URY] = fury;
			    if (fllx <
				    doc->pages[doc->numpages].boundingbox[LLX])
				doc->pages[doc->numpages].boundingbox[LLX]--;
			    if (flly <
				    doc->pages[doc->numpages].boundingbox[LLY])
				doc->pages[doc->numpages].boundingbox[LLY]--;
			    if (furx >
				    doc->pages[doc->numpages].boundingbox[URX])
				doc->pages[doc->numpages].boundingbox[URX]++;
			    if (fury >
				    doc->pages[doc->numpages].boundingbox[URY])
				doc->pages[doc->numpages].boundingbox[URY]++;
			}
		    }
		}
	    }
	}
	section_len += line_len;
	doc->pages[doc->numpages].end = position;
	doc->pages[doc->numpages].len = section_len - line_len;
	doc->numpages++;
    }

    /* Document Trailer */

    if (beginsection) {
	doc->begintrailer = beginsection;
	beginsection = 0;
    } else {
	doc->begintrailer = position;
	section_len = line_len;
    }

    preread = 1;
    while ((preread ||
	    readline(line, sizeof line, file, &position, &line_len)) &&
	   !(DSCcomment(line) && iscomment(line+2, "EOF"))) {
	if (!preread) section_len += line_len;
	preread = 0;
	if (!DSCcomment(line)) {
	    /* Do nothing */
	} else if (iscomment(line+2, "Page:")) {
	    free(gettext(line+length("%%Page:"), &next_char));
	    if (sscanf(next_char, "%d", &thispage) != 1) thispage = 0;
	    if (!ignore && thispage == nextpage) {
		if (doc->numpages > 0) {
		    doc->pages[doc->numpages-1].end = position;
		    doc->pages[doc->numpages-1].len += section_len - line_len;
		} else {
		    /* [KDE1 Revival 2026-12] 往后延的是 setup / prolog 段的长度（lensetup / lenprolog），
		       原来把偏移又加了一遍：段长没变，送给解释器的还是旧的一截 */
		    if (doc->endsetup) {
			doc->endsetup = position;
			doc->lensetup += section_len - line_len;
		    } else if (doc->endprolog) {
			doc->endprolog = position;
			doc->lenprolog += section_len - line_len;
		    }
		}
		goto newpage;
	    }
	} else if (bb_set == ATEND && iscomment(line+2, "BoundingBox:")) {
	    if (sscanf(line+length("%%BoundingBox:"), "%d %d %d %d",
		       &(doc->boundingbox[LLX]),
		       &(doc->boundingbox[LLY]),
		       &(doc->boundingbox[URX]),
		       &(doc->boundingbox[URY])) != 4) {
		float fllx, flly, furx, fury;
		if (sscanf(line+length("%%BoundingBox:"), "%f %f %f %f",
			   &fllx, &flly, &furx, &fury) == 4) {
		    doc->boundingbox[LLX] = fllx;
		    doc->boundingbox[LLY] = flly;
		    doc->boundingbox[URX] = furx;
		    doc->boundingbox[URY] = fury;
		    if (fllx < doc->boundingbox[LLX])
			doc->boundingbox[LLX]--;
		    if (flly < doc->boundingbox[LLY])
			doc->boundingbox[LLY]--;
		    if (furx > doc->boundingbox[URX])
			doc->boundingbox[URX]++;
		    if (fury > doc->boundingbox[URY])
			doc->boundingbox[URY]++;
		}
	    }
	} else if (orientation_set == ATEND &&
		   iscomment(line+2, "Orientation:")) {
	    scan_word(line+length("%%Orientation:"), text);
	    if (strcmp(text, "Portrait") == 0) {
		doc->orientation = PORTRAIT;
	    } else if (strcmp(text, "Landscape") == 0) {
		doc->orientation = LANDSCAPE;
	    }
	} else if (page_order_set == ATEND && iscomment(line+2, "PageOrder:")) {
	    scan_word(line+length("%%PageOrder:"), text);
	    if (strcmp(text, "Ascend") == 0) {
		doc->pageorder = ASCEND;
	    } else if (strcmp(text, "Descend") == 0) {
		doc->pageorder = DESCEND;
	    } else if (strcmp(text, "Special") == 0) {
		doc->pageorder = SPECIAL;
	    }
	} else if (pages_set == ATEND && iscomment(line+2, "Pages:")) {
	    if (sscanf(line+length("%%Pages:"), "%*u %d", &i) == 1) {
		if (page_order_set == NONE) {
		    if (i == -1) doc->pageorder = DESCEND;
		    else if (i == 0) doc->pageorder = SPECIAL;
		    else if (i == 1) doc->pageorder = ASCEND;
		}
	    }
	}
    }
    section_len += line_len;
    if (DSCcomment(line) && iscomment(line+2, "EOF")) {
	readline(line, sizeof line, file, &position, &line_len);
	section_len += line_len;
    }
    doc->endtrailer = position;
    doc->lentrailer = section_len - line_len;

#if 0
    section_len = line_len;
    preread = 1;
    while (preread ||
	   readline(line, sizeof line, file, &position, &line_len)) {
	if (!preread) section_len += line_len;
	preread = 0;
	if (DSCcomment(line) && iscomment(line+2, "Page:")) {
	    free(gettext(line+length("%%Page:"), &next_char));
	    if (sscanf(next_char, "%d", &thispage) != 1) thispage = 0;
	    if (!ignore && thispage == nextpage) {
		if (doc->numpages > 0) {
		    doc->pages[doc->numpages-1].end = position;
		    doc->pages[doc->numpages-1].len += doc->lentrailer +
						       section_len - line_len;
		} else {
		    if (doc->endsetup) {
			doc->endsetup = position;
			doc->endsetup += doc->lentrailer +
					 section_len - line_len;
		    } else if (doc->endprolog) {
			doc->endprolog = position;
			doc->endprolog += doc->lentrailer +
					  section_len - line_len;
		    }
		}
		goto newpage;
	    }
	}
    }
#endif
    return doc;
}

/*
 *	psfree -- free dynamic storage associated with document structure.
 */

void
psfree(doc)
    struct document *doc;
{
    int i;

    if (doc) {
    printf("This document exists\n");
	for (i=0; i<doc->numpages; i++) {
	    if (doc->pages[i].label) free(doc->pages[i].label);
	}
	for (i=0; i<doc->nummedia; i++) {
	    if (doc->media[i].name) free(doc->media[i].name);
	}
	if (doc->title) free(doc->title);
	if (doc->date) free(doc->date);
	if (doc->pages) free(doc->pages);
	if (doc->media) free(doc->media);
	if (doc->pdffile) free(doc->pdffile);	/* [KDE1 Revival 2026-12] */
	free(doc);
    }
}

/*
 * gettextine -- skip over white space and return the rest of the line.
 *               If the text begins with '(' return the text string
 *		 using gettext().
 */

static char *
gettextline(line)
    char *line;
{
    char *cp;

    while (*line && (*line == ' ' || *line == '\t')) line++;
    if (*line == '(') {
	return gettext(line, NULL);
    } else {
	size_t len = strlen(line);
	/* [KDE1 Revival 2026-12] 只去掉行尾的换行：原来无条件砍掉最后一个字符，最后一行没有换行
	   （下载中断的文件）时标题 / 日期就少一个字 */
	if (len == 0) return NULL;
	if (line[len-1] == '\n') len--;
	cp = (char *) malloc(len + 1);
	if (cp == NULL) {
	    fprintf(stderr, "Fatal Error: Dynamic memory exhausted.\n");
	    exit(-1);
	}
	memcpy(cp, line, len);
	cp[len] = '\0';
	return cp;
    }
}

/*
 *	gettext -- return the next text string on the line.
 *		   return NULL if nothing is present.
 */

static char *
gettext(line, next_char)
    char *line;
    char **next_char;
{
    char text[PSLINELENGTH];	/* Temporary storage for text */
    char *cp;
    int quoted=0;

    while (*line && (*line == ' ' || *line == '\t')) line++;
    cp = text;
    if (*line == '(') {
	int level = 0;
	quoted=1;
	line++;
	while (*line && !(*line == ')' && level == 0 )) {
	    if (*line == '\\') {
		if (*(line+1) == 'n') {
		    *cp++ = '\n';
		    line += 2;
		} else if (*(line+1) == 'r') {
		    *cp++ = '\r';
		    line += 2;
		} else if (*(line+1) == 't') {
		    *cp++ = '\t';
		    line += 2;
		} else if (*(line+1) == 'b') {
		    *cp++ = '\b';
		    line += 2;
		} else if (*(line+1) == 'f') {
		    *cp++ = '\f';
		    line += 2;
		} else if (*(line+1) == '\\') {
		    *cp++ = '\\';
		    line += 2;
		} else if (*(line+1) == '(') {
		    *cp++ = '(';
		    line += 2;
		} else if (*(line+1) == ')') {
		    *cp++ = ')';
		    line += 2;
		} else if (*(line+1) >= '0' && *(line+1) <= '9') {
		    if (*(line+2) >= '0' && *(line+2) <= '9') {
			if (*(line+3) >= '0' && *(line+3) <= '9') {
			    *cp++ = ((*(line+1) - '0')*8 + *(line+2) - '0')*8 +
				    *(line+3) - '0';
			    line += 4;
			} else {
			    *cp++ = (*(line+1) - '0')*8 + *(line+2) - '0';
			    line += 3;
			}
		    } else {
			*cp++ = *(line+1) - '0';
			line += 2;
		    }
		} else if (line[1] != '\0') {
		    line++;
		    *cp++ = *line++;
		} else {
		    /* [KDE1 Revival 2026-12] 反斜杠是这一行的最后一个字符（转义序列缺后半）：原来照样
		       先跳过它、把结尾的 NUL 也拷进 text，再从 NUL 后面一个字节继续读——越过缓冲区去读
		       栈上的旧数据，并把它们当标签文字拷出来 */
		    line++;
		}
	    } else if (*line == '(') {
		level++;
		*cp++ = *line++;
	    } else if (*line == ')') {
		level--;
		*cp++ = *line++;
	    } else {
		*cp++ = *line++;
	    }
	}
    } else {
	while (*line && !(*line == ' ' || *line == '\t' || *line == '\n'))
	    *cp++ = *line++;
    }
    *cp = '\0';
    if (next_char) *next_char = line;
    if (!quoted && strlen(text) == 0) return NULL;
    cp = (char *) malloc(strlen(text)+1);
    if (cp == NULL) {
	fprintf(stderr, "Fatal Error: Dynamic memory exhausted.\n");
	exit(-1);
    }
    strcpy(cp, text);
    return cp;
}

/*
 *	readline -- Read the next line in the postscript file.
 *                  Automatically skip over data (as indicated by
 *                  %%BeginBinary/%%EndBinary or %%BeginData/%%EndData
 *		    comments.)
 *		    Also, skip over included documents (as indicated by
 *		    %%BeginDocument/%%EndDocument comments.)
 */

/* [KDE1 Revival 2026-12] 原函数改名为 readline_section，入口是下面的 readline（按嵌套深度限流） */

static char *
readline_section(line, size, fp, position, line_len)
    char *line;
    int size;
    FILE *fp;
    long *position;
    unsigned int *line_len;
{
    char text[PSLINELENGTH];	/* Temporary storage for text */
    char save[PSLINELENGTH];	/* Temporary storage for text */
    char *cp;
    int num;	/* [KDE1 Revival 2026-12] BeginData / BeginBinary 后面的字节数或行数按带符号数读 */
    unsigned int nbytes;
    int i;
    char buf[BUFSIZ];

    if (position) *position = ftell(fp);
    cp = fgets(line, size, fp);
    if (cp == NULL) line[0] = '\0';
    *line_len = strlen(line);
    if (!(DSCcomment(line) && iscomment(line+2, "Begin"))) {
	/* Do nothing */
    } else if (iscomment(line+7, "Document:")) {
	strcpy(save, line+7);
	while (readline(line, size, fp, NULL, &nbytes) &&
	       !(DSCcomment(line) && iscomment(line+2, "EndDocument"))) {
	    *line_len += nbytes;
	}
	*line_len += nbytes;
	strcpy(line, save);
    } else if (iscomment(line+7, "Feature:")) {
	strcpy(save, line+7);
	while (readline(line, size, fp, NULL, &nbytes) &&
	       !(DSCcomment(line) && iscomment(line+2, "EndFeature"))) {
	    *line_len += nbytes;
	}
	*line_len += nbytes;
	strcpy(line, save);
    } else if (iscomment(line+7, "File:")) {
	strcpy(save, line+7);
	while (readline(line, size, fp, NULL, &nbytes) &&
	       !(DSCcomment(line) && iscomment(line+2, "EndFile"))) {
	    *line_len += nbytes;
	}
	*line_len += nbytes;
	strcpy(line, save);
    } else if (iscomment(line+7, "Font:")) {
	strcpy(save, line+7);
	while (readline(line, size, fp, NULL, &nbytes) &&
	       !(DSCcomment(line) && iscomment(line+2, "EndFont"))) {
	    *line_len += nbytes;
	}
	*line_len += nbytes;
	strcpy(line, save);
    } else if (iscomment(line+7, "ProcSet:")) {
	strcpy(save, line+7);
	while (readline(line, size, fp, NULL, &nbytes) &&
	       !(DSCcomment(line) && iscomment(line+2, "EndProcSet"))) {
	    *line_len += nbytes;
	}
	*line_len += nbytes;
	strcpy(line, save);
    } else if (iscomment(line+7, "Resource:")) {
	strcpy(save, line+7);
	while (readline(line, size, fp, NULL, &nbytes) &&
	       !(DSCcomment(line) && iscomment(line+2, "EndResource"))) {
	    *line_len += nbytes;
	}
	*line_len += nbytes;
	strcpy(line, save);
    } else if (iscomment(line+7, "Data:")) {
	text[0] = '\0';
	strcpy(save, line+7);
	/* [KDE1 Revival 2026-12] 个数按带符号数读、非正数不处理：原来是无符号数，"%%BeginData: -1 Lines"
	   变成 40 多亿行——文件读完后 fgets 立刻返回空，循环还要空转几十亿次；读到文件尾就停 */
	if (sscanf(line+length("%%BeginData:"), "%d %*s %s", &num, text) >= 1
	    && num > 0) {
	    if (strcmp(text, "Lines") == 0) {
		for (i=0; i < num; i++) {
		    cp = fgets(line, size, fp);
		    if (cp == NULL) break;
		    *line_len += strlen(line);
		}
	    } else {
		while (num > BUFSIZ) {
		    fread(buf, sizeof (char), BUFSIZ, fp);
		    *line_len += BUFSIZ;
		    num -= BUFSIZ;
		}
		fread(buf, sizeof (char), num, fp);
		*line_len += num;
	    }
	}
	while (readline(line, size, fp, NULL, &nbytes) &&
	       !(DSCcomment(line) && iscomment(line+2, "EndData"))) {
	    *line_len += nbytes;
	}
	*line_len += nbytes;
	strcpy(line, save);
    } else if (iscomment(line+7, "Binary:")) {
	strcpy(save, line+7);
	if(sscanf(line+length("%%BeginBinary:"), "%d", &num) == 1
	    && num > 0) {
	    while (num > BUFSIZ) {
		fread(buf, sizeof (char), BUFSIZ, fp);
		*line_len += BUFSIZ;
		num -= BUFSIZ;
	    }
	    fread(buf, sizeof (char), num, fp);
	    *line_len += num;
	}
	while (readline(line, size, fp, NULL, &nbytes) &&
	       !(DSCcomment(line) && iscomment(line+2, "EndBinary"))) {
	    *line_len += nbytes;
	}
	*line_len += nbytes;
	strcpy(line, save);
    }
    return cp;
}

/* ┌─ [KDE1 Revival 2026-12] readline：按嵌套深度限流的入口
// │  What : 包住 readline_section；Begin…/End… 的嵌套深度超过 PS_MAX_NESTING 时，这一行只按普通行读入
// │  Why  : readline_section 遇到 %%BeginDocument: / %%BeginData: / %%BeginBinary: 这类行会递归读下去，
// │         直到对应的 End 为止——嵌套多深就压多深栈。构造一个每行都是 %%BeginDocument: 而没有 End 的
// │         文件，四千来行就把 8 MB 的栈压穿
// │  Who  : psscan 与 readline_section 自己的递归调用都经由这里
// │  When : 每读一行
// │  How  : 伪代码：深度 ≥ 上限 → 只读一行（不处理 Begin…），返回（外层各自找到 End 或文件尾为止）；
// │            否则深度加一 → readline_section → 深度减一 */
static char *
readline(line, size, fp, position, line_len)
    char *line;
    int size;
    FILE *fp;
    long *position;
    unsigned int *line_len;
{
    static int nesting = 0;
    char *cp;

    if (nesting >= PS_MAX_NESTING) {
	if (position) *position = ftell(fp);
	cp = fgets(line, size, fp);
	if (cp == NULL) line[0] = '\0';
	*line_len = strlen(line);
	return cp;
    }
    nesting++;
    cp = readline_section(line, size, fp, position, line_len);
    nesting--;
    return cp;
}

/*
 *	pscopy -- copy lines of Postscript from a section of one file
 *		  to another file.
 *                Automatically switch to binary copying whenever
 *                %%BeginBinary/%%EndBinary or %%BeginData/%%EndData
 *		  comments are encountered.
 */

void
pscopy(from, to, begin, end)
    FILE *from;
    FILE *to;
    long begin;			/* set negative to avoid initial seek */
    long end;
{
    char line[PSLINELENGTH];	/* 255 characters + 1 newline + 1 NULL */
    char text[PSLINELENGTH];	/* Temporary storage for text */
    int num;	/* [KDE1 Revival 2026-12] BeginData / BeginBinary 的个数按带符号数读 */
    int i;
    char buf[BUFSIZ];

    if (begin >= 0) fseek(from, begin, SEEK_SET);
    /* [KDE1 Revival 2026-12] 读到文件尾就停：文件的长度不到 end（打印时文件已被改短）时 fgets 一直返回空，
       line 里是上一行的旧内容，ftell 又停在原处——原来会把这一行无穷无尽地写给打印机 / 文件 */
    while (ftell(from) < end) {

	if (fgets(line, sizeof line, from) == NULL) break;
	fputs(line, to);

	if (!(DSCcomment(line) && iscomment(line+2, "Begin"))) {
	    /* Do nothing */
	} else if (iscomment(line+7, "Data:")) {
	    text[0] = '\0';
	    if (sscanf(line+length("%%BeginData:"),
		       "%d %*s %s", &num, text) >= 1 && num > 0) {
		if (strcmp(text, "Lines") == 0) {
		    for (i=0; i < num; i++) {
			if (fgets(line, sizeof line, from) == NULL) break;
			fputs(line, to);
		    }
		} else {
		    while (num > BUFSIZ) {
			fread(buf, sizeof (char), BUFSIZ, from);
			fwrite(buf, sizeof (char), BUFSIZ, to);
			num -= BUFSIZ;
		    }
		    fread(buf, sizeof (char), num, from);
		    fwrite(buf, sizeof (char), num, to);
		}
	    }
	} else if (iscomment(line+7, "Binary:")) {
	    if(sscanf(line+length("%%BeginBinary:"), "%d", &num) == 1
		&& num > 0) {
		while (num > BUFSIZ) {
		    fread(buf, sizeof (char), BUFSIZ, from);
		    fwrite(buf, sizeof (char), BUFSIZ, to);
		    num -= BUFSIZ;
		}
		fread(buf, sizeof (char), num, from);
		fwrite(buf, sizeof (char), num, to);
	    }
	}
    }
}

/*
 *	pscopyuntil -- copy lines of Postscript from a section of one file
 *		       to another file until a particular comment is reached.
 *                     Automatically switch to binary copying whenever
 *                     %%BeginBinary/%%EndBinary or %%BeginData/%%EndData
 *		       comments are encountered.
 */

char *
pscopyuntil(from, to, begin, end, comment)
    FILE *from;
    FILE *to;
    long begin;			/* set negative to avoid initial seek */
    long end;
#if NeedFunctionPrototypes
    const
#endif
    char *comment;
{
    char line[PSLINELENGTH];	/* 255 characters + 1 newline + 1 NULL */
    char text[PSLINELENGTH];	/* Temporary storage for text */
    int num;	/* [KDE1 Revival 2026-12] BeginData / BeginBinary 的个数按带符号数读 */
    int comment_length;
    int i;
    char buf[BUFSIZ];
    char *cp;

    comment_length = strlen(comment);
    if (begin >= 0) fseek(from, begin, SEEK_SET);
    /* [KDE1 Revival 2026-12] 读到文件尾就停（原因同 pscopy） */
    while (ftell(from) < end) {

	if (fgets(line, sizeof line, from) == NULL) break;

	/* iscomment cannot be used here,
	 * because comment_length is not known at compile time. */
	if (strncmp(line, comment, comment_length) == 0) {
	    cp = (char *) malloc(strlen(line)+1);
	    if (cp == NULL) {
		fprintf(stderr, "Fatal Error: Dynamic memory exhausted.\n");
		exit(-1);
	    }
	    strcpy(cp, line);
	    return cp;
	}
	fputs(line, to);
	if (!(DSCcomment(line) && iscomment(line+2, "Begin"))) {
	    /* Do nothing */
	} else if (iscomment(line+7, "Data:")) {
	    text[0] = '\0';
	    if (sscanf(line+length("%%BeginData:"),
		       "%d %*s %s", &num, text) >= 1 && num > 0) {
		if (strcmp(text, "Lines") == 0) {
		    for (i=0; i < num; i++) {
			if (fgets(line, sizeof line, from) == NULL) break;
			fputs(line, to);
		    }
		} else {
		    while (num > BUFSIZ) {
			fread(buf, sizeof (char), BUFSIZ, from);
			fwrite(buf, sizeof (char), BUFSIZ, to);
			num -= BUFSIZ;
		    }
		    fread(buf, sizeof (char), num, from);
		    fwrite(buf, sizeof (char), num, to);
		}
	    }
	} else if (iscomment(line+7, "Binary:")) {
	    if(sscanf(line+length("%%BeginBinary:"), "%d", &num) == 1
		&& num > 0) {
		while (num > BUFSIZ) {
		    fread(buf, sizeof (char), BUFSIZ, from);
		    fwrite(buf, sizeof (char), BUFSIZ, to);
		    num -= BUFSIZ;
		}
		fread(buf, sizeof (char), num, from);
		fwrite(buf, sizeof (char), num, to);
	    }
	}
    }
    return NULL;
}

/*
 *	blank -- determine whether the line contains nothing but whitespace.
 */

static int
blank(line)
    char *line;
{
    char *cp = line;

    while (*cp == ' ' || *cp == '\t') cp++;
    return *cp == '\n' || (*cp == '%' && (line[0] != '%' || line[1] != '%'));
}
