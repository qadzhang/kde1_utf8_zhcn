// kmmsginfo.cpp

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "kmmsginfo.h"
#include "kmmessage.h"

#include <string.h>
#include <stdio.h>
#include <assert.h>
#include <mimelib/datetime.h>

static QString result;

//-----------------------------------------------------------------------------
KMMsgInfo::KMMsgInfo(KMFolder* p): 
  KMMsgInfoInherited(p), mSubject(), mFrom(), mTo()
{
}


//-----------------------------------------------------------------------------
KMMsgInfo::~KMMsgInfo()
{
}


//-----------------------------------------------------------------------------
KMMsgInfo& KMMsgInfo::operator=(const KMMsgInfo& other)
{
  KMMsgInfoInherited::assign(&other);
  mSubject = other.mSubject;
  mFrom = other.mFrom;
  mTo = other.mTo;
  return *this;
}


//-----------------------------------------------------------------------------
KMMsgInfo& KMMsgInfo::operator=(const KMMessage& msg)
{
  KMMsgInfoInherited::assign(&msg);
  mSubject = msg.subject();
  mFrom = msg.from();
  mTo = msg.to();
  return *this;
}


//-----------------------------------------------------------------------------
void KMMsgInfo::init(const QString aSubject, const QString aFrom,
                     const QString aTo, time_t aDate,
		     KMMsgStatus aStatus, const QString aXMark, 
		     unsigned long aFolderOffset, unsigned long aMsgSize)
{
  mSubject = decodeRFC1522String(aSubject);
  mFrom    = decodeRFC1522String(aFrom);
  mTo      = decodeRFC1522String(aTo);
  mDate    = aDate;
  mXMark   = aXMark;
  mStatus  = aStatus;
  mMsgSize = aMsgSize;
  mFolderOffset = aFolderOffset;
  mDirty   = FALSE;
}


//-----------------------------------------------------------------------------
const QString KMMsgInfo::subject(void) const
{
  return mSubject;
}


//-----------------------------------------------------------------------------
const QString KMMsgInfo::from(void) const
{
  return mFrom;
}


//-----------------------------------------------------------------------------
const QString KMMsgInfo::to(void) const
{
  return mTo;
}


//-----------------------------------------------------------------------------
const QString KMMsgInfo::xmark(void) const
{
  return mXMark;
}


//-----------------------------------------------------------------------------
void KMMsgInfo::setSubject(const QString aSubject)
{
  mSubject = aSubject;
  mDirty = TRUE;  
}


//-----------------------------------------------------------------------------
void KMMsgInfo::setFrom(const QString aFrom)
{
  mFrom = aFrom;
  mDirty = TRUE;  
}


//-----------------------------------------------------------------------------
void KMMsgInfo::setXMark(const QString aXMark)
{
  mXMark = aXMark;
  mDirty = TRUE;  
}


//-----------------------------------------------------------------------------
void KMMsgInfo::fromIndexString(const QString str)
{
  /* [2026-11-30] 按原始字节解析索引行（KDE1 Revival，TQt3/UTF-8 适配 + 日期截断修复）
   * What : 把一行索引（状态、偏移、长度、时间戳、X 标记、主题、发件人、收件人）读进本对象
   * Why  : ① 原 sscanf("%c %9lu %9lu %9lu") 把时间戳限制为 9 位十进制——1999 年的 Unix 时间是 9 位，
   *           2001-11 之后都是 10 位，被截成 1/10（2026-01-01 → 1975-08-08），邮件列表日期全错；
   *        ② 其后四列用固定字节偏移 mid(32,3)/mid(36,100)/mid(137,100)/mid(238,100) 切分：
   *           一则 TQString::mid 按 UTF-16 码元计数而索引文件是 UTF-8 字节——中文主题（3 字节/字）
   *           时主题/发件人/收件人三列全部错位（主题尾部混入发件人字段）；二则时间戳多出一位后
   *           文件里各列整体后移 1 字节，原偏移本身对任何邮件都差 1
   * How  : 伪代码：
   *          raw = str 的 UTF-8 字节副本（readIndex 用 char[] 构造 str，字节可原样还原）
   *          sscanf("%c %lu %lu %lu") 读前四个字段（不限位数，空白分隔）
   *          p = raw 中第 4 个空格之后 = xmark 列起点
   *          xmark = p[0..3)，subject = p[4..104)，from = p[105..205)，to = p[206..306)
   *          各列按 UTF-8 解码后去首尾空白（列不足长时 TQCString::mid 自行截断）
   * Who  : KMFolder::readIndex（打开文件夹时读 .<名>.index 文件）
   * When : 每次打开带索引的文件夹 */
  char statusCh;
  unsigned long ldate;
  TQCString raw = str.utf8();

  sscanf(raw.data(), "%c %lu %lu %lu", &statusCh, &mFolderOffset,
	 &mMsgSize, &ldate);

  mDate    = (time_t)ldate;
  mStatus  = (KMMsgStatus)statusCh;

  const char* p = raw.data();
  int spaces = 0;
  while (*p && spaces < 4)
  {
    if (*p == ' ') spaces++;
    p++;
  }
  TQCString rest(p);
  mXMark   = TQString::fromUtf8(rest.mid(0, 3)).stripWhiteSpace();
  mSubject = TQString::fromUtf8(rest.mid(4, 100)).stripWhiteSpace();
  mFrom    = TQString::fromUtf8(rest.mid(105, 100)).stripWhiteSpace();
  mTo      = TQString::fromUtf8(rest.mid(206, 100)).stripWhiteSpace();
  mDirty   = FALSE;
}
