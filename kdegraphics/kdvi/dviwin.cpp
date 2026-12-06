//
// Class: dviWindow
//
// Previewer for TeX DVI files.
//

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "dviwin.h"
#include "prefs.h"
#include <qbitmap.h> 
#include <qkeycode.h>
#include <qpaintd.h>
#include <kapp.h>
#include <qmsgbox.h>
#include <qfileinf.h>
#include <kdebug.h>

#include <klocale.h>

#include <stdlib.h>
#include <unistd.h>

//------ some definitions from xdvi ----------


#include <X11/Xlib.h>
#include <X11/Intrinsic.h>

struct	WindowRec {
	Window		win;
	int		shrinkfactor;
	int		base_x, base_y;
	unsigned int	width, height;
	int	min_x, max_x, min_y, max_y;
};

extern	struct WindowRec mane, alt, currwin;

#include "c-openmx.h" // for OPEN_MAX

	float	_gamma;
	int	_pixels_per_inch;
	_Xconst char	*_paper;
	Pixel	_fore_Pixel;
	Pixel	_back_Pixel;
	Boolean	_postscript;
	Boolean	useGS;
	Boolean	_use_grey;

extern char		*prog;
extern char *		dvi_name;
extern FILE *		dvi_file;
extern int 		n_files_left;
extern int 		min_x;
extern int 		min_y;
extern int 		max_x;
extern int 		max_y;
extern int		offset_x, offset_y;
extern unsigned int	unshrunk_paper_w, unshrunk_paper_h;
extern unsigned int	unshrunk_page_w, unshrunk_page_h;
extern unsigned int	page_w, page_h;
extern int 		current_page;
extern int 		total_pages;
extern Display *	DISP;
extern Screen  *	SCRN;
Window mainwin;
int			useAlpha;

extern "C" void 	draw_page(void);
// extern "C" void 	kpse_set_progname(const char*);
// extern "C" void 	kpse_init_prog(const char*, unsigned, const char*, bool, const char*);
extern "C" Boolean 	check_dvi_file();
extern "C" void 	reset_fonts();
extern "C" void 	init_page();
extern "C" void 	init_pix(Boolean warn);
extern "C" void 	psp_destroy();
extern "C" void 	psp_toggle();
extern "C" void 	psp_interrupt();

//------ next the drawing functions called from C-code (dvi_draw.c) ----

QPainter *dcp;

extern "C" void qtPutRule(int x, int y, int w, int h)
{
	dcp->fillRect( x, y, w, h, black );
}

extern "C" void qtPutBorder(int x, int y, int w, int h)
{
	dcp->drawRect( x, y, w, h );
}

extern "C" void qtPutBitmap( int x, int y, int w, int h, uchar *bits )
{
	QBitmap bm( w, h, bits, TRUE );
	dcp->drawPixmap( x, y, bm );
}

extern "C" void qt_processEvents()
{
	qApp->processEvents();
}

//------ now comes the dviWindow class implementation ----------

dviWindow::dviWindow( int bdpi, const char *mfm, const char *ppr,
			int mkpk, QWidget *parent, const char *name )
	: QWidget( parent, name ), block( this )
{
	ChangesPossible = 1;
	showsbs = 1;
	FontPath = QString( 0 );
	setBackgroundColor( white );
	setUpdatesEnabled(FALSE);
	setFocusPolicy(QWidget::StrongFocus);
	setFocus();

	timer = new QTimer( this );
	connect( timer, SIGNAL(timeout()),
		 this, SLOT(timerEvent()) );
	checkinterval = 1000;

  // Create a Vertical scroll bar

	vsb = new QScrollBar( QScrollBar::Vertical,this,"scrollBar" );
	connect( vsb, SIGNAL(valueChanged(int)), SLOT(scrollVert(int)) );

  // Create a Horizontal scroll bar

	hsb = new QScrollBar( QScrollBar::Horizontal,this,"scrollBar" );
	connect( hsb, SIGNAL(valueChanged(int)), SLOT(scrollHorz(int)) );

	// initialize the dvi machinery

	setResolution( bdpi );
	setMakePK( mkpk );
	setMetafontMode( mfm );
	setPaper( ppr );

	DISP = x11Display();
	mainwin = handle();
	currwin.shrinkfactor = 6;
	mane = currwin;
	SCRN = DefaultScreenOfDisplay(DISP);
	_fore_Pixel = BlackPixelOfScreen(SCRN);
	_back_Pixel = WhitePixelOfScreen(SCRN);
	useGS = 1;
	_postscript = 0;
	_use_grey = 1;
	pixmap = NULL;
	init_pix(FALSE);
}

