/* Yo Emacs, this is -*- C++ -*-
 *******************************************************************
 *******************************************************************
 *
 *
 * KREVERSI
 *
 *
 *******************************************************************
 *
 * A Reversi (or sometimes called Othello) game
 *
 *******************************************************************
 *
 * created 1997 by Mario Weilguni <mweilguni@sime.com>
 *
 *******************************************************************
 *
 * This file is part of the KDE project "KREVERSI"
 *
 * KREVERSI is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * KREVERSI is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with KREVERSI; see the file COPYING.  If not, write to
 * the Free Software Foundation, 59 Temple Place - Suite 330,
 * Boston, MA 02111-1307, USA.
 *
 *******************************************************************
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <qdir.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <qaccel.h>
#include <qpopmenu.h>
#include <kmsgbox.h>
#include <kapp.h>
#include <kmsgbox.h>
#include <qpushbt.h>
#include <qlistbox.h>
#include <qdatetm.h>
#include <qlabel.h>
#include <qlined.h>
#include <kconfig.h>
#include <kcolordlg.h>
#include <qregexp.h>
#include <qtimer.h>
#include <qlayout.h>
#include "Score.h"
#include "app.h"
#include "about.h"
#include "playsound.h"
#include <kseparator.h>
#include <kwm.h>
#include <qmsgbox.h>

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

const int ID_FSAVE	= 101;
const int ID_FLOAD	= 102;
const int ID_FQUIT	= 104;

const int ID_GSTOP	= 200;
const int ID_GCONTINUE	= 201;
const int ID_GNEW	= 202;
const int ID_GUNDO	= 203;
const int ID_GSWITCH	= 204;
const int ID_GHIGHSCORES= 205;

const int ID_VZOOMIN	= 400;
const int ID_VZOOMOUT	= 401;
const int ID_VZOOMBASE	= 1000;
const int ID_VZOOM50	= 1050;
const int ID_VZOOM60	= 1060;
const int ID_VZOOM80	= 1080;
const int ID_VZOOM100	= 1100;
const int ID_VZOOM120	= 1120;
const int ID_VZOOM140	= 1140;
const int ID_VZOOM160	= 1160;
const int ID_VZOOM180	= 1180;
const int ID_VZOOM200	= 1200;

const int ID_OBASE	= 500;
const int ID_O2		= 502;
const int ID_O3		= 503;
const int ID_O4		= 504;
const int ID_O5		= 505;
const int ID_O6		= 506;
const int ID_O7		= 507;
const int ID_O8		= 508;
const int ID_OANIMATION = 509;
const int ID_OSPEED     = 510;
const int ID_COLOR	= 549;
const int ID_PIXMAP	= 550;
const int ID_OSOUND	= 580;
const int ID_OGSCALE	= 581;

const int ID_HCONTENTS	= 900;
const int ID_HABOUT	= 2;
const int ID_HHINT	= 903;
const int ID_HRULES	= 904;
const int ID_HSTRATEGY	= 905;
const int ID_HABOUTQT	= 906;

const int SB_SCOREH	= 2;
const int SB_SCOREC	= 3;
const int SB_TURN       = 4;

extern QString PICDIR;

// 前置声明：实现与说明见 App::readHighscore 之前
static void copyNameUtf8(char *dst, size_t size, const char *src);

App::App() : KTopLevelWidget() {
  // create locale
  locale = kapp->getLocale();

  highscore.resize(0);
  readHighscore();
  setCaption( kapp->getCaption() );

  // create reversi board
  b = new Board(this);
  createMenuBar();
  createToolBar();
  createStatusBar();

  b->setFixedSize(b->sizeHint());
  b->show();
  tb->show();
  sb->show();
  menu->show();
  setView(b);
  addToolBar(tb);
  setStatusBar(sb);
  setMenu(menu);

  connect(b, SIGNAL(score()), this, SLOT(slotScore()));
  connect(b, SIGNAL(gameWon(int)), this, SLOT(slotGameEnded(int)));
  connect(b, SIGNAL(turn(int)), this, SLOT(slotTurn(int)));
  connect(b, SIGNAL(strengthChanged(int)), this, SLOT(slotStrength(int)));
  connect(b, SIGNAL(statusChange(int)), this, SLOT(slotStatusChange(int)));
  connect(b, SIGNAL(illegalMove()), this, SLOT(slotIllegalMove()));

  b->start();

#define menuPosition
  connect(menu, SIGNAL(moved(menuPosition)),
	  this, SLOT(slotBarChanged()));
#undef menuPosition

#define BarPosition
  connect(tb, SIGNAL(moved(BarPosition)),
	  this, SLOT(slotBarChanged()));
#undef BarPosition

  KConfig *conf = kapp->getConfig();
  if(conf != 0) {
    if(conf->readNumEntry("Background", -1) != -1) {
      int i = conf->readNumEntry("Background");
      if(i == 1) {
	int red, green, blue;
	QString s = conf->readEntry("BackgroundColor");
	// 中文更正：原直接 sscanf 后使用 red/green/blue；条目缺失或格式不对时三者是未初始化的栈值，
	// 而且 Background=1 而 BackgroundColor 条目缺失时 (const char *)s 是空指针（sscanf 直接崩溃）。
	// 现只在条目存在且确实读出三个分量时才设背景色（读不出则保持缺省背景）。
	if(!s.isNull() && sscanf((const char *)s, "%d %d %d", &red, &green, &blue) == 3)
	  b->setColor(QColor(red, green, blue));
      } else if(i == 2) {
	QString s = conf->readEntry("BackgroundPixmap");
	if(s.length() > 0) {
	  QPixmap bg((const char *)s);
	  if(bg.width())
	    b->setPixmap(bg);
	}
      }
    }
    
    if(conf->readNumEntry("Skill", -1) != -1)
      b->setStrength(conf->readNumEntry("Skill", -1));
    
    if(conf->readNumEntry("Zoom", -1) != -1) {      
      b->setZoom(conf->readNumEntry("Zoom", -1)); 
      b->setFixedSize(b->sizeHint());
      updateRects();
    }

    // set menubar position
    int mbpos = conf->readNumEntry("Menubar_Pos",
				   (int)(KMenuBar::Top));
    menu->setMenuBarPos((KMenuBar::menuPosition)mbpos);

    // set toolbar position
    int tbpos = conf->readNumEntry("Toolbar_1_Pos",
				   (int)(KToolBar::Top));
    tb->setBarPos((KToolBar::BarPosition)tbpos);
    
    if(conf->readNumEntry("AnimationSpeed", -1000) != -1000) 
      b->setAnimationSpeed(conf->readNumEntry("AnimationSpeed", 0)); 

    if(conf->readNumEntry("Grayscale", 0)) {
      b->loadChips("chips_mono.xpm");
      menu->setItemChecked(ID_OGSCALE, TRUE);
    }

#ifdef HAVE_MEDIATOOL
    if(conf->readNumEntry("Sound", 0) != 0) {
      initAudio();
      if(!audioOK()) {
	show();
	kapp->processEvents();
	KMsgBox::message(this, locale->translate("Error"),
			 locale->translate("A problem with the sound server "
			 "occured!\nCannot enable sound "
			 "support."), KMsgBox::STOP);	
      }
    } else
      doneAudio(); // just to be sure
#endif
  }
    
  updateRects();
  
  if(kapp->isRestored())
    restore(1);
}


App::~App() {
  if(tb)
    delete tb;
  if(menu)
    delete menu;
}

void App::createMenuBar() {
  menu = new KMenuBar(this);

  QPopupMenu *fm = new QPopupMenu;
  fm->insertItem(locale->translate("&New game"), ID_GNEW);
  fm->insertItem(locale->translate("&Load game"), ID_FLOAD);
  fm->insertItem(locale->translate("&Save game"), ID_FSAVE);
  fm->insertSeparator();
  fm->insertItem(locale->translate("&Quit"), ID_FQUIT);

  QPopupMenu *gm = new QPopupMenu;
  gm->insertItem(locale->translate("Get &hint"), ID_HHINT);
  gm->insertSeparator();  
  gm->insertItem(locale->translate("&Stop thinking"), ID_GSTOP);
  gm->insertItem(locale->translate("&Continue"), ID_GCONTINUE);
  gm->insertSeparator();
  gm->insertItem(locale->translate("&Undo move"), ID_GUNDO);
  gm->insertItem(locale->translate("Switch si&des"), ID_GSWITCH);
  gm->insertSeparator();
  gm->insertItem(locale->translate("Hall Of &Fame..."), ID_GHIGHSCORES);
  
  QPopupMenu *om = new QPopupMenu;
  om->setCheckable(TRUE);
  QPopupMenu *om_s = new QPopupMenu;  
  om_s->setCheckable(TRUE);
  om_s->insertItem(locale->translate("Level 1 (Wimp)"), ID_O2);
  om_s->insertItem(locale->translate("Level 2 (Beginner)"), ID_O3);
  om_s->insertItem(locale->translate("Level 3 (Novice)"),  ID_O4);
  om_s->insertItem(locale->translate("Level 4 (Average)"),  ID_O5);
  om_s->insertItem(locale->translate("Level 5 (Good)"),  ID_O6);
  om_s->insertItem(locale->translate("Level 6 (Expert)"),  ID_O7);
  om_s->insertItem(locale->translate("Level 7 (Master)"),  ID_O8);
  om->insertItem(locale->translate("Skill"), om_s);
  om->insertSeparator();
  om->insertItem(locale->translate("&Shrink board"), ID_VZOOMOUT);
  om->insertItem(locale->translate("&Enlarge board"), ID_VZOOMIN);

  QPopupMenu *zm = new QPopupMenu;
  zm->setCheckable(TRUE);
  zm->insertItem(locale->translate("&Half size"), ID_VZOOM50);
  zm->insertItem(locale->translate("60%"), ID_VZOOM60);
  zm->insertItem(locale->translate("80%"), ID_VZOOM80);
  zm->insertItem(locale->translate("D&efault size"), ID_VZOOM100);
  zm->insertItem(locale->translate("120%"), ID_VZOOM120);
  zm->insertItem(locale->translate("140%"), ID_VZOOM140);
  zm->insertItem(locale->translate("160%"), ID_VZOOM160);
  zm->insertItem(locale->translate("180%"), ID_VZOOM180);
  zm->insertItem(locale->translate("&Double size"), ID_VZOOM200);
  om->insertItem(locale->translate("Set size"), zm);

  om->insertSeparator();
  om->insertItem(locale->translate("Select &background color..."), ID_COLOR);
  
  QPopupMenu *om_bg = new QPopupMenu;
  lookupBackgroundPixmaps();

  if(backgroundPixmaps.count() == 0)
    om_bg->insertItem(locale->translate("none"), ID_PIXMAP);
  else
    for(unsigned i = 0; i < backgroundPixmaps.count(); i++) {
      // since the filename may contain underscore, they
      // are replaced with spaces in the menu entry
      QString s(backgroundPixmaps.at(i)->baseName());
      s = s.replace(QRegExp("_"), " ");
      om_bg->insertItem((const char *)s, ID_PIXMAP + i);
    }
  
  om->insertItem(locale->translate("Select background image"), om_bg);
  om->insertItem(locale->translate("&Grayscale"), ID_OGSCALE);
  om->insertSeparator();
  om->insertItem(locale->translate("&Animations"), ID_OANIMATION);

  QPopupMenu *om_sp = new QPopupMenu;
  om_sp->setCheckable(TRUE);
  om_sp->insertItem(locale->translate("1 (fastest)"), ID_OSPEED+1);
  for(int i = ID_OSPEED+2; i < ID_OSPEED + 10; i++) {
    QString txt;
    txt.setNum(i - ID_OSPEED);
    om_sp->insertItem((const char *)txt, i);
  }
  om_sp->insertItem(locale->translate("10 (slowest)"), ID_OSPEED+10);
  om->insertItem(locale->translate("Animation speed"), om_sp, ID_OSPEED);
#ifdef HAVE_MEDIATOOL
  om->insertSeparator();
  om->insertItem(locale->translate("S&ound"), ID_OSOUND);
#endif

  QPopupMenu *help = kapp->getHelpMenu(true, 0);  // Use our own About box

  menu->insertItem(locale->translate("&File"), fm);
  menu->insertItem(locale->translate("&Game"), gm);
  menu->insertItem(locale->translate("&Options"), om);
  menu->insertSeparator();
  menu->insertItem(locale->translate("&Help"), help);
  connect(menu, SIGNAL(activated(int)), this, SLOT(processEvent(int)));

  menu->setAccel(CTRL+Key_S, ID_FSAVE);
  menu->setAccel(CTRL+Key_L, ID_FLOAD);
  menu->setAccel(CTRL+Key_Q, ID_FQUIT);
  menu->setAccel(Key_F1, ID_HCONTENTS);
  menu->setAccel(Key_Escape, ID_GSTOP);
  menu->setAccel(CTRL+Key_N, ID_GNEW);
  menu->setAccel(CTRL+Key_U, ID_GUNDO);
  menu->setAccel(CTRL+Key_1, ID_O2);
  menu->setAccel(CTRL+Key_2, ID_O3);
  menu->setAccel(CTRL+Key_3, ID_O4);
  menu->setAccel(CTRL+Key_4, ID_O5);
  menu->setAccel(CTRL+Key_5, ID_O6);
  menu->setAccel(CTRL+Key_6, ID_O7);
  menu->setAccel(CTRL+Key_7, ID_O8);

  menu->setAccel(CTRL + Key_Minus, ID_VZOOMOUT);
  menu->setAccel(CTRL + Key_Plus, ID_VZOOMIN);

  // if no background pixmaps were found, disable
  // the "none" entry
  menu->setItemEnabled(ID_PIXMAP, backgroundPixmaps.count()!=0);
}


void App::createToolBar() {
  tb = new KToolBar(this);
  QPixmap p1((const char *)(PICDIR + "stop.xpm"));
  QPixmap p2((const char *)(PICDIR + "zoomin.xpm"));
  QPixmap p3((const char *)(PICDIR + "zoomout.xpm"));
  QPixmap p4((const char *)(PICDIR + "undo.xpm"));
  QPixmap p5((const char *)(PICDIR + "hint.xpm"));
  QPixmap p6((const char *)(PICDIR + "help.xpm"));
  tb->insertButton(p1, ID_GSTOP, TRUE, locale->translate("Stop thinking"));
  tb->insertButton(p4, ID_GUNDO, TRUE, locale->translate("Undo move"));
  tb->insertButton(p3, ID_VZOOMOUT, TRUE, locale->translate("Shrink board"));
  tb->insertButton(p2, ID_VZOOMIN, TRUE, locale->translate("Enlarge board"));  
  tb->insertButton(p5, ID_HHINT, TRUE, locale->translate("Get hint"));
  tb->insertButton(p6, ID_HCONTENTS, TRUE, locale->translate("Get help"));
  connect(tb, SIGNAL(clicked(int)), this, SLOT(processEvent(int)));  
}


void App::createStatusBar() {
  sb = new KStatusBar(this);
  sb->insertItem(locale->translate("XXXXX's turn"), SB_TURN);
  sb->insertItem(locale->translate("You (XXXXX): 88"), SB_SCOREH);
  sb->insertItem(locale->translate("Computer (XXXXX): 88"), SB_SCOREC);
}


void App::lookupBackgroundPixmaps() {  
  QDir dir((const char *)(PICDIR + "background/"), "*.xpm");
  if(!dir.exists())
    return;

  const QFileInfoList *fl = dir.entryInfoList();

  // sanity check, maybe the directory is unreadable
  if(fl == 0)
    return;

  QFileInfoListIterator it( *fl );
  QFileInfo *fi;

  while((fi = it.current())) {
    backgroundPixmaps.append(new QFileInfo(*fi));
    ++it;
  }
}

void App::processEvent(int itemid) {
  QString s;
  QColor c;

  switch(itemid) {

  case 0:
      break;        // Built in help 
  case 3:
      break;        // About KDE  

  case ID_HCONTENTS:
  {
      KApplication::getKApplication()->invokeHTMLHelp("", "");  
      break;
  }
  case ID_FSAVE:
    {
      KConfig *config = kapp->getConfig();
      config->setGroup("Savegame");
      b->saveGame(config);
      /* [KDE1 Revival 2026-12] 框标题也走翻译：与「读档」那一处（locale->translate("Information")）同一句 */
      KMsgBox::message(this, locale->translate("Information"), 
		       locale->translate("Game saved"));
    }
    break;

  case ID_FLOAD: 
    {
      KConfig *config = kapp->getConfig();
      config->setGroup("Savegame");

      if(b->canLoad(config))
	b->loadGame(config);
    }
    break;

  case ID_FQUIT:
    // ┌─ What : 退出：打断电脑的思考，然后请求事件循环退出；本窗口交给 main() 在 exec() 返回后删除
    // │  Why  : 原先在这里 delete this。本槽是经菜单栏/工具栏的信号调进来的，删掉本窗口等于在
    // │         信号发射途中删掉作为发送者的子部件；更要紧的是电脑正在思考时（Engine::yield 让出
    // │         事件循环期间）思考的调用栈还压在 Board 上，删掉它后搜索继续在被释放的引擎上运行，
    // │         原注释「without this kreversi seems to segfault」说的就是这个脆弱点。
    // │  Who  : 菜单 File→Quit / Ctrl+Q → KMenuBar::activated → App::processEvent
    // │  When : 用户选择退出时；电脑思考中亦可
    // │  Where: App::processEvent；对应的释放在 main.cpp（exec() 返回后 delete app）
    // │  How  : 伪代码——
    // │          1. b->interrupt()：搜索在最近的检查点退出（ComputeMove 返回无效着法，Board 置回 READY）
    // │          2. kapp->quit()：置退出标志，事件循环在最外层返回（嵌套的 processEvents 立即空转返回）
    // │          3. return，不再碰任何成员
    b->interrupt();
    kapp->quit();
    return;
    break;

  case ID_GNEW:
    b->newGame();
    break;

  case ID_GCONTINUE:
    b->doContinue();
    break;

  case ID_GSTOP:
    b->interrupt();
    break;

  case ID_GUNDO:
    b->undo();
    break;
    
  case ID_GSWITCH:
    b->switchSides();
    break;

  case ID_GHIGHSCORES:
    showHighscore();
    break;

  case ID_VZOOMIN:
    b->zoomIn();
    b->setFixedSize(b->sizeHint());
    updateRects();
    kapp->getConfig()->writeEntry("Zoom", b->getZoom());
    break;
    
  case ID_VZOOMOUT:
    b->zoomOut();
    b->setFixedSize(b->sizeHint());
    updateRects();
    kapp->getConfig()->writeEntry("Zoom", b->getZoom());
    break;

  case ID_VZOOM50:
  case ID_VZOOM60:
  case ID_VZOOM80:
  case ID_VZOOM100:
  case ID_VZOOM120:
  case ID_VZOOM140:
  case ID_VZOOM160:
  case ID_VZOOM180:
  case ID_VZOOM200:
    b->setZoom(itemid - ID_VZOOMBASE);
    b->setFixedSize(b->sizeHint());
    updateRects();
    kapp->getConfig()->writeEntry("Zoom", b->getZoom());
    break;

  case ID_OANIMATION:
    b->setAnimationSpeed(-b->animationSpeed());
    kapp->getConfig()->writeEntry("AnimationSpeed", b->animationSpeed());
    break;

  case ID_OGSCALE:
    {
      bool gs;
      
      if(b->chipsName() == "chips.xpm") {
	b->loadChips("chips_mono.xpm");
	gs = TRUE;
      } else {
	b->loadChips("chips.xpm");
	gs = FALSE;
      }
      menu->setItemChecked(ID_OGSCALE, gs);
      kapp->getConfig()->writeEntry("Grayscale", gs);
    }
    // ┌─ What : 「灰度」开关处理完到此为止
    // │  Why  : 原先这里漏了 break，落穿到下面的等级分支：ID_OGSCALE(581) − ID_OBASE(500) = 81 被
    // │         当成棋力等级——Board::setStrength 虽拒收 81，但 "Skill=81" 已写进配置；下次启动读回 81
    // │         同样被拒收，棋力停在缺省的 4 级而不是用户上次选的等级（「灰度」一按、下次等级就丢）。
    // │  Who  : App::processEvent（Options→Grayscale 菜单项）
    // │  When : 每次切换灰度
    // │  Where: switch(ID_OGSCALE) 分支末尾
    // │  How  : 伪代码——补上 break，不再进入 ID_O2..ID_O8 的公共分支
    break;

  case ID_O2:
  case ID_O3:
  case ID_O4:
  case ID_O5:
  case ID_O6:
  case ID_O7:
  case ID_O8:
    b->setStrength(itemid - ID_OBASE);
    kapp->getConfig()->writeEntry("Skill", itemid - ID_OBASE);
    break;

  case ID_COLOR:
    {
      if(KColorDialog::getColor(c)) {
	b->setColor(c);
	kapp->getConfig()->writeEntry("Background", 1);
	s.sprintf("%d %d %d", c.red(), c.green(), c.blue());
	kapp->getConfig()->writeEntry("BackgroundColor", (const char *)s);
      }
    };
    break;

