// kpanel. Part of the KDE project.
//
// Copyright (C) 1996,97 Matthias Ettrich
//

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   [2026-08-29] myTaskButton::drawButtonLabel 绕开 KCharsetConverter：
//   变换字体在矩形绘制路径丢字形回退致任务栏中文方块（详见函数内注释）
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)

#include <stdio.h>
#include <unistd.h>
#include <time.h>

#include "kpanel.h"
#include "kfm.h"

#include <kcharsets.h>

#include <qapp.h>
#include <qmsgbox.h>
#include <qdrawutl.h>
#include <qpmcache.h>
#include <qmenudta.h>
#include <qkeycode.h>
#include <qbitmap.h>
#include <qstring.h>

int myPopupMenu::keyStatus = 0;

/////////////////////////////////////////////////////////////////////////////
bool myPopupMenu::x11Event( XEvent * xe)
{
  if (xe->type == UnmapNotify)
    if (parentMenu)
      parentMenu->deactivated(id);

  return QPopupMenu::x11Event(xe);
}

/////////////////////////////////////////////////////////////////////////////
void myPopupMenu::mousePressEvent ( QMouseEvent *e )
{
  myPopupMenu::keyStatus = e->state();
  QPopupMenu::mousePressEvent(e);
}

/////////////////////////////////////////////////////////////////////////////
int myPopupMenu::entryHeight()
{
  return itemHeight(0);  // TQt3 迁移：QPopupMenu 的 cellHeight→itemHeight
}

/////////////////////////////////////////////////////////////////////////////
int myPopupMenu::maxEntriesOnScreen()
{
  QWidget *desktop = QApplication::desktop();
  int sh = desktop->height();			// screen height

  int entryh = entryHeight();

  return sh / entryh;

}

//////////////////////////////////////////////////////////////////////////////

myPopupMenu::myPopupMenu( QWidget *parent, const char *name )
  : QPopupMenu( parent, name ), id(-1), parentMenu(NULL) {
    setMouseTracking(true);
}

myPopupMenu::myPopupMenu( PFileMenu* _parentMenu )
  : QPopupMenu( 0, 0 ), id(-1), parentMenu(_parentMenu) {
    setMouseTracking(true);
}

int myPopupMenu::height(){
//   if (badSize){
//     QPoint p = pos();
//     move(-1000,-1000);
//     show();
//     hide();
//     move(p);
//   }
  return QPopupMenu::height();
}
int myPopupMenu::width(){
//   if (badSize){
//     QPoint p = pos();
//     move(-1000,-1000);
//     show();
//     hide();
//     move(p);
//   }
  return QPopupMenu::width();
}


myPushButton::myPushButton(QWidget *parent, const char* name)
  : QPushButton( parent, name ){
    setMouseTracking(true);
    setFocusPolicy(NoFocus);
    flat = True;
    never_flat = False;
    flat_means_down = False;
    draw_down = False;
    swallowed_window = None;
    last_button = 0;
}

myPushButton::~myPushButton () {
  if (most_recent_pressed == this)
    most_recent_pressed = 0;
}

myPushButton* myPushButton::most_recent_pressed = 0;

void myPushButton::enterEvent( QEvent * ){
  if (!flat)
    return;
  flat = False;
  if (!never_flat){
    repaint();
  }
}

void myPushButton::leaveEvent( QEvent * ){
  if (flat)
    return;
  flat = True;
  if (!never_flat)
    repaint();
}

void myPushButton::paint(QPainter *painter){
  draw_down = (isDown() || (isOn()) && (never_flat || !flat));
  if (flat_means_down && !never_flat && flat)
    draw_down = true;
	
  drawButtonLabel(painter);

  if (draw_down ) {
    if ( style().inherits("TQWindowsStyle") )
      qDrawWinButton( painter, 0, 0, width(),
		      height(), colorGroup(), true );
    else
	  qDrawShadePanel( painter, 0, 0, width(),
	  	       height(), colorGroup(), true, 2, 0L );
  }
  else if (!flat || never_flat) {
    if ( style().inherits("TQWindowsStyle") )
      qDrawWinButton( painter, 0, 0, width(), height(),
		      colorGroup(), false );
    else {
      qDrawShadePanel( painter, 0, 0, width(), height(),
		       colorGroup(), false, 2, 0L );
//       painter->setPen(black);
//       painter->drawRect(0,0,width(),height());
    }
  }

}

void myPushButton::drawButtonLabel(QPainter *painter){
  if ( pixmap() ) {
    int dx = ( width() - pixmap()->width() ) / 2;
    int dy = ( height() - pixmap()->height() ) / 2;
    if ( draw_down && style().inherits("TQWindowsStyle") ) {
      dx++;
      dy++;
    }
    painter->drawPixmap( dx, dy, *pixmap() );
  }
}


void myPushButton::mousePressEvent( QMouseEvent *e){
  if ( isDown())
    return;

  bool hit = hitButton( e->pos() );
  if ( hit ){
    most_recent_pressed = this;
    last_button = e->button();
    setDown( true );
    if (style().inherits("TQWindowsStyle") && swallowed_window != None)
      XMoveWindow(qt_xdisplay(), swallowed_window, 4, 4);
    repaint( false );
    emit pressed();
  }
}

void myPushButton::mouseReleaseEvent( QMouseEvent *e){
  if ( !isDown() ){
    last_button = 0;
    releaseMouse();
    return;
  }
  bool hit = hitButton( e->pos() );
  if (style().inherits("TQWindowsStyle") && swallowed_window != None)
    XMoveWindow(qt_xdisplay(), swallowed_window, 3, 3);
  setDown( false );
  if ( hit ){
    if ( isToggleButton() )
      setOn( !isOn() );
    repaint( false );
    if ( isToggleButton() )
      emit toggled( isOn() );
    emit released();
    emit clicked();
  }
  else {
    repaint();
    emit released();
  }
  last_button = 0;
  releaseMouse();
}

