/* 
 * patience -- main program
 *   Copyright (C) 1995  Paul Olav Tvete
 *
 * Permission to use, copy, modify, and distribute this software and its
 * documentation for any purpose and without fee is hereby granted,
 * provided that the above copyright notice appear in all copies and that
 * both that copyright notice and this permission notice appear in
 * supporting documentation.
 *
 * This file is provided AS IS with no warranties of any kind.  The author
 * shall have no liability with respect to the infringement of copyrights,
 * trade secrets or any patents by this file or any part thereof.  In no
 * event will the author be liable for any lost revenue or profits or
 * other special, indirect and consequential damages.
 *
 *
 * Heavily modified by Mario Weilguni <mweilguni@sime.com>
 *
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "pwidget.h"
#include "version.h"
#include "global.h"
#include <qregexp.h>
#include "basiccard.h"
#include <qobjcoll.h>
#include <kiconloader.h>
#include <qmsgbox.h>
#include <kwm.h>
#include <kapp.h>

// menu constants
// file menu
#define ID_FQUIT	101

// game menu
#define ID_GUNDO		201
#define ID_GRESTART		202
#define ID_GNEWTYPE		203
#define ID_GNKLONDIKE		(ID_GNEWTYPE + PT_KLONDIKE)
#define ID_GNMSOLITAIRE		(ID_GNEWTYPE + PT_MSOLITAIRE)
#define ID_GNIDIOT		(ID_GNEWTYPE + PT_IDIOT)
#define ID_GNGRANDFATHER	(ID_GNEWTYPE + PT_GRANDFATHER)
#define ID_GNNAPOLEON		(ID_GNEWTYPE + PT_NAPOLEON)
#define ID_GNTEN		(ID_GNEWTYPE + PT_TEN)
#define ID_GNMOD3		(ID_GNEWTYPE + PT_MOD3)
#define ID_GNFREECELL		(ID_GNEWTYPE + PT_FREECELL)
#define ID_GNCOMPUTATION	(ID_GNEWTYPE + PT_COMPUTATION)

// option menu
#define ID_OBACK	801
#define ID_OAFTERBACK	820
#define ID_OANIMATION	821


#define ID_HHELP	100	

pWidget::pWidget(QWidget *, const char *) 
  : KTopLevelWidget()
{
  type = PT_NONE;
  dill = 0;

  // set application icon: for 16 and 32 bit display use
  // a very color-hungry icon, otherwise use a 16 color
  // icon
  QPixmap pm;
  if(QColor::numBitPlanes() > 8)
    pm = kapp->getIconLoader()->loadIcon("kpat.xpm");
  else
    pm = kapp->getIconLoader()->loadIcon("kpat-lq.xpm");
  KWM::setIcon(winId(), pm);
  KWM::setMiniIcon(winId(), pm);
  
  m = new KMenuBar( this );
  connect(m, SIGNAL(activated(int)),
	  this, SLOT(action(int)));
#define menuPosition
  connect(m, SIGNAL(moved(menuPosition)),
	  this, SLOT(slotMenubarChanged()));
#undef menuPosition

  // start default game
  actionNewGame(getDefaultType() + ID_GNEWTYPE);

  QPopupMenu *p1 = new QPopupMenu;
  p1->insertItem(i18n("&Quit"), ID_FQUIT);

  m->insertItem(i18n("&File"), p1 );

  QPopupMenu *p2 = new QPopupMenu;
  m->insertItem(i18n("&Game"), p2 );

  p2->insertItem(i18n("&Undo"), ID_GUNDO);
  p2->insertItem(i18n("&Restart game"), ID_GRESTART);

  QPopupMenu *popup = new QPopupMenu;

  popup->insertItem(i18n("&Klondike"), ID_GNKLONDIKE);
  popup->insertItem(i18n("MicroSolitaire"), ID_GNMSOLITAIRE);
  popup->insertItem(i18n("Calculation"), ID_GNCOMPUTATION);
  popup->insertItem(i18n("Napoleon's Tomb"), ID_GNNAPOLEON);
  popup->insertItem(i18n("The Idiot"), ID_GNIDIOT);
  popup->insertItem(i18n("Grandfather"), ID_GNGRANDFATHER);
  popup->insertItem(i18n("Ten"), ID_GNTEN);
  popup->insertItem(i18n("Mod3"), ID_GNMOD3);
  popup->insertItem(i18n("Freecell"), ID_GNFREECELL);

  p2->insertItem(i18n("Choose new game"), popup);

  // option menu
  QPopupMenu *m_opt = new QPopupMenu();
  m_opt->setCheckable(TRUE);
  QPopupMenu *m_opt_bg = new QPopupMenu();
  m_opt_bg->insertItem(i18n("KDE"), ID_OBACK);
  m_opt_bg->insertItem(i18n("Classic blue"), ID_OBACK + 1);
  m_opt_bg->insertItem(i18n("Classic red"), ID_OBACK + 2);
  m_opt_bg->insertItem(i18n("Technical"), ID_OBACK+3);
  m_opt->insertItem(i18n("Card backside"), m_opt_bg);
  m_opt->insertItem(i18n("Animation on startup"), ID_OANIMATION);
  m->insertItem(i18n("&Options"), m_opt);

  m->insertSeparator();

  QPopupMenu *help = kapp->getHelpMenu(true, QString(i18n("Patience"))
                                     + " " + KPAT_VERSION
                                     + i18n("\n\nby Paul Olav Tvetei\n\n")
                                     + i18n("Additional work done by:\n")
				     + "Rodolfo Borges (barrett@labma.ufrj.br)\n"
                                     + "Matthias Ettrich (ettrich@kde.org)\n"
                                     + "Mario Weilguni (mweilguni@sime.com)");
  m->insertItem(i18n("&Help"), help);

  // create the toolbar
  tb = new KToolBar(this);
#define BarPosition
  connect(tb, SIGNAL(moved(BarPosition)),
	  this, SLOT(slotToolbarChanged()));
#undef BarPosition

  KIconLoader *loader = kapp->getIconLoader();
  tb->insertButton(loader->loadIcon("exit.xpm"), 
  	ID_FQUIT, -1, i18n("Quit"));
  tb->insertButton(loader->loadIcon("help.xpm"), 
  	ID_HHELP, -1, i18n("Help"));

  connect(tb, SIGNAL(clicked(int)),
	  this, SLOT(action(int)));

  // setup accelerators
  m->setAccel(CTRL+Key_K, ID_GNKLONDIKE);
  m->setAccel(CTRL+Key_M, ID_GNMSOLITAIRE);
  m->setAccel(CTRL+Key_C, ID_GNCOMPUTATION);
  m->setAccel(CTRL+Key_N, ID_GNNAPOLEON);
  m->setAccel(CTRL+Key_I, ID_GNIDIOT);
  m->setAccel(CTRL+Key_G, ID_GNGRANDFATHER);
  m->setAccel(CTRL+Key_T, ID_GNTEN);
  m->setAccel(CTRL+Key_3, ID_GNMOD3);
  m->setAccel(CTRL+Key_F, ID_GNFREECELL);
  m->setAccel(CTRL+Key_Q, ID_FQUIT);
//  m->setAccel(CTRL+Key_Z, ID_GUNDO);

  if(config) {
    config->setGroup("General Settings");
    int bg = config->readNumEntry("Backside", 0);
    // ┌─ What : 牌背图案编号夹到菜单给过的 0..3（KDE / Classic blue / Classic red / Technical）
    // │  Why  : 越界的编号会去拼不存在的 back%d.bmp，加载失败后在构造函数里弹模态报错框——
    // │         主窗口还没出现就先弹「Could not load background image!」，且每次启动如此
    // │  Who  : pWidget 构造 → setBackSide
    // │  When : 每次启动读配置
    // │  Where: kdegames/kpat/pwidget.cpp
    // │  How  : 伪代码——若 bg 不在 [0, 3] → bg = 0；再调 setBackSide(bg)
    if (bg < 0 || bg > 3)
      bg = 0;
    setBackSide(bg);

    // move the toolbar to it's default position
    config->setGroup("General Settings");
    int tbpos = config->readNumEntry("Toolbar_1_Position", 
				     (int)(KToolBar::Left));
    tb->setBarPos((KToolBar::BarPosition)(tbpos));

    // move the menubar to it's default position
    int mbpos = config->readNumEntry("Menubar_Position", 
				     (int)(KMenuBar::Top));
    m->setMenuBarPos((KMenuBar::menuPosition)(mbpos));

    bool animate = \
      (bool)(config->readNumEntry("Animation", 1) != 0);
    m->setItemChecked(ID_OANIMATION, animate);
  }

  m->show();
  /* TQt3 迁移:dealer 声明纯虚 show()(各玩法子类只显示牌、不调基类),
   * 虚派发使容器本体永不映射(X 窗口 IsUnMapped,牌桌全空);
   * 先显式调 TQWidget::show() 映射容器,再走虚派发显示牌 */
  dill->TQWidget::show();
  dill->show();
  tb->show();  
  setView(dill);

  setMenu(m);
  addToolBar(tb);
  updateRects();
}