#ifdef HAVE_MEDIATOOL
  case ID_OSOUND:
    if(!audioOK()) {
      initAudio();
      if(!audioOK()) {
	KMsgBox::message(this, locale->translate("Error"), 
			 locale->translate("A problem with the sound server "
			 "occured!\nCannot enable sound "
			 "support."), KMsgBox::STOP);
	kapp->getConfig()->writeEntry("Sound", 0);
      } else 
	kapp->getConfig()->writeEntry("Sound", 1);  
    } else {
      doneAudio();
      kapp->getConfig()->writeEntry("Sound", 0);
    }
    break;
#endif

  case ID_HHINT:
    b->hint();
    break;

  case ID_HABOUT:
    {
      QDialog *dlg = new About(0);
      dlg->exec();
      delete dlg;
    }
  break;

  default:
    {
      if((itemid >= ID_PIXMAP) && (itemid < ID_PIXMAP + (int)backgroundPixmaps.count())) {
	QPixmap pm(backgroundPixmaps.at(itemid - ID_PIXMAP)->filePath());
	b->setPixmap(pm);
	kapp->getConfig()->writeEntry("Background", 2);
	s.sprintf("%d %d %d", c.red(), c.green(), c.blue());
	kapp->getConfig()->writeEntry("BackgroundPixmap",
				      backgroundPixmaps.at(itemid - ID_PIXMAP)->filePath());
      } else if((itemid >= ID_OSPEED) && (itemid <= ID_OSPEED + 10)) {
	b->setAnimationSpeed(itemid - ID_OSPEED);
	kapp->getConfig()->writeEntry("AnimationSpeed", b->animationSpeed());
      } else
	KMsgBox::message(this, locale->translate("Information"), locale->translate("not yet implemented"));
    }
  }
  enableItems();
}


