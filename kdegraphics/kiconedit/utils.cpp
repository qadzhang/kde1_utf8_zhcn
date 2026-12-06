/*  
    KDE Icon Editor - a small graphics drawing program for the KDE

    Copyright (C) 1998 Thomas Tanghus (tanghus@kde.org)

    This program is free software; you can redistribute it and/or
    modify it under the terms of the GNU General Public
    License as published by the Free Software Foundation; either
    version 2 of the License, or (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    General Public License for more details.

    You should have received a copy of the GNU Library General Public License
    along with this library; see the file COPYING.LIB.  If not, write to
    the Free Software Foundation, Inc., 59 Temple Place - Suite 330,
    Boston, MA 02111-1307, USA.
*/  

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <kimgio.h>
#include "debug.h"
#include "utils.h"
#include "../config.h"

imageFormats *formats = 0L;

void setupImageHandlers()
{
  if(formats != 0L)
    return;

  kimgioRegister();

  tqWarning("Initializing formats");
  formats = new imageFormats;
  CHECK_PTR(formats);
  formats->setAutoDelete(true);
  formats->append(new imageFormat("GIF", "Gif",  "gif"));
#ifdef HAVE_LIBJPEG
  formats->append(new imageFormat("JFIF", "JPEG", "jpg"));
#endif
  formats->append(new imageFormat("XPM", "XPM",  "xpm"));
/*
#ifdef HAVE_LIBJPEG
  QImageIO::defineIOHandler("JFIF","^\377\330\377\340", 0, read_jpeg_jfif, NULL);
#endif
*/
}

// Simple copy operation on local files (isn't there something like this in the libs?)
bool copyFile(const QString &src, const QString &dest)
{
  QFile f_src(src.data());  
  QFile f_dest(dest.data());  
  QFileInfo fi(f_src);
  uint src_size = fi.size();
  tqWarning("Size: %u", src_size);

  /* ┌─ [KDE1 Revival 2026-11-30] copyFile 的三处数据完整性修补
  // │  What : 字节级复制 src → dest，返回是否完整复制
  // │  Why  : ① 目标文件原来以 IO_WriteOnly 打开、不截断：新内容比旧内容短时，旧文件的尾巴原样留在
  // │            新文件后面（图标缩小后再保存，文件尾部拖着上一版的旧字节）
  // │         ② 写入只判 −1：磁盘满时 writeBlock 写了一部分也当成功，报告「保存完成」而文件是半截的
  // │         ③ TQFile::close() 不返回出错状态，缓冲没刷到盘上的错误被吞掉——保存的全部流程都靠这里的返回值
  // │  When : kiconedit 保存（临时文件 → 目标文件）与打开（原文件 → 备份）各一次
  // │  How  : 伪代码：
  // │            打开源（只读）、目标（只写 + 截断）→ 读满 src_size 字节，不足即失败
  // │            写出的字节数 != src_size → 失败；flush() 失败 → 失败
  // │            失败：关两个文件、释放缓冲，返回假；成功：刷新目录缓存，返回真 */
  if ( f_src.open(IO_ReadOnly) )
  {    // file opened successfully      
    if ( !f_dest.open(IO_WriteOnly|IO_Truncate) )
    {
      tqWarning(i18n("copyFile - There was an error opening destination file: %s"), dest.data());
      f_src.close();
      return false;
    }
    char *data = new char[src_size];
    if(f_src.readBlock(data, src_size) != (int)src_size)
    {
      tqWarning(i18n("copyFile - There was an error reading source file: %s"), src.data());
      f_src.close();
      f_dest.close();
      delete [] data;
      return false;
    }
    // TQt3 的 TQFile::flush() 没有返回值：写入是否完整看 writeBlock 的字节数与刷盘后的 status()
    const int wrote = f_dest.writeBlock(data, src_size);
    f_dest.flush();
    if(wrote != (int)src_size || f_dest.status() != IO_Ok)
    {
      tqWarning(i18n("copyFile - There was an error writing to destination file: %s"), dest.data());
      f_src.close();
      f_dest.close();
      delete [] data;
      return false;
    }

    f_src.close();
    f_dest.close();
    delete [] data;
    refreshDirectory(dest);
    return true;
  }
  tqWarning(i18n("copyFile - There was an error opening source file: %s"), src.data());
  return false;
}

bool removeFile(const QString &file)
{
  if(file.length() > 0 && QFile::exists(file.data()))
  {
    QDir d;
    tqWarning("Removing %s", file.data());
    if(!d.remove(file.data()))
    {
      tqWarning(i18n("removeFile - There was an error removing the file: %s"), file.data());
      return false;
    }
    refreshDirectory(file);
    return true;
  }
  return false;
}

bool moveFile(const QString &src, const QString &dest)
{
  if(copyFile(src, dest))
    return removeFile(src);
  return false;
}

// lets KFM refresh the directory. "path" can be a directory or a file.
void refreshDirectory(const QString &path)
{
    KFM *k = new KFM;
    CHECK_PTR(k);
    if(k->isOK())
    {
      QFileInfo fi(path.data());
      QString d = "file:" + fi.dirPath(true) + "/";
      k->refreshDirectory(d.data());
    }
    delete k;
}

uint kdeColor(uint color)
{
  uint c = iconpalette[0]|OPAQUE_MASK;

  for(uint i = 0; i < 42; i++)
  {
    //tqWarning("Color #%d %u", i, iconpalette[i]);
    if( (iconpalette[i]|OPAQUE_MASK) - c < (iconpalette[i]|OPAQUE_MASK) - color)
      c = iconpalette[i]|OPAQUE_MASK;
  }
  //tqWarning("%u -> %u", color, c);
  return c;
}