void myPushButton::mouseMoveEvent( QMouseEvent *e ){

  if (!last_button)
    return;

  if ( !(e->state() & LeftButton) &&
       !(e->state() & MidButton) &&
       !(e->state() & RightButton))
    return;

  bool hit = hitButton( e->pos() );
  if ( hit ) {
    if ( !isDown() ) {
      setDown(true);
      if (style().inherits("TQWindowsStyle") && swallowed_window != None)
	XMoveWindow(qt_xdisplay(), swallowed_window, 4, 4);
      repaint(false);
      emit pressed();
    }
  } else {
    if ( isDown() ) {
      setDown(false);
      if (style().inherits("TQWindowsStyle") && swallowed_window != None)
	XMoveWindow(qt_xdisplay(), swallowed_window, 3, 3);
      repaint();
      emit released();
    }
  }
}

myTaskButton* myTaskButton::active = 0;

myTaskButton::myTaskButton(QWidget *parent, const char* name)
  :myPushButton(parent, name){
    win = None;
    virtual_desktop = 1;
    never_flat = True;
    flat_means_down = True;
    k1_peer = 0;          /* [KDE1 Revival 2026] 镜像/活动态/icon_only 的初值（见 kpanel.h 类前注释） */
    k1_active = false;
    k1_icon_only = false;
}

myTaskButton::~myTaskButton () {
  if (active == this)
    active = 0;
  /* [KDE1 Revival 2026] 先走的一方摘掉对方的回指，避免镜像按钮悬垂；若自己是活动态而镜像还在
   * （正常流程两者总是一起删，这里只是防御），让镜像一并退出活动态 */
  if (k1_peer){
    myTaskButton* peer = k1_peer;
    k1_peer = 0;
    peer->k1_peer = 0;
    if (k1_active && peer->k1_active)
      peer->setActive(false);
  }
}

bool myTaskButton::isActive() const
{
   return k1_active;    /* [KDE1 Revival 2026] 原为 this == active——镜像按钮也要能报出活动态 */
}

/* ┌─ [KDE1 Revival 2026] 活动态外观落到单个按钮上
// │  What : 置 k1_active；活动态 never_flat=false（按钮保持凸起、按下态由 flat 决定），非活动态 never_flat=true；
// │        flat 按指针是否在按钮内；repaint
// │  Why  : 原 setActive 的两段外观代码抽成一处，供自身与镜像复用（见类前注释）
// │  How  : 伪代码：k1_active = value → never_flat = !value → flat = !rect.contains(指针) → repaint */
void myTaskButton::k1_setActiveVisual(bool value){
  k1_active = value;
  never_flat = !value;
  flat = !(rect().contains(mapFromGlobal(QCursor::pos()), true));
  repaint();
}

/* ┌─ [KDE1 Revival 2026] setActive：活动态同步到镜像按钮
// │  What : 置活动（true）：记静态 active、让上一个活动按钮（连同其镜像）退出活动、再把自身与镜像置为活动；
// │        置非活动（false）：自身与镜像一起退出活动
// │  Why  : 同一个窗口在独立任务栏与主面板任务条各有一个按钮，活动窗口必须在两处同时高亮。
// │        静态 active 仍只记「主」按钮（setNoActive 靠它找到要回落的那个），调用方只对独立任务栏的
// │        按钮调 setActive，镜像的亮灭全由这里同步——所以 k1_peer 不能被再次 setActive（否则会把自己
// │        的镜像当「上一个活动按钮」来回翻转）
// │  Who  : kPanel::windowActivate（主按钮）、myTaskButton::setNoActive、析构
// │  When : kwm 的 windowActivate 信号；按钮增删
// │  How  : 伪代码：若 value：tmp = active；active = this；tmp 非空且不是自己 → tmp->setActive(false)
// │            → 自身 k1_setActiveVisual(true)；镜像存在 → 镜像 k1_setActiveVisual(true)
// │          否则：自身 k1_setActiveVisual(false)；镜像存在 → 镜像 k1_setActiveVisual(false) */
void myTaskButton::setActive(bool value){
  if (value){
    myTaskButton* tmp = active;
    active = this;
    if (tmp && tmp != this)
      tmp->setActive(false);
    k1_setActiveVisual(true);
    if (k1_peer)
      k1_peer->k1_setActiveVisual(true);
  }
  else {
    k1_setActiveVisual(false);
    if (k1_peer)
      k1_peer->k1_setActiveVisual(false);
  }
}


void myTaskButton::setNoActive()
{
  myTaskButton* buttontolower = active;
  active = 0;
  if (buttontolower!=0)
    buttontolower->setActive(FALSE);   /* [KDE1 Revival 2026] 连带其镜像一起退出活动态 */
}

void myTaskButton::setText(const char* arg){
  if (s != arg){
    s = arg;
    QToolTip::add(this, s);
    repaint();
  }
}

