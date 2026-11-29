
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifdef HAVE_CONFIG_H
#include"config.h"
#endif

#ifdef HAVE_LIBTIFF

#include<tiffio.h>
#include<qimage.h>

#include"tiffr.h"

void kimgio_tiff_read( QImageIO *io )
{
	TIFF *tiff;
	uint32 width, height;
	uint32 *data;

	// FIXME: use qdatastream

	// open file
	tiff = TIFFOpen( io->fileName(), "r" );

	if( tiff == 0 ) {
		return;
	}

	// [KDE1 Revival 2026] 尺寸标签必须取到且合法：原实现不检查 TIFFGetField 返回值、width/height
	// 未初始化——缺标签的畸形文件拿栈垃圾建图。两标签任一缺失或为 0 即判为失败（QImageIO::read()
	// 调用前已把状态置 1，此处只需关闭文件返回）。
	width = height = 0;
	if( !TIFFGetField( tiff, TIFFTAG_IMAGEWIDTH, &width )
	    || !TIFFGetField( tiff, TIFFTAG_IMAGELENGTH, &height )
	    || width == 0 || height == 0 ) {
		tqWarning( "kimgio TIFF: missing or invalid width/height tags in %s",
			   io->fileName().utf8().data() );
		TIFFClose( tiff );
		return;
	}

	// create image with loaded dimensions
	QImage image( width, height, 32 );
	// [KDE1 Revival 2026] QImage 构造失败（尺寸超出 int 字节数 / 内存不足）即返回：原实现不判空，
	// bits() 为 0 仍交给 TIFFReadRGBAImage 写像素、翻转循环解引用 NULL scanLine——段错误
	if( image.isNull() ) {
		tqWarning( "kimgio TIFF: cannot create %ux%u image for %s",
			   (unsigned)width, (unsigned)height,
			   io->fileName().utf8().data() );
		TIFFClose( tiff );
		return;
	}
	data = (uint32 *)image.bits();

	//Sven: changed to %ld for 64bit machines
	tqDebug( "unsigned size: %ld, uint32 size: %ld",
		(long)sizeof(unsigned), (long)sizeof(uint32) );

	// read data
	bool stat =TIFFReadRGBAImage( tiff, width, height, data );

	if( stat == 0 ) {
		TIFFClose( tiff );
		return;
	}

	// reverse image (it's upside down)
	for( unsigned ctr = 0; ctr < (height>>1); ) {
		unsigned *line1 = (unsigned *)image.scanLine( ctr );
		unsigned *line2 = (unsigned *)image.scanLine( height 
			- ( ++ctr ) );

		for( unsigned x = 0; x < width; x++ ) {
			int temp = *line1;
			*line1 = *line2;
			*line2 = temp;
			line1++;
			line2++;
		}

		// swap rows
	}

	// set channel order to Qt order
	// FIXME: Right now they are the same, but will it change?
	// [KDE1 Revival 2026] 启用此转换循环：TIFFReadRGBAImage 输出的 uint32 是
	// 0xAABBGGRR（R 在低字节，TIFFGetR(x)=x&0xff），Qt1 时代恰与本机字节序
	// 的 QImage 内存布局巧合一致，故当年注释掉；TQt3 的 QRgb 为 0xAARRGGBB
	// 值语义，直灌必然红蓝对调——按通道取值经 qRgba 重组，字节序无关。
	{
	    uint32 *px = data;
	    for( int ctr = (image.numBytes() / sizeof(uint32)); ctr ; ctr-- ) {
		*px = qRgba( TIFFGetR( *px ),
			TIFFGetG( *px ), TIFFGetB( *px ), TIFFGetA( *px ) );
		px++;
	    }
	}
	TIFFClose( tiff );

	io->setImage( image );
	io->setStatus ( 0 );
}

void kimgio_tiff_write( QImageIO * )
{
	// TODO: stub
}
#endif
