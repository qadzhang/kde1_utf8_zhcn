// kmreaderwin.cpp
// Author: Markus Wuebben <markus.wuebben@kde.org>

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <qdir.h>
#include <kfiledialog.h>
#include <stdlib.h>
#include <sys/stat.h>

#ifndef KRN
#include "kmglobal.h"
#include "kmmainwin.h"
#else
#endif

#include "kmimemagic.h"
#include "kmmessage.h"
#include "kmmsgpart.h"
#include "kmreaderwin.h"
#include "kfileio.h"
#include "kbusyptr.h"
#include "kmmsgpartdlg.h"
#include "kpgp.h"
#include "kfontutils.h"

#include <html.h>
#include <kapp.h>
#include <kconfig.h>
#include <kprocess.h> /* [2026-11-30] slotAtmOpen 以 KProcess 打开附件（替代 system） */
#include <mimelib/mimepp.h>
#include <qregexp.h>
#include <qstring.h>
#include <errno.h>
#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include <qbitmap.h>
#include <qclipboard.h>
#include <qcursor.h>
#include <qmlined.h>
#include <qregexp.h>

// for selection
#include <X11/X.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>


#define hand_width 16
#define hand_height 16

static unsigned char hand_bits[] = {
  0x00,0x00,0xfe,0x01,0x01,0x02,0x7e,0x04,0x08,0x08,0x70,0x08,0x08,0x08,0x70,
  0x14,0x08,0x22,0x30,0x41,0xc0,0x20,0x40,0x12,0x80,0x08,0x00,0x05,0x00,0x02,
  0x00,0x00};
static unsigned char hand_mask_bits[] = {
  0xfe,0x01,0xff,0x03,0xff,0x07,0xff,0x0f,0xfe,0x1f,0xf8,0x1f,0xfc,0x1f,0xf8,
  0x3f,0xfc,0x7f,0xf8,0xff,0xf0,0x7f,0xe0,0x3f,0xc0,0x1f,0x80,0x0f,0x00,0x07,
  0x00,0x02};

#ifdef KRN
extern KApplication *app;
extern KLocale *nls;
extern KBusyPtr *kbp;
#endif

//-----------------------------------------------------------------------------
KMReaderWin::KMReaderWin(QWidget *aParent, const char *aName, int aFlags)
  :KMReaderWinInherited(aParent, aName, aFlags)
{

  mPicsDir = app->kde_datadir()+"/kmail/pics/";
  mAutoDelete = FALSE;
  mMsg = NULL;

  initHtmlWidget();
  readConfig();
}


//-----------------------------------------------------------------------------
KMReaderWin::~KMReaderWin()
{
  if (mAutoDelete) delete mMsg;
}


//-----------------------------------------------------------------------------
void KMReaderWin::readConfig(void)
{
  KConfig *config = kapp->getConfig();

  config->setGroup("Reader");
  mAtmInline = config->readNumEntry("attach-inline", 100);
  mHeaderStyle = (HeaderStyle)config->readNumEntry("hdr-style", HdrFancy);
  mAttachmentStyle = (AttachmentStyle)config->readNumEntry("attmnt-style",
							SmartAttmnt);
#ifdef KRN
  config->setGroup("ArticleListOptions");
#endif
  QColor c1=QColor("black");
  QColor c2=QColor("blue");
  QColor c3=QColor("red");
  QColor c4=QColor("white");

  mViewer->setDefaultBGColor(config->readColorEntry("BackgroundColor",&c4));
  mViewer->setDefaultTextColors(config->readColorEntry("ForegroundColor",&c1)
                                ,config->readColorEntry("LinkColor",&c2)
                                ,config->readColorEntry("FollowedColor",&c3));
  mViewer->setDefaultFontBase(config->readNumEntry("DefaultFontBase",3));

#ifndef KRN
  config->setGroup("Fonts");
  mBodyFont = config->readEntry("body-font", "helvetica-medium-r-12");
  mViewer->setStandardFont(kstrToFont(mBodyFont).family());
  //mViewer->setFixedFont(mFixedFont);
#else
  // [KDE1 Revival 2026] 配置缺省值弃 helvetica/courier：置 null 走 fontconfig 默认族
  mViewer->setStandardFont(config->readEntry("StandardFont",QString::null));
  mViewer->setFixedFont(config->readEntry("FixedFont",QString::null));
#endif
  update();
}


