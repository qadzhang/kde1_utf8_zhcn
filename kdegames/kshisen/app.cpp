/* Yo Emacs, this is -*- C++ -*-
 *******************************************************************
 *******************************************************************
 *
 *
 * KSHISEN
 *
 *
 *******************************************************************
 *
 * A japanese game similar to mahjongg
 *
 *******************************************************************
 *
 * created 1997 by Mario Weilguni <mweilguni@sime.com>
 *
 *******************************************************************
 *
 * This file is part of the KDE project "KSHISEN"
 *
 * KSHISEN is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * KSHISEN is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with KSHISEN; see the file COPYING.  If not, write to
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
#include "app.h"
#include "version.h"

#include <kapp.h>
#include <kmsgbox.h>
#include <qtimer.h>
#include <qaccel.h>
#include <kiconloader.h>
#include <kseparator.h>
#include <qlayout.h>
#include <qmsgbox.h>
#include "debug.h"
#include <math.h>

#define ID_FQUIT	101

#define ID_GUNDO	201
#define ID_GREDO	202
#define ID_GHOF		203
#define ID_GRESTART	204
#define ID_GNEW		205
#define ID_GHINT	206
#define ID_GISSOLVE	207

#ifdef DEBUGGING
#define ID_GFINISH      220
#endif

#define ID_OSIZE1	300
#define ID_OSIZE2	301
#define ID_OSIZE3	302
#define ID_OSIZE4	303
#define ID_OSIZE5	304
//#define ID_OSIZECUSTOM	305
#define ID_OSPEED1	306
#define ID_OSPEED2	307
#define ID_OSPEED3	308
#define ID_OSPEED4	309
#define ID_OSPEED5	310
#define ID_OLVL1	311
#define ID_OLVL2	312
#define ID_OLVL3	313
#define ID_OSOLVABLE	314

#define ID_HTUTORIAL	901
#define ID_HHELP	900	

static int size_x[5] = {14, 18, 24, 26, 30};
static int size_y[5] = { 6,  8, 12, 14, 16};
static int DELAY[5] = {125, 250, 500, 750, 1000};

/* ┌─ What: 把配置里读回的命令号夹到它所属菜单项的编号区间内
   │ Why  : 三个「Speed / Size / Level」键读回来后直接交给 menuCallback() 执行，
   │         不查范围。菜单项编号与命令编号是同一套数字：值被手改成 101 时
   │         启动即执行「退出」，改成别的编号就执行别的命令
   │ Who  : App::App() 读配置的三个调用点
   │ When : 每次启动
   │ Where: kshisen/app.cpp
   │ How  : 伪代码——v 落在 [lo, hi] 内原样返回；否则返回 def（越界值当作没配置） */
static int idInRange(int v, int lo, int hi, int def)
{
  return (v >= lo && v <= hi) ? v : def;
}

/* ┌─ What: 把定长缓冲里的 UTF-8 串收尾到最后一个完整字符
   │ Why  : 名字按字节数截断（31 字节 / 读回的 30 字节）可能落在一个汉字的中间，
   │         残缺的尾巴显示成替换符，写回配置后每次读出都带着
   │ Who  : App::slotEndOfGame()（写入前）、App::readHighscore()（读出后）
   │ When : 每次对 HighScore::name 截断之后
   │ Where: kshisen/app.cpp
   │ How  : 伪代码——
   │         缓冲为空 → 返回
   │         p 从末尾回溯到最后一个非续字节（前导或 ASCII）
   │         由前导字节得出该字符应有几个字节 need
   │         实际剩的字节数 < need → 最后一个字符残缺，在前导处截断 */
static void utf8TrimTail(char *buf)
{
  int L = strlen(buf);
  if (L <= 0)
    return;
  int p = L - 1;
  while (p > 0 && ((unsigned char)buf[p] & 0xC0) == 0x80)
    p--;
  unsigned char lead = (unsigned char)buf[p];
  int need = 1;
  if ((lead & 0xE0) == 0xC0)
    need = 2;
  else if ((lead & 0xF0) == 0xE0)
    need = 3;
  else if ((lead & 0xF8) == 0xF0)
    need = 4;
  if (L - p < need)
    buf[p] = '\0';
}

extern int MAX(int, int);

