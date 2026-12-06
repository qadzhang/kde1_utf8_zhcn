/*
* canvas.cpp -- Implementation of class KImageCanvas.
* Author:	Sirtaj Singh Kang
* Version:	$Id: canvas.cpp,v 1.10 1999/01/10 18:16:43 ssk Exp $
* Generated:	Thu Oct  9 09:03:54 EST 1997
*/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include<stdio.h>
#include<unistd.h>
#include<stdlib.h>
#include<assert.h>

#include<qcolor.h>
#include<qpixmap.h>
#include<qapp.h>
#include<assert.h>
#include<qlabel.h>
#include<qimage.h>
#include<qpainter.h>
#include<qpen.h>
#include<qpaintdevicemetrics.h>

#include"canvas.h"


static QString loadStdin();
static void maxpect( QWidget *dest, QPixmap *image );

KImageCanvas::KImageCanvas( QWidget *parent )
	: QScrollView( parent ),
	_status( OK ),
	_file( "" ),
	_client( 0 ),
	_orig( 0 )
{
	_client = new KVImageHolder( this );
	
	connect(_client, SIGNAL( contextPress(const QPoint&) ), 
		this, SIGNAL ( contextPress(const QPoint&) ));
	addChild( _client );

	_client->setAutoResize( TRUE );
	_client->hide();
}

KImageCanvas::~KImageCanvas()
{
	delete _orig;
}

KImageCanvas::Error KImageCanvas::status() const
{
	return _status;
}

int KImageCanvas::load( const char *file, const char *URL,
	bool max )
{
	if( file == 0 ) {
		setStatus( BadPath );
		return 0;
	}

	QString realfile = file;
	bool std = false;

	if( realfile == "-") {
		// stdin
		std = true;
		realfile = loadStdin();

		if( realfile.isEmpty() ) {
			setStatus( BadPath );
			return 0;
		}
	}

	static int allocContext = 0;
	if( allocContext )  {
		QColor::destroyAllocContext( allocContext );
	}

	allocContext = QColor::enterAllocContext();

	QApplication::setOverrideCursor( WaitCursor );

	QPixmap newImage;
	bool loadOK = newImage.load( realfile );

	if( !loadOK && realfile.contains( ".tga", false ) ) {
		loadOK = newImage.load( realfile, "TGA" );
	}

	QColor::leaveAllocContext();

	if( std ) {
		unlink( realfile );
	}

	if( loadOK ) {
		delete _orig; // delete old buffered image
		_orig = 0;

		_client->move( 0, 0 );
		_originalSize = size();
		if ( max ) {
			maxpect( this, &newImage );
		}
		_client->setImagePix( newImage );
		_client->show();
		
		updateScrollBars();

		_file = ( URL ? URL : realfile.data() );
		setStatus( OK );
		setCaption( _file );
		QApplication::restoreOverrideCursor();
		return -1;
	}
	else {
		tqWarning( "Couldn't open %s", realfile.data() );
		setStatus( BadPath );
	}

	QApplication::restoreOverrideCursor();
	return 0;
}

bool KImageCanvas::save( const char *urls, const char *format )
{
	/* ┌─ [KDE1 Revival 2026-12] 把当前图像存到 urls，返回是否存成功
	// │  What : 另存为的落地实现
	// │  Why  : 原来不判空——没打开图像时「另存为」解引用空指针即崩溃；format 为空时一律按 BMP 写，
	// │        不管文件叫什么扩展名；保存失败也没有任何返回
	// │  Who  : Viewer 的「另存为」
	// │  When : 用户另存时
	// │  How  : 伪代码：urls 为空 → 告警，返回假；当前没有像素图（没打开图像）→ 告警，返回假；
	// │        format 为空 → 交给 TQt 按文件扩展名定格式；像素图 save 返回假 → 告警，返回假 */
	if( urls == 0 ) {
		tqWarning( "KImageCanvas::save：目标路径为空" );
		return false;
	}
	const QPixmap *pix = _client->pixmap();
	if ( pix == 0 ) {
		tqWarning( "KImageCanvas::save：没有打开图像" );
		return false;
	}
	if ( !pix->save( urls, format ) ) {
		tqWarning( "KImageCanvas::save：无法把 %s 存成 %s", urls, format ? format : "（按扩展名）" );
		return false;
	}
	return true;
}

