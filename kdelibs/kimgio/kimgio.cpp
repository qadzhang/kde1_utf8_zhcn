 
/**
* kimgio.h -- Implementation of interface to the KDE Image IO library.
* Sirtaj Singh Kang <taj@kde.org>, 23 Sep 1998.
*
* $Id: kimgio.cpp,v 1.2.4.1 1999/08/23 15:51:45 porten Exp $
*
* This library is distributed under the conditions of the GNU LGPL.
*/

static int registered = 0;

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include"jpeg.h"
#include"pngr.h"
#include"xview.h"
#include"eps.h"
#include"tiffr.h"

#ifdef HAVE_CONFIG_H
#include"config.h"
#endif

#include<qimage.h>

void kimgioRegister(void)
{
	if( registered ) {
		return;
	}

	registered = 1;

#ifdef HAVE_LIBJPEG
	// JPEG
	QImageIO::defineIOHandler( "JPEG", "^\377\330", 0,
			kimgio_jpeg_read, kimgio_jpeg_write );
#endif

	// XV thumbnails
	QImageIO::defineIOHandler( "XV", "^P7 332", "T", 
		kimgio_xv_read, kimgio_xv_write );

	QImageIO::defineIOHandler("EPS", "^%!PS-Adobe-[^\n]+\n"
		"%%BoundingBox", "T", kimgio_epsf_read, kimgio_epsf_write );

#ifdef HAVE_LIBPNG
	/* [KDE1 Revival 2026] 不再注册 PNG 处理器：TQt3 内建 PNG（系统
	 * libpng）本就存在且同时支持文件与内存数据两种来源；kimgio 的
	 * 1998 年文件版处理器一经 defineIOHandler 即覆盖内建实现——
	 * 文件加载侥幸可用，QImage/QPixmap::loadFromData 被劫持到
	 * fopen(io->fileName())，数据型调用拿空/垃圾文件名必失败（真机
	 * 钉钉 logo.ico 内嵌 PNG 解码 0x0、图标退化小窗的根因）。 */
#endif

#ifdef HAVE_LIBTIFF
	QImageIO::defineIOHandler("TIFF","[MI][MI]", 0,
                kimgio_tiff_read, kimgio_tiff_write );
#endif
}