void myTaskButton::drawButtonLabel( QPainter *painter ){
  /* [KDE1 Revival 2026] 活动态改看每个按钮自己的 k1_active（原为 this == active，镜像按钮画不出高亮） */
  if (k1_active){
    if (QApplication::style().inherits("TQWindowsStyle"))
      painter->fillRect(rect(), QBrush( white, Dense4Pattern ));
    else
      painter->fillRect(rect(), QBrush( colorGroup().mid(), Dense4Pattern ));
  }

  if ( pixmap() ) {
    /* [KDE1 Revival 2026] k1_icon_only（竖直面板 / 收窄到下限）：图标在整个按钮里居中，下方不画标题 */
    int dx = k1_icon_only ? ( width() - pixmap()->width() ) / 2
                          : ( 32 - pixmap()->width() ) / 2;
    int dy = ( height() - pixmap()->height() ) / 2;
    if ( draw_down && style().inherits("TQWindowsStyle") ) {
      dx++;
      dy++;
    }
    painter->drawPixmap( dx, dy, *pixmap() );
  }
  painter->setPen(colorGroup().text());
  if (!s.isNull() && !k1_icon_only){   /* [KDE1 Revival 2026] icon_only 不画标题（工具提示仍给完整标题） */
    const QFont origFont = painter->font();

    // ┌─ [KDE1 Revival 2026] 任务栏中文方块修复：绕开 KCharsetConverter
    // │  What : 按钮文字直接用原字体与原字符串绘制，不再经
    // │        KCharsetConverter 的 convert()/font() 变换
    // │  Why  : 转换器的 font() 会按 1999 字符集语义变换字体族——变换
    // │        后的字体在矩形 drawText 排版路径上丢掉 Xft 字形回退，
    // │        中文整字变方块（实测"文本编辑器"→5 个□，ASCII 正常；
    // │        K 菜单项走原字体的同一矩形绘制路径，中文完好）。
    // │        UTF-8 全局策略下（kcharsetsdata 已改 NoConversion
    // │        透传），本转换对本字符串本就是恒等变换，仅字体被
    // │        错误改写，绕开即恢复。
    // │  How  ：s2 = s 原样；省略宽度截断循环的字体切换（截断按
    // │        TQString 字符边界，UTF-8 安全）
    // └──────────────────────────────────────────────────────────────────┘
    QString s2 = s;

    if (painter->fontMetrics().width(s2) > width()-32){
      while (s2.length()>0 &&
	     painter->fontMetrics().width(s2) > width()-32-painter->fontMetrics().width("...")){
	s2.truncate(s2.length()-1);  // TQt3 迁移
      }
      s2.append("...");
    }
    if ( draw_down && style().inherits("TQWindowsStyle") )
      painter->drawText( 33, 1, width()-31, height()+1, AlignLeft|AlignVCenter, s2);
    else
      painter->drawText( 32, 0, width()-32, height(), AlignLeft|AlignVCenter, s2);

    painter->setFont(origFont);
  }
}


void execute(const char* cmd){
  KShellProcess proc;
  proc << cmd;
  proc.start(KShellProcess::DontCare);
}


void myToolTip::maybeTip(const QPoint &){
  tip(parentWidget()->rect(), text.data());
}


void myToolTip::setText(const QString &s){
  text = s;
}


void kPanel::init_popup(QPopupMenu* popup){
  popup->installEventFilter( this );

//   popup->move(-1000, -1000);
//   popup->show();
//   popup->hide();
}

void kPanel::generateWindowlist(QPopupMenu* p){
  Window *w;
  int i = 0;
  int nw = kwmmapp->windows.count();
  p->clear();
  if (callbacklist)
    delete [] callbacklist;
  callbacklist = new Window[nw];
  for (w = kwmmapp->windows.first(); w; w = kwmmapp->windows.next())
    callbacklist[i++]=*w;
  int d = 1;
  int nd = KWM::numberOfDesktops();
  int cd = KWM::currentDesktop();
  Window active_window = KWM::activeWindow();
  if (nd>1){
    for (d=1; d<=nd; d++){
      p->insertItem(QString("&")+KWM::getDesktopName(d), 1000+d);
      if (!active_window && d == cd)
	p->setItemChecked(1000+d, true);
      for (i=0; i<nw;i++){
	if (
	    (KWM::desktop(callbacklist[i]) == d
	     && !KWM::isSticky(callbacklist[i])
	     )
	    ||
	    (d == cd && KWM::isSticky(callbacklist[i]))
	    ){
	    QPixmap pm = KWM::miniIcon(callbacklist[i], 16, 16);
	    p->insertItem(pm.isNull()?defaultPixmap:pm,
			  QString("   ")+KWM::titleWithState(callbacklist[i]),i);
	  if (callbacklist[i] == active_window)
	    p->setItemChecked(i, true);
	}
      }
      if (d < nd)
	p->insertSeparator();
    }
  }
  else {
    for (i=0; i<nw;i++){
      if (
	  (KWM::desktop(callbacklist[i]) == d
	   && !KWM::isSticky(callbacklist[i])
	   )
	  ||
	  (d == cd && KWM::isSticky(callbacklist[i]))
	  ){
	    QPixmap pm = KWM::miniIcon(callbacklist[i], 16, 16);
	    p->insertItem(pm.isNull()?defaultPixmap:pm,
			  KWM::titleWithState(callbacklist[i]),i);
	    if (callbacklist[i] == active_window)
		p->setItemChecked(i, true);
      }
    }
  }
}


void kPanel::windowlistActivated(int item){
  if (item>1000){
    KWM::switchToDesktop(item-1000);
  }
  else {
    Window w = callbacklist[item];
    delete [] callbacklist;
    callbacklist = 0L;
    KWM::activate(w);
  }
}