void KImageCanvas::reset()
{
	if( _orig == 0 ) {
		return;
	}

	_client->setImagePix( *_orig );
	emit imageSizeChanged();
}

void KImageCanvas::clear()
{
	_client->setBackgroundColor( QColor(0,0,0) );
	_client->resize( 0, 0 );
}

void KImageCanvas::transformImage( const QWMatrix& mat )
{
	const QPixmap *image = transPixmap();

	if( image == 0 ) {
		return;
	}

	QApplication::setOverrideCursor( waitCursor );
	QPixmap newimage = _orig->xForm( mat );

	_client->clearSelection();
	_client->setImagePix( newimage );

	QApplication::restoreOverrideCursor();
}

void KImageCanvas::tileToDesktop() const
{

	const QPixmap *image = _client->pixmap();

	if( image == 0 ) {
		return;
	}

	qApp->desktop()->setBackgroundPixmap(
			*image );
}

void KImageCanvas::maxToDesktop() const
{
	if( _client->pixmap() == 0 )
		return;
	
	QPixmap image = *(_client->pixmap());

	int h = qApp->desktop()->height();
	int w = qApp->desktop()->width();

	image.convertFromImage(image.convertToImage().smoothScale(w,h));

	qApp->desktop()->setBackgroundPixmap( image );

}

void KImageCanvas::maxpectToDesktop() const
{
	if( _client->pixmap() == 0 )
		return;
	
	QPixmap image = *(_client->pixmap());

	double dh = (double)qApp->desktop()->height()/(double)image.height();
	double dw = (double)qApp->desktop()->width()/(double)image.width();
	double d = ( dh < dw ? dh : dw );
	
	image.convertFromImage(image.convertToImage().smoothScale(
		int(d*image.width()),
		int (d*image.height())));

	qApp->desktop()->setBackgroundPixmap( image );
}

static void maxpect( QWidget *dest, QPixmap *image )
{
	/* [KDE1 Revival 2026-12] 目标还没有尺寸时不缩放（同 maxToWin），也避开按 0 除 */
	if ( dest->width() <= 0 || dest->height() <= 0
	     || image->width() <= 0 || image->height() <= 0 )
		return;
	double dh = (double)dest->height()/(double)image->height();
	double dw = (double)dest->width()/(double)image->width();
	double d = ( dh < dw ? dh : dw );
	
	image->convertFromImage(image->convertToImage().smoothScale(
			int(d*image->width()),
			int (d*image->height())));
}

void KImageCanvas::resizeEvent( QResizeEvent *ev )
{
	QScrollView::resizeEvent( ev );

	emit imageSizeChanged();
}

QImage KImageCanvas::getImage() const
{
	/* [KDE1 Revival 2026-12] 没打开图像时像素图为空指针，原来直接解引用。滤镜菜单在第一次成功载入后才可用，
	   但之后图像仍可能变空（缩到没有像素、滤镜送回空图像），这时再选滤镜就走到这里 */
	const QPixmap *pix = _client->pixmap();
	return pix ? pix->convertToImage() : QImage();
}

void KImageCanvas::setImage( const QImage& image )
{
	transPixmap();

	QPixmap pixmap;
	pixmap.convertFromImage( image );

	_client->setImagePix( pixmap );

	emit imageSizeChanged();
}

QPixmap *KImageCanvas::transPixmap()
{
	QPixmap *client = _client->pixmap();

	if( client == 0 ) {
		return 0;
	}

	if( _orig == 0 ) {
		_orig = new QPixmap( *client );
	}

	return client;
}

void KImageCanvas::cropImage()
{
	QRect select = _client->selected();

	if ( select.isNull() ) {
		return;
	}

	transPixmap();

	QPixmap *oldpix = _client->pixmap();

	QPixmap newpix( select.width(), select.height() );
	
	bitBlt( &newpix, 0, 0, oldpix, select.left(),
		select.top(), select.width(), select.height(), CopyROP );

	_client->setImagePix( newpix );
	emit imageSizeChanged();
}


