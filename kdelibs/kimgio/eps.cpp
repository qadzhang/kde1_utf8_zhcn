//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <qimage.h>
#include <qiodevice.h>
#include <qstring.h>

#include "eps.h"

#define BUFLEN 200
char buf[BUFLEN+1];

// [KDE1 Revival 2026] gs 页面宽高上限（点）：gs 按 -g<WxH> 分配整页位图，恶意声明的超大 BoundingBox
// 会让 gs 吃光内存；A0 海报为 2384x3370 点，上限远高于任何真实 EPS
#define EPS_MAX_DIM 10000

#define BBOX "%%BoundingBox:"
#define BBOX_LEN strlen(BBOX)

int bbox ( const char *fileName, int *x1, int *y1, int *x2, int *y2)
{
	FILE * file;
	// [KDE1 Revival 2026] 四个坐标零初始化，且 %s 改写入独立令牌缓冲：原实现 sscanf(buf, "%s %d …",
	// buf, …) 把令牌写回源缓冲本身——%s 的终止符恰好覆盖冒号后的空格，后续四个 %d 全部失败、
	// 返回值恒为 1（已用 glibc 实测）；这个 1 又被当布尔返回成功，调用方拿未初始化的 a/b/c/d
	// 拼 gs -g<WxH>。%%BoundingBox: (atend) 一类行同样返回 1，亦被视为成功
	int a = 0, b = 0, c = 0, d = 0;
	char keyword[BUFLEN + 1];
	int ret = FALSE;

	// [KDE1 Revival 2026] fopen 失败即返回：数据来源为内存（QBuffer，文件名为空）或路径不可读时
	// fopen 返回 NULL，原实现照样 fgets(NULL) 段错误
	file = fopen (fileName, "r");
	if ( !file )
		return FALSE;

	do {
		if (! fgets (buf, BUFLEN, file)) break;

		if (strncmp (buf, BBOX, BBOX_LEN) == 0)
		{
			// [KDE1 Revival 2026] 四个整数全部解析出来才算成功（%200s 的宽度 = BUFLEN）
			if ( sscanf (buf, "%200s %d %d %d %d", keyword,
					&a, &b, &c, &d) == 5) {
				ret = TRUE;
				break;
			} 
		}  
	} while ( true );

	*x1 = a;
	*y1 = b;
	*x2 = c;
	*y2 = d;

	fclose (file);
	return ret;
}  

void kimgio_epsf_read (QImageIO *image)
{
	FILE * ghostfd, * imagefd;
	char tmpFileName[] = P_tmpdir "/kimgioXXXXXX";
	int tmpFd;
	int x1, y1, x2, y2;

	QString cmdBuf;
	QString tmp;

	// find bounding box
	if ( bbox (image->fileName(), &x1, &y1, &x2, &y2) == 0 ) {
		return;
	}

	// x1, y1 -> translation
	// x2, y2 -> new size

	x2 -= x1;
	y2 -= y1;

	// [KDE1 Revival 2026] 几何合法性：宽高必须为正且不超过 EPS_MAX_DIM（见其定义处说明），
	// 不合法即拒绝——不再拿去拼 gs -g<WxH>
	if ( x2 <= 0 || y2 <= 0 || x2 > EPS_MAX_DIM || y2 > EPS_MAX_DIM ) {
		tqWarning( "kimgio EPS: ignoring %s: invalid bounding box %dx%d",
			   image->fileName().utf8().data(), x2, y2 );
		return;
	}

	// temporary file name
	// [KDE1 Revival 2026] tmpnam → mkstemp：tmpnam 只给出可预测的 /tmp 文件名，gs 以 -sOutputFile
	// 覆盖写入时存在被同机其他用户抢注/符号链接劫持的窗口；mkstemp 以 O_EXCL 原子建出空文件，
	// 随后关闭描述符只借用其文件名（gs 自行以 "wb" 截断重写），读完后照旧 unlink
	tmpFd = mkstemp( tmpFileName );

	if( tmpFd < 0 ) {
		tqWarning( "kimgio EPS: mkstemp(%s) failed: %s",
			   tmpFileName, strerror( errno ) );
		return;
	}
	close( tmpFd );

	// create GS command line

	cmdBuf = "gs -sOutputFile=";
	cmdBuf += tmpFileName;
	cmdBuf += " -q -g";
	tmp.setNum( x2 );
	cmdBuf += tmp;
	tmp.setNum( y2 );
	cmdBuf += "x";
	cmdBuf += tmp;
	cmdBuf += " -dNOPAUSE -sDEVICE=ppm -c "
		"0 0 moveto "
		"1000 0 lineto "
		"1000 1000 lineto "
		"0 1000 lineto "
		"1 1 254 255 div setrgbcolor fill "
		"0 0 0 setrgbcolor - -c showpage quit";

	// run ghostview

	ghostfd = popen (cmdBuf, "w");

	if ( ghostfd == 0 ) {
		// [KDE1 Revival 2026] mkstemp 已建出的空文件需随之清理（tmpnam 时代此处无文件可清）
		unlink( tmpFileName );
		return;
	}

	fprintf (ghostfd, "\n%d %d translate\n", -x1, -y1);

	// write image to gs

	imagefd = fopen( image->fileName(), "r" );

	if ( imagefd != 0 )
	{
		while( fgets (buf, BUFLEN, imagefd) != 0 ) {

			fputs (buf, ghostfd);
		}

		fclose (imagefd);  
	}
	pclose ( ghostfd );

	// load image
	QImage myimage;
	bool loadstat = myimage.load (tmpFileName);

	if( loadstat ) {
		myimage.createHeuristicMask();

		image->setImage (myimage);
		image->setStatus (0);
	}

	unlink (tmpFileName);

	return;
}

void kimgio_epsf_write( QImageIO * )
{
	// TODO: implement this
	tqWarning( "kimgio_epsf_write: not yet implemented" );
}
