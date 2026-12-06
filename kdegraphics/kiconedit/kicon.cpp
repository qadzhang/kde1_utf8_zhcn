/*
    KDE Icon Editor - a small graphics drawing program for the KDE
    Copyright (C) 1998  Thomas Tanghus (tanghus@kde.org)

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
#include "kiconfiledlg.h"
#include "debug.h"
#include <string.h> /* [KDE1 Revival 2026-11-30] strcmp（保存时判断格式） */
#include "kicon.h"

KIcon::KIcon(QObject *parent, const QImage *img, const char *filename) : QObject(parent)
{
  kfm = 0L;
  f = 0;

  checkUnNamedBackup(img);

  if(filename != 0)
  {
    open(img, filename);
  }
}

KIcon::~KIcon()
{
}

void KIcon::cleanup()
{
  if(_backup.length() > 0 && QFile::exists(_backup.data()))
  {
    if(!removeFile(_backup))
    {
      QString msg = i18n("There was an error removing temporary backup file:\n");
      msg += _backup.data();
      msg += "\n";
      KMsgBox::message((QWidget*)parent(), i18n("Warning"), msg);
    }
  }

  _backup = "";
  _url = "";
  unlock(f);
  closeKFM();
  emit newname("");
}


void KIcon::open(const QImage *image, const char *xpm)
{
  QImage *img = (QImage*)image;
  QString filename(xpm);

  if(filename.isEmpty())
    return;
  tqWarning("KIcon::open %s", filename.data());
  if(kfm != 0L)
  {
    KMsgBox::message((QWidget*)parent(), i18n("Warning"),
      i18n("We've got a KFM job running.\nPlease wait."), KMsgBox::STOP);
    return;    
  }
  char *t;
  QString tmp = "";

  if(filename.at(0) == '/')
    filename = "file:" + filename;

  tqWarning("KIcon::open - checked for absolute path");

  KURL _turl(filename.data());
  if(_turl.isMalformed()) // try to see if it is a relative filename
  {
    tqWarning("KIcon::open (malformed) %s", filename.data());

    QFileInfo fi(filename.data());
    if(fi.isRelative())
      filename = "file:" + fi.absFilePath();
    _turl = filename.data();

    if(_turl.isMalformed()) // Giving up
    {
      QString msg = i18n("The URL:\n");
      msg += _turl.url();
      msg += i18n("\nseems to be malformed.\n");
      KMsgBox::message((QWidget*)parent(), i18n("ERROR"), msg, KMsgBox::EXCLAMATION);
      return;
    }
  }

  tqWarning("KIcon::open (not malformed) %s", filename.data());

  bool r;
  t = (char*)kapp->checkRecoverFile(_turl.url().data(), r);
  tmp = t;
  if(t)
    delete t;

  if(r)
  {
    tqWarning("KIcon: Found recover file");
    QString msg = i18n("The KDE Icon Editor has found a recover file for:\n");
    msg += filename;
    msg += i18n("\nDo you want to open this?");
    if(KMsgBox::yesNo((QWidget*)parent(), i18n("Information"), msg.data()) == 1)
    {
      tqWarning("Opening recover file for: %s", filename.data());
    }
  }
  else
  {
    t = (char*)kapp->tempSaveName(_turl.url());
    tmp = t;
    if(t)
      delete t;
    //tqWarning("KIcon: tempSaveName: %s", tmp.data());

    tqWarning("isLocalFile   : %d", _turl.isLocalFile());
    tqWarning("hasSubProtocol: %d", _turl.hasSubProtocol());
    tqWarning("Path:         : %s", _turl.path());
    tqWarning("URL:          : %s", _turl.url().data());

    if(_turl.isLocalFile() && !_turl.hasSubProtocol())
    {
      tqWarning("KIcon::open local: %s", _turl.url().data());
      QFileInfo f(_turl.path());
      if(!f.exists() || !f.isReadable())
      {
        QString msg = i18n("The file:\n");
        msg += _turl.path();
        msg += i18n("\ndoesn't exist or isn't readable.\n");
        KMsgBox::message((QWidget*)parent(), i18n("ERROR"), msg, KMsgBox::EXCLAMATION);
        return;
      }
      else
      {
        removeFile(_backup);
        copyFile(_turl.path(), tmp.data());
      }
    } // if local
    else
    {
      tqWarning("KIcon::open non-local: %s %s", _turl.path(), tmp.data());
      if(kfm != 0L)
      {
        QString msg = i18n("The Icon Editor is already downloading a non-local file.\nPlease wait.\n");
        KMsgBox::message((QWidget*)parent(), i18n("Warning"), msg, KMsgBox::STOP);
        return;
      }

      QString src = _turl.url();

      if(!initKFM())
      {
        KMsgBox::message((QWidget*)parent(), i18n("ERROR"), 
          i18n("Couldn't initiate KFM!"), KMsgBox::EXCLAMATION);
        return;
      }

      tqWarning("KIcon::open - before download: %s", tmp.data());
      removeFile(_backup);
      if(!kfm->download(src, tmp))
      {
        QString msg = i18n("There was a KFM error creating a backup for:\n");
        msg += _turl.path();
        msg += "\n";
        KMsgBox::message((QWidget*)parent(), i18n("ERROR"), msg, KMsgBox::EXCLAMATION);
      }

      tqWarning("KIcon::open - after download: %s", tmp.data());

      closeKFM();
      tqWarning("KIcon::open - after closeKFM");
    } // remote
    if(!QFile::exists(tmp))
    {
      QString msg = i18n("There was an error creating a backup for:\n");
      msg += _turl.url();
      msg += "\n";
      KMsgBox::message((QWidget*)parent(), i18n("ERROR"), msg, KMsgBox::EXCLAMATION);
      return;
    }
    tqWarning("KIcon::open - backup created");
  } // not recovered

  FILE *fs = lock(tmp.data());

  if(!fs)
  {
    QString msg = i18n("KIcon: There was a error locking:\n");
    msg += tmp;
    msg += "\n";
    KMsgBox::message((QWidget*)parent(), i18n("ERROR"), msg.data(), KMsgBox::EXCLAMATION);
    removeFile(tmp);
    return;
  }

  tqWarning("KIcon::open - Before loading image");
  if(!img->load(tmp.data()))
  {
    QString msg = i18n("KIcon: There was a QT error loading:\n");
    msg += tmp;
    msg += "\n";
    KMsgBox::message((QWidget*)parent(), i18n("ERROR"), msg.data(), KMsgBox::EXCLAMATION);
    removeFile(tmp);
    return;
  }

  // hack to make pixels opaque
  QString format = QImage::imageFormat(tmp.data());
  if(format == "JFIF")
  {
    *img = img->convertDepth(32);
    for(int y = 0; y < img->height(); y++)
    {
      uint *l = (uint*)img->scanLine(y);
      for(int x = 0; x < img->width(); x++, l++)
      {
        if(*l < 0xff000000) // the dnd encoding stuff turns off the opaque bits
          *l = *l | 0xff000000;
      }
    }
  }

  tqWarning("KIcon::open - Image loaded");
  unlock(f);
  f = fs;
  _backup = tmp;
  _url = _turl.url();
  _format = format;	/* [KDE1 Revival 2026-11-30] 记下原始格式，保存时沿用（见 save） */

  tqWarning("KIcon: _backup: %s", _backup.data());
  tqWarning("KIcon: _url: %s", _url.data());
  emit loaded(img);
  emit newname(_url.data());
  tqWarning("KIcon::open - done");
}