#define BUF_SIZE 1024
/**
* Read standard input into a file.
* @return filename
*/
static QString loadStdin()
{
	if( feof( stdin ) ) {
		return "";
	}

	/* [KDE1 Revival 2026] Qt1 QString::data() writable buffer is gone in
	   TQt3; use a plain char buffer with tmpnam then wrap it. */
	/* ┌─ [KDE1 Revival 2026-12] 临时文件改用 mkstemp
	// │  What : 把标准输入的内容存进一个用 mkstemp 建出来的临时文件，返回文件名
	// │  Why  : 上面这段迁移写法用 tmpnam 取名再 fopen("w")：名字可以预测，别人先在临时目录放一个
	// │         同名符号链接，这里就顺着链接把数据写进别的文件——与上一批 ps.c 的同类问题
	// │  When : 以「-」为文件名从标准输入载入图像时
	// │  How  : 伪代码：目录取 TMPDIR（没有或为空则 /tmp）→ 目录 + "/kviewXXXXXX" → mkstemp，失败返回空；
	// │          fdopen 成写流（失败关描述符、删文件）→ 分块抄标准输入，读不到就停 → 关闭 → 返回文件名 */
	const char *dir = getenv( "TMPDIR" );
	char tmpbuf[ 1024 ];
	snprintf( tmpbuf, sizeof tmpbuf, "%s/kviewXXXXXX",
		   ( dir && *dir ) ? dir : "/tmp" );
	int fd = mkstemp( tmpbuf );
	if( fd < 0 ) {
		return "";
	}
	QString name( tmpbuf );

	char buffer[ BUF_SIZE ];
	FILE *o;

	o = fdopen( fd, "w" );
	if( o == 0 ) {
		close( fd );
		unlink( tmpbuf );
		return "";
	}

	while( !feof( stdin ) ) {
		size_t bytes = fread( buffer, sizeof(char), BUF_SIZE,
			stdin );

		if ( bytes == 0 )
			break;
		fwrite( buffer, sizeof( char ), bytes, o );
	}
	fclose( o );

	return name;
}


void KImageCanvas::maxToWin()
{
	transPixmap();

	if( _client->pixmap() == 0 )
		return;
	
	/* [KDE1 Revival 2026-12] 窗口还没有尺寸（宽或高为 0）时不缩放：smoothScale(0, …) 得到空图像，
	   画面上的图像就这么消失了 */
	if ( width() <= 0 || height() <= 0 )
		return;
	QPixmap image = *(_client->pixmap());

	image.convertFromImage(image.convertToImage().smoothScale(
			width(),height()));
	_client->setImagePix( image );
	
	emit imageSizeChanged();
}

void KImageCanvas::maxpectToWin()
{
	transPixmap();

	if( _client->pixmap() == 0 )
		return;
	
	/* [KDE1 Revival 2026-12] 同 maxToWin：窗口还没有尺寸时不缩放 */
	if ( width() <= 0 || height() <= 0 )
		return;
	QPixmap image = *(_client->pixmap());


	double dh = (double)height()/(double)image.height();
	double dw = (double)width()/(double)image.width();

	double d = ( dh < dw ? dh : dw );
	
	image.convertFromImage(image.convertToImage().smoothScale(int(d*image.width()),
								   int (d*image.height())));

	_client->setImagePix( image );
	emit imageSizeChanged();
}