App::App() : KTopLevelWidget() {
  locale = kapp->getLocale();
  setCaption(i18n("Shisen-Sho"));
  readHighscore();

  cheat = FALSE;

  // create menu
  mb = new KMenuBar(this);
  QPopupMenu *fm = new QPopupMenu;
  fm->insertItem(i18n("&Quit"), ID_FQUIT);

  QPopupMenu *gm = new QPopupMenu;
  gm->insertItem(i18n("&Undo"), ID_GUNDO);
  gm->insertItem(i18n("&Redo"), ID_GREDO);
  gm->insertSeparator();
  gm->insertItem(i18n("Get &hint"), ID_GHINT);
  gm->insertSeparator();
  gm->insertItem(i18n("&New game"), ID_GNEW);
  gm->insertItem(i18n("Res&tart game"), ID_GRESTART);
  gm->insertSeparator();
  gm->insertItem(i18n("Is game solvable?"), ID_GISSOLVE);
  gm->insertSeparator();
  gm->insertItem(i18n("&Hall of Fame"), ID_GHOF);
#ifdef DEBUGGING
  gm->insertSeparator();
  gm->insertItem(i18n("&Finish"), ID_GFINISH);
#endif

  QPopupMenu *om = new QPopupMenu;
  om->setCheckable(TRUE);
  QPopupMenu *om_s = new QPopupMenu;
  om_s->setCheckable(TRUE);
  om_s->insertItem(i18n("14x6"), ID_OSIZE1);
  om_s->insertItem(i18n("18x8"), ID_OSIZE2);
  om_s->insertItem(i18n("24x12"), ID_OSIZE3);
  om_s->insertItem(i18n("26x14"), ID_OSIZE4);
  om_s->insertItem(i18n("30x16"), ID_OSIZE5);
  //om_s->insertItem(i18n("Custom size..."), ID_OSIZECUSTOM);
  QPopupMenu *om_sp = new QPopupMenu;
  om_sp->setCheckable(TRUE);
  om_sp->insertItem(i18n("Very fast"), ID_OSPEED1);
  om_sp->insertItem(i18n("Fast"), ID_OSPEED2);
  om_sp->insertItem(i18n("Medium"), ID_OSPEED3);
  om_sp->insertItem(i18n("Slow"), ID_OSPEED4);
  om_sp->insertItem(i18n("Very slow"), ID_OSPEED5);
  QPopupMenu *om_l = new QPopupMenu;
  om_l->insertItem(i18n("Easy"), ID_OLVL1);
  om_l->insertItem(i18n("Medium"), ID_OLVL2);
  om_l->insertItem(i18n("Hard"), ID_OLVL3);

  QPopupMenu *help = kapp->getHelpMenu(true, QString(i18n("Shisen-Sho"))
                                         + " " + KSHISEN_VERSION
                                         + i18n("\n\nby Mario Weilguni")
                                         + " (mweilguni@sime.com)");    


  mb->insertItem(i18n("&File"), fm);
  mb->insertItem(i18n("&Game"), gm);
  om->insertItem(i18n("Si&ze"), om_s);
  om->insertItem(i18n("S&peed"), om_sp);
  om->insertItem(i18n("&Level"), om_l);
  om->insertItem(i18n("Disallow unsolvable games"), ID_OSOLVABLE);
  mb->insertItem(i18n("&Options"), om);
  mb->insertSeparator();
  mb->insertItem(i18n("&Help"), help);

  mb->setAccel(CTRL+Key_Q, ID_FQUIT);
  mb->setAccel(CTRL+Key_Z, ID_GUNDO);
  mb->setAccel(CTRL+Key_N, ID_GNEW);
  mb->setAccel(CTRL+Key_D, ID_GREDO);
  mb->setAccel(CTRL+Key_R, ID_GRESTART);
  mb->setAccel(CTRL+Key_H, ID_GHINT);
  mb->setAccel(Key_F1, ID_HHELP);

  mb->show();
  setMenu(mb);

  b = new Board(this);  
  setView(b);
  b->show();

  sb = new KStatusBar(this);
  sb->insertItem(i18n("Your time: XX:XX:XX"), 1);
  sb->insertItem(i18n("Cheat mode"), 2);
  sb->show();
  setStatusBar(sb);
  sb->changeItem("", 2);

  tb = new KToolBar(this);
  connect(tb, SIGNAL(clicked(int)),
	  this, SLOT(menuCallback(int)));
  KIconLoader *il = kapp->getIconLoader();
  tb->insertButton(il->loadIcon("exit.xpm"), 
		   ID_FQUIT, TRUE, i18n("Quit"));
  tb->insertButton(il->loadIcon("back.xpm"), 
		   ID_GUNDO, TRUE, i18n("Undo"));
  tb->insertButton(il->loadIcon("forward.xpm"), 
		   ID_GREDO, TRUE, i18n("Redo"));
  tb->insertButton(il->loadIcon("help.xpm"), 
		   ID_HHELP, TRUE, i18n("Help"));
  tb->show();
  addToolBar(tb);
  updateRects();

  connect(mb, SIGNAL(activated(int)),
	  this, SLOT(menuCallback(int)));

  connect(b, SIGNAL(changed()),
	  this, SLOT(enableItems()));

  connect(b, SIGNAL(sizeChange()),
	  this, SLOT(sizeChanged()));

  // load default settings
  KConfig *conf = kapp->getConfig();
  int i;
  /* [KDE1 Revival 2026-12] 三个键读回后先夹到各自的编号区间（见 idInRange）：
     越界值按「没配置」处理，走缺省项 */
  i = idInRange(conf->readNumEntry("Speed", ID_OSPEED3),
		ID_OSPEED1, ID_OSPEED5, ID_OSPEED3);
  menuCallback(i); // what a hack

  i = idInRange(conf->readNumEntry("Size", ID_OSIZE2),
		ID_OSIZE1, ID_OSIZE5, ID_OSIZE2);
  //if(i == ID_OSIZECUSTOM)
  //printf("CUSTOM SIZE, TODO\n");
  //  else
    menuCallback(i);

  QTimer *t = new QTimer(this);
  t->start(1000);
  connect(t, SIGNAL(timeout()),
	  this, SLOT(updateScore()));
  updateScore();

  connect(b, SIGNAL(endOfGame()),
 	  this, SLOT(slotEndOfGame()));

  bool _b;
  _b = conf->readNumEntry("Solvable", 1) > 0;
  b->setSolvableFlag(_b);
  mb->setItemChecked(ID_OSOLVABLE, 
		     b->getSolvableFlag());

  kapp->processEvents();
  i = idInRange(conf->readNumEntry("Level", ID_OLVL2),
		ID_OLVL1, ID_OLVL3, ID_OLVL2);
  menuCallback(i);

  sizeChanged();
  enableItems();
}