// Prompts the user for a file to open.
void KIcon::promptForFile(const QImage *img)
{
  if(kfm != 0L)
  {
    KMsgBox::message((QWidget*)parent(), i18n("Warning"),
      i18n("We've got a KFM job running.\nPlease wait."), KMsgBox::STOP);
    return;    
  }
  QString filter = i18n("*|All files (*)\n"
                        "*.xpm|XPM (*.xpm)\n"
                        "*.gif|GIF files (*.gif)\n"
                        "*jpg|JPEG files (*.jpg)\n");
  /* [KDE1 Revival 2026-11-30] 追加 PNG 与 BMP：QImage 一直都能读这两种格式，只是对话框的过滤器里没有，
     列目录时看不到 .png / .bmp 文件。格式名不是自然语言，接在译文后面即可 */
  filter += "*.png|PNG (*.png)\n*.bmp|BMP (*.bmp)\n";
  QString tmpname = KIconFileDlg::getOpenFileURL(_lastdir.data(), filter.data());
  if(tmpname.length() == 0)
    return;
  open(img, tmpname.data());
}

void KIcon::checkUnNamedBackup(const QImage *image)
{
  QImage *img = (QImage*)image;
  bool r;
  char *t = (char*)kapp->checkRecoverFile("UnNamed.xpm", r);
  QString tmp = t;
  if(t)
    delete t;

  if(r)
  {
    tqWarning("KIcon: Found recover file");
    QString msg = i18n("The KDE Icon Editor has found a recover\n");
    msg += i18n("file for an unsaved icon.");
    msg += i18n("\nDo you want to open this?");
    if(KMsgBox::yesNo((QWidget*)parent(), i18n("Information"), msg.data()) == 1)
    {
      tqWarning("Opening recover file for: %s", tmp.data());
      if(!img->load(tmp.data()))
      {
        QString msg = i18n("KIcon: There was a QT error loading:\n");
        msg += tmp;
        msg += "Do you wan't to remove this backup file?\n";
        if(KMsgBox::yesNo((QWidget*)parent(), i18n("Information"), msg.data()) == 1)
          removeFile(tmp);
        return;
      }

      tqWarning("KIcon::checkForUnNamed - Image loaded");
      _backup = tmp;
      emit loaded(img);
      emit newname(tmp.data());
    }
  }
}