//-----------------------------------------------------------------------------
void KMReaderWin::writeConfig(bool aWithSync)
{
  KConfig *config = kapp->getConfig();

  config->setGroup("Reader");
  config->writeEntry("attach-inline", mAtmInline);
  config->writeEntry("hdr-style", (int)mHeaderStyle);
  config->writeEntry("attmnt-style",(int)mAttachmentStyle);

  config->setGroup("Fonts");
  config->writeEntry("body-font", mBodyFont);
  // config->writeEntry("fixed-font", mFixedFont);

  if (aWithSync) config->sync();
}


//-----------------------------------------------------------------------------
void KMReaderWin::initHtmlWidget(void)
{
  QBitmap handImg(hand_width, hand_height, hand_bits, TRUE);
  QBitmap handMask(hand_width, hand_height, hand_mask_bits, TRUE);
  QCursor handCursor(handImg, handMask, 0, 0);

  mViewer = new KHTMLWidget(this, mPicsDir);
  mViewer->resize(width()-16, height()-110);
  mViewer->setURLCursor(handCursor);
  mViewer->setDefaultBGColor(QColor("#ffffff"));
  /*
  mViewer->setDefaultBGColor(pal->normal().background());
  mViewer->setDefaultTextColor(app->textColor, app->);
  */
  connect(mViewer,SIGNAL(URLSelected(const char *,int)),this,
	  SLOT(slotUrlOpen(const char *,int)));
  connect(mViewer,SIGNAL(onURL(const char *)),this,
	  SLOT(slotUrlOn(const char *)));
  connect(mViewer,SIGNAL(popupMenu(const char *, const QPoint &)),  
	  SLOT(slotUrlPopup(const char *, const QPoint &)));
  connect(mViewer,SIGNAL(textSelected(bool)), 
	  SLOT(slotTextSelected(bool)));

  mSbVert = new QScrollBar(0, 110, 12, height()-110, 0, 
			   QScrollBar::Vertical, this);
  mSbHorz = new QScrollBar(0, 0, 24, width()-32, 0,
			   QScrollBar::Horizontal, this);	
  connect(mViewer, SIGNAL(scrollVert(int)), SLOT(slotScrollVert(int)));
  connect(mViewer, SIGNAL(scrollHorz(int)), SLOT(slotScrollHorz(int)));
  connect(mSbVert, SIGNAL(valueChanged(int)), mViewer, SLOT(slotScrollVert(int)));
  connect(mSbHorz, SIGNAL(valueChanged(int)), mViewer, SLOT(slotScrollHorz(int)));
  connect(mViewer, SIGNAL(documentChanged()), SLOT(slotDocumentChanged()));
  connect(mViewer, SIGNAL(documentDone()), SLOT(slotDocumentDone()));
}


//-----------------------------------------------------------------------------
void KMReaderWin::setBodyFont(const QString aFont)
{
  mBodyFont = aFont;
  update();
}


//-----------------------------------------------------------------------------
void KMReaderWin::setHeaderStyle(KMReaderWin::HeaderStyle aHeaderStyle)
{
  mHeaderStyle = aHeaderStyle;
  update();
}


//-----------------------------------------------------------------------------
void KMReaderWin::setAttachmentStyle(int aAttachmentStyle)
{  
  mAttachmentStyle = (AttachmentStyle)aAttachmentStyle;
  update();
}

//-----------------------------------------------------------------------------
void KMReaderWin::setInlineAttach(int aAtmInline)
{
  mAtmInline = aAtmInline;
  update();
}


//-----------------------------------------------------------------------------
void KMReaderWin::setMsg(KMMessage* aMsg)
{
  mMsg = aMsg;

  if (mMsg) parseMsg();
  else
  {
    mViewer->begin(mPicsDir);
    mViewer->write("<HTML><BODY></BODY></HTML>");
    mViewer->end();
    mViewer->parse();
  }
}


//-----------------------------------------------------------------------------
void KMReaderWin::parseMsg(void)
{
  //assert(mMsg!=NULL);
  if(mMsg == NULL)
    return;

  mViewer->begin(mPicsDir);
  mViewer->write("<HTML><BODY>");
#if defined CHARSETS  
  printf("Setting viewer charset to %s\n",(const char *)mMsg->charset());
  mViewer->setCharset(mMsg->charset());
#endif  

  parseMsg(mMsg);

  mViewer->write("</BODY></HTML>");
  mViewer->end();
  mViewer->parse();
}