App::~App() {
  delete tb;
  delete mb;
  delete b;
  delete sb;
}

void App::menuCallback(int id) {
  int i;

  if ( id < 10 )		// Use default help menu
    return;

  switch(id) {
  case ID_FQUIT:
    /* ┌─ What: 退出只通知事件循环结束，删除 App 的工作交给 main()（事件循环返回之后）
       │ Why  : 原写作 delete this; kapp->quit();——在槽里删除自己。发信号的 KMenuBar /
       │         工具栏 / 弹出菜单都是本对象的子对象，delete this 会把它们一并析构；
       │         信号发射代码（TQObject::activate_signal 的连接表迭代器、菜单项激活
       │         之后的收尾）返回后还要访问发送者，访问的是刚释放的内存（释放后使用）。
       │         菜单项、Ctrl+Q、工具栏退出按钮三条路径都经过这里
       │ Who  : App::menuCallback() 的「退出」分支
       │ When : 用户退出时
       │ Where: kshisen/app.cpp；配套改动在 main.cpp（exec() 返回后 delete app）
       │ How  : 伪代码——
       │         kapp->quit() 让主事件循环返回 → main() 里 delete app → 析构在事件循环
       │         之外、槽栈之外进行；窗口管理器关闭主窗口的路径同样走 main() 的删除 */
    kapp->quit();
    return;
    break;

  case ID_GISSOLVE:
    if(b->solvable())
      KMsgBox::message(this, i18n("Information"),
		       i18n("This game is solveable"));
    else
      KMsgBox::message(this, i18n("Information"),
		       i18n("This game is NOT solveable"));
    break;

  case ID_GHINT:
    b->getHint();
    cheat = TRUE;
    sb->changeItem(i18n("Cheat mode"), 2);
    break;

  case ID_GHOF:
    showHighscore();
    break;

  case ID_GNEW:
    b->newGame();
    cheat = FALSE;
  sb->changeItem("", 2);
    break;

  case ID_GRESTART:
    b->setUpdatesEnabled(FALSE);
    while(b->canUndo())
      b->undo();
    b->setUpdatesEnabled(TRUE);
    b->update();
    break;

  case ID_GUNDO:
    if(b->canUndo()) {
      b->undo();
      cheat = TRUE;
      sb->changeItem(i18n("Cheat mode"), 2);
    }
    break;

  case ID_GREDO:
    if(b->canRedo()) 
      b->redo();
    break;

#ifdef DEBUGGING
  case ID_GFINISH:
    b->finish();
    break;
#endif

  case ID_OSOLVABLE:
    b->setSolvableFlag(!b->getSolvableFlag());
    kapp->getConfig()->writeEntry("Solvable", (int)b->getSolvableFlag());
    mb->setItemChecked(id, b->getSolvableFlag());
    break;

  case ID_OLVL1:
  case ID_OLVL2:
  case ID_OLVL3:
    for(i = ID_OLVL1; i <= ID_OLVL3; i++)
      mb->setItemChecked(i, i == id);
    b->setShuffle((id - ID_OLVL1) * 4 + 1);
    b->newGame();
    kapp->getConfig()->writeEntry("Level", id);
    break;
   
  case ID_OSIZE1:
  case ID_OSIZE2:
  case ID_OSIZE3:
  case ID_OSIZE4:
  case ID_OSIZE5:
    {
      b->setSize(size_x[id-ID_OSIZE1], size_y[id-ID_OSIZE1]);
      b->newGame();
      for(i = ID_OSIZE1; i <= ID_OSIZE5; i++)
	mb->setItemChecked(i, FALSE);
      mb->setItemChecked(id, TRUE);
      kapp->getConfig()->writeEntry("Size", id);
    }
    break;

    //  case ID_OSIZECUSTOM:
    //printf("CUSTOM SIZE\n");
    //break;

  case ID_OSPEED1:
  case ID_OSPEED2:
  case ID_OSPEED3:
  case ID_OSPEED4:
  case ID_OSPEED5:
    b->setDelay(DELAY[id - ID_OSPEED1]);
    for(i = ID_OSPEED1; i <= ID_OSPEED5; i++)
      mb->setItemChecked(i, i == id);
    break;

  case ID_HTUTORIAL:
    printf("ENTER TUTORIAL\n");
    break;

  case ID_HHELP:
    KApplication::getKApplication()->invokeHTMLHelp("", ""); 
    break;

  default:
    printf("kshisen: unimplemented command %d\n", id);
  }

  enableItems();
}