// only used for backups under a crash
void KIcon::saveBackup(const QImage *image, const char *filename)
{
  if(!image || image->isNull())
    return;

  if(!filename)
  {
    if(_url.isEmpty())
      filename = "UnNamed.xpm";
    else
      filename = _url.data();
  }

  const char *t = (char*)kapp->tempSaveName(filename);
  QString str = t;
  if(t)
    delete t;

  QImage *img = (QImage*)image, *tmp;
  img->setAlphaBuffer(true);
  tmp = new QImage(img->convertDepth(8, ColorOnly|AvoidDither));
  CHECK_PTR(tmp);
  tmp->setAlphaBuffer(true);
  tmp->save(str.data(), "XPM");
  delete tmp;
}

/* ┌─ [KDE1 Revival 2026-11-30] 目标文件该用什么图像格式保存
// │  What : 文件名 → TQt 的格式名
// │  Why  : 图标 traditionally 是 XPM，但 PNG / JPEG / GIF / BMP 的图标同样常见（QImage 都能读）。
// │         扩展名认得就按扩展名；认不得（.gif、.xbm…）就沿用这张图打开时的格式 opened；
// │         连它也没有才用 XPM。这样任何情况下都不会把一张 PNG / GIF 图标悄悄换成别的格式
// │  How  : 伪代码：取文件名最后一个小数点之后的部分（转小写）→ 查表；查不到 → opened 非空就返回它，否则 XPM */
static const char *kiconFormatFor(const char *filename, const QString &opened)
{
  QString name(filename), ext;
  name = name.lower();
  int dot = name.findRev('.');
  if(dot >= 0)
    ext = name.mid(dot);
  if(ext == ".png")
    return "PNG";
  if(ext == ".jpg" || ext == ".jpeg")
    return "JPEG";
  if(ext == ".bmp")
    return "BMP";
  if(ext == ".xpm")
    return "XPM";
  if(!opened.isEmpty())
    return opened.data();
  return "XPM";
}

/* ┌─ [KDE1 Revival 2026-11-30] 把图像按指定格式写到文件
// │  What : 两次尝试——32 位原图；失败且格式不是 PNG / JPEG 时，8 位色图再来一次
// │  Why  : 见下方 save 的伪代码。降色用 ColorOnly|AvoidDither：图标要的是干净平整的色块，不要抖动噪点
// │  How  : 伪代码：
// │            以 32 位图调 QImageIO::write → 成功即返回真
// │            PNG / JPEG 不重试（它们本来就写真彩色，失败另有原因）→ 返回假
// │            转成 8 位色图（透明保留）→ 再写一次，返回其结果 */
static bool kiconWriteImage(const QImage &image, const QString &fileName, const char *format)
{
  QImageIO iio;
  iio.setImage(image);
  iio.setFileName(fileName.data());
  iio.setFormat(format);
  iio.setDescription("Created by the KDE Icon Editor");
  if(iio.write())
    return true;
  if(strcmp(format, "PNG") == 0 || strcmp(format, "JPEG") == 0)
    return false;

  /* TQt3 的图像转换标志在 TQt 名字空间里：TQObject 派生类的成员函数能经基类作用域直接写 ColorOnly，
     本函数是普通函数，必须写全限定名 */
  QImage reduced = image.convertDepth(8, TQt::ColorOnly | TQt::AvoidDither);
  reduced.setAlphaBuffer(true);
  QImageIO iio2;
  iio2.setImage(reduced);
  iio2.setFileName(fileName.data());
  iio2.setFormat(format);
  iio2.setDescription("Created by the KDE Icon Editor");
  return iio2.write();
}