dviWindow::~dviWindow()
{
	psp_destroy();
}

void dviWindow::setChecking( int time )
{
	checkinterval = time;
	if ( timer->isActive() )
		timer->changeInterval( time );
}

int dviWindow::checking()
{
	return checkinterval;
}

void dviWindow::setShowScrollbars( int flag )
{
	if ( showsbs == flag )
		return;
	showsbs = flag;
	setChildrenGeometries();
}

int dviWindow::showScrollbars()
{
	return showsbs;
}

void dviWindow::setShowPS( int flag )
{
	if ( _postscript == flag )
		return;
	_postscript = flag;
	psp_toggle();
	drawPage();
}

int dviWindow::showPS()
{
	return _postscript;
}

void dviWindow::setAntiAlias( int flag )
{
	if ( !useAlpha == !flag )
		return;
	useAlpha = flag;
	psp_destroy();
	drawPage();
}

int dviWindow::antiAlias()
{
	return useAlpha;
}

void dviWindow::setMakePK( int flag )
{
	if (!ChangesPossible)
		QMessageBox::warning( this, i18n("Notice"),
			i18n("The change in font generation will be effective\n"
			"only after you start kdvi again!"), i18n( "OK" ) );
	makepk = flag;
}

int dviWindow::makePK()
{
	return makepk;	
}
	
/* [KDE1 Revival 2026] kpathsea.h has its own extern "C" guard; wrapping it
   in extern "C" here breaks the modern declarations (too-many-args errors) */
#include <kpathsea/kpathsea.h>

#include "dviwin.moc" /* [KDE1 Revival 2026] TQt3 moc linkage */

void dviWindow::setFontPath( const char *s )
{
	if (!ChangesPossible)
		QMessageBox::warning( this, i18n("Notice"),
			i18n("The change in font path will be effective\n"
			"only after you start kdvi again!"), i18n( "OK" ) );
	FontPath = s;
}

const char * dviWindow::fontPath()
{
	return FontPath;
}

void dviWindow::setMetafontMode( const char *mfm )
{
	if (!ChangesPossible)
		QMessageBox::warning( this, i18n("Notice"),
			i18n("The change in Metafont mode will be effective\n"
			"only after you start kdvi again!"), i18n( "OK" ) );
	MetafontMode = mfm;
}

const char * dviWindow::metafontMode()
{
	return MetafontMode;
}

void dviWindow::setPaper( const char *paper )
{
	if ( !paper )
		return;
	paper_type = paper;
	_paper = paper_type;
	float w, h;
	if (!kdviprefs::paperSizes( paper, w, h ))
	{
		KDEBUG( KDEBUG_WARN, 0, "Unknown paper type!");
		// A4 paper is used as default, if paper is unknown
		w = 21.0/2.54;
		h = 29.7/2.54;
	}
	unshrunk_paper_w = int( w * basedpi + 0.5 );
	unshrunk_paper_h = int( h * basedpi + 0.5 ); 
}

const char * dviWindow::paper()
{
	return paper_type;
}

void dviWindow::setResolution( int bdpi )
{
	if (!ChangesPossible)
		QMessageBox::warning( this, i18n("Notice"),
			i18n("The change in resolution will be effective\n"
			"only after you start kdvi again!"), i18n( "OK" ) );
	basedpi = bdpi;
	_pixels_per_inch = bdpi;
	offset_x = offset_y = bdpi;
}