//-----------------------------------------------------------------------------
void KMReaderWin::parseMsg(KMMessage* aMsg)
{
  KMMessagePart msgPart;
  int i, numParts;
  QString type, subtype, str, contDisp;
  bool asIcon = false;

  assert(aMsg!=NULL);
  writeMsgHeader();

  numParts = aMsg->numBodyParts();
  if (numParts > 0)
  {
    for (i=0; i<numParts; i++)
    {
      aMsg->bodyPart(i, &msgPart);
      type = msgPart.typeStr();
      subtype = msgPart.subtypeStr();
      contDisp = msgPart.contentDisposition();
      tqDebug("type: %s",type.data());
      tqDebug("subtye: %s",subtype.data());
      tqDebug("contDisp %s",contDisp.data());
      
      if (i <= 0) asIcon = FALSE;
      else switch (mAttachmentStyle)
      {
      case IconicAttmnt: 
	asIcon=TRUE; break;
      case InlineAttmnt:
	asIcon=FALSE; break;
      case SmartAttmnt:
	asIcon=(contDisp.find("inline")<0);
      }

      if (!asIcon)
      {
	if (i<=0 || stricmp(type, "text")==0)//||stricmp(type, "message")==0)
	{
	  str = msgPart.bodyDecoded();
	  if (i>0) mViewer->write("<BR><HR><BR>");

	  if (stricmp(subtype, "html")==0) mViewer->write(str);
	  else writeBodyStr(str);
	}
	else asIcon = TRUE;
      }
      if (asIcon)
      {
	writePartIcon(&msgPart, i);
      }
    }
  }
  else // if numBodyParts <= 0
  {
    writeBodyStr(aMsg->bodyDecoded());
  }
}


//-----------------------------------------------------------------------------
void KMReaderWin::writeMsgHeader(void)
{
  QString str;

  switch (mHeaderStyle)
  {
  case HdrBrief:
    mViewer->write("<FONT SIZE=+1><B>" + strToHtml(mMsg->subject()) + 
		   "</B></FONT>&nbsp; (" +
		   KMMessage::emailAddrAsAnchor(mMsg->from(),TRUE) + ", ");
    if (!mMsg->cc().isEmpty())
      mViewer->write(i18n("Cc: ")+
		     KMMessage::emailAddrAsAnchor(mMsg->cc(),TRUE) + ", ");
    mViewer->write(strToHtml(mMsg->dateShortStr()) + ")<BR>\n");
    break;

  case HdrStandard:
    mViewer->write("<FONT SIZE=+1><B>" +
		   strToHtml(mMsg->subject()) + "</B></FONT><BR>\n");
    mViewer->write(i18n("From: ") +
		   KMMessage::emailAddrAsAnchor(mMsg->from(),FALSE) + "<BR>\n");
    mViewer->write(i18n("To: ") +
                   KMMessage::emailAddrAsAnchor(mMsg->to(),FALSE) + "<BR>\n");
    if (!mMsg->cc().isEmpty())
      mViewer->write(i18n("Cc: ")+
		     KMMessage::emailAddrAsAnchor(mMsg->cc(),FALSE) + "<BR>\n");
#ifdef KRN
    if (!mMsg->references().isEmpty())
        mViewer->write(i18n("References: ") +
                       KMMessage::refsAsAnchor(mMsg->references()) + "<BR>");
#endif
    mViewer->write("<BR>");
    break;

  case HdrFancy:
    mViewer->write(QString("<TABLE><TR><TD><IMG SRC=") + mPicsDir +
		   "kdelogo.xpm></TD><TD HSPACE=50><B><FONT SIZE=+2>");
    mViewer->write(strToHtml(mMsg->subject()) + "</FONT></B><BR>");
    mViewer->write(i18n("From: ")+
		   KMMessage::emailAddrAsAnchor(mMsg->from(),FALSE) + "<BR>\n");
    mViewer->write(i18n("To: ")+
		   KMMessage::emailAddrAsAnchor(mMsg->to(),FALSE) + "<BR>\n");
    if (!mMsg->cc().isEmpty())
      mViewer->write(i18n("Cc: ")+
		     KMMessage::emailAddrAsAnchor(mMsg->cc(),FALSE) + "<BR>\n");
    mViewer->write(i18n("Date: ")+
		   strToHtml(mMsg->dateStr()) + "<BR>\n");
#ifdef KRN
    if (!mMsg->references().isEmpty())
        mViewer->write(i18n("References: ") +
                       KMMessage::refsAsAnchor(mMsg->references()) + "<BR><BR>\n");
#endif
    mViewer->write("</B></TD></TR></TABLE><BR>\n");
    break;

  case HdrLong:
    mViewer->write("<FONT SIZE=+1><B>" +
		   strToHtml(mMsg->subject()) + "</B></FONT><BR>");
    mViewer->write(i18n("Date: ")+strToHtml(mMsg->dateStr())+"<BR>");
    mViewer->write(i18n("From: ")+
		   KMMessage::emailAddrAsAnchor(mMsg->from(),FALSE) + "<BR>");
    mViewer->write(i18n("To: ")+
                   KMMessage::emailAddrAsAnchor(mMsg->to(),FALSE) + "<BR>");
    if (!mMsg->cc().isEmpty())
      mViewer->write(i18n("Cc: ")+
		     KMMessage::emailAddrAsAnchor(mMsg->cc(),FALSE) + "<BR>");
    if (!mMsg->bcc().isEmpty())
      mViewer->write(i18n("Bcc: ")+
		     KMMessage::emailAddrAsAnchor(mMsg->bcc(),FALSE) + "<BR>");
    if (!mMsg->replyTo().isEmpty())
      mViewer->write(i18n("Reply to: ")+
		     KMMessage::emailAddrAsAnchor(mMsg->replyTo(),FALSE) + "<BR>");
#ifdef KRN
    if (!mMsg->references().isEmpty())
        mViewer->write(i18n("References: ")+
                       KMMessage::refsAsAnchor(mMsg->references()) + "<BR>\n");
    if (!mMsg->groups().isEmpty())
        mViewer->write(i18n("Groups: ") + mMsg->groups()+"<BR>\n");
#endif
    mViewer->write("<BR>\n");
    break;

  case HdrAll:
    str = strToHtml(mMsg->headerAsString());
    mViewer->write(str);
    mViewer->write("\n<BR>\n");
    break;

  default:
    tqWarning("Unsupported header style %d", mHeaderStyle);
  }
  mViewer->write("<BR>\n");
  return;
}