int kPanel::show_popup(QPopupMenu* popup, QWidget* button, bool isTaskButton){
  int xp;
  int yp;

  if (popup == windowlist)
    generateWindowlist(windowlist);

  /* [KDE1 Revival 2026] 僵尸菜单根治：原 Qt1 流程"预 show 在
   * (-1000,-1000) 量尺寸 → move 到目标位 → exec()"。TQt3 的
   * QPopupMenu::popup() 开头即 `if (isVisible()) return;`——预显示
   * 过的菜单不会再建立指针/键盘抓取，exec() 的事件循环随即空转退出：
   * 菜单留屏、点击外部/Escape 全部无效（用户实测"开始菜单不消失"）。
   * 改为 TQt3 正规入口 exec(QPoint)：一次性完成布局/显示/抓取/模态
   * 循环/外部点击关闭。尺寸经 sizeHint() 获取，无需预映射。 */
  int pw = popup->sizeHint().width();
  int ph = popup->sizeHint().height();

  if (!isTaskButton){
    if (orientation == vertical){
      yp = button->mapToGlobal(QPoint(0,0)).y();
      if (position == top_left)
	xp = button->mapToGlobal(QPoint(0,0)).x() + button->width();
      else
	xp = button->mapToGlobal(QPoint(0,0)).x() - pw;
    }
    else {
      xp = button->mapToGlobal(QPoint(0,0)).x();
      if (position == top_left)
	yp = button->mapToGlobal(QPoint(0,0)).y() + button->height();
      else
	yp = button->mapToGlobal(QPoint(0,0)).y() - ph;
    }
    /* [KDE1 Revival 2026] 屏幕真值钳位（见 kpanel.h kpanel_screen_size） */
    int screen_w, screen_h;
    kpanel_screen_size( &screen_w, &screen_h );
    if (yp + ph > screen_h)
      yp = button->y()+button->height()-ph;
    if (yp < 0)
      yp = screen_h-ph+button->height();
  }
  else {
    /* ┌─ [KDE1 Revival 2026] 主面板任务条里的任务按钮（直接挂在面板上，父窗口即面板）：操作菜单按面板的
    // │  朝向与贴边弹出——水平面板在按钮上/下方、竖直面板在按钮左/右，与面板上其它按钮的菜单同向。
    // │  Why  : 下方的 1999 年分支只按独立任务栏的 taskbar_position 摆放；面板任务条的按钮若沿用它，
    // │        任务栏在顶端而面板在底部时菜单会弹到屏幕之外
    // │  How  : 伪代码：竖直 → 面板贴左：菜单在按钮右侧，贴右：左侧；水平 → 面板贴顶：按钮下方，贴底：上方 */
    if (button->parentWidget() == this){
      if (orientation == vertical){
        yp = button->mapToGlobal(QPoint(0,0)).y();
        xp = position == top_left ? button->mapToGlobal(QPoint(0,0)).x() + button->width()
                                  : button->mapToGlobal(QPoint(0,0)).x() - pw;
      }
      else {
        xp = button->mapToGlobal(QPoint(0,0)).x();
        yp = position == top_left ? button->mapToGlobal(QPoint(0,0)).y() + button->height()
                                  : button->mapToGlobal(QPoint(0,0)).y() - ph;
      }
    }
    else if (taskbar_position == taskbar_top_left){
      xp = button->mapToGlobal(QPoint(0,0)).x() + button->width();
      yp = button->mapToGlobal(QPoint(0,0)).y();
    }
    else {
      xp = button->mapToGlobal(QPoint(0,0)).x();
      if (taskbar_position == top)
	yp = button->mapToGlobal(QPoint(0,0)).y() + button->height();
      else
	yp = button->mapToGlobal(QPoint(0,0)).y() - ph;
    }
  }

  int v = popup->exec( QPoint(xp, yp) );
  QEvent ev(Event_Leave);
  QMouseEvent mev (Event_MouseButtonRelease,
		   QCursor::pos(), LeftButton, LeftButton);
  QApplication::sendEvent(button, &ev);
  QApplication::sendEvent(button, &mev);
  return v;
}

void kPanel::set_button_text(QButton* button, const char* s){
  // To avoid killing performance, assume that the supported charset of the
  // font doesn't change (usually holds true).
  static KCharsetConverter *converter = new KCharsetConverter(klocale->charset());
  const KCharsetConversionResult conversion = converter->convert(s);
  const QString converted = (const char*)conversion;

  /* ┌─ [KDE1 Revival 2026] 桌面按钮的字号贴合按钮
   * │  What : 字体族沿用转换器给出的（配置了可用的 DesktopButtonFont 就是它，否则是面板缺省族），
   * │        像素字号取按钮高度放得下的最大值（高度 − 6，上下各留 3 像素——中日韩字体的字框几乎占满
   * │        整个 em，再大「二」「三」的下画就贴到按钮边框上）；非 ASCII 的名字（中日韩文字）用粗体；
   * │        文字比按钮宽时逐像素收缩到放得下（下限 8 像素）
   * │  Why  : 按钮只有 22 像素高（两行桌面各占面板一半），而字一直沿用面板缺省字体的字号——
   * │        中文桌面名「一 二 三」在 22 像素的格子里只有十几像素见方、笔画只有一像素粗，
   * │        「一」看上去就是一条线，认不出是哪个数字（用户真机报障 2026-11-29「按钮上的汉字太小」）。
   * │        按钮高度是面板布局定死的，能做的是把字撑到格子放得下的极限，并给笔画细的汉字加粗；
   * │        按宽度收缩保证长名字（英文 "Desktop 1" 之类）不被截断。
   * │  Who  : 桌面按钮（desktopbar 里的 QButton）；kwmDesktopNameChange / 布局后重设文字时都走这里
   * │  When : 每次给桌面按钮设文字
   * │  Where: kpanel tools.C
   * │  How  : 伪代码：f = 转换器字体(按钮当前字体) → px = max(8, 按钮高 − 6) → f.setPixelSize(px)
   * │        → 名字里有码位 > 0x7F 的字符 → f.setWeight(粗体)
   * │        → 只要 px > 8 且 文字宽 > 按钮宽 − 6：px−1、重设、重量 → button->setFont(f)
   * └──────────────────────────────────────────────────────────────────────────── */
  QFont k1_font = conversion.font(button->font());
  int k1_px = button->height() - 6;
  if (k1_px < 8)
    k1_px = 8;
  k1_font.setPixelSize(k1_px);
  for (unsigned k1_i = 0; k1_i < converted.length(); k1_i++) {
    if (converted.at(k1_i).unicode() > 0x7F) {
      k1_font.setWeight(TQFont::Bold);
      break;
    }
  }
  QFontMetrics k1_fm(k1_font);
  while (k1_px > 8 && k1_fm.width(converted) > button->width() - 6) {
    k1_px--;
    k1_font.setPixelSize(k1_px);
    k1_fm = QFontMetrics(k1_font);
  }
  button->setFont(k1_font);

  QToolTip::add(button, converted);
  QPixmap pm(button->width(), button->height());
  pm.fill(button->backgroundColor());

  QPainter p;
  /* ┌─ [KDE1 Revival 2026] 文字按「实际墨迹」纵向居中
   * │  What : 用字体度量给出的墨迹包围盒（boundingRect）算基线，让墨迹在按钮里上下居中；左边距 3 像素
   * │  Why  : 上游按行框（ascent + descent）居中。拉丁字体的行框约 1.2 em，字在中间；中日韩字体的行框
   * │        约 1.45 em 而字只占中间 1 em——按行框居中会把汉字整体压向底边，「二」的下画离按钮的
   * │        黑色边框只剩 1 像素（沙箱 :95 像素图实测）。改按墨迹居中后「一」「二」「三」上下留白对称。
   * │  How  : 伪代码：br = fm.boundingRect(文字)（相对基线的墨迹框，top 为负）→
   * │        基线 b = (按钮高 − br 高) / 2 − br.top()；起笔 a = 3 − br.left()
   * └──────────────────────────────────────────────────────────────────────────── */
  QFontMetrics k1_fm_draw(button->font());
  QRect k1_ink = k1_fm_draw.boundingRect(converted);
  int a = 3 - k1_ink.left();
  int b = (pm.height() - k1_ink.height())/2 - k1_ink.top();

  p.begin( &pm );
  p.setFont(button->font());
  p.setPen(colorGroup().text());
  p.drawText(a,b,converted);
  p.end();
  QBitmap bm(pm.width(), pm.height());
  bm.fill( color0 );
  p.begin(&bm);
  p.setFont(button->font());
  p.drawText(a,b,converted);
  p.end();
  pm.setMask(bm);
  button->setPixmap(pm);
}

