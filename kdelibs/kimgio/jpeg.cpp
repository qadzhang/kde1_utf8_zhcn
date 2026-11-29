////////////////////////////////////////////////////
//
// Transparent support for JPEG files in Qt Pixmaps,
// using IJG JPEG library.
//
// Sirtaj Kang, Oct 1996.
//
// $Id: jpeg.cpp,v 1.4.4.1 1999/06/29 18:27:39 garbanzo Exp $

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifdef HAVE_CONFIG_H
#include"config.h"
#endif

#ifdef HAVE_LIBJPEG

#include<stdio.h>
#include<setjmp.h> /* [KDE1 Revival 2026] setjmp/longjmp：libjpeg 致命错误的统一出口 */
#include<assert.h>
#include<sys/types.h>

#include"qimage.h"
#include"qdstream.h"
#include"qcolor.h"
#include"qpixmap.h"
#include"jpeg.h"

//
// Hack to fix INT16 redefinition problem
//

#define XMD_H
typedef short INT16;
extern "C" {
#include<jpeglib.h>
#include<jerror.h> /* [KDE1 Revival 2026] 错误码与 ERREXIT/WARNMS 宏（jpeglib.h 注明应用可包含此头） */
}
#undef XMD_H

//////
// [KDE1 Revival 2026] libjpeg 致命错误处理（读、写共用）
// ┌─ What : 以 libjpeg 文档推荐的「自定义 error_exit + setjmp/longjmp」模式替换默认 error_exit
// │         （默认实现是 exit(EXIT_FAILURE)）：致命错误 longjmp 回读写函数的失败出口，由出口统一
// │         释放 libjpeg 对象并以非零状态返回空图
// │ Why  : 1999 年原实现只调 jpeg_std_error——kfm/kdehelp/kview/kiconedit 打开任一截断或畸形 JPEG，
// │         libjpeg 直接 exit() 掉整个进程（桌面图标、帮助窗口随之消失）；QImageIO::read()/write()
// │         的契约是「失败返回 false、进程继续」
// │ Who  : kimgio_jpeg_read / kimgio_jpeg_write 共用；调用方为 QImageIO 的 "JPEG" 格式分发
// │ When : 每次 JPEG 读写；libjpeg 任何 ERREXIT（文件头损坏、截断、不支持的色彩空间、磁盘写满、
// │         内存不足）触发
// │ Where: 本文件；错误消息经 tqWarning 输出到 stderr（替代默认处理器的 fprintf）
// │ How  : ① 在 jpeg_error_mgr 之后附加 jmp_buf 得到扩展错误结构 ② error_exit 用 format_message
// │         取 libjpeg 标准消息，tqWarning 后 longjmp ③ 读写函数在 jpeg_create_* 之前 setjmp
// │         （create 本身也可能报错）；longjmp 回来后只调用 jpeg_destroy_*（对未完整初始化的对象
// │         亦安全：libjpeg 文档明确 mem 为 NULL 时为空操作）并返回。出口之后仍被访问的对象
// │         （image/s/cinfo/jerr/outfile）都在 setjmp 之前构造、地址逸出给外部函数——必在栈内存
// │         而非寄存器，不受 longjmp 寄存器恢复的影响；其析构在函数 return 时正常执行（中间帧
// │         全是 libjpeg 的 C 代码，不存在被跳过的析构）
struct kimgio_jpeg_error_mgr {
    struct jpeg_error_mgr pub;   /* libjpeg 公开字段，必须放首位（cinfo->err 指向此处） */
    jmp_buf setjmp_buffer;       /* error_exit 由这里跳回 */
};

static void kimgio_jpeg_error_exit( j_common_ptr cinfo )
{
    struct kimgio_jpeg_error_mgr *err = (struct kimgio_jpeg_error_mgr *) cinfo->err;
    char msg[JMSG_LENGTH_MAX];

    (*cinfo->err->format_message)( cinfo, msg );
    tqWarning( "kimgio JPEG: %s", msg );
    longjmp( err->setjmp_buffer, 1 );
}