void App::slotScore() {
  int black, white;
  QString s1, s2;

  b->getScore(black, white);
  if(b->humanIs() == Score::BLACK) {
    s1 = kde_sprintf(locale->translate("You (%s): %d"),
	       locale->translate("blue"), black);
    s2 = kde_sprintf(locale->translate("Computer (%s): %d"),
	       locale->translate("red"), white);
  } else {
    s2 = kde_sprintf(locale->translate("You (%s): %d"),
		       locale->translate("red"), white);
    s1 = kde_sprintf(locale->translate("Computer (%s): %d"),
		       locale->translate("blue"), black);
  }

  sb->changeItem((char *)(const char *)s1, SB_SCOREH);
  sb->changeItem((char *)(const char *)s2, SB_SCOREC);
  enableItems();
}


void App::enableItems() {
  int i;

  menu->setItemEnabled(ID_VZOOMIN, b->canZoomIn());
  menu->setItemEnabled(ID_VZOOMOUT, b->canZoomOut());
  menu->setItemEnabled(ID_GSTOP, (bool)(b->getState() == Board::THINKING));
  tb->setItemEnabled(ID_VZOOMIN, b->canZoomIn());
  tb->setItemEnabled(ID_VZOOMOUT, b->canZoomOut());
  tb->setItemEnabled(ID_GSTOP, (bool)(b->getState() == Board::THINKING));  
  menu->setItemEnabled(ID_GCONTINUE, b->interrupted());

  // check size entry
  for(i = ID_VZOOM50; i < ID_VZOOM200; i += 10)
    menu->setItemChecked(i, (b->getZoom() + ID_VZOOMBASE == i));

  // check animation speed
  menu->setItemChecked(ID_OANIMATION, (bool)(b->animationSpeed() > 0));
  for(i = ID_OSPEED+1; i <= ID_OSPEED + 10; i++)
    menu->setItemChecked(i, (bool)(b->animationSpeed() == i - ID_OSPEED));
  menu->setItemEnabled(ID_OSPEED, (bool)(b->animationSpeed() > 0));
  menu->setItemEnabled(ID_GUNDO, (bool)(b->getMoveNumber() != 0));
  menu->setItemEnabled(ID_GNEW, (bool)(b->getMoveNumber() != 0));
  tb->setItemEnabled(ID_GUNDO, (bool)(b->getMoveNumber() != 0));

  // check sound
#ifdef HAVE_MEDIATOOL
  menu->setItemChecked(ID_OSOUND, (bool)(audioOK()));
#endif
}