int dviWindow::resolution()
{
	return basedpi;
}

void dviWindow::setGamma( float gamma )
{
	if (!ChangesPossible)
	{
		QMessageBox::warning( this, i18n("Notice"),
			i18n("The change in gamma will be effective\n"
			"only after you start kdvi again!"), i18n( "OK" ) );
		return;	// Qt will kill us otherwise ??
	}
	_gamma = gamma;
	init_pix(FALSE);
}

float dviWindow::gamma()
{
	return _gamma;
}


//------ reimplement virtual event handlers -------------

void dviWindow::mousePressEvent ( QMouseEvent *e)
{
	if (!(e->button()&LeftButton))
		return;
	mouse = e->pos();
	emit setPoint( mouse + base );
}

void dviWindow::mouseMoveEvent ( QMouseEvent *e)
{
	const int mouseSpeed = 1;

	if (!(e->state()&LeftButton))
		return;
	QPoint diff = mouse - e->pos();
	mouse = e->pos();
	scrollRelative(diff*mouseSpeed);
}

void dviWindow::keyPressEvent ( QKeyEvent *e)
{
	const int slowScrollSpeed = 1;
	const int fastScrollSpeed = 15;
	int speed = e->state() & ControlButton ?
			slowScrollSpeed : fastScrollSpeed;

	switch( e->key() ) {
	case Key_Next:	nextPage();				break;
	case Key_Prior:	prevPage();				break;
	case Key_Space:	goForward();				break;
	case Key_Plus:	prevShrink();				break;
	case Key_Minus:	nextShrink();				break;
	case Key_Down:	scrollRelative(QPoint(0,speed));	break;
	case Key_Up:	scrollRelative(QPoint(0,-speed));	break;
	case Key_Right:	scrollRelative(QPoint(speed,0));	break;
	case Key_Left:	scrollRelative(QPoint(-speed,0));	break;
	case Key_Home:	
		if (e->state() == ControlButton)
			firstPage();
		else
			scrollAbsolute(QPoint(base.x(),0));
		break;
	case Key_End:
		if (e->state() == ControlButton)
			lastPage();
		else
			scrollAbsolute(QPoint(base.x(),page_h));
		break;

	default:	e->ignore();				break;
	}
}

void dviWindow::paintEvent( QPaintEvent *p )
{
	if ( !pixmap )
		return;
	QRect r( 0, 0, hclip, vclip );
	r = r.intersect( p->rect() );

	bitBlt( this, r.x(), r.y(),
		pixmap, base.x() + r.x(), base.y() + r.y(),
		r.width(), r.height() );
}

void dviWindow::resizeEvent ( QResizeEvent *)
{
	if ( !pixmap || ( width() > pixmap->width() )
	     || ( height() > pixmap->height() ) )
		changePageSize();
	setChildrenGeometries( FALSE );
	// The following will ensure that view position is within limits
	scrollRelative( QPoint(0,0) );
}

/* ┌─ [KDE1 Revival 2026-12] 本程序的可执行文件路径——交给 kpathsea 定位自己的安装目录
// │  What : 给出 kpathsea 能读到的程序路径：优先真实的 argv[0]，找不到时退到 /proc/self/exe
// │  Why  : initDVI 原来把程序名写死成 "xdvi" 传给 kpse_set_program_name；现代 kpathsea 靠这个
// │         参数找程序所在目录，找不到即 exit(1)——"xdvi" 不是存在的文件，打开任何 DVI 都会让
// │         kdvi 不建窗口、不留提示地退出（1999 年的 kpathsea 3.x 只把它当名字用，不查文件）
// │  Who  : dviWindow::initDVI（打开文档时调用）
// │  When : initDVI 调 kpse_set_program_name 之前
// │  Where: dviwin.cpp；kpathsea 以此设置 SELFAUTOLOC / SELFAUTODIR，供 texmf.cnf 里的相对路径使用
// │  How  : 伪代码：
// │          argv[0] 本身可读（相对或绝对路径）      → 原样返回
// │          argv[0] 是裸名字（经 PATH 找到的）     → 按 PATH 逐个目录找，找到即返回「目录/名字」
// │          仍找不到（argv[0] 被改写成不存在的路径） → /proc/self/exe 可读则返回它
// │          否则                                   → 原样返回 argv[0]（由 kpathsea 报错退出） */
static QString kdvi_program_path()
{
	QString argv0 = qApp->argv()[0];
	if (QFileInfo(argv0).isReadable())
		return argv0;
	if (argv0.find('/') < 0) {
		QStringList dirs = QStringList::split(':', QString(getenv("PATH")));
		for (QStringList::Iterator it = dirs.begin(); it != dirs.end(); ++it) {
			QString cand = it->isEmpty() ? QString("./") + argv0 : *it + "/" + argv0;
			if (QFileInfo(cand).isReadable())
				return cand;
		}
	}
	if (QFileInfo("/proc/self/exe").isReadable())
		return "/proc/self/exe";
	return argv0;
}