void App::enableItems() {
  mb->setItemEnabled(ID_GUNDO, b->canUndo());
  mb->setItemEnabled(ID_GREDO, b->canRedo());
  mb->setItemEnabled(ID_GRESTART, b->canUndo());
  tb->setItemEnabled(ID_GUNDO, b->canUndo());
  tb->setItemEnabled(ID_GREDO, b->canRedo());
  tb->setItemEnabled(ID_GRESTART, b->canUndo());
}

void App::sizeChanged() {
  b->setFixedSize(b->sizeHint());
  updateRects();
}

void App::slotEndOfGame() {
  if(b->tilesLeft() > 0)
    KMsgBox::message(this, i18n("End of game"),
		     i18n("No more moves possible!"));
  else {
    // create highscore entry
    /* [KDE1 Revival 2026-12] HighScore 是栈上的聚合，原代码只给 seconds/x/y/date 赋值，
       name 靠 strncpy 填：名字达到 31 字节时 strncpy 不写终止符、第 32 字节保持栈上
       的旧值，名人堂与配置文件里的名字后面拖着乱码直到碰到 0。先整体清零 */
    HighScore hs;
    memset(&hs, 0, sizeof(hs));
    hs.seconds = b->getTimeForGame();
    hs.x = b->x_tiles();
    hs.y = b->y_tiles();

    // check if we made it into Top10
    bool isHighscore = FALSE;
    if(highscore.size() < HIGHSCORE_MAX)
      isHighscore = TRUE;
    else if(isBetter(hs, highscore[HIGHSCORE_MAX-1]))
      isHighscore = TRUE;

    if(isHighscore) {
      QString name = getPlayerName();
      /* [KDE1 Revival 2026-12] 名字最多保留 30 字节（与 writeHighscore/readHighscore
         的 %30c 对称），按 UTF-8 字符边界收尾：31 字节处可能截在汉字中间 */
      strncpy(hs.name, (const char *)name, sizeof(hs.name) - 2);
      hs.name[sizeof(hs.name) - 2] = '\0';
      utf8TrimTail(hs.name);
      hs.date = time((time_t*)0);
      hs.x = b->x_tiles();
      hs.y = b->y_tiles();
      int rank = insertHighscore(hs);
      showHighscore(rank);
    } else {
      QString s;
      /* [KDE1 Revival 2026-12] 翻译格式串走 kde_sprintf：TQString::sprintf 把译文按 Latin-1 逐字节升位，中文全是方框 */
      s = kde_sprintf(
		i18n("Congratulations! You made it in %02d:%02d:%02d"),
		b->getTimeForGame()/3600,
		(b->getTimeForGame() / 60)  % 60,
		b->getTimeForGame() % 60);
      
      KMsgBox::message(this, i18n("End of game"), s.data());
    }
  }

  cheat = FALSE;
  sb->changeItem("", 2);
  b->newGame();
}