void pWidget::action(int id) {
  bool animate;

  switch(id) {
  case ID_FQUIT:
    delete this;
    kapp->quit();
    break;

  case ID_GUNDO:
    if(dill)
      dill->undo();
    break;

  case ID_GRESTART:
    if(dill)
      dill->restart();
    break;

  case ID_GNEWTYPE:
  case ID_GNKLONDIKE:
  case ID_GNMSOLITAIRE:
  case ID_GNIDIOT:
  case ID_GNGRANDFATHER:
  case ID_GNNAPOLEON:
  case ID_GNTEN:
  case ID_GNMOD3:
  case ID_GNFREECELL:
  case ID_GNCOMPUTATION:
    actionNewGame(id);
    break;

  case ID_OANIMATION:
    animate = !(bool)(config->readNumEntry("Animation", 1) != 0);    
    config->setGroup("General Settings");
    config->writeEntry("Animation", (int)animate);
    m->setItemChecked(ID_OANIMATION, animate);
    break;

  case ID_HHELP:
    KApplication::getKApplication()->invokeHTMLHelp("", "");
    break;

  default:
    // background stuff?
    if(id >= ID_OBACK && id < ID_OAFTERBACK) {
      setBackSide(id - ID_OBACK);
    }/* else
      fprintf(stderr, 
	      i18n("COMMAND %d not implemented!\n"), id);
*/
  }
}