/* ┌─ [KDE1 Revival 2026-12] 给 C 层的报错装上翻译
// │  What : util.c 的 dvi_msg_translator 指向 dvi_translate_hook，C 层（oops / tell_oops / dvi_oops）的
// │        英文报错格式串经 i18n 换成译文再排版
// │  Why  : kdvi 的 C 文件编译为 C、没有 i18n；报错串的参数（字体名、字符码、字节数……）只有 C 层知道，
// │         在界面侧对排好版的英文串做模式匹配既脆弱又取不回参数（tell_oops 交给界面的原来连参数都没排）。
// │         把「格式串」的翻译放在 C 层排版之前做最干净：四十多处调用点一行不改，译文在 po 里带
// │         c-format 标记、由 msgfmt --check 核对转换符一一对应
// │  Who  : dviWindow::initDVI（首次打开文档时装上）
// │  When : initDVI 之后（KApplication 已建好、译文目录已加载）；此前没有会走到界面的 C 层报错
// │  How  : 伪代码：i18n(串) 返回的指针交给 C 层，由它在当次报错里排版用掉 */
extern "C" {
	extern const char *(*dvi_msg_translator)(const char *);
}

static const char *dvi_translate_hook( const char *s )
{
	return i18n( s );
}

void dviWindow::initDVI()
{
	prog = "kdvi";
	n_files_left = OPEN_MAX;
	/* [KDE1 Revival 2026-12] C 层报错的翻译钩子（见文件前部 dvi_translate_hook 的说明） */
	dvi_msg_translator = dvi_translate_hook;
	/* [KDE1 Revival 2026] modern kpathsea API；
	   [KDE1 Revival 2026-12] 第一个参数改传本程序的真实路径（原来写死 "xdvi"，见 kdvi_program_path） */
	kpse_set_program_name (kdvi_program_path().utf8().data(), "kdvi");
	kpse_init_prog ("XDVI", basedpi, MetafontMode.data(), "cmr10");
	kpse_set_program_enabled (kpse_any_glyph_format,
				  makepk, kpse_src_client_cnf);
//	*(const_cast<char**>(&kpse_font_override_path)) = FontPath.data();
	kpse_format_info[kpse_pk_format].override_path
		= kpse_format_info[kpse_gf_format].override_path
                = kpse_format_info[kpse_any_glyph_format].override_path
                = kpse_format_info[kpse_tfm_format].override_path
		= FontPath.data();
	ChangesPossible = 0;
}

#include <setjmp.h>
extern	jmp_buf	dvi_env;	/* mechanism to communicate dvi file errors */
extern	char *dvi_oops_msg;
extern	time_t dvi_time;
extern	int dvi_error_jmp_ok;