//-----------------------------------------------------------------------------
void KMReaderWin::writeBodyStr(const QString aStr)
{
  QString line, sig, htmlStr = "";  /* TQt3 迁移:QString(size) 预分配已删 */
  Kpgp* pgp = Kpgp::getKpgp();
  assert(pgp != NULL);
  assert(!aStr.isNull());
  bool pgpMessage = false;

  if (pgp->setMessage(aStr))
  {
    QString str = pgp->frontmatter();
    if(!str.isEmpty()) htmlStr += quotedHTML(str.data());
    htmlStr += "<BR>";
    if (pgp->isEncrypted())
    {      
      pgpMessage = true;
      if(pgp->decrypt())
      {
	line.sprintf("<B>%s</B><BR>",
		     (const char*)i18n("Encrypted message"));
	htmlStr += line;
      }
      else
      {
	line.sprintf("<B>%s</B><BR>%s<BR><BR>",
		     (const char*)i18n("Cannot decrypt message:"),
		     (const char*)pgp->lastErrorMsg());
	htmlStr += line;
      }
    }
    // check for PGP signing
    if (pgp->isSigned())
    {
      pgpMessage = true;
      if (pgp->goodSignature()) sig = i18n("Message was signed by");
      else sig = i18n("Warning: Bad signature from");
      
      /* HTMLize signedBy data */
      QString *sdata=new QString(pgp->signedBy());
      sdata->replace(QRegExp("\""), "&quot;");
      sdata->replace(QRegExp("<"), "&lt;");
      sdata->replace(QRegExp(">"), "&gt;");

      if (sdata->contains(QRegExp("unknown key ID")))
      {
      sdata->replace(QRegExp("unknown key ID"), i18n("unknown key ID"));
      line.sprintf("<B>%s %s</B><BR>",sig.data(), sdata->data());
      } 
      else
      line.sprintf("<B>%s <A HREF=\"mailto:%s\">%s</A></B><BR>", sig.data(), 
		   sdata->data(),sdata->data());

      delete sdata;
      htmlStr += line;
    }
    htmlStr += quotedHTML(pgp->message().data());
    if(pgpMessage) htmlStr += "<BR><B>End pgp message</B><BR><BR>";
    str = pgp->backmatter();
    if(!str.isEmpty()) htmlStr += quotedHTML(str.data());
  }
  else htmlStr += quotedHTML(aStr.data());

  mViewer->write(htmlStr);
}