/* ┌─ [KDE1 Revival 2026-11-30] 保存图像
// │  What : 把图像存到 filename（空则用当前 URL；连 URL 也没有就转「另存为」），返回是否真的存好了
// │  Why  : ① 原来恒按 XPM 写：打开一张 PNG / JPEG / GIF 图标改完一保存，文件被整个换成 XPM 文本，
// │            引用它的主题、菜单从此读不出来；② 原来没有返回值——在「是否保存」里选了保存，可磁盘满、
// │            文件只读、或「另存为」点了取消，调用方一律当成存好了，照样关窗口 / 新建 / 打开，改动就丢了
// │  When : 菜单「保存」「另存为」；关闭、新建、打开、退出前的询问
// │  How  : 伪代码：
// │            有 KFM 任务在跑 → 提示，返回假
// │            没给文件名：没有 URL → 转另存为并返回其结果；否则用 URL
// │            格式 = kiconFormatFor(文件名, 打开时的格式)
// │            写到临时文件（kiconWriteImage）：先用 32 位原图——这是 1999 年以来一直用的数据路径，
// │              XPM / PNG / JPEG / BMP 都直接支持，输出与从前逐字节相同；没写成功、又不是 PNG / JPEG
// │              → 降到 8 位色图（保留透明）再试一次，照顾 GIF 这类只收 256 色的格式
// │            还是失败（含这种格式根本不能写）→ 提示，返回假
// │            本地文件 → 拷到目标；失败 → 提示，返回假。远程文件 → 交给 KFM 复制
// │            成功 → 记下备份名、发出 saved / newmessage / newname，返回真 */
bool KIcon::save(const QImage *image, const char *filename)
{
  tqWarning("KIcon::save");
  if(kfm != 0L)
  {
    KMsgBox::message((QWidget*)parent(), i18n("Warning"),
      i18n("We've got a KFM job running.\nPlease wait."), KMsgBox::STOP);
    return false;    
  }

  if(filename == 0)
  {
    if(_url.isEmpty())
    {
      return saveAs(image);
    }
    else
      filename = _url.data();
  }

  const char *format = kiconFormatFor(filename, _format);

  QImage *img = (QImage*)image;
  img->setAlphaBuffer(true);

  const char *t = (char*)kapp->tempSaveName(filename);
  QString str = t;
  if(t)
    delete t;

  /* [KDE1 Revival 2026-11-30] 写临时文件（见 kiconWriteImage）。原来格式写死 XPM，而且另建的 8 位色图
     从没被用到（真正写出去的是 32 位原图）；现在格式由目标文件决定 */
  if(kiconWriteImage(*img, str, format))
  {
    tqWarning("KIcon::save - backup image written: %s", str.data());
    KURL _turl(filename);
    if(_turl.isLocalFile())
    {
/*
      if(QFile::exists(filename))
      {
        QString msg = i18n("The file:\n");
        msg += filename;
        msg += i18n("\nallready exist. Overwrite it?");
        if(!KMsgBox::yesNo((QWidget*)parent(), i18n("Information"), msg.data()) == 1)
        {
          removeFile(str.data());
          delete tmp;
          return;
        }
      }
*/
      if(!copyFile(str, _turl.path()))
      {
        QString msg = i18n("There was an error creating a backup for:\n");
        msg += _url;
        msg += "\n";
        KMsgBox::message((QWidget*)parent(), i18n("ERROR"), msg, KMsgBox::EXCLAMATION);
        return false;
      }
    } // local
    else
    {
      if(!initKFM())
      {
        KMsgBox::message((QWidget*)parent(), i18n("Warning"),
          i18n("Couldn't initiate KFM"), KMsgBox::EXCLAMATION);
        return false;
      }
      kfm->copy(str, filename);
      closeKFM();
    }
    if(_backup != str)
    {
      removeFile(_backup);
      _backup = str.copy();
    }
    emit saved();
    emit newmessage(i18n("Done saving"));
    _url = filename;
    _format = format;
    emit newname(_url.data());
    refreshDirectory(str);
    tqWarning("KIcon::save - done");
    return true;
  }
  else // 没写成功
  {
    QString msg = i18n("There was an error saving:\n");
    msg += _url;
    msg += "\n";
    KMsgBox::message((QWidget*)parent(), i18n("ERROR"), msg, KMsgBox::EXCLAMATION);
    tqWarning("KIcon::save - %s", msg.data());
  }
  tqWarning("KIcon::save - done");
  return false;
}