//////
// Plug-in source manager for IJG JPEG compression/decompression library
//


// 
// Source control structure.
// 

typedef struct {
  struct jpeg_source_mgr pub;   /* public fields */

    QDataStream *infile;                /* Pointer to QIODevice object */
      JOCTET * buffer;              /* start of buffer */
        boolean start_of_file;        /* have we gotten any data yet? */
	} qimageio_jpeg_source_mgr;

	void qimageio_jpeg_src(j_decompress_ptr cinfo, QDataStream *image);

	//
	// Source manager file request plug-in methods.
	//

	void qimageio_init_source(j_decompress_ptr cinfo);
	boolean qimageio_fill_input_buffer(j_decompress_ptr cinfo);
	void qimageio_skip_input_data(j_decompress_ptr cinfo, long num_bytes);
	void qimageio_term_source(j_decompress_ptr cinfo);

	// Buffer for file reads (max bytes)
	// ?? Is this good enough? Bigger, perhaps?

	#define INPUT_BUFFER_SIZE 4096

/////////////////////
//
// [KDE1 Revival 2026] JPEG 写实现（原为空桩："No JPEG save support
// yet"——桩被注册为 "JPEG" 格式处理器后，ksnapshot 等一切经 kimgio
// 的 JPEG 保存都是"文件已建、零字节写入、返回失败"。改用 Debian 12
// 现行 libjpeg 压缩 API 真实现：jpeg_create_compress 三板斧，质量
// 固定 75（与主流截图工具默认一致），逐行 RGB 喂扫描线。
//

void kimgio_jpeg_write(QImageIO * iio)
{
    // 伪代码：
    //   1. 空图或目标文件打不开 → setStatus(1) 返回
    //   2. 挂接自定义错误管理器并在 jpeg_create_compress 之前 setjmp；libjpeg 致命错误（磁盘写满、
    //      内存不足）longjmp 回来 → jpeg_destroy_compress、fclose、setStatus(1) 返回
    //   3. 创建压缩对象、stdio 目标，填宽高/RGB，设默认参数与质量 75，jpeg_start_compress
    //   4. 从 libjpeg 图像池取一行 RGB 缓冲（随 jpeg_destroy_compress 释放；OOM 时走 error_exit），
    //      逐行把 QRgb 拆成 R,G,B 喂给 jpeg_write_scanlines
    //   5. jpeg_finish_compress、jpeg_destroy_compress、fclose、setStatus(0)
    QImage img = iio->image();
    if ( img.isNull() ) {
	iio->setStatus( 1 );
	return;
    }

    FILE *outfile = fopen( iio->fileName(), "wb" );
    if ( !outfile ) {
	iio->setStatus( 1 );
	return;
    }

    struct jpeg_compress_struct cinfo;
    struct kimgio_jpeg_error_mgr jerr;

    cinfo.err = jpeg_std_error( &jerr.pub );
    jerr.pub.error_exit = kimgio_jpeg_error_exit;

    if ( setjmp( jerr.setjmp_buffer ) ) {
	// libjpeg 致命错误的统一出口（见文件头部 kimgio_jpeg_error_mgr 说明）
	jpeg_destroy_compress( &cinfo );
	fclose( outfile );
	iio->setStatus( 1 );
	return;
    }

    jpeg_create_compress( &cinfo );
    jpeg_stdio_dest( &cinfo, outfile );

    cinfo.image_width      = img.width();
    cinfo.image_height     = img.height();
    cinfo.input_components = 3;
    cinfo.in_color_space   = JCS_RGB;

    jpeg_set_defaults( &cinfo );
    jpeg_set_quality( &cinfo, 75, TRUE );
    jpeg_start_compress( &cinfo, TRUE );

    int w = img.width();
    // [KDE1 Revival 2026] 行缓冲改由 libjpeg 图像池分配（jpeg_destroy_compress 连带释放）：
    // 原 malloc 的指针要在 longjmp 失败出口里释放，非 volatile 局部变量经 longjmp 后值不确定
    JSAMPROW row = (JSAMPROW)(*cinfo.mem->alloc_small)( (j_common_ptr)&cinfo, JPOOL_IMAGE,
							(size_t)w * 3 * sizeof(JSAMPLE) );

    while ( cinfo.next_scanline < cinfo.image_height ) {
	const QRgb *src = (const QRgb *) img.scanLine( cinfo.next_scanline );
	for ( int x = 0; x < w; x++ ) {
	    row[ x * 3 + 0 ] = qRed( src[x] );
	    row[ x * 3 + 1 ] = qGreen( src[x] );
	    row[ x * 3 + 2 ] = qBlue( src[x] );
	}
	JSAMPROW rp = row;
	jpeg_write_scanlines( &cinfo, &rp, 1 );
    }

    jpeg_finish_compress( &cinfo );
    jpeg_destroy_compress( &cinfo );
    fclose( outfile );
    iio->setStatus( 0 );
}