void KImageCanvas::copyImage( QPaintDevice *dest ) const
{
	/* ┌─ [KDE1 Revival 2026-12] 打印时按可打印区域缩放
	// │  What : 图像比一页（可打印区域）还大时等比缩小到正好放得下，再画到打印设备上
	// │  Why  : 原来把屏幕像素图原样画在 (0,0)：一像素对一个打印点，一张 4000×3000 的照片在 A4 上
	// │         只印得出左上角一小块。没打开图像时像素图为空指针，原来直接解引用即崩溃
	// │  Who  : Viewer 的「打印」
	// │  When : 用户在打印对话框里确定之后
	// │  How  : 伪代码：没有图像 → 返回；取不到页面尺寸 → 原样画；宽或高超出页 → 取较小的缩放比，
	// │        smoothScale 后 drawImage；放得下 → 原样 drawPixmap */
	const QPixmap *pix = _client->pixmap();
	if ( pix == 0 )
		return;
	QPainter painter( dest );
	TQPaintDeviceMetrics metrics( dest );
	const int pw = metrics.width();
	const int ph = metrics.height();
	if ( pw > 0 && ph > 0 && ( pix->width() > pw || pix->height() > ph ) ) {
		double s = QMIN( (double)pw / pix->width(), (double)ph / pix->height() );
		int w = (int)( s * pix->width() );
		int h = (int)( s * pix->height() );
		if ( w < 1 ) w = 1;
		if ( h < 1 ) h = 1;
		painter.drawImage( 0, 0, pix->convertToImage().smoothScale( w, h ) );
	} else {
		painter.drawPixmap( 0, 0, *pix );
	}
}

void KImageCanvas::mouseReleaseEvent( QMouseEvent *ev )
{
	// wheel support
	// maybe one day this will work...

#if 0
	switch ( ev->button() ) {
		case 4: lineUp();	break;
		case 5: lineDown();	break;
		default:	
			QScrollView::mouseReleaseEvent( ev );
	}
#else
	QScrollView::mouseReleaseEvent( ev );
#endif

}

/*
******************************
* KVImageHolder implementation
*/

KVImageHolder::KVImageHolder( QWidget *parent )
		: QLabel( parent ), _selected( false ),
		_painter( new QPainter ),
		_pen( new QPen( QColor( 255, 255, 255 ), 0, DashLine ) )
{
	assert( _painter != 0 );
}

KVImageHolder::~KVImageHolder()
{
	delete _painter;
	delete _pen;
}

void KVImageHolder::mousePressEvent( QMouseEvent *ev )
{
    if ( ev->button() == RightButton ) {
	    emit contextPress( mapToGlobal( ev->pos() ) );
	    return;
    }

    if( pixmap() == 0 ) {
	    return;
    }

    if( _selected ) {
	    // remove old rubberband
	    eraseSelect();
	    _selected = false;
    }

    _selection.setLeft( ev->x() );
    _selection.setTop( ev->y() );
}

void KVImageHolder::mouseMoveEvent( QMouseEvent *ev )
{
	// currently called only on drag,
	// so assume a selection has been started
	bool erase = _selected;

	if( !_selected ) {
		_selected = true;
	}

	int r = (ev->x() < width()) ? ev->x() : width() - 1;
	int b = (ev->y() < height()) ? ev->y() : height() - 1;

	if( r != _selection.right() || b != _selection.bottom() ) {
		if ( erase )
			eraseSelect();
		
		_selection.setRight( r );
		_selection.setBottom( b );

		drawSelect();
	}
}

void KVImageHolder::drawSelect()
{
	_painter->begin( this );
	_painter->setRasterOp( XorROP );
	_painter->setPen( *_pen );
	_painter->drawRect( _selection );
	_painter->end();
}

void KVImageHolder::eraseSelect()
{
	QRect r = _selection.normalize();

	bitBlt( this, r.left(), r.top(), pixmap(), r.left(), r.top(),
			r.width(), r.height(), CopyROP );
}

void KVImageHolder::paintEvent( QPaintEvent *ev )
{
	QLabel::paintEvent( ev );

	if( _selected ) {
		drawSelect();
	}
}

QRect KVImageHolder::selected() const
{
	if( !_selected ) {
		return QRect();
	}

	return _selection.normalize();
}

void KVImageHolder::setImagePix( const QPixmap& pix )
{
	clearSelection();
	setPixmap( pix );
	resize( pix.size() );
}



#include "canvas.moc" /* [KDE1 Revival 2026] TQt3 moc linkage */