QString KMReaderWin::quotedHTML(char * pos)
{
  QString htmlStr, line;
  /* [2026-11-30] 字节比较改 unsigned 语义（KDE1 Revival，UTF-8 适配；与 kmail/kmreaderwin.cpp 同款）
   * What : 正文逐行转 HTML 时，先跳过开头空行、再识别行首引用符（'>'/'|'）
   * Why  : 原 `char ch` 与 `*pos<=' '` 按带符号 char 比较——UTF-8 高位字节为负数、恒「≤ 空格」：
   *        首行以中文开头的正文被整行当作空白跳过，直到遇到 ASCII 字符才停（文章窗口缺正文第一行）；
   *        行首检测 `ch > ' '` 对中文恒假，行内任意位置的 '>'/'|' 会把整行误标为引用
   * How  : ch 用 unsigned char，空行跳过按 (unsigned char)*pos 比较 */
  unsigned char ch;
  char *beg;
  bool quoted = FALSE;
  bool lastQuoted = FALSE;
  bool atStart = TRUE;

  htmlStr = "";

  // skip leading empty lines
  for (beg=pos; *pos && (unsigned char)*pos<=' '; pos++)
  {
    if (*pos=='\n') beg = pos+1;
  }

  pos = beg;
  int tcnt = 0;
  QString tmpStr;

  while (1)
  {
    ch = *pos;
    if (ch=='\n' || ch=='\0')
    {
      tcnt ++;
      *pos = '\0';
      line = strToHtml(beg,TRUE,TRUE);
      *pos = ch;
      if (quoted && !lastQuoted) line.prepend("<I>");
      else if (!quoted && lastQuoted) line.prepend("</I>");
      tmpStr += line + "<BR>\n";
      if (!(tcnt % 100)) {
	htmlStr += tmpStr;
	tmpStr.truncate(0);
      }
      beg = pos+1;
      atStart = TRUE;
      lastQuoted = quoted;
      quoted = FALSE;
    }
    else if (ch > ' ' && atStart)
    {
      if (ch=='>' || /*ch==':' ||*/ ch=='|') quoted = TRUE;
      atStart = FALSE;
    }
    if (!ch) break;
    pos++;
  }
  htmlStr += tmpStr;
  return htmlStr;
}

//-----------------------------------------------------------------------------
void KMReaderWin::writePartIcon(KMMessagePart* aMsgPart, int aPartNum)
{
  QString iconName, href, label, comment;  /* TQt3 迁移:同上 */

  if(aMsgPart == NULL) {
    tqDebug("writePartIcon: aMsgPart == NULL\n");
    return;
  }

  tqDebug("writePartIcon: PartNum: %i",aPartNum);

  label = aMsgPart->name();
  comment = aMsgPart->contentDescription();
  href.sprintf("part://%i", aPartNum+1);

  iconName = aMsgPart->iconName();
  if (iconName.left(11)=="unknown.xpm")
  {
    aMsgPart->magicSetType();
    iconName = aMsgPart->iconName();
  }
  mViewer->write("<TABLE><TR><TD><A HREF=\"" + href + "\"><IMG SRC=\"" + 
		 iconName + "\">" + label + "</A></TD></TR></TABLE>" +
		 comment + "<BR>");
}