void App::slotGameEnded(int color) {
  QString s;
  int winner, loser;

  sb->changeItem(locale->translate("End of game"), SB_TURN);
    
  // get the score
  if(color == Score::BLACK) 
    b->getScore(winner, loser);
  else
    b->getScore(loser, winner);
  
  if(color == Score::NOBODY) {
    playSound("drawn.wav");
    s = kde_sprintf(locale->translate("Game is drawn!\n\nYou     : %d\nComputer: %d"), winner, loser);
    KMsgBox::message(this, locale->translate("Game ended"), (const char *)s);
  } else if(b->humanIs() == color) {
    // calculate score
    int  st = b->getStrength();
    int sum = winner + loser;    
    float score= (float)winner / sum * 
                 (st - (ID_O2 - ID_OBASE) + 1) / (ID_O8 - ID_O2 + 1) * 
                 100.0;

    playSound("won.wav");
    s = kde_sprintf(locale->translate("Congratulations, you have won!\n\nYou     : %d\nComputer: %d\nYour rating %4.1f%%"), 
	      winner, loser, score);
    KMsgBox::message(this, locale->translate("Game ended"), (const char *)s);

    // create highscore entry
    HighScore hs;
    QString name = getPlayerName();
    // 中文更正：原为 strncpy(hs.name, (const char *)name, sizeof(hs.name) - 1)——名字超过 31 字节时不写
    // 终止符，且会把三字节的汉字从中间截断；现改用下方按 UTF-8 字符边界截断的 copyNameUtf8()，
    // 并先把整条记录清零（hs 的其余字段随后逐一赋值）。
    memset(&hs, 0, sizeof(hs));
    copyNameUtf8(hs.name, sizeof(hs.name), name.utf8().data());
    hs.color = b->humanIs();
    hs.winner = winner;
    hs.loser = loser;
    hs.rating = score;   
    hs.date = time((time_t*)0);

    int rank = insertHighscore(hs);
    if(rank != -1) {
      showHighscore(rank);
    }
  } else {
    playSound("lost.wav");
    s = kde_sprintf(locale->translate("You have lost the game!\n\nYou     : %d\nComputer: %d"), 
	      loser, winner);
    KMsgBox::message(this, locale->translate("Game ended"), (const char *)s);
  }
}


