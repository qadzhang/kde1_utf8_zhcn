// kfileio.cpp
// Author: Stefan Taferner <taferner@kde.org>

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <kapp.h>
#include <kapp.h>
#include <kmsgbox.h>
#include <qmsgbox.h>
#include <qstring.h>
#include <unistd.h>
#include <string.h>
#include <assert.h>
#include <qfile.h>
#include <qfileinf.h>

#include "kfileio.h"


//-----------------------------------------------------------------------------
static void msgDialog(const char* msg, const char* arg=NULL)
{
  TQString str;  /* TQt3 迁移 */

  if (arg) str.sprintf(msg, arg);
  else str = msg;

  KMsgBox::message(NULL, i18n("File I/O Error"), str,
		   KMsgBox::STOP, i18n("OK"));
}


//-----------------------------------------------------------------------------
QString kFileToString(const char* aFileName, bool aEnsureNL, bool aVerbose)
{
  QString result;
  QFileInfo info(aFileName);
  unsigned int readLen;
  unsigned int len = info.size();
  QFile file(aFileName);

  //assert(aFileName!=NULL);
  if( aFileName == NULL)
    return "";

  if (!info.exists())
  {
    if (aVerbose)
      msgDialog(i18n("The specified file does not exist:\n%s"),
		aFileName);
    return 0;
  }
  if (info.isDir())
  {
    if (aVerbose)
      msgDialog(i18n("This is a directory and not a file:\n%s"),
		aFileName);
    return 0;
  }
  if (!info.isReadable())
  {
    if (aVerbose)
      msgDialog(i18n("You do not have read permissions "
				   "to the file:\n%s"), aFileName);
    return 0;
  }
  if (len <= 0) return 0;

  if (!file.open(IO_Raw|IO_ReadOnly))
  {
    if (aVerbose) switch(file.status())
    {
    case IO_ReadError:
      msgDialog(i18n("Could not read file:\n%s"), aFileName);
      break;
    case IO_OpenError:
      msgDialog(i18n("Could not open file:\n%s"), aFileName);
      break;
    default:
      msgDialog(i18n("Error while reading file:\n%s"),aFileName);
    }
    return 0;
  }

  /* [2026-11-29] 重写（KDE1 Revival，TQt3 适配）——与 krn/kfileio.cpp 同款
   * What : 把文件原始字节读进 TQCString，再经 UTF-8 codec 构成 TQString 返回
   * Why  : 原 `result.truncate(len+…); readBlock(result.data(),…)` 是 Qt1 字节缓冲惯用法：
   *        TQt3 的 truncate 对 null 串不分配、data() 返回 NULL → readBlock 失败返回 -1，
   *        随后 at()/operator[] 把串扩成全 NUL，且 `readLen < len` 因 int/unsigned 比较失真
   *        不报错 → 「插入文件」/加载签名得到的内容全是 NUL
   * How  : 伪代码：
   *          buf = TQCString(len + aEnsureNL + 1)
   *          rlen = readBlock(buf) → rlen<0 → 报错返回 0；readLen = rlen
   *          readLen < len（短读）→ 报错返回 0
   *          aEnsureNL 且末字节非 '\n' → 补 '\n'
   *          buf[len] = NUL → return TQString(buf)（codecForCStrings=UTF-8） */
  if (len > 0x7FFFFFF0U)
  {
    if (aVerbose)
      msgDialog(i18n("Could not read file:\n%s"), aFileName);
    return 0;
  }
  TQCString buf((int)len + (int)aEnsureNL + 1);
  int rlen = file.readBlock(buf.data(), len);
  if (rlen < 0)
  {
    if (aVerbose)
      msgDialog(i18n("Error while reading file:\n%s"), aFileName);
    return 0;
  }
  readLen = (unsigned int)rlen;
  if (readLen < len)
  {
    TQString msg;  /* TQt3 迁移 */
    msg = kde_sprintf(i18n("Could only read %u bytes of %u."),
		readLen, len);
    msgDialog(msg);
    return 0;
  }

  if (aEnsureNL && buf[(int)len-1]!='\n')
  {
    buf[(int)len++] = '\n';
    readLen++;
  }
  buf[(int)len] = '\0';
  result = TQString(buf);

  //tqDebug("kFileToString: %d bytes read", readLen);
  return result;
}


//-----------------------------------------------------------------------------
bool kStringToFile(const QString aBuffer, const char* aFileName, 
		   bool aAskIfExists, bool aBackup, bool aVerbose)
{
  QFile file(aFileName);
  QFileInfo info(aFileName);
  int writeLen, len, rc;

  //assert(aFileName!=NULL);
  if(aFileName == NULL)
    return "";

  if (info.exists())
  {
    if (aAskIfExists)
    {
      QString str;
      str = kde_sprintf(i18n(
		  "File %s exists.\nDo you want to replace it ?"),
		  aFileName);
      rc = QMessageBox::information(NULL, i18n("Information"),
	   str, i18n("&OK"), i18n("&Cancel"),
	   0, 1);
      if (rc != 0) return FALSE;
    }
    if (aBackup)
    {
      // make a backup copy
      QString bakName = aFileName;
      bakName += '~';
      unlink(bakName);
      rc = rename(aFileName, bakName);
      if (rc)
      {
	// failed to rename file
	if (!aVerbose) return FALSE;
	rc = QMessageBox::warning(NULL, i18n("Warning"),
	     i18n(
             "Failed to make a backup copy of %s.\nContinue anyway ?"),
	     i18n("&OK"), i18n("&Cancel"), 0, 1);
	if (rc != 0) return FALSE;
      }
    }
  }

  if (!file.open(IO_Raw|IO_WriteOnly))
  {
    if (aVerbose) switch(file.status())
    {
    case IO_WriteError:
      msgDialog(i18n("Could not write to file:\n%s"), aFileName);
      break;
    case IO_OpenError:
      msgDialog(i18n("Could not open file for writing:\n%s"),
		aFileName);
      break;
    default:
      msgDialog(i18n("Error while writing file:\n%s"),aFileName);
    }
    return FALSE;
  }

  /* [2026-11-29] 写盘按 UTF-8 字节数（KDE1 Revival，TQt3 适配）——与 krn/kfileio.cpp 同款
   * What : 把 aBuffer 的 UTF-8 字节串完整写出（不含 NUL）
   * Why  : 原 `len = aBuffer.length() - 1` 是 UTF-16 码元数减一，而 writeBlock(aBuffer.data())
   *        写的是 ascii()/utf8() 字节：ASCII 内容恒丢末字符，中文内容截掉约 2/3 →
   *        保存邮件/附件得到残缺文件
   * How  : out = aBuffer.utf8(); len = out.length(); writeBlock(out.data(), len) */
  TQCString out = aBuffer.utf8();
  len = out.length();
  // This has to many arguments in format warning so I commented it out (sven)
  //tqDebug("kStringToFile: writing %d bytes", len, aBuffer.length());
  writeLen = file.writeBlock(out.data(), len);

  if (writeLen < 0) 
  {
    msgDialog(i18n("Could not write to file:\n%s"), aFileName);
    return FALSE;
  }
  else if (writeLen < len)
  {
    QString msg;
    msg = kde_sprintf(i18n("Could only write %d bytes of %d."),
		writeLen, len);
    msgDialog(msg);
    return FALSE;
  } 

  return TRUE;
}