void App::updateScore() {
  QString s;
  /* [KDE1 Revival 2026-12] 同上：原来状态栏整行方框（上机巡检截图实锤） */
  s = kde_sprintf(
	    i18n("Your time: %02d:%02d:%02d"),
	    b->getTimeForGame()/3600,
	    (b->getTimeForGame() / 60)  % 60,
	    b->getTimeForGame() % 60);

  sb->changeItem(s.data(), 1);
}

QString App::getPlayerName() {
  QDialog *dlg = new QDialog(this, "Hall Of Fame", TRUE);

  QLabel  *l1  = new QLabel(i18n("You've made in into the \"Hall Of Fame\".Type in\nyour name so mankind will always remember\nyour cool rating."), dlg);
  l1->setFixedSize(l1->sizeHint());

  QLabel *l2 = new QLabel(i18n("Your name:"), dlg);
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

int App::getScore(HighScore &hs) {
  double ntiles = hs.x*hs.y;
  /* [KDE1 Revival 2026-12] 配置里的成绩用时为 0 或负数（条目损坏）时，原来的
     ntiles/0.0 得到无穷大，再转 int 是未定义行为（x86 上得到 INT_MIN）。
     非正的用时按 1 秒计 */
  int seconds = (hs.seconds > 0) ? hs.seconds : 1;
  double tilespersec = ntiles/(double)seconds;
  
  double sizebonus = sqrt(ntiles/(double)(14.0 * 6.0));
  double points = tilespersec / 0.14 * 100.0;
  return (int)(points * sizebonus);
}

bool App::isBetter(HighScore &hs, HighScore &than) {
  if(getScore(hs) > getScore(than))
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
    if(isBetter(hs, last) || (highscore.size() < HIGHSCORE_MAX)) {
      if(highscore.size() == HIGHSCORE_MAX)
	highscore[HIGHSCORE_MAX - 1] = hs;
      else {
	highscore.resize(highscore.size()+1);
	highscore[highscore.size() - 1] = hs;
      }

      // sort in new entry
      int bestsofar = highscore.size() - 1;
      for(i = highscore.size() - 1; i > 0; i--)
	if(isBetter(highscore[i], highscore[i-1])) {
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


void App::readHighscore() {
  int i;
  QString s, e, grp;
  KConfig *conf = kapp->getConfig();

  highscore.resize(0);
  i = 0;
  bool eol = FALSE;
  grp = conf->group();
  conf->setGroup("Hall of Fame");
  while ((i < (int)HIGHSCORE_MAX) && !eol) {
    s.sprintf("Highscore_%d", i);
    if(conf->hasKey(s)) {
      e = conf->readEntry(s.data());

      /* ┌─ What: 读回一条名人堂记录；前四项解析不全就不收
         │ Why  : 原代码只清了 name，x/y/seconds/date 在 sscanf 失败时是栈上的旧值
         │         （棋盘尺寸、用时是垃圾数——显示天文数字，getScore 还可能除以 0）
         │ Who  : App::readHighscore()
         │ When : 每次启动
         │ Where: kshisen/app.cpp；配置的 [Hall of Fame] 组 Highscore_N
         │ How  : 伪代码——
         │         整条清零 → sscanf("%d %d %d %ld %30c") → 不足四项：条目损坏，
         │         表当作到此为止 → break；否则 %30c 按字节截的名字做 UTF-8 收尾 */
      HighScore hs;
      memset(&hs, 0, sizeof(hs));
      if (sscanf((const char *)e, "%d %d %d %ld %30c",
		 &hs.x, &hs.y, &hs.seconds, &hs.date, (char*)&hs.name) < 4)
	break;
      utf8TrimTail(hs.name);
      highscore.resize(i+1);
      highscore[i] = hs;
    } else
      eol = TRUE;
    i++;
  }

//   // freshly installed, add my own highscore
//   if(highscore.size() == 0) {
//     HighScore hs;
//     hs.x = 28;
//     hs.y = 16;
//     hs.seconds = 367;
//     strcpy(hs.name, "Mario");
//     highscore.resize(1);
//     highscore[0] = hs;
//   }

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
    e.sprintf("%d %d %d %ld %30s",
	      hs.x, hs.y, hs.seconds, hs.date, hs.name);
    conf->writeEntry(s, e);
  }
  
  // restore old group
  conf->setGroup(grp.data());
}

void App::showHighscore(int focusitem)  {
  // this may look a little bit confusing...
  QDialog *dlg = new QDialog(0, i18n("Hall Of Fame"), TRUE);
  dlg->setCaption(i18n("Shisen-Sho: Hall Of Fame"));

  QVBoxLayout *tl = new QVBoxLayout(dlg, 10);
  
  QLabel *l = new QLabel(i18n("Hall Of Fame"), dlg);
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
  l = new QLabel(i18n("Rank"), dlg);
  l->setFont(f);
  l->setMinimumSize(l->sizeHint());
  table->addWidget(l, 0, 0);
  l = new QLabel(i18n("Name"), dlg);
  l->setFont(f);
  l->setMinimumSize(l->sizeHint());
  table->addWidget(l, 0, 1);
  l = new QLabel(i18n("Time"), dlg);
  l->setFont(f);
  l->setMinimumSize(l->sizeHint());
  table->addWidget(l, 0, 2);
  l = new QLabel(i18n("Size"), dlg);
  l->setFont(f);
  l->setMinimumSize(l->sizeHint());
  table->addWidget(l, 0, 3);
  l = new QLabel(i18n("Score"), dlg);
  l->setFont(f);
  l->setMinimumSize(l->sizeHint());
  table->addWidget(l, 0, 4);
  
  QString s;
  QLabel *e[10][5];
  unsigned i, j;

  for(i = 0; i < 10; i++) {
    HighScore hs;
    if(i < highscore.size())
      hs = highscore[i];   
    
    // insert rank    
    s.sprintf("%d", i+1);
    e[i][0] = new QLabel(s.data(), dlg);

    // insert name
    if(i < highscore.size())
      e[i][1] = new QLabel(hs.name, dlg);
    else
      e[i][1] = new QLabel("", dlg);

    // insert time
    QTime ti(0,0,0);
    if(i < highscore.size()) {
      ti = ti.addSecs(hs.seconds);
      s.sprintf("%02d:%02d:%02d", ti.hour(), ti.minute(), ti.second());
      e[i][2] = new QLabel(s.data(), dlg);
    } else
      e[i][2] = new QLabel("", dlg);

    // insert size
    if(i < highscore.size()) 
      s.sprintf("%d x %d", hs.x, hs.y);
    else
      s = "";
    e[i][3] = new QLabel(s.data(), dlg);

    // insert score
    if(i < highscore.size()) 
      s.sprintf("%d", getScore(hs));
    else
      s = "";
    e[i][4] = new QLabel(s.data(), dlg);
    e[i][4]->setAlignment(AlignRight);
  }

  f = font();
  f.setBold(TRUE);
  f.setItalic(TRUE);
  for(i = 0; i < 10; i++)
    for(j = 0; j < 5; j++) {
      e[i][j]->setMinimumHeight(e[i][j]->sizeHint().height());
      if(j == 1)
	e[i][j]->setMinimumWidth(MAX(e[i][j]->sizeHint().width(), 100));
      else
	e[i][j]->setMinimumWidth(MAX(e[i][j]->sizeHint().width(), 60));
      if((int)i == focusitem)
	e[i][j]->setFont(f);
      table->addWidget(e[i][j], i+2, j, AlignCenter);	
    }
    
  QPushButton *b = new QPushButton(i18n("Close"), dlg);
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

  dlg->exec();
  delete dlg;
}

#include "app.moc"