void App::slotTurn(int color) {
  QString s;

  if(color == Score::WHITE)
    s.sprintf("%s %s", locale->translate("Red's"), locale->translate("turn"));
  else if(color == Score::BLACK)
    s.sprintf("%s %s", locale->translate("Blue's"), locale->translate("turn"));
  else
    s = "";
  sb->changeItem(s.data(), SB_TURN);
}


void App::slotStrength(int st) {
  for(int i = ID_O2; i <= ID_O8; i++)
    menu->setItemChecked(i, (bool)(i == ID_OBASE + st));
}


void App::slotStatusChange(int) {
  bool oldstate = (bool)(b->getState() == Board::THINKING);
  enableItems();
  bool newstate = (bool)(b->getState() == Board::THINKING);

  if(newstate != oldstate) {
    if(newstate) // we are thinking now
      kapp->setOverrideCursor(waitCursor);
    if(oldstate) // stopped thinking
      kapp->restoreOverrideCursor();
  }
}


void App::slotIllegalMove() {
  if(!audioOK())
    kapp->beep();
  else
    playSound("illegalmove.wav");
}


bool App::isBetter(HighScore &hs, HighScore &than) {
  if(hs.rating > than.rating)
    return TRUE;
  else if(hs.rating < than.rating)
    return FALSE;
  // better if less pieces are set
  else if(hs.winner + hs.loser < than.winner + than.loser)
    return TRUE;
  else
    return FALSE;
}


