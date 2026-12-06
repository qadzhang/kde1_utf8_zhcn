//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <kdebug.h>
#include <kimgio.h>
#include "formats.h"
#include "gif.h"

static int numFormats= 8;
//static int numFormats= 5;

static FormatRecord formatlist[]= {
#ifndef QT13B_TESTER
  {
   "GIF",
   FormatRecord::ReadFormat | FormatRecord::WriteFormat,
   "^GIF[0-9][0-9][a-z]",
   "*.gif",
   "gif",
   read_gif_file, write_gif_file,
},
#else
  {
    "GIF",
    FormatRecord::InternalFormat | FormatRecord::ReadFormat | FormatRecord::WriteFormat,
    "^GIF[0-9][0-9][a-z]",
    "*.gif",
    "gif",
    0, 0,
  },
#endif
  {
   "JPEG",
   /* [KDE1 Revival 2026-11-30] 加上 WriteFormat：TQt 自带 JPEG 编码（系统 libjpeg），一直能写，
      只是从前的清单把它标成只读 */
   FormatRecord::InternalFormat | FormatRecord::ReadFormat | FormatRecord::WriteFormat,
   "^\377\330\377\340",
   "*.jpeg *.jpg",
   "jpeg",
   0, 0,
  },
  /* [KDE1 Revival 2026-11-30] 补上 PNG 与 TIFF：两种格式 TQt / kimgio 一直都能读（PNG 是 TQt 内建，
     TIFF 由 kimgio 注册），只是清单里没有——「打开」对话框列目录时看不到 .png 文件，
     「图像格式…」里也选不到，PNG 图只能存成别的格式 */
  {
   "PNG",
   FormatRecord::InternalFormat | FormatRecord::ReadFormat | FormatRecord::WriteFormat,
   0,
   "*.png",
   "png",
   0, 0,
  },
  {
   "TIFF",
   FormatRecord::InternalFormat | FormatRecord::ReadFormat | FormatRecord::WriteFormat,
   0,
   "*.tif *.tiff",
   "tiff",
   0, 0,
  },
  {
    "BMP",
    FormatRecord::InternalFormat | FormatRecord::ReadFormat | FormatRecord::WriteFormat,
    0,
    "*.bmp",
    "bmp",
    0, 0,
  },
  {	 
    "XBM",
    FormatRecord::InternalFormat | FormatRecord::ReadFormat | FormatRecord::WriteFormat,
    0,
    "*.xbm",
    "xbm",
    0, 0,
  },
  {
    "XPM",
    FormatRecord::InternalFormat | FormatRecord::ReadFormat | FormatRecord::WriteFormat,
    0,
    "*.xpm",
    "xpm",
    0, 0,
  },
  {
    "PNM",
    FormatRecord::InternalFormat | FormatRecord::ReadFormat | FormatRecord::WriteFormat,
    "*.pbm *.pgm *.ppm",
    "ppm",
    0, 0
  }
};

FormatManager::FormatManager()
{
   list.setAutoDelete(TRUE);
   init(formatlist);
}

FormatManager::~FormatManager()
{
}

void FormatManager::init(FormatRecord formatlist[])
{
   int i;
   FormatRecord *rec;
   
   // Build format list
   for (i= 0; i < numFormats; i++) {
     list.append(&formatlist[i]);
     names.append(formatlist[i].formatName);
     globAll.append(formatlist[i].glob);
     if (i < numFormats-1)
       globAll.append(" ");
   };
   
   // Register them with Qt
   for (rec= list.first(); rec != 0; rec= list.next()) {
     if ( (rec->flags & FormatRecord::InternalFormat) == 0L)
       QImageIO::defineIOHandler(rec->formatName, rec->magic,
				 0, 
				 rec->read_format, rec->write_format);
   }
   // Register the ones implemented by kimgio (tiff, jpeg, png, ...)
   kimgioRegister();
}
	  
QStrList *FormatManager::formats()
{
  return &names;
}

const char *FormatManager::allImagesGlob()
{
  return globAll;
}
 
const char *FormatManager::glob(const char *format)
{
  FormatRecord *rec;
  QString name(format);
  QString curr;
  bool done= FALSE;

  rec= list.first();
  do { 
    curr= rec->formatName;
    if (curr == name)
      done= TRUE;
    else 
      rec= list.next();
  } while (!done && (rec != 0));

  if (done)
    return rec->glob;
  else
    return 0;
}

const char *FormatManager::suffix(const char *format)
{
  FormatRecord *rec;
  QString name(format);
  QString curr;
  bool done= FALSE;

  rec= list.first();
  do { 
    curr= rec->formatName;
    if (curr == name)
      done= TRUE;
    else 
      rec= list.next();
  } while (!done && (rec != 0));

  if (done)
    return rec->suffix;
  else
    return 0;
}