QPixmap kPanel::create_arrow_pixmap(QPixmap pm){
  QColorGroup colgrp = QColorGroup( colorGroup().text(),
				    backgroundColor(),
				    white, black, black,
  				    black, white );
  QColorGroup colgrp2 = QColorGroup( color1, color0, color1, color1, color1,
 				     color1, color1 );

  QPixmap pm2 = QPixmap(box_width, box_height);
  QBitmap bm = QBitmap(box_width, box_height);
  bm.fill(color0);
  pm2.setMask(bm);

  QPainter p;
  QPainter p2;

  pm2.fill( backgroundColor() );
	  	
  p.begin( &pm2 );

  p2.begin( pm2.mask());
	
  if (!pm.isNull()){
    p.drawPixmap( (pm2.width()-pm.width())/2,
		  (pm2.height()-pm.height())/2,
		  pm, 0, 0, pm.width(), pm.height());
    if (pm.mask())
      p2.drawPixmap( (pm2.width()-pm.mask()->width())/2,
		     (pm2.height()-pm.mask()->height())/2,
		     *(pm.mask()), 0, 0, pm.mask()->width(), pm.mask()->height());
  }

  if (orientation == horizontal){
    if (position == top_left){
      qDrawArrow( &p, DownArrow, WindowsStyle, false,
		  box_width-6, box_height-5, 0, 0, colgrp, true )  /* TQt3 迁移：补 enabled 尾参 */;
      qDrawArrow( &p2, DownArrow, WindowsStyle, false,
 		  box_width-6, box_height-5, 0, 0, colgrp2, true )  /* TQt3 迁移：补 enabled 尾参 */;
    }
    else{
      qDrawArrow( &p, UpArrow, WindowsStyle, false,
		  box_width-6, 4, 0, 0, colgrp, true )  /* TQt3 迁移：补 enabled 尾参 */;
      qDrawArrow( &p2, UpArrow, WindowsStyle, false,
		  box_width-6, 4, 0, 0, colgrp2, true )  /* TQt3 迁移：补 enabled 尾参 */;
    }
  }
  else{ // position == vertical
    if (position == top_left){
      qDrawArrow( &p, RightArrow, WindowsStyle, false,
		  box_width-5, box_height-6, 0, 0, colgrp, true )  /* TQt3 迁移：补 enabled */;
      qDrawArrow( &p2, RightArrow, WindowsStyle, false,
 		  box_width-5, box_height-6, 0, 0, colgrp2, true );  /* TQt3 迁移 */
    }
    else{
      qDrawArrow( &p, LeftArrow, WindowsStyle, false,
		  5, box_height-6, 0, 0, colgrp, true );  /* TQt3 迁移 */
      qDrawArrow( &p2, LeftArrow, WindowsStyle, false,
		  5, box_height-6, 0, 0, colgrp2, true );  /* TQt3 迁移 */
    }
  }
  p.end();
  p2.end();
  return pm2;
}


void kPanel::arrow_on_pixmap(QPixmap* pm, ArrowType rt){
  QColorGroup colgrp = QColorGroup( colorGroup().text(),
				    backgroundColor(),
				    white, black, black,
				    black, white );
  QColorGroup colgrp2 = QColorGroup( color1, color0, color1, color1, color1,
				     color1, color1 );
  QPainter paint;
  QPainter paint2;
  paint.begin(pm);
  paint2.begin(pm->mask());
  qDrawArrow( &paint, rt, WindowsStyle, false,
	      pm->width()/2, pm->height()/2,
	      0, 0,
	      colgrp, true );  /* TQt3 迁移 */
  qDrawArrow( &paint2, rt, WindowsStyle, false,
	      pm->width()/2, pm->height()/2,
	      0, 0,
	      colgrp2, true );  /* TQt3 迁移 */
  paint.end();
  paint2.end();
}