int App::insertHighscore(HighScore &hs) {
  int i;

  if(highscore.size() == 0) {
    highscore.resize(1);
    highscore[0] = hs;
    writeHighscore();
    return 0;
  } else {
    HighScore last = highscore[highscore.size() - 1];
    if(isBetter(hs, last) || ((int)highscore.size() < HIGHSCORE_MAX)) {
      if((int)highscore.size() == HIGHSCORE_MAX)
	highscore[HIGHSCORE_MAX - 1] = hs;
      else {
	highscore.resize(highscore.size()+1);
	highscore[highscore.size() - 1] = hs;
      }

      // sort in new entry
      int bestsofar = highscore.size() - 1;
      for(i = highscore.size() - 1; i > 0; i--)
	if(highscore[i-1].rating < highscore[i].rating) {
	  // swap entries
	  HighScore temp = highscore[i-1];
	  highscore[i-1] = highscore[i];
	  highscore[i] = temp;
	  bestsofar = i - 1;
	}

      writeHighscore();
      return bestsofar;
    }
  }
  return -1;
}


// ┌─ What : 把 UTF-8 字节串形式的姓名复制进定长的 HighScore::name（32 字节）
// │  Why  : 姓名表用 "%s 其余字段" 的形式落盘，名字最多 31 字节。原来 strncpy(dst, src, 31) 在名字
// │         长于 31 字节时不写终止符（hs 是未清零的栈变量，之后 sprintf("%s") 一路越界读），
// │         并且会把一个三字节的汉字从中间截断，末尾留下半个字符显示成乱码。
// │  Who  : App::slotGameEnded（新纪录入库）、parseHighscoreLine（读回记录）
// │  When : 每次写/读最高分姓名
// │  Where: app.cpp
// │  How  : 伪代码——
// │          1. 先把 dst 清零（保证一定有终止符）
// │          2. 复制前 size-1 字节
// │          3. 末尾若只剩半个多字节字符（截点落在续字节上），由 dropIncompleteUtf8Tail 把该字符去掉
static void dropIncompleteUtf8Tail(char *s);

static void copyNameUtf8(char *dst, size_t size, const char *src)
{
  memset(dst, 0, size);
  strncpy(dst, src, size - 1);
  dropIncompleteUtf8Tail(dst);
}

// ┌─ What : 去掉被截断的 UTF-8 串末尾那半个多字节字符
// │  Why  : 见 copyNameUtf8。截断只可能发生在定长缓冲的末尾，所以只检查最后一个字符是否完整。
// │  Who  : copyNameUtf8
// │  When : 复制完之后
// │  Where: app.cpp
// │  How  : 伪代码——
// │          1. 从串尾往前找到最后一个字符的首字节（首字节形如 0xxxxxxx / 110xxxxx / 1110xxxx / 11110xxx，
// │             续字节形如 10xxxxxx）
// │          2. ASCII → 完整，不动
// │          3. 多字节首字节声明它还需要 2/3/4 个字节；首字节位置 + 声明长度 超过串长 → 只剩半个字符，
// │             在首字节处写 '\0' 去掉它
static void dropIncompleteUtf8Tail(char *s)
{
  size_t n = strlen(s);
  if(n == 0)
    return;
  size_t lead = n - 1;
  while(lead > 0 && ((((unsigned char)s[lead]) & 0xC0) == 0x80))
    lead--;
  unsigned char c = (unsigned char)s[lead];
  if((c & 0x80) == 0)
    return;
  size_t need = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : 2;
  if(lead + need > n)
    s[lead] = '\0';
}