/* ┌─ [KDE1 Revival 2026-12] setjmp(dvi_env) 生效期间的守卫对象
// │  What : 构造时把 util.c 的 oops() 切到「跳回界面」模式，析构时切回原来的 exit(1)
// │  Why  : oops() 是字体文件（PK / GF / VF）读不出来、位图出错、内嵌 PostScript 特殊命令出错等致命错误
// │         的出口，1999 年的做法是 exit(1)——打开一个字体文件损坏的 DVI，kdvi 没有任何提示就消失了。
// │         解释器只在 drawDVI 的两处 setjmp 之内被界面调用，所以在这一段里让 oops 改走 longjmp，
// │         错误就能进同一条报错框的路
// │  Who  : dviWindow::drawDVI（两处）
// │  When : 每次调用解释器期间
// │  How  : 伪代码：构造 → dvi_error_jmp_ok = 1；析构（任何 return 路径）→ 0。
// │            longjmp 跳走时析构函数不会运行，所以 setjmp 的返回分支里要手动清零 */
struct DviJmpGuard {
	DviJmpGuard() { dvi_error_jmp_ok = 1; }
	~DviJmpGuard() { dvi_error_jmp_ok = 0; }
};

//------ this function calls the dvi interpreter ----------

/* [KDE1 Revival 2026] dvi_name 深拷贝存储：原实现直接把 dvi_name 指向
 * QString filename 的内部缓冲（filename.data()）——filename 后续被赋值
 * 即 detach，C 侧（dvi_init.c）持有的旧指针悬空。QCString 静态存储
 * 内容稳定，重新打开文档时整体重写；dvi_name 命名冲突由 setFile 置 0
 * 的既有语义接管（C 侧自行 malloc 的 ".dvi" 后缀名仍按 1999 语义
 * 由其自管）。 */
static QCString dvi_name_store;

/* ┌─ [KDE1 Revival 2026-12] DVI 解释器报错后的收场
// │  What : dvi_oops 经 longjmp 跳回 drawDVI 之后调用：弹报错框，或只把错误写进 stderr
// │  Why  : 出错后 dvi_time 置 0，下一次重画会重新初始化并再次出错。文件本身损坏时每重画一次弹一个框，
// │         关掉立刻又来一个；框开着时后面重画还会嵌套出更多的框。自动重新加载（TeX 重新生成文件后重读）
// │         依赖每次重画重试，所以不能不重试，只能不重复打扰
// │  Who  : dviWindow::drawDVI 的两处 setjmp 返回点
// │  When : DVI 文件解析出错时
// │  How  : 伪代码：
// │            已在报错框里（重入）            → 只写 stderr，返回
// │            错误信息与上一次弹过的相同       → 只写 stderr，返回（换了文件会清掉记录，见 setFile）
// │            否则记下这条信息，弹框 */
static QString dvi_last_error;
static bool dvi_in_error = FALSE;

static void dvi_report_error(dviWindow *w)
{
	const char *msg = dvi_oops_msg ? dvi_oops_msg : "";
	if (dvi_in_error || dvi_last_error == msg)
	{
		fprintf(stderr, "kdvi: %s\n", msg);
		return;
	}
	dvi_last_error = msg;
	dvi_in_error = TRUE;
	QMessageBox::critical(w, i18n("HEY"),
		QString(i18n("What's this? DVI problem!\n")) + msg, i18n("OK"));
	dvi_in_error = FALSE;
}