void pWidget::actionNewGame(int id) {
  if(dill != 0) {
    delete dill;
    dill = 0;
  }

  type = id - ID_GNEWTYPE;
  switch(id) {
  case ID_GNTEN:
    dill = new Ten(this, i18n("Ten"));
    break;

  case ID_GNMOD3:
    dill = new Mod3(this, i18n("Mod3"));
    break;

  case ID_GNFREECELL:
    dill = new Freecell(this, i18n("Freecell"));
    break;

  case ID_GNGRANDFATHER:
    dill = new Grandf(this, i18n("Grandfather"));
    break;

  case ID_GNKLONDIKE:
    dill = new Klondike(this, i18n("Klondike"));
    break;

  case ID_GNMSOLITAIRE:
    dill = new MicroSolitaire(this, i18n("MicroSolitaire"));
    break;

  case ID_GNCOMPUTATION:
    dill = new Computation(this, i18n("Calculation"));
    break;

  case ID_GNIDIOT:
    dill = new Idiot(this, i18n("The Idiot"));
    break;

  case ID_GNNAPOLEON:
    dill = new Napoleon(this, i18n("Napoleons Tomb"));
    break;

  default:
    fprintf(stderr, 
	    i18n("kpat: unimplemented game type %d\n"), 
	    type);
    kapp->quit();
    // ┌─ What : 玩法编号不认识时到此为止，不再往下走（原为 break）
    // │  Why  : 这个分支里 dill 仍是 0，break 出 switch 后照样执行 dill->setFixedSize()，
    // │         空指针崩溃——本该是安静退出，结果变成段错误
    // │  Who  : pWidget::actionNewGame 的 default 分支（缺省玩法已由 getDefaultType 夹过范围，
    // │         这里只对将来新增菜单编号时漏写分支的情况兜底）
    // │  When : 玩法编号没有对应分支
    // │  Where: kdegames/kpat/pwidget.cpp
    // │  How  : 伪代码——打印原因 → 请求退出 → 直接 return
    return;
  }

  dill->setFixedSize(dill->sizeHint());
  dill->TQWidget::show();  /* TQt3 迁移:同上,显式映射容器本体 */
  dill->show();
  setView(dill);
  updateRects();

  setCaption( kapp->getCaption() );

  setDefaultType();  
}

