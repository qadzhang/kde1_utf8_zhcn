//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11] UTF-16 码元下标访问（TQString::data() 是 UTF-16）

#include <iostream>  /* TQt3 迁移:老 C++ 头改标准头 */
#include <stdlib.h>
#include <qpainter.h>
#include <qpaintd.h>

#include <kfontdialog.h>

#include "ksticker.h"
#include "speeddialog.h"

#include "kspainter.h"

#include <kwm.h>
#include <kapp.h>

KSTicker::KSTicker(QWidget * parent, const char * name, WFlags f)  /*FOLD00*/
: QFrame(parent, name, f)
{

  pHeight = 1;

  pic = new  QPixmap(); // create pic map here, resize it later though.
  //  pic->setBackgroundMode(TransparentMode);

  KConfig *conf = kapp->getConfig();
  conf->setGroup("KSTicker");
  bScrollConstantly = conf->readNumEntry("ScollConst", TRUE);

  bAtEnd = FALSE;

  setFont(QFont("")); /* [2026-08-31] 默认族：原硬编码西文字族无 CJK 字形，中文渲染 tofu */
  // ring = "Hi";
  ring = "";
  SInfo *si = new  SInfo;
  si->length = 0;
  StrInfo.append(si);  
  StrInfo.setAutoDelete(TRUE);
  setMinimumSize(100, 10);
  setFixedHeight((fontMetrics().height()+fontMetrics().descent()*2)*pHeight);
  descent =  fontMetrics().descent();
  onechar = fontMetrics().width("X");

  pic->resize(width() + onechar, height());
  pic->fill(backgroundColor());

  tickStep = 2;
  cOffset = 0;  /* TQt3 迁移 */

  tickRate = 30;

  currentChar = 0;  /* TQt3 迁移 */
  chars = this->width() / onechar;
  StrInfo.setAutoDelete( TRUE );

  popup = new  QPopupMenu();
  /* [KDE1 Revival 2026-12] What：跑马灯右键菜单的四个菜单项改为经翻译目录交付。
   * Why：原来写死英文、没送交翻译，中文界面里这个菜单是英文。
   * When：每次构造跑马灯（ksirc 的跑马灯模式）时。菜单项按 insertItem 返回的标识勾选，
   * 不比较文字，翻译不影响行为 */
  popup->insertItem(i18n("Font..."), this, SLOT(fontSelector()));
  popup->insertItem(i18n("Scroll Rate..."), this, SLOT(scrollRate()));
  iScrollItem = popup->insertItem(i18n("Scroll Constantly"), this, SLOT(scrollConstantly()));
  popup->setItemChecked(iScrollItem, bScrollConstantly);
  popup->insertSeparator();
  popup->insertItem(i18n("Hide..."), this, SIGNAL(doubleClick()));

  display = " ";

  /*
   * Tell KWM to use only minimum decurations
   */
  KWM::setDecoration(winId(), KWM::tinyDecoration);

  /*
   * Setup basic colours and background status info for ticker.
   */
  bold = FALSE;
  underline = FALSE;
  italics = FALSE;
  defbg = backgroundColor();
  deffg = foregroundColor();
  bg = backgroundColor();
  fg = foregroundColor();

}

KSTicker::~KSTicker() /*fold00*/
{
  killTimers();
  delete pic;
}

void KSTicker::show() /*fold00*/
{
  /*
   * Tell KWM to use only minimum decurations
   */
  KWM::setDecoration(winId(), KWM::tinyDecoration);
  QFrame::show();
  if(display.length() != 0)
    startTicker();
  currentChar = display.length() + 1;
  repaint(TRUE);
}

void KSTicker::hide() /*fold00*/
{
  killTimers();
  QFrame::hide();
}

void KSTicker::iconify() /*fold00*/
{
  QFrame::iconify();
  killTimers();
}

void KSTicker::setString(QString str) /*fold00*/
{
  ring.truncate(0);
  ring = str;
  StrInfo.clear();
  SInfo *si = new  SInfo;
  si->length = str.length();
  StrInfo.append(si);
  repaint(TRUE);
  startTicker();
}