QPixmap kPanel::load_pixmap(const char* name, bool is_folder){
  QPixmap pm;
  pm.resize(0,0);
  if (!name || name[0]=='\0')
    name = is_folder?"folder.xpm":"exec.xpm";

  if (box_width-10 > 16 || box_height-10 > 16){
    pm =  kapp->getIconLoader()
      ->loadApplicationIcon(name, box_width-4, box_height-4);
    if (pm.isNull())
      pm = kapp->getIconLoader()
	->loadApplicationIcon(is_folder?"folder.xpm":"exec.xpm",
			      box_width-4, box_height-4);
  }
  else {
    pm =  kapp->getIconLoader()
      ->loadApplicationMiniIcon(name, box_width-4, box_height-4);
    if (pm.isNull())
      pm = kapp->getIconLoader()
	->loadApplicationMiniIcon(is_folder?"folder.xpm":"exec.xpm",
				  box_width-4, box_height-4);
  }
  return pm;
}


void kPanel::set_label_date(){

  struct tm *loctime;
  char dayline[256];
  char timeline[256];
  char dateline[256];
  time_t curtime;

  curtime=time(0);

  if( clockBeats )
    loctime=gmtime(&curtime);
  else
    loctime=localtime(&curtime);

  strftime(dayline,256,"%a\n",loctime);

  if (clockBeats) {
    long iTime = (((loctime->tm_hour*3600 + loctime->tm_min*60 + loctime->tm_sec)+3600)*1000)/86400;

    if( iTime >= 1000 )
      iTime -= 1000;
    else if( iTime < 0 )
      iTime += 1000;

    sprintf(timeline,"@%.3d", (int)iTime );
  }
  else if( clockAmPm )
    strftime(timeline,256,"%I:%M%p",loctime);
  else
    strftime(timeline,256,"%H:%M",loctime);

  strftime(dateline,256,i18n("\n%b %d"),loctime);

  date_tip->setText(QString(dayline)+QString(timeline)+QString(dateline));

  // ┌─ [KDE1 Revival 2026] 时钟固定单行显示（根治日期行挤压/乱码）
  // │  What : 面板时钟 label_date 只显示时间一行；星期+日期保留在悬停
  // │        提示（date_tip）中完整展示
  // │  Why  : 1999 年原版按 label 高度在 1/2/3 行文本间切换（星期\时间\
  // │        日期），但 setText 后 QLabel 几何不随文本增长——首分钟后
  // │        切到多行文本时第二/三行被固定高度裁切，中文日期被压成一
  // │        条黑线，叠加乱码字体族（DateFont 固化 "`@"）即用户真机
  // │        报障"时间显示一开始乱码"（2026-09-20）。多行显示的正确性
  // │        依赖 label 高度、字体度量、面板高度三者联动，在 TQt3+
  // │        fontconfig 栈上永不可靠；单行+悬停是信息等价且确定性的收敛
  // │  Who  : kpanel 时钟（label_date），悬停提示 myToolTip（date_tip）
  // │  When : 每次 set_label_date（构造期 + 每分钟/每 Beat 跳变）
  // │  Where: tools.C 本函数；提示文本构造保持原样不变
  // │  How  : ① strftime 三段照旧生成星期/时间/日期 → ② date_tip 仍是
  // │        三行全文 → ③ label_date 只 setText(timeline) 单行
  // │        → ④ 背景纹理逻辑保持不变
  label_date->setText(timeline);

  if ( !mBackTexture.isNull() )
    label_date->setBackgroundPixmap( mBackTexture );
}

void kPanel::add_windowlist(){
  if (has_windowlist_button) {
    for (int i = 0; i < nbuttons; i++)
      if (entries[i].popup == windowlist) {
	delete_button(entries[i].button);
	break;
      }
  }
  else
    addButtonInternal(0, -1, -1, "windowlist");

  has_windowlist_button = !has_windowlist_button;
  panel_popup->setItemChecked(add_windowlist_entry, has_windowlist_button);
  writeOutConfiguration();
}

// --sven: kdisknav button start --
void kPanel::add_kdisknav(){
  if (has_kdisknav_button) {
    for (int i = 0; i < nbuttons; i++)
      if (entries[i].popup == kdisknav) {
	delete_button(entries[i].button);
	break;
      }
  }
  else
    addButtonInternal(0, -1, -1, "kdisknav");

  has_kdisknav_button = !has_kdisknav_button;
  panel_popup->setItemChecked(add_disknav_entry, has_kdisknav_button);
  writeOutConfiguration();
}
// --sven: kdisknav button end --

void kPanel::ask_logout(){
  KWM::logout();
}


void kPanel::call_klock(){
  execute("klock");
}

 void kPanel::call_help(){
  execute("kdehelp");
}


void kPanel::showToolTip(QString s){
  if (menu_tool_tips_disabled)
    return;
  if (menu_tool_tips == -1)
    return;

  //if (s.isEmpty())
  //   s = klocale->translate("No comment available");

  if (s.length() > 60){
    QString s2 = "";
    int w = 0;
    unsigned int i = 0;
    for (i=0; i<s.length(); i++){
      if (w > 55 && s.mid(i,1) == " "){
        s2.append("\n");
        w = -1;
      }
      else {
        s2.append(s.mid(i,1));
      }
      w++;
    }
    s = "";
    s.append(s2);
  }


  tipSleepTimer->start(4000, true);

  if (s != "" && !s.isEmpty()) {
    int t = menu_tool_tips;

    if (!info_label_is_sleeping && t > 0)
      t = 100;

    info_label->hide();
    info_label->setText(s);
    info_label->adjustSize();
    info_label->move(QCursor::pos().x()+6, QCursor::pos().y()+16);
    if (t>=0){
      tipTimer->start(t, true);
    }
  }
  else{
    info_label->hide();
    tipTimer->stop();
    info_label->setText("");
  }

}

void kPanel::addButton(PMenuItem* pmi)
{
  QString s = pmi->getSaveName();
  s.remove(0,1);
  PMenuItem* pmi2 = pmenu->searchItem(s);

  addButtonInternal(pmi2);
  writeOutConfiguration();
}