void pWidget::setDefaultType() {
  if(type != PT_NONE) {
    if(config != 0) {
      config->setGroup("General Settings");
      config->writeEntry("DefaultGame", type);
    }
  }
}

int pWidget::getDefaultType() {
  if(config == 0)
    return PT_KLONDIKE;
  else {
    config->setGroup("General Settings");
    // ┌─ What : 读出的缺省玩法先夹到已知玩法编号（PT_KLONDIKE..PT_FREECELL），越界退回 Klondike
    // │  Why  : 配置值没有校验：手改过的 kpatrc（或写成 0）会让 actionNewGame 落到 default
    // │         分支，在主窗口出现之前就退出/崩溃；缺省值没被改写，此后每次启动都如此，
    // │         用户无从在界面里改回。夹到合法值后程序照常起来，选一次玩法即自愈
    // │  Who  : pWidget 构造时选开局玩法
    // │  When : 每次启动
    // │  Where: kdegames/kpat/pwidget.cpp
    // │  How  : 伪代码——
    // │           t = 读配置（缺省 Klondike）
    // │           若 t 不在 [PT_KLONDIKE, PT_FREECELL] → t = PT_KLONDIKE
    // │           返回 t
    int defaultType = config->readNumEntry("DefaultGame", PT_KLONDIKE);
    if (defaultType < PT_KLONDIKE || defaultType > PT_FREECELL)
      return PT_KLONDIKE;
    return defaultType;
  }
}

void pWidget::setBackSide(int id) {
  if(cardmaps != 0) {
    if(id == 0) {
      cardmaps->setBackSide(0);
      config->setGroup("General Settings");
	config->writeEntry("Backside", 0);
    } else {
      QString fname;
      fname.sprintf("%s/back%d.bmp", PICDIR.data(), id);
      QPixmap *pm = new QPixmap(fname.data());
      if(pm->width() > 0 && pm->height() > 0) {
	cardmaps->setBackSide(pm);
	config->setGroup("General Settings");
	config->writeEntry("Backside", id);
      } else
	KMsgBox::message(this, i18n("Error"),
			 i18n("Could not load background image!"),
			 KMsgBox::STOP);
    }
  }

  // this hack is needed, update() is not enough
  QObjectList *ol = queryList("basicCard");
  QObjectListIt it( *ol );
  while(it.current()) {
    QWidget *w = (QWidget *)it.current();
    ++it;
    w->repaint(TRUE);
  }
  delete ol;
}

void pWidget::slotToolbarChanged() {
  int p = (int)tb->barPos();
  config->setGroup("General Settings");
  config->writeEntry("Toolbar_1_Position", p);
}

void pWidget::slotMenubarChanged() {
  int p = (int)m->menuBarPos();
  config->setGroup("General Settings");
  config->writeEntry("Menubar_Position", p);
}

#include "pwidget.moc"

/* TQt3 迁移:主窗显示后再确认 dealer 已映射——dealer 的纯虚 show() 遮蔽链
 * 使常规路径下其 X 窗口停留 IsUnMapped,此兜底在顶层 ShowEvent 后强制 show */
void pWidget::showEvent( QShowEvent* )
{
  if (dill)
    dill->TQWidget::show();
}