void KSTicker::mergeString(QString str) /*FOLD00*/
{
  str.append("~C");
  ring += str;
  SInfo *si = new  SInfo;
  si->length = str.length();
  StrInfo.append(si);
  while((ring.length() > (uint) 2*chars + 10) && 
	((ring.length() - StrInfo.at(0)->length) > (uint) (chars + chars/2)) &&
        (StrInfo.count() > 1)) {
    
    if(currentChar < StrInfo.at(0)->length)
      break;

    currentChar -= StrInfo.at(0)->length;

    ring.remove(0, StrInfo.at(0)->length);
    StrInfo.removeFirst();
  }

  if(bScrollConstantly == FALSE)
    startTicker();

  display = ring.data();

  
}

void KSTicker::timerEvent(QTimerEvent *e) /*FOLD00*/
{
  if((uint)currentChar >= display.length()){
    if(bScrollConstantly == TRUE){
      display = ring.data();
      currentChar = 0;  /* TQt3 迁移 */
    }
    else{
      stopTicker();
      return;
    }
  }
  
  bAtEnd = FALSE;
  static BGMode bgmode = TransparentMode;
  
  bitBlt(pic, -tickStep, 0, pic);
  QPainter p(pic);
  
  cOffset += tickStep;
  if(cOffset >= onechar){      
    // [KDE1 Revival 2026] 控制码解析按 UTF-16 码元取字符。原来写的是
    // char *text = display.data() + currentChar —— 字节偏移（UTF-8）去配 UTF-16 下标，
    // 文本里一出现中文二者就错位，颜色/粗体码会解析到半个字符上，且越界读。
    // TICKCH(k)：当前位置之后第 k 个码元的 Latin-1 值（非 Latin-1 字符与越界均为 0）。
    int dlen = (int)display.length();
#define TICKCH(k) ((currentChar + (k)) < dlen ? display[currentChar + (k)].latin1() : '\0')
    int step = 1; // Used to check if we did anything, and hence
    // catch ~c~c type things. Set to 1 to start loop
    while(((display[currentChar] == '~') || (display[currentChar] == 0x03))
	  && (step > 0)){
      step = 1; // reset in case it's our second, or more loop.
      char buf[3];
      memset(buf, 0, sizeof(char)*3);
      
      if((TICKCH(step) >= '0') &&
	 (TICKCH(step) <= '9')) {
	buf[0] = TICKCH(step);
	step++;
	if((TICKCH(step) >= '0') &&
	   (TICKCH(step) <= '9')) {
	  buf[1] = TICKCH(step);
	  step++;
	}
	int col = atoi(buf);
	if((col >= 0) || (col <= KSPainter::maxcolour)){
	  fg = KSPainter::num2colour[col];
	}
	bg = defbg;
	if(TICKCH(step) == ','){
	  step++;
	  memset(buf, 0, sizeof(char)*3);
	  if((TICKCH(step) >= '0') &&
	     (TICKCH(step) <= '9')) {
	    buf[0] = TICKCH(step);
	    step++;
	    if((TICKCH(step) >= '0') &&
	       (TICKCH(step) <= '9')) {
	      buf[1] = TICKCH(step);
	      step++;
	    }
	    int col = atoi(buf);
	    if((col >= 0) || (col <= KSPainter::maxcolour)){
	      bg = KSPainter::num2colour[col];
	      bgmode = OpaqueMode;
	    }
	  }
	}
	else{
	  bgmode = TransparentMode;
	}
      }
      else{
	switch(TICKCH(step)){
	case 'c':
	  fg = deffg;
	  bg = defbg;
	  step++;
	  break;
	case 'C':
	  fg = deffg;
	  bg = defbg;
	  bold = FALSE;
	  underline = FALSE;
	  italics = FALSE;
	  step++;
	  break;
	case 'b':
	  bold == TRUE ? bold = FALSE : bold = TRUE;
	  step++;
	  break;
	case 'u':
	  underline == TRUE ? underline = FALSE : underline = TRUE;
	  step++;
	  break;
	case 'i':
	  italics == TRUE ? italics = FALSE : italics = TRUE;
	  step++;
	  break;
	case '~':
	  currentChar++; // Move ahead 1, but...
	  step = 0;      // Don't loop on next ~.
	  break;
	default:
	  if(display[currentChar] == 0x03){
	    fg = deffg;
	    bg = defbg;
	  }
	  else
	    step = 0;  /* TQt3 迁移 */
	}
      }
      currentChar += step;
    }
    if((uint)currentChar >= display.length()){ // Bail out if we're
      // at the end of the string.
      return;
    }


    QFont fnt = font();
    fnt.setBold(bold);
    fnt.setUnderline(underline);
    fnt.setItalic(italics);
    p.setFont(fnt);
    
    p.setPen(fg);
    p.setBackgroundColor(bg);
    p.setBackgroundMode(OpaqueMode);
    p.drawText(this->width() - cOffset + onechar, // remove -onechar.
	       this->height() / 4 + p.fontMetrics().height() / 2,
	       display.mid(currentChar, 1),
	       1);
    currentChar++; // Move ahead to next character.
    cOffset -= onechar; // Set offset back one.
  }
#undef TICKCH
  p.end();
  bitBlt(this, 0, descent, pic);
}