void kPanel::delete_button(QWidget* button){
  int i,tmp_width,tmp_height;

  tmp_width  = button->width();
  tmp_height = button->height();

  for (i=0; i<nbuttons && entries[i].button!=button; i++);
  if (i<nbuttons && button){
    if (entries[i].drop_zone)
      delete entries[i].drop_zone;
    if (entries[i].swallowed)
      KWM::close(entries[i].swallowed);
    nbuttons--;
    for (;i<nbuttons;i++){
       entries[i] = entries[i+1];
       if (orientation == vertical)
          entries[i].button->move(entries[i].button->x(), entries[i].button->y() - tmp_height );
       else
          entries[i].button->move(entries[i].button->x() - tmp_width, entries[i].button->y());
    }
    delete button;

    if (kde_button == button)
      kde_button = 0;
  }
}

/* [KDE1 Revival 2026] 屏幕真实尺寸——实现（5W1H 见 kpanel.h 声明处）
 * How  : XGetGeometry 直查根窗；查询失败（理论上仅根窗已销毁时）
 *        才回退 desktop() 缓存，保证任何路径都有可用尺寸 */
void kpanel_screen_size( int *w, int *h )
{
    Window root_ret;
    int x_ret, y_ret;
    unsigned int rw, rh, border, depth;
    if ( XGetGeometry( qt_xdisplay(), qt_xrootwin(), &root_ret,
		       &x_ret, &y_ret, &rw, &rh, &border, &depth ) ) {
	*w = (int) rw;
	*h = (int) rh;
    } else {
	*w = QApplication::desktop()->width();
	*h = QApplication::desktop()->height();
    }
}

void kPanel::cleanup(){
     int i;
     Window *w;
     for (w = kwmmapp->dock_windows.first(); w;
 	  w = kwmmapp->dock_windows.next()){
       XReparentWindow(qt_xdisplay(), *w, qt_xrootwin(), 0, 0);
       XFlush(qt_xdisplay());
     }

     for (i=0; i<nbuttons; i++)
       if (entries[i].swallowed){
  	 KWM::close(entries[i].swallowed);
  	 XFlush(qt_xdisplay());
       }
     QApplication::syncX();
}

void kPanel::showSystem(){
  if (!kmenu ||kmenu->isVisible())
    return;

  if (info_label->isVisible())
    info_label->hide();
  tipTimer->stop();
  if (panelHidden[currentDesktop]){
    miniButtons(1);
  }
  else {
    kmenu->setActiveItem(kmenu->count()-1);
    show_popup(kmenu, kde_button);
  }
}


void kPanel::tipTimerDone(){
  info_label->move(QCursor::pos().x()+6, QCursor::pos().y()+16);
  // make sure it is visible
  /* [KDE1 Revival 2026] 屏幕真值钳位（XGetGeometry），原因见 kpanel.h */
  int tip_screen_w, tip_screen_h;
  kpanel_screen_size( &tip_screen_w, &tip_screen_h );
  if (info_label->y() + info_label->height() > tip_screen_h)
    info_label->move(info_label->x(),
		     QCursor::pos().y()-16 - info_label->height());
  if (info_label->x() + info_label->width() > tip_screen_w)
    info_label->move(QCursor::pos().x()-6 - info_label->width(),
		     info_label->y());

  if (QString("") != info_label->text()){
    // one might think the check below is stupid since I also
    // check the leave-events, BUT.....
    // when you leave a window during you position another
    // (new) window for kwm, you get NO leave event!
    if (!last_tip_widget ||
	last_tip_widget->rect().contains(last_tip_widget->mapFromGlobal(QCursor::pos()))){
      info_label->raise();
      {
	// a bit crude...
	QColorGroup g( black, QColor(255,255,220),
		       QColor(96,96,96), black, black,
		       black, QColor(255,255,220) );
	info_label->setPalette( QPalette( g, g, g ) );
      }
      info_label->show();
    }
  }
  else
    info_label->hide();
  info_label_is_sleeping = False;
  tipSleepTimer->start(4000, true);
}

void kPanel::tipSleepTimerDone(){
  info_label->hide();
  info_label_is_sleeping = True;
  tipTimer->stop();
}