//-----------------------------------------------------------------------------
const QString KMReaderWin::strToHtml(const QString aStr, bool aDecodeQP,
			     bool aPreserveBlanks) const
{
  /* ┌──────────────────────────────────────────────────────────────────┐
   │ [2026-08-31] 全量重写（KDE1 Revival）                              │
   │ What : 文本 → HTML 片段（转义、空白展开、URL/邮箱自动加链接）       │
   │ Why  : 原实现用 30KB 定长栈缓冲 + HTML_ADD 宏 strcpy 不做边界复查：
   │        连续空格按 6 字节/格展开、URL/邮箱分支单次可写数百字节，均
   │        在内层循环进行——超长行直接栈越界（1999 原有缺陷）。且逐字节
   │        扫描 data()，中文被当作单字节过启发式。改为 TQString 拼接
   │        （缓冲随需增长，无上限问题）+ TQChar 迭代（ASCII 启发式只
   │        作用于 ASCII，非 ASCII 字符原样入串）
   │ Who  : 邮件头/正文/附件名上屏路径
   │ When : 每次渲染消息（含每行文本）
   │ Where: kmreaderwin.cpp；[2026-11-30] 自 kmail 同名函数移植到 krn/kmreaderwin.cpp（krn 原为旧版
│        逐字节实现：`htmlStr += ch` 把 char 按 Latin-1 升位，中文正文每字节一个假字符；
│        quotedHTML 按字符回退的长度启发式同样失效）
   │ How  : 伪代码：
   │   1. aDecodeQP → 先过 RFC2047 解码
   │   2. 逐 TQChar：
   │      a. aPreserveBlanks：空格串逐格输出 &nbsp;；Tab 展开到 8 格对齐
   │      b. < > & \n 输出对应 HTML 实体/<BR>
   │      c. http:/ftp:/mailto: 起头 → 取 ASCII 串至空白或 255 字符为
   │         URL，尾部孤立标点（'/' 除外）回退，包 <A HREF>
   │      d. '@' → 前后扫 ASCII 邮箱字符（alnum @ . _ - * [ ]）组完整
   │         地址；回退结果串中已按普通字符输出的前段，>3 字符包 mailto
   │      e. 其余字符（含全部非 ASCII/中文）原样输出
   └──────────────────────────────────────────────────────────────────┘ */
  QString result;
  QString qpstr = aDecodeQP ? KMMsgBase::decodeRFC1522String(aStr) : aStr;
  const TQString &s = qpstr;

  for ( uint i = 0; i < s.length(); i++ )
  {
    TQChar ch = s[i];

    if ( aPreserveBlanks )
    {
      if ( ch == ' ' )
      {
        while ( i < s.length() && s[i] == ' ' )
        {
          result += "&nbsp;";
          i++;
        }
        i--;
        continue;
      }
      else if ( ch == '\t' )
      {
        int x = (int)i;
        do { result += "&nbsp;"; x++; } while ( ( x & 7 ) != 0 );
        continue;
      }
    }

    if ( ch == '<' ) result += "&lt;";
    else if ( ch == '>' ) result += "&gt;";
    else if ( ch == '\n' ) result += "<BR>";
    else if ( ch == '&' ) result += "&amp;";
    else if ( ( ch == 'h' && s.mid( i, 5 ).lower() == "http:" ) ||
	      ( ch == 'f' && s.mid( i, 4 ).lower() == "ftp:" ) ||
	      ( ch == 'm' && s.mid( i, 7 ).lower() == "mailto:" ) )
    {
      QString url;
      uint j = i;
      while ( j < s.length() && url.length() < 255 )
      {
        ushort u = s[j].unicode();
        if ( u <= 32 || u >= 127 ) break;   // URL 取 ASCII 可见字符段
        url += s[j];
        j++;
      }
      while ( url.length() > 0 &&
              url[(int)url.length()-1].isPunct() &&
              url[(int)url.length()-1] != '/' )
      {
        url.truncate( url.length() - 1 );
        j--;
      }
      result += "<A HREF=\"" + url + "\">" + url + "</A>";
      i = j - 1;
    }
    else if ( ch == '@' )
    {
      static const ushort ok[] = { '@', '.', '_', '-', '*', '[', ']', 0 };
      // 前扫：@ 前的 ASCII 邮箱字符（这些字符已按普通文本进了结果串，
      // 后面按长度回退再统一替换为链接）
      int b = (int)i;
      while ( b > 0 )
      {
        ushort u = s[b-1].unicode();
        bool good = ( u >= 'a' && u <= 'z' ) || ( u >= 'A' && u <= 'Z' ) ||
                    ( u >= '0' && u <= '9' );
        for ( int k = 0; ok[k] && !good; k++ ) if ( u == ok[k] ) good = TRUE;
        if ( !good ) break;
        b--;
        if ( (int)i - b >= 255 ) break;
      }
      // 后扫：@ 起的 ASCII 邮箱字符
      int e = (int)i;
      while ( e < (int)s.length() )
      {
        ushort u = s[e].unicode();
        bool good = ( u >= 'a' && u <= 'z' ) || ( u >= 'A' && u <= 'Z' ) ||
                    ( u >= '0' && u <= '9' );
        for ( int k = 0; ok[k] && !good; k++ ) if ( u == ok[k] ) good = TRUE;
        if ( !good ) break;
        e++;
        if ( e - (int)i >= 255 ) break;
      }
      int backLen = (int)i - b;             // 已按普通文本输出的前段长度
      if ( backLen > 0 )
        result.truncate( result.length() - backLen );
      QString addr = s.mid( b, e - b );
      if ( addr.length() > 3 )
        result += "<A HREF=\"mailto:" + addr + "\">" + addr + "</A>";
      else
        result += addr;
      i = e - 1;
    }
    else
      result += ch;
  }

  return result;
}