// ┌─ What : 解析一条最高分记录「姓名 颜色 胜方子数 负方子数 评级 日期」
// │  Why  : 原实现 sscanf("%s %d %d %d %f %ld", (char *)&hs.name, ...)：① %s 不限宽度，配置里一个
// │         超过 31 字节的词就冲掉栈上的 HighScore；② 不查返回值——条目残缺时颜色/子数/评级/日期
// │         是未初始化的栈值，之后原样再写回配置、在「名人堂」里显示成乱值；③ %s 遇空格即止，
// │         姓名带空格（"John Doe"）时后五个字段全部错位。
// │  Who  : App::readHighscore
// │  When : 启动时读 [Hall of Fame] 组
// │  Where: app.cpp
// │  How  : 伪代码——
// │          1. 整条记录先清零
// │          2. 后五个字段从行尾按空格逐个取出来（日期、评级、负方子数、胜方子数、颜色），
// │             任一取不到、不是合法数字、或评级不是 0..1000 之间的有限数 → 返回 false
// │          3. 剩下的前缀去掉首尾空白就是姓名（允许含空格），为空 → 返回 false
// │          4. 姓名按 UTF-8 字符边界截到 31 字节后存入 name
static bool parseHighscoreLine(const QString &line0, HighScore &hs)
{
  memset(&hs, 0, sizeof(hs));
  QString line = line0.stripWhiteSpace();
  QString tok[5];
  for(int k = 0; k < 5; k++) {
    int pos = line.findRev(' ');
    if(pos < 0)
      return false;
    tok[k] = line.mid(pos + 1);
    line.truncate(pos);
  }

  bool ok;
  hs.date = (time_t)tok[0].toLong(&ok);
  if(!ok) return false;
  hs.rating = tok[1].toFloat(&ok);
  // 中文补充：TQString::toFloat 把 "nan" 也当合法数字（返回 nan 且 ok 为真），评级必须落在正常范围内
  // （最高 100%）；NaN 与任何数比较都为假，所以下面一个条件同时挡住 NaN、inf 与离谱的评级。
  if(!ok || !(hs.rating >= 0.0f && hs.rating <= 1000.0f)) return false;
  hs.loser = tok[2].toInt(&ok);
  if(!ok) return false;
  hs.winner = tok[3].toInt(&ok);
  if(!ok) return false;
  hs.color = tok[4].toInt(&ok);
  if(!ok) return false;

  line = line.stripWhiteSpace();
  if(line.isEmpty())
    return false;

  TQCString utf8 = line.utf8();
  copyNameUtf8(hs.name, sizeof(hs.name), utf8.data());
  return true;
}

void App::readHighscore() {
  int i;
  QString s, e, grp;
  KConfig *conf = kapp->getConfig();

  highscore.resize(0);
  i = 0;
  bool eol = FALSE;
  grp = conf->group();
  conf->setGroup("Hall of Fame");
  while ((i < HIGHSCORE_MAX) && !eol) {
    s.sprintf("Highscore_%d", i);
    if(conf->hasKey(s)) {
      e = conf->readEntry(s.data());

      // ┌─ What : 逐条解析名人堂记录；有一条不完整就在这里停住并给中文告警
      // │  Why  : 见 parseHighscoreLine；原来条目值为空时 (const char *)e 得到空指针直接喂给
      // │         sscanf 也会崩溃，这里一并避开
      // │  Who  : App::readHighscore（构造函数里调用）
      // │  When : 启动时
      // │  Where: ~/.kderc 的 [Hall of Fame] 组 Highscore_N 条目
      // │  How  : 伪代码——读出条目 → parseHighscoreLine 失败 → 告警并置 eol；成功 → 追加进表
      HighScore hs;
      if(!parseHighscoreLine(e, hs)) {
	tqWarning("kreversi: 配置 [Hall of Fame] 的 %s 不是一条完整的记录，其后的条目不再读入", s.data());
	eol = TRUE;
      } else {
	highscore.resize(i+1);
	highscore[i] = hs;
      }
    } else
      eol = TRUE;
    i++;
  }

  // restore old group
  conf->setGroup(grp.data());
}


void App::writeHighscore() {
  int i;
  QString s, e, grp;
  KConfig *conf = kapp->getConfig();

  grp = conf->group();
  conf->setGroup("Hall of Fame");
  for(i = 0; i < (int)highscore.size(); i++) {
    s.sprintf("Highscore_%d", i);
    HighScore hs = highscore[i];
    e.sprintf("%s %d %d %d %f %ld", 
	      hs.name, hs.color, hs.winner,
	      hs.loser, hs.rating, hs.date);
    conf->writeEntry(s, e);
  }
  
  // restore old group
  conf->setGroup(grp.data());
}

int MAX(int a, int b) {
  if(a > b)
    return a;
  else
    return b;
}