///////////
//
// Plug-in to read files from JPEG into QImage
//

void kimgio_jpeg_read(QImageIO * iio)
{
    // 伪代码：
    //   1. 挂接自定义错误管理器，在 jpeg_create_decompress 之前 setjmp：libjpeg 任何致命错误由此回到
    //      失败出口 → jpeg_destroy_decompress、setStatus(1)、返回空图（QImageIO::read() 即返回 false）
    //   2. 创建解压对象、挂接 QDataStream 源、读文件头；返回值非 JPEG_HEADER_OK（只剩「仅有表、无图」
    //      一路，源管理器不挂起故无 SUSPENDED）走同一出口——原实现此处直接 return，泄漏解压对象
    //   3. 8 位深度显示器且输出为 RGB → 开启量化（调色板输出）；jpeg_start_decompress
    //   4. 按输出色彩空间三选一 image.create；返回 false（尺寸溢出/内存不足）→ 失败出口——原实现
    //      不检查返回值，之后 image.scanLine() 为 NULL 仍被写入扫描线
    //   5. 从 libjpeg 图像池取一行扫描线缓冲（随 jpeg_destroy_decompress 释放——原实现 new[] 后从未
    //      delete[]），逐行 jpeg_read_scanlines 并展开为调色板索引或 32 位 QRgb
    //   6. jpeg_finish_decompress（截断文件在此报错 → longjmp → 失败出口）、jpeg_destroy_decompress、
    //      setImage + setStatus(0)
    QIODevice *d = iio->ioDevice();
    QImage image;
    QDataStream s(d);
    JSAMPROW buffer[1];
    unsigned int *ui_row;
    unsigned char *uc_row, *uc_row_index;
    unsigned int depth, col;
    unsigned char r,g,b;

    // We need to know if the display can handle 32-bit images

    depth = QPixmap::defaultDepth();

    // Init jpeg decompression structures

    struct jpeg_decompress_struct cinfo;
    struct kimgio_jpeg_error_mgr jerr;

    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = kimgio_jpeg_error_exit;

    if ( setjmp( jerr.setjmp_buffer ) ) {
	// libjpeg 致命错误的统一出口（见文件头部 kimgio_jpeg_error_mgr 说明）
	jpeg_destroy_decompress(&cinfo);
	iio->setStatus( 1 );
	return;
    }

    jpeg_create_decompress(&cinfo);

    qimageio_jpeg_src(&cinfo, &s);
    if( jpeg_read_header(&cinfo, (boolean) FALSE )
		!= JPEG_HEADER_OK ) {
	jpeg_destroy_decompress(&cinfo); // Header error
	iio->setStatus( 1 );
	return;
    }




    // If we're in an 8bit display, we want a colourmap.

    if ((depth < 32) && (cinfo.out_color_space == JCS_RGB)) {
	cinfo.quantize_colors = (boolean) TRUE;
	cinfo.dither_mode = JDITHER_ORDERED;
    }
    jpeg_start_decompress(&cinfo);




    // [KDE1 Revival 2026] image.create 的返回值必须检查：失败时为空图，scanLine() 返回 NULL，
    // 原实现照常往 NULL 写扫描线（超大尺寸 / 内存不足的 JPEG 即段错误）
    bool created;

    if (cinfo.quantize_colors == TRUE) {

	created = image.create(cinfo.output_width, cinfo.output_height,
		     8, cinfo.actual_number_of_colors,
		      QImage::LittleEndian);

	// Read colourmap

	for ( col = 0; created && col < (unsigned)cinfo.actual_number_of_colors;
			col++ ) {
	    image.setColor(col, qRgb(cinfo.colormap[0][col],
				     cinfo.colormap[1][col],
				     cinfo.colormap[2][col]));
	}

    } else if (cinfo.out_color_space == JCS_GRAYSCALE) {

	created = image.create(cinfo.output_width, cinfo.output_height,
		      8, 256, QImage::LittleEndian);

	// Read colourmap

	for (col = 0; created && col < 256; col++) {
	    image.setColor(col, qRgb(col, col, col));
	}
    } else {
	created = image.create(cinfo.output_width, cinfo.output_height, 32);
    }

    if ( !created ) {
	tqWarning( "kimgio JPEG: cannot create %dx%d image for %s",
		   (int)cinfo.output_width, (int)cinfo.output_height,
		   iio->fileName().utf8().data() );
	jpeg_destroy_decompress(&cinfo);
	iio->setStatus( 1 );
	return;
    }




    // Alloc one-row buffer for scanline
    // [KDE1 Revival 2026] 改由 libjpeg 图像池分配，随 jpeg_destroy_decompress 释放；内存不足时
    // alloc_small 自行走 error_exit（longjmp 到上方出口），不会返回 NULL
    buffer[0] = (JSAMPROW)(*cinfo.mem->alloc_small)( (j_common_ptr)&cinfo, JPOOL_IMAGE,
			(size_t)cinfo.output_width * cinfo.output_components * sizeof(JSAMPLE) );




    //
    // Perform decompression
    //

    // Decompress with colormap
    if (cinfo.quantize_colors == TRUE || cinfo.out_color_space != JCS_RGB) {
	while (cinfo.output_scanline < cinfo.output_height) {
	    uc_row_index = image.scanLine(cinfo.output_scanline);
	    uc_row = buffer[0];

	    jpeg_read_scanlines(&cinfo, buffer, 1);

	    for (col = 0; col < cinfo.output_width; col++)
		*uc_row_index++ = *uc_row++;
	}
	// Decompress 24-bit
    } else {
	while (cinfo.output_scanline < cinfo.output_height) {
	    ui_row = (unsigned int *)
		image.scanLine(cinfo.output_scanline);
	    uc_row = buffer[0];

	    jpeg_read_scanlines(&cinfo, buffer, 1);

	    for (col = 0; col < cinfo.output_width; col++) {
		r = *uc_row++;
		g = *uc_row++;
		b = *uc_row++;
		*ui_row++ = qRgb(r, g, b);
            }
	}
    }

    // Clean up JPEG structs

    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);


    // Bind new image to screen

    iio->setImage(image);
    iio->setStatus(0);

}