void dviWindow::drawDVI()
{
	psp_interrupt();
	if (filename.isEmpty())	// must call setFile first
		return;
	if (!dvi_name)
	{			//  dvi file not initialized yet
		QApplication::setOverrideCursor( waitCursor );
		dvi_name_store = filename.utf8();
		dvi_name = dvi_name_store.data();

		dvi_file = NULL;
		if (setjmp(dvi_env))
		{	// dvi_oops called
			dvi_time = 0; // force init_dvi_file
			dvi_error_jmp_ok = 0;
			QApplication::restoreOverrideCursor();
			dvi_report_error(this);
			return;
		}
		DviJmpGuard guard;
		if ( !check_dvi_file() )
			emit fileChanged();

		QApplication::restoreOverrideCursor();
		gotoPage(1);
		setChildrenGeometries(FALSE);
		changePageSize();
		emit viewSizeChanged( QSize( hclip, vclip ) );
		timer->start( 1000 );
		return;
	}
	min_x = 0;
	min_y = 0;
	max_x = page_w;
	max_y = page_h;

	if ( !pixmap )	return;
	if ( !pixmap->paintingActive() )
	{
		QPainter paint;
		paint.begin( pixmap );
		QApplication::setOverrideCursor( waitCursor );
		dcp = &paint;
		if (setjmp(dvi_env))
		{	// dvi_oops called
			dvi_time = 0; // force init_dvi_file
			dvi_error_jmp_ok = 0;
			QApplication::restoreOverrideCursor();
			paint.end();
			dvi_report_error(this);
			return;
		}
		else
		{
			DviJmpGuard guard;
			if ( !check_dvi_file() )
				emit fileChanged();
			pixmap->fill( white );
			draw_page();
		}
		QApplication::restoreOverrideCursor();
		paint.end();
	}
}

void dviWindow::drawPage()
{
	drawDVI();
	setUpdatesEnabled(TRUE);repaint(0);setUpdatesEnabled(FALSE);
}

bool dviWindow::changedDVI()
{
	return changetime != QFileInfo(filename).lastModified();
}

bool dviWindow::correctDVI()
{
	QFile f(filename);
	if (!f.open(IO_ReadOnly))
		return FALSE;
	int n = f.size();
	if ( n < 134 )	// Too short for a dvi file
		return FALSE;
	f.at( n-4 );
	char test[4], trailer[4] = { 0xdf,0xdf,0xdf,0xdf };
	if ( f.readBlock( test, 4 )<4 || strncmp( test, trailer, 4 ) )
		return FALSE;
	// We suppose now that the dvi file is complete	and OK
	return TRUE;
}
void dviWindow::timerEvent()
{
	static int changing = 0;
	
	if ( !changedDVI() )
		return;
	if ( !changing )
		emit statusChange( i18n("File status changed.") );
	changing = 1;
	if ( !correctDVI() )
		return;
	changing = 0;
	emit statusChange( i18n("File reloaded.") );
	changetime = QFileInfo(filename).lastModified();
	drawPage();
	emit fileChanged();
}

void dviWindow::changePageSize()
{
	if ( pixmap && pixmap->paintingActive() )
		return;
	psp_destroy();
	if (pixmap)
		delete pixmap;
	pixmap = new QPixmap( QMAX( width(), (int)page_w ),
				QMAX( height(), (int)page_h ) );
	emit pageSizeChanged( QSize( page_w, page_h ) );

	currwin.win = mane.win = pixmap->handle();

	pixmap->fill( white );
	drawPage();
}

//------ setup the dvi interpreter (should do more here ?) ----------

void dviWindow::setFile( const char *fname )
{
	if (ChangesPossible)
		initDVI();
	filename = fname;
	dvi_name = 0;
	dvi_last_error = QString::null;	// [2026-12] 换了文件：下一条错误要重新弹框
	changetime = QFileInfo(filename).lastModified();
	drawPage();
}

//------ class private stuff, scrolling----------

#define SBW 16

void dviWindow::setChildrenGeometries(int doupdate)
{
	int oldhc = hclip;
	int oldvc = vclip;

	// deside if scrollbars needed

	hscroll = vscroll = 0;
	if (showsbs)
	{
		if ( width()		< int(page_w) ) hscroll = SBW;
		if ( height() - hscroll < int(page_h) ) vscroll = SBW;
		if ( width()  - vscroll < int(page_w) ) hscroll = SBW;
	}

	// store clip sizes

	hclip = width() - vscroll;
	vclip = height() - hscroll;

	// reconfig scrollbars accordingly

	if (hscroll)
	{
		hsb->show();
		hsb->setGeometry( 0, vclip, hclip, hscroll );
		hsb->setRange( 0, page_w - hclip );
		hsb->setValue( base.x() );
		hsb->setSteps( 15, hclip );
	}
	else
		hsb->hide();

	if (vscroll)
	{
		vsb->show();
		vsb->setGeometry( hclip, 0, vscroll, vclip );
		vsb->setRange( 0, page_h - vclip );
		vsb->setValue( base.y() );
		vsb->setSteps( 15, vclip );
	}
	else
		vsb->hide();

	if (hscroll&&vscroll)
	{
		block.setGeometry( hclip, vclip, SBW, SBW );
		block.show();
	}
	else
		block.hide();
	if (doupdate)
		setUpdatesEnabled(TRUE);repaint(0);setUpdatesEnabled(FALSE);

	if ( oldhc != hclip || oldvc != vclip )
		emit viewSizeChanged( QSize( hclip, vclip ) );
}