void App::showHighscore(int focusitem) {
  // this may look a little bit confusing...
  QDialog *dlg = new QDialog(0, locale->translate("Hall of Fame"), TRUE);
  dlg->setCaption(locale->translate("KReversi: Hall Of Fame"));

  QVBoxLayout *tl = new QVBoxLayout(dlg, 10);
  
  QLabel *l = new QLabel(locale->translate("KReversi: Hall Of Fame"), dlg);
  QFont f = font();
  f.setPointSize(24);
  f.setBold(TRUE);
  l->setFont(f);
  l->setFixedSize(l->sizeHint());
  l->setFixedWidth(l->width() + 32);
  l->setAlignment(AlignCenter);
  tl->addWidget(l);

  // insert highscores in a gridlayout
  QGridLayout *table = new QGridLayout(12, 5, 5);
  tl->addLayout(table, 1);

  // add a separator line
  KSeparator *sep = new KSeparator(dlg);
  table->addMultiCellWidget(sep, 1, 1, 0, 4);

  // add titles
  f = font();
  f.setBold(TRUE);
  l = new QLabel(locale->translate("Rank"), dlg);
  l->setFont(f);
  l->setMinimumSize(l->sizeHint());
  table->addWidget(l, 0, 0);
  l = new QLabel(locale->translate("Name"), dlg);
  l->setFont(f);
  l->setMinimumSize(l->sizeHint());
  table->addWidget(l, 0, 1);
  l = new QLabel(locale->translate("Color"), dlg);
  l->setFont(f);
  l->setMinimumSize(l->sizeHint());
  table->addWidget(l, 0, 2);
  l = new QLabel(locale->translate("Score"), dlg);
  l->setFont(f);
  l->setMinimumSize(l->sizeHint());
  table->addWidget(l, 0, 3);
  l = new QLabel(locale->translate("Rating"), dlg);
  l->setFont(f);
  l->setMinimumSize(l->sizeHint());
  table->addWidget(l, 0, 4);
  
  QString s;
  QLabel *e[10][5];
  unsigned i, j;

  for(i = 0; i < 10; i++) {
    const char *color = 0;
    HighScore hs;
    if(i < highscore.size()) {
      hs = highscore[i];
      if(hs.color == Score::BLACK)
	color = locale->translate("blue");
      else
	color = locale->translate("red");
    }
    
    // insert rank    
    s.sprintf("%d", i+1);
    e[i][0] = new QLabel(s.data(), dlg);

    // insert name
    if(i < highscore.size())
      e[i][1] = new QLabel(hs.name, dlg);
    else
      e[i][1] = new QLabel("", dlg);

    // insert color
    if(i < highscore.size())
      e[i][2] = new QLabel(color, dlg);
    else
      e[i][2] = new QLabel("", dlg);

    // insert score
    if(i < highscore.size())
      s.sprintf("%d/%d", hs.winner, hs.loser);
    else
      s = "";
    e[i][3] = new QLabel(s.data(), dlg);
    
    // insert rating
    if(i < highscore.size())
      s.sprintf("%3.0f", hs.rating);
    else
      s = "";
    e[i][4] = new QLabel(s.data(), dlg);
  }

  f = font();
  f.setBold(TRUE);
  f.setItalic(TRUE);
  for(i = 0; i < 10; i++)
    for(j = 0; j < 5; j++) {
      e[i][j]->setMinimumSize(e[i][j]->sizeHint());
      if((int)i == focusitem)
	e[i][j]->setFont(f);
      table->addWidget(e[i][j], i+2, j, AlignCenter);	
    }
    
  QPushButton *b = new QPushButton(locale->translate("Close"), dlg);
  if(style().inherits("TQMotifStyle"))
    b->setFixedSize(b->sizeHint().width() + 10,
		    b->sizeHint().height() + 10);
  else
    b->setFixedSize(b->sizeHint());

  // connect the "Close"-button to done
  connect(b, SIGNAL(clicked()),
	  dlg, SLOT(accept()));
  b->setDefault(TRUE);
  b->setFocus();

  // make layout
  tl->addSpacing(10);
  tl->addWidget(b);
  tl->activate();
  tl->freeze();

  playSound("hof.wav");
  dlg->exec();
  delete dlg;
}


QString App::getPlayerName() {
  QDialog *dlg = new QDialog(this, "Hall Of Fame", TRUE);

  QLabel  *l1  = new QLabel(locale->translate("You've made in into the \"Hall Of Fame\".Type in\nyour name so mankind will always remember\nyour cool rating."), dlg);
  l1->setFixedSize(l1->sizeHint());

  QLabel *l2 = new QLabel(locale->translate("Your name:"), dlg);
  l2->setFixedSize(l2->sizeHint());

  QLineEdit *e = new QLineEdit(dlg);
  e->setText("XXXXXXXXXXXXXXXX");
  e->setMinimumWidth(e->sizeHint().width());
  e->setFixedHeight(e->sizeHint().height());
  e->setText("");
  e->setFocus();

  QPushButton *b = new QPushButton(i18n("OK"), dlg);
  b->setDefault(TRUE);
  if(style().inherits("TQMotifStyle"))
    b->setFixedSize(b->sizeHint().width() + 10,
		    b->sizeHint().height() +10);
  else
    b->setFixedSize(b->sizeHint());
  connect(b, SIGNAL(released()), dlg, SLOT(accept()));
  connect(e, SIGNAL(returnPressed()), 
	  dlg, SLOT(accept()));

  // create layout
  QVBoxLayout *tl = new QVBoxLayout(dlg, 10);
  QHBoxLayout *tl1 = new QHBoxLayout();
  tl->addWidget(l1);
  tl->addSpacing(5);
  tl->addLayout(tl1);
  tl1->addWidget(l2);
  tl1->addWidget(e);
  tl->addSpacing(5);
  tl->addWidget(b);
  tl->activate();
  tl->freeze();

  dlg->exec();

  QString s = e->text();
  delete dlg;

  if(s.length() == 0)
    s = " ";
  return s;
}

void App::slotBarChanged() {
  KConfig *conf = kapp->getConfig();
  if(conf) {
    conf->writeEntry("Menubar_Pos", (int)(menu->menuBarPos()));
    conf->writeEntry("Toolbar_1_Pos", (int)(tb->barPos()));
  }
}

void App::saveProperties(KConfig *c) {  
  // make sure options are written
  kapp->getConfig()->sync();
  b->saveGame(c);
}

void App::readProperties(KConfig *c) {
  b->loadGame(c);
}

#include "app.moc"