/////////
    //
    // JPEG plug in routines for QDataStream as input.
    //

// Registers stream routines for use by IJG JPEG library

void qimageio_jpeg_src(j_decompress_ptr cinfo, QDataStream * image)
{
    qimageio_jpeg_source_mgr *src;

    // Set up buffer for the first time

    if (cinfo->src == NULL) {

	cinfo->src = (struct jpeg_source_mgr *)
	    (*cinfo->mem->alloc_small)
	    ((j_common_ptr) cinfo,
	     JPOOL_PERMANENT,
	     sizeof(qimageio_jpeg_source_mgr));

	src = (qimageio_jpeg_source_mgr *) cinfo->src;

	src->buffer = (JOCTET *)
	    (*cinfo->mem->alloc_small)
	    ((j_common_ptr) cinfo,
	     JPOOL_PERMANENT,
	     INPUT_BUFFER_SIZE * sizeof(JOCTET));
    }
    // Register methods
    src = (qimageio_jpeg_source_mgr *) cinfo->src;

    src->pub.init_source = qimageio_init_source;
    src->pub.fill_input_buffer = qimageio_fill_input_buffer;
    src->pub.skip_input_data = qimageio_skip_input_data;
    src->pub.resync_to_restart = jpeg_resync_to_restart;
    src->pub.term_source = qimageio_term_source;

    // This is potentially dangerous, as it has chance of being
    // misinterpreted. Saves effort, tho!

    src->infile = image;

    src->pub.bytes_in_buffer = 0;	/* forces fill_input_buffer on first read */
    src->pub.next_input_byte = NULL;	/* until buffer loaded */

}