void kPanel::showMiniPanel ()
{

  int mh = taskbar_height;

  /* [KDE1 Revival 2026] 屏幕真值（XGetGeometry），原因见 kpanel.h */
  int mini_screen_w, h;
  kpanel_screen_size( &mini_screen_w, &h );

  if (miniPanelHidden) {

  miniPanelHidden = false;


  miniPanelFrame = new QFrame(0, 0,
			      WStyle_Customize|WStyle_NoBorder|WStyle_Tool);
  miniPanelFrame->setMouseTracking( true );
  miniPanelFrame->installEventFilter (this);

  miniPanel = new QButtonGroup(miniPanelFrame);
  miniPanel->setFrameStyle(QFrame::Panel| QFrame::Raised);
  miniPanel->setMouseTracking( true );
  miniPanel->installEventFilter (this);
  connect( miniPanel, SIGNAL( pressed( int )), this, SLOT( miniButtons(int)) );

  miniSystem = new myPushButton(miniPanel);
  miniSystem->setFocusPolicy(NoFocus);
  miniSystem->setPixmap(kapp->getIconLoader()
			->loadMiniIcon("go.xpm", mh,mh));

  miniSystem->setMouseTracking( true );
  miniSystem->installEventFilter (this);

  miniDesk = new myPushButton(miniPanel);
  QToolTip::add(miniDesk, klocale->translate("Windowlist"));
  miniDesk->setFocusPolicy(NoFocus);
  miniDesk->setPixmap(kapp->getIconLoader()
		      ->loadMiniIcon("window_list.xpm", mh, mh));
  miniDesk->setMouseTracking( true );
  miniDesk->installEventFilter (this);

  // -- pietro: kdisknav button start --
  miniDiskNav = new myPushButton(miniPanel);
  QToolTip::add(miniDiskNav, klocale->translate("KDiskNavigator"));
  miniDiskNav->setFocusPolicy(NoFocus);
  miniDiskNav->setPixmap(kapp->getIconLoader()
			->loadMiniIcon("kdisknav.xpm", mh,mh));
  miniDiskNav->setMouseTracking( true );
  miniDiskNav->installEventFilter (this);
  // -- pietro: kdisknav button end --

  miniPanel->setGeometry (0, 0, 3*mh, mh);
  miniPanel->insert(miniSystem, 1);
  miniPanel->insert(miniDesk, 2);
  // -- pietro: kdisknav button start --
  miniPanel->insert(miniDiskNav, 3);
  // -- pietro: kdisknav button end --

  miniSystem->setGeometry(1, 1, mh-1, mh-2);
  miniDesk->setGeometry(mh, 1, mh-1, mh-2);
  // -- pietro: kdisknav button start --
  miniDiskNav->setGeometry(mh*2, 1, mh-1, mh-2);
  // -- pietro: kdisknav button end --
 }
  int sx=0; int sx1 =0;
  if (position == top_left && panelCurrentlyLeft)
    sx = x() + panel_button->x() + panel_button->width()+1;
  if (position == bottom_right && (orientation == horizontal && panelCurrentlyLeft))
    sx1 = x() + panel_button->x() + panel_button->width()+1;
  if (position == top_left && (orientation == vertical && !panelCurrentlyLeft))
    sx1 = x() + panel_button->x() + panel_button->width()+1;

  if (taskbar_position == taskbar_top_left)
    miniPanelFrame->setGeometry(sx, 0, 3*mh, mh);
  else if (taskbar_position == hidden)
    miniPanelFrame->setGeometry(sx, 0, 3*mh, mh);
  else if (taskbar_position == bottom)
    miniPanelFrame->setGeometry(sx1, h-mh, 3*mh, mh);
  else if (taskbar_position == top)
    miniPanelFrame->setGeometry(sx, 0, 3*mh, mh);

  miniPanelFrame->show();
  // tell kwm to keep the panel raised. This will move into libkdecore after KDE-1.1
  {
      XEvent ev;
      long mask;
      
      memset(&ev, 0, sizeof(ev));
      ev.xclient.type = ClientMessage;
      ev.xclient.window = qt_xrootwin();
      ev.xclient.message_type = XInternAtom(qt_xdisplay(), "KWM_KEEP_ON_TOP", False);
      ev.xclient.format = 32;
      ev.xclient.data.l[0] = (long)miniPanelFrame->winId();
      ev.xclient.data.l[1] = CurrentTime;
      mask = SubstructureRedirectMask;
      XSendEvent(qt_xdisplay(), qt_xrootwin(), False, mask, &ev);
      ev.xclient.data.l[0] = (long)winId();
      XSendEvent(qt_xdisplay(), qt_xrootwin(), False, mask, &ev);
  }
}

 void kPanel::hideMiniPanel() {
   if (miniPanelHidden)
     return;              // do nothing if not there
   miniPanelHidden=true;
   miniPanelFrame->hide();
   delete miniPanelFrame;
 }

void kPanel::miniButtons(int i){
  switch (i)
    {
    case 1:
      if (!kmenu)
	break;
      if (taskbar_position == bottom){
	kmenu->move(-1000,-1000);
	kmenu->show();
	kmenu->move(QPoint(miniPanelFrame->x()+miniSystem->x(),
			   miniPanelFrame->y()-
			   kmenu->height()));
      }
      else
	kmenu->move(QPoint(miniPanelFrame->x()+miniSystem->x(),
			   miniSystem->y()+
			   miniPanelFrame->height()));
      kmenu->exec();
      break;

    case 2:
      generateWindowlist(windowlist);
      if (taskbar_position == bottom){
	windowlist->move(-1000,-1000);
	windowlist->show();
	windowlist->move(QPoint(miniPanelFrame->x()+miniDesk->x(),
				miniPanelFrame->y()-
				windowlist->height()));
	}
      else
	windowlist->move(QPoint(miniPanelFrame->x()+miniDesk->x(),
				miniDesk->y()+
				miniPanelFrame->height()));

      windowlist->exec();
      break;
    // -- pietro: kdisknav button start --
    case 3:
      if (!kdisknav) // might be uninitialized...
	break;

      if (taskbar_position == bottom){
	kdisknav->move(-1000,-1000);
	kdisknav->show();
	kdisknav->move(QPoint(miniPanelFrame->x()+miniDesk->x(),
			      miniPanelFrame->y()-
			      kdisknav->height()));
      }
      else
	kdisknav->move(QPoint(miniPanelFrame->x()+miniDesk->x(),
				miniDesk->y()+
				miniPanelFrame->height()));

      kdisknav->exec();
      break;
      // -- pietro: kdisknav button end --
    }

  QButton* button = miniPanel->find(i);
  QEvent ev(Event_Leave);
  QMouseEvent mev (Event_MouseButtonRelease,
		   QCursor::pos(), LeftButton, LeftButton);
  QApplication::sendEvent(button, &ev);
  QApplication::sendEvent(button, &mev);
}



QString kPanel::findMenuEditor( const QString& folder)
{
    QString result;
    QDir d ( folder );
    if (!d.exists() )
	return result;

    const QFileInfoList *list = d.entryInfoList();
    QFileInfoListIterator it( *list );
    QFileInfo *fi;
    if( it.count() < 3 )
	return -1;
    while ( (fi=it.current()) && result.isEmpty() )
	{
	    if( fi->fileName() == "." || fi->fileName() == ".." )
		{ ++it; continue; }
	    if( fi->isDir() && fi->isReadable() )
		{
		    result = findMenuEditor( fi->filePath() );
		}
	    else
		{
		    if (fi->fileName() == "KMenuEdit.kdelnk")
			result = fi->filePath();
		}
	    ++it;
	}
    return result;
}