void dviWindow::scrollVert( int value )
{
	scrollRelative( QPoint(0,value - base.y()) );
}

void dviWindow::scrollHorz( int value )
{
	scrollRelative( QPoint(value - base.x(),0) );
}

void dviWindow::scrollRelative(const QPoint r, int doupdate)
{
	int maxx = page_w - hclip;
	int maxy = page_h - vclip;

	QPoint old = base;
	base += r;

	if ( maxx < 0 ) maxx = 0;
	if ( maxy < 0 ) maxy = 0;
	if ( base.x() <= 0 )
		base.rx() = 0;
	else if ( base.x() > maxx )
		base.rx() = maxx;
	if ( base.y() <= 0)
		base.ry() = 0;
	else if ( base.y() > maxy )
		base.ry() = maxy;

	if ( (base-old).isNull() )
		return;

	setChildrenGeometries(FALSE);

	if ( doupdate )
	{
		setUpdatesEnabled(TRUE);repaint(0);setUpdatesEnabled(FALSE);
	}
	emit currentPosChanged( base );
}

void dviWindow::scrollAbsolute(const QPoint p)
{
	scrollRelative( p - base );
}

//------ following member functions are in the public interface ----------

QPoint dviWindow::currentPos()
{
	return base;
}

void dviWindow::scroll( QPoint to )
{
	scrollAbsolute( to );
}

QSize dviWindow::viewSize()
{
	return QSize( hclip, vclip );
}

QSize dviWindow::pageSize()
{
	return QSize( page_w, page_h );
}

//------ handling pages ----------

void dviWindow::goForward()
{
	if ( base.y() >= int(page_h) - vclip )
	{
		scrollRelative(QPoint (0,-base.y()), FALSE );
		nextPage();
	}
	else
		scrollRelative(QPoint(0,2*vclip/3));
}

void dviWindow::prevPage()
{
	gotoPage( page()-1 );
}

void dviWindow::nextPage()
{
	gotoPage( page()+1 );
}

void dviWindow::gotoPage(int new_page)
{
	if (new_page<1)
		new_page = 1;
	if (new_page>total_pages)
		new_page = total_pages;
	if (new_page-1==current_page)
		return;
	current_page = new_page-1;
	emit currentPage(new_page);
	drawPage();
}

void dviWindow::firstPage()
{
	gotoPage(1);
}

void dviWindow::lastPage()
{
	gotoPage(totalPages());
}

int dviWindow::page()
{
	return current_page+1;
}

int dviWindow::totalPages()
{
	return total_pages;
}

//------ handling shrink factor ----------

int dviWindow::shrink()
{
	return currwin.shrinkfactor;
}

void dviWindow::prevShrink()
{
	setShrink( shrink() - 1 );
}

void dviWindow::nextShrink()
{
	setShrink( shrink() + 1 );
}

void dviWindow::setShrink(int s)
{
	int olds = shrink();

	if (s<=0 || s>basedpi/20 || olds == s)
		return;
	mane.shrinkfactor = currwin.shrinkfactor = s;
	init_page();
	init_pix(FALSE);
	reset_fonts();
	QPoint newbase = ((base + mouse) * olds - s * mouse) / s;
	setChildrenGeometries();
	changePageSize();
	scrollAbsolute(newbase);
	emit shrinkChanged( shrink() );
}