void KSTicker::paintEvent( QPaintEvent *) /*fold00*/
{
  if(isVisible() == FALSE)
    return;
  bitBlt(this, 0, descent, pic);
}

void KSTicker::resizeEvent( QResizeEvent *e) /*fold00*/
{
  QFrame::resizeEvent(e);
  onechar = fontMetrics().width("X");
  chars = this->width() / onechar;
  killTimers();
  QPixmap *new_pic = new  QPixmap(width() + onechar, height());
  new_pic->fill(backgroundColor());
  bitBlt(new_pic,
	 new_pic->width() - pic->width(), 0,
	 pic, 0, 0,
	 pic->width(), pic->height(),
	 CopyROP, TRUE);
  delete pic;
  pic = new_pic;
  //  if(ring.length() > (uint) chars)
    startTicker();
}

void KSTicker::closeEvent( QCloseEvent *) /*fold00*/
{
  emit closing();
  killTimers();
  //  delete this;
}

void KSTicker::startTicker() /*FOLD00*/
{
  killTimers();
  startTimer(tickRate);
}

void KSTicker::stopTicker() /*fold00*/
{
  killTimers();
}

void KSTicker::mouseDoubleClickEvent( QMouseEvent * )  /*fold00*/
{
  emit doubleClick();
}

void KSTicker::mousePressEvent( QMouseEvent *e) /*fold00*/
{
  if(e->button() == RightButton){
    popup->popup(this->cursor().pos());
  }
  else{
    QFrame::mousePressEvent(e);
  }
}
void KSTicker::fontSelector() /*fold00*/
{
  KFontDialog *kfd = new  KFontDialog();
  kfd->setFont(font());
  connect(kfd, SIGNAL(fontSelected(const QFont &)),
	  this, SLOT(updateFont(const QFont &)));
  kfd->show();
}

void KSTicker::scrollRate() /*fold00*/
{
  SpeedDialog *sd = new  SpeedDialog(tickRate, tickStep);
  sd->setLimit(5, 200, 1, onechar);
  connect(sd, SIGNAL(stateChange(int, int)),
	  this, SLOT(setSpeed(int, int)));
  sd->show();
}

void KSTicker::scrollConstantly() /*FOLD00*/
{
  bScrollConstantly = !bScrollConstantly;
  popup->setItemChecked(iScrollItem, bScrollConstantly);
  if(bScrollConstantly == TRUE)
    startTicker();
  KConfig *conf = kapp->getConfig();
  conf->setGroup("KSTicker");
  conf->writeEntry("ScollConst", bScrollConstantly);
  conf->sync();
}

void KSTicker::updateFont(const QFont &font){ /*fold00*/
  setFont(font);
  setFixedHeight((fontMetrics().height()+fontMetrics().descent()*2)*pHeight);
  resize(fontMetrics().width("X")*chars, 
	 (fontMetrics().height()+fontMetrics().descent())*pHeight);
}

void KSTicker::setSpeed(int _tickRate, int _tickStep){ /*fold00*/
  tickRate = _tickRate;
  tickStep = _tickStep;
  startTicker();
}

void KSTicker::speed(int *_tickRate, int *_tickStep){ /*fold00*/
  *_tickRate = tickRate;
  *_tickStep = tickStep;
}

void KSTicker::setBackgroundColor ( const QColor &c )  /*fold00*/
{
  QFrame::setBackgroundColor(c);
  pic->fill(c);  
  bitBlt(this, 0,0, pic);
  defbg = backgroundColor();
  bg = backgroundColor();
}

void KSTicker::setPalette ( const QPalette & p ) /*fold00*/
{
  QFrame::setPalette(p);
  
  pic->fill(backgroundColor());
  bitBlt(this, 0,0, pic);
  defbg = backgroundColor();
  bg = backgroundColor();
  deffg = p.normal().text();
  fg = p.normal().text();
}

#include "ksticker.moc"