bool KIcon::saveAs(const QImage *image)
{
  tqWarning("KIcon::saveAs");
  if(kfm != 0L)
  {
    KMsgBox::message((QWidget*)parent(), i18n("Warning"),
      i18n("We've got a KFM job running.\nPlease wait."), KMsgBox::STOP);
    return false;    
  }
  /* [KDE1 Revival 2026-11-30] 「另存为」可选的格式：原来只有 XPM。保存时按所选扩展名决定格式（见 save） */
  QString tmpname = KIconFileDlg::getSaveFileName(_lastdir.data(),
    "*.xpm|XPM (*.xpm)\n*.png|PNG (*.png)\n*.jpg|JPEG (*.jpg)\n*.bmp|BMP (*.bmp)\n");
  if(tmpname.length() == 0)
    return false;	/* [KDE1 Revival 2026-11-30] 取消：没存 */
  return save(image, tmpname.data());
}

bool KIcon::initKFM(bool allowrestart)
{
  if(kfm != 0L)
    return false;    

  kfm = new KFM();
  CHECK_PTR(kfm);
  if(allowrestart)
    kfm->allowKFMRestart(true);
  if(!kfm->isOK())
  {
    delete kfm;
    return false;
  }
  else
    return true;
}

void KIcon::closeKFM()
{
  if(kfm)
    delete kfm;
  kfm = 0L;
}

FILE *KIcon::lock(const char *file)
{
  FILE *fs = fopen(file, "r+");
  if (!fs) 
  {
    tqWarning("Cannot open file `%s': %s", file, 
	  strerror(errno));
    return 0;
  }

  int rc;
#if !HAVE_FLOCK
  struct flock fl;
  fl.l_type=F_WRLCK;
  fl.l_whence=0;
  fl.l_start=0;
  fl.l_len=0;
#endif


#if HAVE_FLOCK
  rc = flock(fileno(fs), LOCK_NB|LOCK_EX);
#else
  rc = fcntl(fileno(fs), F_SETLK, &fl);
#endif

  if (rc < 0)
  {
    tqWarning("Cannot lock `%s': %s (%d)", file,
	  strerror(errno), errno);
#if HAVE_FLOCK
    rc = flock(fileno(fs), LOCK_UN);
#else
    fl.l_type = F_UNLCK;
    rc = fcntl(fileno(fs), F_SETLK, &fl);
#endif
    return 0;
  }
  tqWarning("Locked %d %s", fileno(fs), file);
  return fs;
}

bool KIcon::unlock(FILE *fs)
{
  if(!fs)
    return false;

  int rc;
#if !HAVE_FLOCK
  struct flock fl;
  fl.l_type=F_UNLCK;
  fl.l_whence=0;
  fl.l_start=0;
  fl.l_len=0;
#endif

#if HAVE_FLOCK
  tqWarning("Using flock");
  rc = flock(fileno(fs), LOCK_UN);
#else
  tqWarning("Using fcntl");
  rc = fcntl(fileno(fs), F_SETLK, &fl);
  //rc = fcntl(fileno(fs), F_SETLK, F_UNLCK);
#endif

  if(rc == 0)
  {
    tqWarning("Unlocked : %d", fileno(fs));
    fclose(fs);
    fs = 0;
    return true;
  }
  tqWarning("Cannot unlock descriptor %d: %s (%d)", fileno(fs), strerror(errno), errno);
  
  return false;
}



#include "kicon.moc" /* [KDE1 Revival 2026] TQt3 moc linkage */