//-----------------------------------------------------------------------------
void KMReaderWin::printMsg(void)
{
  if (!mMsg) return;
  mViewer->print();
}


//-----------------------------------------------------------------------------
int KMReaderWin::msgPartFromUrl(const char* aUrl)
{
  if (!aUrl || !mMsg || strncmp(aUrl,"part://",7)) return -1;
  return (aUrl ? atoi(aUrl+7) : 0);
}


//-----------------------------------------------------------------------------
void KMReaderWin::resizeEvent(QResizeEvent *)
{
  mViewer->setGeometry(0, 0, width()-16, height()-16);
  mSbHorz->setGeometry(0, height()-16, width()-16, 16);
  mSbVert->setGeometry(width()-16, 0, 16, height()-16);

  mSbHorz->setSteps( 12, mViewer->width() - 12 );
  mSbVert->setSteps( 12, mViewer->height() - 12 );
}


//-----------------------------------------------------------------------------
void KMReaderWin::closeEvent(QCloseEvent *e)
{
  KMReaderWinInherited::closeEvent(e);
  writeConfig();
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotUrlOn(const char* aUrl)
{
  int id;
  KMMessagePart msgPart;

  id = msgPartFromUrl(aUrl);
  if (id <= 0)
  {
    emit statusMsg(aUrl);
  }
  else
  {
    mMsg->bodyPart(id-1, &msgPart);
    emit statusMsg(i18n("Attachment: ") + msgPart.name());
  }
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotUrlOpen(const char* aUrl, int aButton)
{
  int id;

  id = msgPartFromUrl(aUrl);
  if (id > 0)
  {
    // clicked onto an attachment
    mAtmCurrent = id-1;
    slotAtmOpen();
  }
  else emit urlClicked(aUrl, aButton);
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotUrlPopup(const char* aUrl, const QPoint& aPos)
{
  KMMessagePart msgPart;
  int id;
  QPopupMenu *menu;

  id = msgPartFromUrl(aUrl);
  if (id <= 0) emit popupMenu(aUrl, aPos);
  else
  {
    // Attachment popup
    mAtmCurrent = id-1;
    menu = new QPopupMenu();
    menu->insertItem(i18n("Open..."), this, SLOT(slotAtmOpen()));
    menu->insertItem(i18n("View..."), this, SLOT(slotAtmView()));
    menu->insertItem(i18n("Save as..."), this, SLOT(slotAtmSave()));
    //menu->insertItem(i18n("Print..."), this, SLOT(slotAtmPrint()));
    menu->insertItem(i18n("Properties..."), this,
		     SLOT(slotAtmProperties()));
    menu->popup(aPos,0);
  }
}


//-----------------------------------------------------------------------------
void KMReaderWin::atmViewMsg(KMMessagePart* aMsgPart)
{
  KMMessage* msg = new KMMessage;
  KMReaderWin* win = new KMReaderWin;
  assert(aMsgPart!=NULL);

  msg->fromString(aMsgPart->bodyDecoded());
  win->setMsg(msg);
  win->setAutoDelete(TRUE);
  win->show();
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotAtmView()
{
  QString str, pname;
  KMMessagePart msgPart;
  QMultiLineEdit* edt = new QMultiLineEdit;

  mMsg->bodyPart(mAtmCurrent, &msgPart);
  pname = msgPart.name();
  if (pname.isEmpty()) pname=msgPart.contentDescription();
  if (pname.isEmpty()) pname="unnamed";

  if (stricmp(msgPart.typeStr(), "message")==0)
  {
    atmViewMsg(&msgPart);
    return;
  }

  kbp->busy();
  str = msgPart.bodyDecoded();

  edt->setCaption(i18n("View Attachment: ") + pname);
  edt->insertLine(str);
  edt->setReadOnly(TRUE);
  edt->show();

  kbp->idle();
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotAtmOpen()
{
  QString str, pname, fileName;  /* [2026-11-30] 去掉 cmd：打开附件不再经 shell 命令串 */
  KMMessagePart msgPart;
  char* tmpName;
  int old_umask;
  int c;

  mMsg->bodyPart(mAtmCurrent, &msgPart);

  if (stricmp(msgPart.typeStr(), "message")==0)
  {
    atmViewMsg(&msgPart);
    return;
  }

  pname = msgPart.name();
  if (pname.isEmpty()) pname="unnamed";
  tmpName = tempnam(NULL, NULL);
  if (!tmpName)
  {
    tqWarning("%s", i18n("Could not create temporary file"));
    return;
  }
  fileName = tmpName;
  free(tmpName);
  fileName += '-';
  fileName += pname;

  // remove quotes from the filename so that the shell does not get confused
  c = 0;  /* TQt3 迁移 */
  while ((c = fileName.find('"', c)) >= 0)
    fileName.remove(c, 1);

  c = 0;  /* TQt3 迁移 */
  while ((c = fileName.find('\'', c)) >= 0)
    fileName.remove(c, 1);

  kbp->busy();
  str = msgPart.bodyDecoded();
  old_umask = umask(077);
  if (!kStringToFile(str, fileName, TRUE))
    tqWarning(i18n("Could not save temporary file %s"),
	    (const char*)fileName);
  umask(old_umask);
  kbp->idle();
  /* [2026-11-30] 打开附件改为无 shell 的 KProcess 传参（KDE1 Revival 安全/流畅性修复）
   * What : 以参数数组启动 $KDE1_BINDIR/kfmclient1 openURL <临时文件>，后台运行不等待
   * Why  : 原 system("kfmclient1 openURL '<文件>'") 经 /bin/sh 解释——文件名靠上方两处循环
   *        删引号才不至于破坏命令串（含空格的附件名仍会被拆成多个参数）；且 system() 同步
   *        等待子进程，阻塞 GUI 线程。可执行文件取 kde_bindir() 全路径，PATH 不含 /usr/kde1/bin
   *        亦可运行
   * How  : KProcess << 可执行文件 << "openURL" << 文件名；DontCare 模式（析构不杀子进程） */
  {
    KProcess proc;
    proc << (kapp->kde_bindir() + "/kfmclient1").data() << "openURL" << fileName.data();
    proc.start(KProcess::DontCare);
  }
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotAtmSave()
{
  KMMessagePart msgPart;
  QString fileName, str;
  fileName = QDir::currentDirPath();
  fileName.append("/");

  
  mMsg->bodyPart(mAtmCurrent, &msgPart);
  fileName.append(msgPart.name());
  
  fileName = KFileDialog::getSaveFileName(fileName.data(), "*", this);
  if(fileName.isEmpty()) return;

  kbp->busy();
  str = msgPart.bodyDecoded();
  if (!kStringToFile(str, fileName, TRUE))
    tqWarning("%s", i18n("Could not save file"));
  kbp->idle();
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotAtmPrint()
{
  KMMessagePart msgPart;
  mMsg->bodyPart(mAtmCurrent, &msgPart);

  tqWarning("KMReaderWin::slotAtmPrint()\nis not implemented");
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotAtmProperties()
{
  KMMessagePart msgPart;
  KMMsgPartDlg  dlg(0,TRUE);

  kbp->busy();
  mMsg->bodyPart(mAtmCurrent, &msgPart);
  dlg.setMsgPart(&msgPart);
  kbp->idle();

  dlg.exec();
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotScrollVert(int _y)
{
  mSbVert->setValue(_y);
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotScrollHorz(int _x)
{
  mSbHorz->setValue(_x);
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotScrollUp()
{
  mSbVert->setValue(mSbVert->value() - 10);	
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotScrollDown()
{
  mSbVert->setValue(mSbVert->value() + 10);	
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotScrollPrior()
{
  mSbVert->setValue(mSbVert->value() - (int)(height()*0.8));	
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotScrollNext()
{
  mSbVert->setValue(mSbVert->value() + (int)(height()*0.8));	
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotDocumentChanged()
{
  if (mViewer->docHeight() > mViewer->height())
    mSbVert->setRange(0, mViewer->docHeight() - 
		    mViewer->height());
  else
    mSbVert->setRange(0, 0);
  
  if (mViewer->docWidth() > mViewer->width())
    mSbHorz->setRange(0, mViewer->docWidth() - 
		    mViewer->width());
  else
    mSbHorz->setRange(0, 0);
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotTextSelected(bool)
{
  QString temp;

  mViewer->getSelectedText(temp);
  kapp->clipboard()->setText(temp);
}


//-----------------------------------------------------------------------------
QString KMReaderWin::copyText()
{
  QString temp;
  mViewer->getSelectedText(temp);
  return temp;
}


//-----------------------------------------------------------------------------
void KMReaderWin::slotDocumentDone()
{
  // mSbVert->setValue(0);
}


//-----------------------------------------------------------------------------
#include "kmreaderwin.moc"