/////////
    //
    // Intializes data source
    //

void qimageio_init_source(j_decompress_ptr cinfo)
{
    qimageio_jpeg_source_mgr *ptr = (qimageio_jpeg_source_mgr *) cinfo->src;

    ptr->start_of_file = (boolean) TRUE;
}				/////////

    //
    // Reads data from stream into JPEG working buffer
    //
boolean qimageio_fill_input_buffer(j_decompress_ptr cinfo)
{
    qimageio_jpeg_source_mgr *ptr = (qimageio_jpeg_source_mgr *) cinfo->src;
    size_t nbytes;

    nbytes = ptr->infile->device()->readBlock((char *) (ptr->buffer),
					      INPUT_BUFFER_SIZE);

    if (nbytes <= 0) {

	if (ptr->start_of_file) {
	    /* [KDE1 Revival 2026] 空文件按 libjpeg 约定报致命错误（ERREXIT → error_exit → longjmp 到
	     * 读取函数的失败出口）。原实现 return FALSE：非挂起源管理器返回 FALSE 违反 libjpeg 约定，
	     * 会被当作「输入挂起」让 jpeg_read_header 返回 JPEG_SUSPENDED */
	    ERREXIT(cinfo, JERR_INPUT_EMPTY);
	}
	/* [KDE1 Revival 2026] 提前 EOF 的提示改用 libjpeg 标准警告消息（替代原裸 fprintf），
	 * 之后照旧插入伪造 EOI 让解码宽容地继续 */
	WARNMS(cinfo, JWRN_JPEG_EOF);

	/* Insert a fake EOI marker */
	ptr->buffer[0] = (JOCTET) 0xFF;
	ptr->buffer[1] = (JOCTET) JPEG_EOI;
	nbytes = 2;

    }
    ptr->pub.next_input_byte = ptr->buffer;
    ptr->pub.bytes_in_buffer = nbytes;
    ptr->start_of_file = (boolean) FALSE;

    return (boolean) TRUE;
}



//////////
    //
    // Jumps over large chunks of data. Can probably be done quicker. (fseek()
    // style).



void qimageio_skip_input_data(j_decompress_ptr cinfo, long num_bytes)
{
    qimageio_jpeg_source_mgr *ptr = (qimageio_jpeg_source_mgr *) cinfo->src;


    if (num_bytes > 0) {

	while (num_bytes > (long) ptr->pub.bytes_in_buffer) {
	    num_bytes -= (long) ptr->pub.bytes_in_buffer;
	    (void) qimageio_fill_input_buffer(cinfo);
	} ptr->pub.next_input_byte += (size_t) num_bytes;
	ptr->pub.bytes_in_buffer -= (size_t) num_bytes;
    }
}


/////////
    //
    // Clean up. Doesn't really do anything, but required for compat.
    //


void qimageio_term_source(j_decompress_ptr)
{
    return;
}

#endif
