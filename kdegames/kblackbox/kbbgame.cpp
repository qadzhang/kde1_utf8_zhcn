//
// KBlackbox
//
// A simple game inspired by an emacs module
// 
// File: kbbgame.cpp
//
// The implementation of the KBBGame widget
// 

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <config.h>

#include <qpopmenu.h>
#include <qkeycode.h>
#include <qlabel.h>
#include <qpushbt.h>
#include <qtooltip.h> 
#include <qstring.h>
#include <qmsgbox.h> 
#include <stdlib.h>
#include <time.h>

#include <kapp.h>
#include <ktopwidget.h>
#include <kmenubar.h>
#include <kiconloader.h>
#include <klocale.h>
#define trans klocale   

#include "kbbgame.h"
#include "util.h"
#include "version.h"

/*
  Names of pixmap files.
*/

const char *pFNames[NROFTYPES] = {
  "white.xpm",
  "gray.xpm",
  "green.xpm",
  "red.xpm",
  "blue.xpm",
  "cyan.xpm",
  "brown.xpm",
  "green2.xpm"
};

/*
   Creates the KBBGame widget and sets saved options (if any).
*/

KBBGame::KBBGame() : KTopLevelWidget()     
{
  int i;

  setCaption(QString("KBlackBox ")+KBVERSION);

  menu                = new KMenuBar(this, "menu");
  QPopupMenu *game    = new QPopupMenu;
  QPopupMenu *file    = new QPopupMenu;
  sizesm  = new QPopupMenu;
  ballsm  = new QPopupMenu;
  QPopupMenu *help = new QPopupMenu;
  options = new QPopupMenu;
 
  CHECK_PTR( file );
  CHECK_PTR( game );
  CHECK_PTR( help );
  CHECK_PTR( sizesm );
  CHECK_PTR( ballsm );
  CHECK_PTR( options );
  CHECK_PTR( menu );

  help->insertItem( trans->translate("&Help"), ID_HELP );
  help->setAccel( CTRL+Key_H, ID_HELP );
  help->insertSeparator();
  help->insertItem( trans->translate("&About KBlackBox"), ID_ABOUT );
  help->setAccel( CTRL+Key_A, ID_ABOUT );
  help->insertItem( trans->translate("About &Qt"), ID_ABOUT_QT );

		    
  file->insertItem( trans->translate("&Quit"), ID_QUIT );
  file->setAccel( CTRL+Key_Q, ID_QUIT );

  game->insertItem( trans->translate("&New"), ID_NEW );
  game->insertItem( trans->translate("&Give up"), ID_GIVEUP );
  game->insertItem( trans->translate("&Done"), ID_DONE );
  game->insertSeparator();
  game->insertItem( trans->translate("&Resize"), ID_RESIZE );

  sizes1id = sizesm->insertItem( "  8 x 8  ", this, SLOT(size1()) );
  sizes2id = sizesm->insertItem( " 10 x 10 ", this, SLOT(size2()) );
  sizes3id = sizesm->insertItem( " 12 x 12 ", this, SLOT(size3()) );
  sizesm->setCheckable( TRUE );

  balls1id = ballsm->insertItem( " 4 ", this, SLOT(balls1()) );
  balls2id = ballsm->insertItem( " 6 ", this, SLOT(balls2()) );
  balls3id = ballsm->insertItem( " 8 ", this, SLOT(balls3()) );
  ballsm->setCheckable( TRUE );

  options->insertItem( trans->translate("&Size"), sizesm );  
  options->insertItem( trans->translate("&Balls"), ballsm );
  tut1id = options->insertItem( trans->translate("&Tutorial"),
				this, SLOT(tutorialSwitch()) );
  options->setCheckable( TRUE );

  connect( file, SIGNAL(activated(int)), SLOT(callBack(int)) );
  connect( help, SIGNAL(activated(int)), SLOT(callBack(int)) );
  connect( game, SIGNAL(activated(int)), SLOT(callBack(int)) );
 
  menu->insertItem( trans->translate("&File"), file );
  menu->insertItem( trans->translate("&Game"), game );
  menu->insertItem( trans->translate("&Options"), options );
  menu->insertSeparator();
  menu->insertItem( trans->translate("&Help"), help );

  menu->show(); 
  setMenu( menu );

  KIconLoader *loader = kapp->getIconLoader();
  QPixmap **pix = new QPixmap * [NROFTYPES];
  pix[0] = new QPixmap();
  *pix[0] = loader->loadIcon( pFNames[0] );
  if (!pix[0]->isNull()) {
    tqDebug( "Pixmap \"%s\" loaded.", pFNames[0] );
    for (i = 1; i < NROFTYPES; i++) {
      pix[i] = new QPixmap;
      *pix[i] = loader->loadIcon( pFNames[i] );
      if (!pix[i]->isNull()) {
	tqDebug( "Pixmap \"%s\" loaded.", pFNames[i] );
      } else {
	// ┌─ What : 某一格的位图找不到时，用上一格位图的独立副本顶替
	// │  Why  : 原来写的是 pix[i] = pix[i-1]（两个下标指向同一个 QPixmap，刚 new 出来的那个
	// │         泄漏），而 ~KBBGraphic 对数组逐个 delete——同一对象被释放两次，缺图时程序
	// │         退出即堆破坏。detach() 只是分离数据，不改变指针相等的事实
	// │  Who  : KBBGame 构造函数（加载 pics/ 下 8 张格子位图）→ KBBGraphic 析构函数
	// │  When : 图标目录缺文件或图标加载失败时（正常安装不触发）
	// │  Where: 本文件 KBBGame::KBBGame() 的加载循环
	// │  How  : 伪代码——释放刚 new 的空位图；以拷贝构造得到独立副本；下标各持有各的对象
	// └─ [KDE1 Revival 2026]
	delete pix[i];
	pix[i] = new QPixmap( *pix[i-1] );
	tqDebug( "Cannot find pixmap \"%s\". Using previous one.", pFNames[i] );
      }
    }
  } else {
    tqDebug( "Cannot find pixmap \"%s\". Pixmaps will not be loaded.",
	   pFNames[0] );
    delete pix[0];
    delete pix;
    pix = NULL;
  }
  gr = new KBBGraphic( pix, this );
  connect( gr, SIGNAL(inputAt(int,int,int)),
	  this, SLOT(gotInputAt(int,int,int)) );
  connect( this, SIGNAL(gameRuns(bool)),
	  gr, SLOT(setInputAccepted(bool)) );
  connect( gr, SIGNAL(endMouseClicked()),
	  this, SLOT(gameFinished()) );
  
  /*
  QToolTip::add( doneButton, trans->translate(
		 "Click here when you think you placed all the balls.") );
		 */

  QString tmps;
  stat = new KStatusBar( this );
  tmps.sprintf( "aaaaaaaa" );
  stat->insertItem( (const char *) tmps, SSCORE );
  tmps.sprintf( "aaaaaaaaaaa" );
  stat->insertItem( (const char *) tmps, SBALLS );
  tmps.sprintf( "aaaaaaa" );
  stat->insertItem( (const char *) tmps, SRUN );
  tmps.sprintf( "aaaaaaaaaa" );
  stat->insertItem( (const char *) tmps, SSIZE );
  setStatusBar( stat );

  tool = new KToolBar( this );
  tool->insertButton( loader->loadIcon("exit.xpm"),
		      ID_QUIT, TRUE, trans->translate("Quit") );
  tool->insertButton( loader->loadIcon("reload.xpm"),
		      ID_NEW, TRUE, trans->translate("New") );
  tool->insertButton( loader->loadIcon("giveup.xpm"),
		      ID_GIVEUP, TRUE, trans->translate("Give up") );
  tool->insertButton( loader->loadIcon("done.xpm"),
		      ID_DONE, TRUE, trans->translate("Done") );
  tool->insertSeparator();
  tool->insertButton( loader->loadIcon("help.xpm"), ID_HELP, TRUE,
		      trans->translate("Help") );
  connect( tool, SIGNAL(clicked(int)), SLOT(callBack(int)) );
  addToolBar( tool );
  tool->setBarPos( KToolBar::Top );
  tool->show();
  
  /*
     Game initializations
  */
  running = FALSE;
  gameBoard = NULL;

  KConfig *kConf;
  int j;
  kConf = KApplication::getKApplication()->getConfig();
  kConf->setGroup( "KBlackBox Setup" );
  if (kConf->hasKey( "Balls" )) {
    i = kConf->readNumEntry( "Balls" );
    // ┌─ What : 配置里的球数、棋盘宽高只接受菜单给出的三档，其余一律回到缺省值
    // │  Why  : 这三个值直接变成数组尺寸与随机取模的除数。缺 Height 时读回 0、或被手改成
    // │         负数/0，棋盘就没有内区：randomBalls 永远找不到空格（启动即卡死），宽为 0
    // │         时 resizeEvent 里的 w / numC() 除零；球数超过格子数时同样死循环
    // │         （原条件把 hasKey("Height") 误写成 hasKey("Balls")，缺 Height 时不设防）
    // │  Who  : KBBGame 构造函数读 kderc 的 "KBlackBox Setup" 组 → KBBGraphic::setSize /
    // │         RectOnArray / randomBalls
    // │  When : 程序启动恢复上次的设置时；值只可能是本程序自己写的 4/6/8 与 8/10/12，
    // │         越界值只来自外部改动或损坏的配置
    // │  Where: 本文件 KBBGame::KBBGame()
    // │  How  : 伪代码——读出球数 → 不是 4/6/8 之一则取 4；读出宽、高 → 各自不是 8/10/12
    // │         之一则取 8；之后按原逻辑建板、勾选对应菜单项
    // └─ [KDE1 Revival 2026]
    if (i != 4 && i != 6 && i != 8) i = 4;
    balls = i;
    switch (i) {
    case 4: ballsm->setItemChecked( balls1id, TRUE ); break;
    case 6: ballsm->setItemChecked( balls2id, TRUE ); break;
    case 8: ballsm->setItemChecked( balls3id, TRUE ); break;
    }
  } else {
    balls = 4;
    ballsm->setItemChecked( balls1id, TRUE );
  }
  if ((kConf->hasKey( "Width" )) &&
      (kConf->hasKey( "Height" ))) { // [KDE1 Revival 2026] 原为 hasKey("Balls")，笔误
    i = kConf->readNumEntry( "Width" );
    j = kConf->readNumEntry( "Height" );
    if (i != 8 && i != 10 && i != 12) i = 8; // [KDE1 Revival 2026] 见上方球数处的说明
    if (j != 8 && j != 10 && j != 12) j = 8;
    gr->setSize( i+4, j+4 ); // +4 is the space for "lasers" and an edge...
    gameBoard = new RectOnArray( gr->numC(), gr->numR() );
    switch (i) {
    case 8: sizesm->setItemChecked( sizes1id, TRUE ); break;
    case 10: sizesm->setItemChecked( sizes2id, TRUE ); break;
    case 12: sizesm->setItemChecked( sizes3id, TRUE ); break;
    }
  } else {
    gr->setSize( 8+4, 8+4 ); // +4 is the space for "lasers" and an edge...
    gameBoard = new RectOnArray( gr->numC(), gr->numR() );
    sizesm->setItemChecked( sizes1id, TRUE );
  }
  if (kConf->hasKey( "tutorial" )) {
    tutorial = (bool) kConf->readNumEntry( "tutorial" );
  } else tutorial = FALSE;
  options->setItemChecked( tut1id, tutorial );

  QString s, s1;
  int pos;
  setMinSize();
  gameResize();
  if (kConf->hasKey( "appsize" )) {
    s = kConf->readEntry( "appsize" );
    tqDebug("%s", (const char *) s);
    pos = s.find( 'x' );
    s1 = s.right( s.length() - pos - 1 );
    s.truncate( pos - 1 );
    //    tqDebug("%s", (const char *) s);
    //    tqDebug("%s", (const char *) s1);
    resize( s.toInt(), s1.toInt() );
  }

  setScore( 0 );
  ballsPlaced = 0;
  updateStats();

  setView( gr );

  newGame();
}

/*
   Saves the options and destroys the KBBGame widget. 
*/

KBBGame::~KBBGame()
{
  KConfig *kConf;
  QString s;

  kConf = KApplication::getKApplication()->getConfig();
  kConf->setGroup( "KBlackBox Setup" );
  kConf->writeEntry( "Balls", balls );
  kConf->writeEntry( "Width", gr->numC() - 4);
  kConf->writeEntry( "Height", gr->numR() - 4);
  kConf->writeEntry( "tutorial", (int) tutorial );
  s.sprintf( "%d x %d", this->width(), this->height() );
  kConf->writeEntry( "appsize", s );
  
  delete gr;
  if (gameBoard != NULL) delete gameBoard;
  delete stat;
  delete tool;
}

/*
 * GUI callbacks.
 */
void KBBGame::callBack( int witch )
{
  switch (witch) {
  case ID_HELP:
    help();
    break;
  case ID_ABOUT:
    about();
    break;
  case ID_ABOUT_QT:
    aboutQt();
    break;
  case ID_QUIT:
    kapp->quit();
    break;
  case ID_NEW:
    newGame();
    break;
  case ID_GIVEUP:
    giveUp();
    break;
  case ID_DONE:
    gameFinished();
    break;
  case ID_RESIZE:
    setMinSize();
    gameResize();
    break;
  }
}

/*
   Resize event of the KBBGame widget.
*/

void KBBGame::resizeEvent( QResizeEvent *e )
{
  KTopLevelWidget::resizeEvent(e);
}


/*
   Resizes yourself to fit the contents perfectly, from menu.
*/

void KBBGame::gameResize()
{
  resize( gr->wHint(), gr->hHint() + menu->height() + stat->height() +
      tool->height() );
}

void KBBGame::setMinSize()
{
  setMinimumSize( gr->wHint(), gr->hHint() + menu->height() + stat->height() +
      tool->height() );
}

/*
   Settings of various options.
*/

void KBBGame::size1() 
{ 
  if (setSize( 8, 8 )) {
    sizesm->setItemChecked( sizes1id, TRUE );
    sizesm->setItemChecked( sizes2id, FALSE );
    sizesm->setItemChecked( sizes3id, FALSE );
  }
}

void KBBGame::size2()
{
  if (setSize( 10, 10 )) {
    sizesm->setItemChecked( sizes2id, TRUE );
    sizesm->setItemChecked( sizes1id, FALSE );
    sizesm->setItemChecked( sizes3id, FALSE );
  }
}

void KBBGame::size3()
{ 
  if (setSize( 12, 12 )) {
    sizesm->setItemChecked( sizes3id, TRUE );
    sizesm->setItemChecked( sizes2id, FALSE );
    sizesm->setItemChecked( sizes1id, FALSE );
  }
}

void KBBGame::balls1()
{ 
  if (setBalls( 4 )) {
    ballsm->setItemChecked( balls1id, TRUE );
    ballsm->setItemChecked( balls2id, FALSE );
    ballsm->setItemChecked( balls3id, FALSE );
  }
}

void KBBGame::balls2()
{ 
  if (setBalls( 6 )) {
    ballsm->setItemChecked( balls2id, TRUE );
    ballsm->setItemChecked( balls1id, FALSE );
    ballsm->setItemChecked( balls3id, FALSE );
  }
}

void KBBGame::balls3()
{ 
  if (setBalls( 8 )) {
    ballsm->setItemChecked( balls3id, TRUE );
    ballsm->setItemChecked( balls2id, FALSE );
    ballsm->setItemChecked( balls1id, FALSE );
  }
}

void KBBGame::tutorialSwitch()
{
  tutorial = !tutorial;
  options->setItemChecked( tut1id, tutorial );
}

/*
  Display various infos.
*/

void KBBGame::about()
{
  QMessageBox::information( 0, trans->translate("About"), 
			    trans->translate(
            "KBlackBox logical game\nauthor: Robert Cimrman\ne-mail: cimrman3@students.zcu.cz"), "Ok" );
}

void KBBGame::aboutQt()
{
  /* [2026-08-31] TQt3 提供 TQMessageBox::aboutTQt——恢复标准 About Qt 对话框
     （原迁移改成两个单词的空桩对话框属降级实现） */
  QMessageBox::aboutTQt( 0, trans->translate("Qt information") );
}

void KBBGame::help()
{
  //  QMessageBox::message( "Help", "Read the file \"help.txt\", please.", "OK" );
  KApplication::getKApplication()->invokeHTMLHelp("", "");
}

/*
   Creates a new game.
*/

void KBBGame::newGame() 
{
  int i, j;

  if (running) {
    bool ok;
    ok = QMessageBox::warning(0, trans->translate("Warning!"), 
			    trans->translate(
			    "Do you really want to give up this game?"), 
			    trans->translate("Yes, I'm burnt out."),
			    trans->translate("No, not yet...") );
    if (!ok) {
      abortGame();
    } else return;
  }

  gameBoard->fill( INNERBBT );
  for (j = 0; j < (gr->numR()); j++) {
    gameBoard->set( 0, j, OUTERBBT );
    gameBoard->set( gr->numC()-1, j, OUTERBBT );
  }
  for (i = 0; i < (gr->numC()); i++) {
    gameBoard->set( i, 0, OUTERBBT );
    gameBoard->set( i, gr->numR()-1, OUTERBBT );
  }
  for (j = 2; j < (gr->numR()-2); j++) {
    gameBoard->set( 1, j, LASERBBT );
    gameBoard->set( gr->numC()-2, j, LASERBBT );
  }
  for (i = 2; i < (gr->numC()-2); i++) {
    gameBoard->set( i, 1, LASERBBT );
    gameBoard->set( i, gr->numR()-2, LASERBBT );
  }
  gameBoard->set( 1, 1, OUTERBBT );
  gameBoard->set( 1, gr->numR()-2, OUTERBBT );
  gameBoard->set( gr->numC()-2, 1, OUTERBBT );
  gameBoard->set( gr->numC()-2, gr->numR()-2, OUTERBBT );

  randomBalls( balls );
  remap( gameBoard, gr->getGraphicBoard() );
  gr->repaint( TRUE );
  setScore( 0 );
  detourCounter = -1;
  ballsPlaced = 0;
  running = TRUE;
  updateStats();
  emit gameRuns( running );
}

/*
   Ends the current game.
*/

void KBBGame::gameFinished()
{
  if (running) {
    QMessageBox mb;
    QString s;
    if (ballsPlaced == balls) {
      getResults();
      abortGame();
      /* [2026-08-31] 翻译格式串走 kde_sprintf：TQString::sprintf 逐字节 Latin-1
         升位格式串，zh_CN 译文「你的最后得分是: %d.」必乱码 */
      s = kde_sprintf( trans->translate("Your final score is: %d."), score );
      // [KDE1 Revival 2026] 按钮文字见下方说明：TQt3 的 setButtonText 第一参数是按钮标识，不是序号
      if (score <= (balls*3))
	mb.setButtonText( QMessageBox::Ok, trans->translate("Wow!") );
      else
	mb.setButtonText( QMessageBox::Ok, trans->translate("Damned!") );
    } else {
      s = kde_sprintf( trans->translate(
                 "You should place %d balls!\nYou have placed %d."),
		balls, ballsPlaced );
      mb.setButtonText( QMessageBox::Ok, trans->translate("D'accord") );
    }
    mb.setText( s );
    // ┌─ What : 让「结束游戏」的结果框真正显示出来，并恢复它原本的按钮文字
    // │  Why  : 栈上的消息框调 show() 立即返回，函数一结束对象即销毁——用户按 Done（或中键）
    // │         后「最后得分 / 还差几个球」的提示从未显示过，看上去像按钮失灵。另外 TQt3 的
    // │         TQMessageBox::setButtonText(int button, …) 的第一参数是按钮标识（Ok=1…），
    // │         缺省构造的框只有一个 Ok 按钮；原代码传 0（Qt1 的序号语义）等于「没有这个
    // │         按钮」，被静默忽略，按钮永远显示 Ok 而不是「噢! / 该死的! / 就这些」
    // │  Who  : KBBGame::gameFinished()（菜单 Done、工具栏按钮、棋盘中键 → endMouseClicked）
    // │  When : 一局按下 Done 时；ballsPlaced 与球数相等则先结算再报告得分，否则报告差多少
    // │  Where: 本文件 KBBGame::gameFinished()
    // │  How  : 伪代码——按 Ok 标识改按钮文字 → exec() 模态等待用户关闭 → 返回后栈对象销毁
    // └─ [KDE1 Revival 2026]
    mb.exec();
  }
}

/*
   Computes the final score and indicate errors.
*/

void KBBGame::getResults()
{
  int i, j, tgam, tgra;
  RectOnArray *r = gr->getGraphicBoard();
  for (j = 0; j < (gr->numR()); j++) {
    for (i = 0; i < (gr->numC()); i++) {
      tgam = gameBoard->get( i, j );
      tgra = r->get( i, j );
      if ((tgam == BALLBBT) && (tgra != TBALLBBG)) {
	setScore( score+5 );
	r->set( i, j, WBALLBBG );
	gr->updateElement( i, j );
      }
      if ((tgam != BALLBBT) && (tgra == TBALLBBG)) {
	r->set( i, j, FBALLBBG );
	gr->updateElement( i, j );
      }
    }
  }
}

/*
   Aborts the current game.
*/

void KBBGame::abortGame()
{
  if (running) {
    running = FALSE;
    ballsPlaced = 0;
    updateStats();
    gr->clearFocus();
    emit gameRuns( running );
  }
}

/*
   Gives the game up.
*/

void KBBGame::giveUp()
{
  if (running) {
    bool ok;
    ok = QMessageBox::warning(0, trans->translate("Warning!"), 
			    trans->translate(
			    "Do you really want to give up this game?"), 
			    trans->translate("Yes, I'm burnt out."),
			    trans->translate("No, not yet...") );
    if (!ok) {
      getResults();
      abortGame();
    }
  }
}

/*
   Displays game statistics.
*/

void KBBGame::updateStats()
{
  QString s;
  if (running) {
    s.sprintf( "%s: %s", trans->translate( "Run"),
	       trans->translate("Yes") );
  } else {
    s.sprintf( "%s: %s", trans->translate( "Run"),
	       trans->translate("No") );
  }
  stat->changeItem( (const char *) s, SRUN );
  s.sprintf( "%s: %2d x %2d", trans->translate( "Size" ),
	       gr->numC()-4, gr->numR()-4 );
  stat->changeItem( (const char *) s, SSIZE );
  s.sprintf( "%s: %2d / %2d", trans->translate("Placed"),
	     ballsPlaced, balls );
  stat->changeItem( (const char *) s, SBALLS );
}

/*
   Sets the score value to n.
*/

void KBBGame::setScore( int n )
{
  score = n;
  QString s;
  s.sprintf( "%s: %d", trans->translate("Score"), n );
  stat->changeItem( (const char *) s, SSCORE );
}

/*
   Sets the size of the black box.
*/

bool KBBGame::setSize( int w, int h )
{
  bool ok = FALSE;
  if (((w+4) != gr->numC()) || ((h+4) != gr->numR())) {
    if (running) {
      ok = !QMessageBox::warning(0, trans->translate("Warning!"), 
			      trans->translate(
			      "This will be the end of the current game!"), 
			      trans->translate("Never mind..."),
			      trans->translate("Oh, no!") );
    } else ok = TRUE;
    if (ok) {
      gr->setSize( w+4, h+4 ); // +4 is the space for "lasers" and an edge...
      setMinSize();
      gameResize();
      if (gameBoard != NULL) delete gameBoard;
      gameBoard = new RectOnArray( gr->numC(), gr->numR() );
      if (running) abortGame();
      newGame();
      //      gr->repaint( TRUE );
    }
  }
  return ok;
}

/*
   Sets the number of balls in the black box to n.
*/

bool KBBGame::setBalls( int n )
{
  bool ok = FALSE;
  if (balls != n) {
    if (running) {
      ok = !QMessageBox::warning(0, trans->translate("Warning!"), 
			      trans->translate(
			      "This will be the end of the current game!"), 
			      trans->translate("Never mind..."),
			      trans->translate("Oh, no!") );
    } else ok = TRUE;
    if (ok) {
      balls = n;
      if (running) abortGame();
      newGame();
    }
  }
  return ok;
}

/*
   Puts n balls in the black box on random positions.
*/

void KBBGame::randomBalls( int n )
{
  int i;
  for (i = 0; i < n; i++) {
    srandom( (int) time( NULL ) );
    int x=0, y=0; // there is OUTERBBT...
    while (gameBoard->get( x, y ) != INNERBBT ) {
      // ┌─ What : 随机挑一个内区格子（去掉四周各 2 格的激光环与外框）
      // │  Why  : 原式 `2 + random() % width - 3` 按 C 优先级等于 (random() % width) - 1，
      // │         取值范围 [-1, width-2]：下标 -1 会越过数组头读堆（行 0 时是数组前 4 字节，
      // │         其余行是上一行末格），读到的垃圾恰为 INNERBBT 时还会越界写 BALLBBT
      // │  Who  : KBBGame::newGame() → randomBalls()，写 gameBoard（RectOnArray 一维数组）
      // │  When : 每局开始放球时，每放一个球抽一次
      // │  Where: 本文件 KBBGame::randomBalls()；前提是棋盘至少 2×2 内区（构造函数已把
      // │         配置尺寸夹到 8/10/12，菜单也只能选这三档，width-4 ≥ 8，不会除零）
      // │  How  : 伪代码——对（宽 - 4）取模得 [0, width-5]，加 2 即内区列 [2, width-3]；行同理
      // └─ [KDE1 Revival 2026]
      x =  2 + random() % (gameBoard->width() - 4);
      y =  2 + random() % (gameBoard->height() - 4);
    }
    gameBoard->set( x, y, BALLBBT );
  }
}

/*
   This is, in fact, the whole game...
*/

int KBBGame::traceRay( int startX, int startY, int *endX, int *endY )
{
  int type, x, y, d, refl;
  int slx, scx, srx, sly, scy, sry;
  bool directionChanged;
  *endX = x = startX;
  *endY = y = startY;
  /*
    Just to avoid compiler warnings
  */
  type = slx = scx = srx = sly = scy = sry = 0;
  /*
     Get the initial direction d.
     0 .. up, 1 .. right, 2 .. down, 3 .. left
     (0,0) is the upper-left corner.
  */
  if ((gameBoard->get( x, y-1 ) == INNERBBT) ||
      (gameBoard->get( x, y-1 ) == BALLBBT)) { d = 0; }
  else if ((gameBoard->get( x+1, y ) == INNERBBT) ||
	   (gameBoard->get( x+1, y ) == BALLBBT)) { d = 1; }
  else if ((gameBoard->get( x, y+1 ) == INNERBBT) ||
	   (gameBoard->get( x, y+1 ) == BALLBBT)) { d = 2; }
  else if ((gameBoard->get( x-1, y ) == INNERBBT) ||
	   (gameBoard->get( x-1, y ) == BALLBBT)) { d = 3; }
  else return WRONGSTART;
  /*
     And now trace the ray.
  */
  while (1) {
    switch (d) {
    case 0:
      slx = -1; scx = 0; srx = 1;
      sly = -1; scy = -1; sry = -1;
      break;
    case 1:
      slx = 1; scx = 1; srx = 1;
      sly = -1; scy = 0; sry = 1;
      break;
    case 2:
      slx = 1; scx = 0; srx = -1;
      sly = 1; scy = 1; sry = 1;
      break;
    case 3:
      slx = -1; scx = -1; srx = -1;
      sly = 1; scy = 0; sry = -1;
      break;
    }
    directionChanged = FALSE;
    if (gameBoard->get( x+scx, y+scy ) == LASERBBT) {
      type = DETOUR;
      *endX = x+scx;
      *endY = y+scy;
      break;
    }
    if (gameBoard->get( x+scx, y+scy ) == BALLBBT) {
      type = HIT;
      break;
    }
    refl = 0;
    if (gameBoard->get( x+slx, y+sly ) == BALLBBT) {
      type = REFLECTION;
      if (gameBoard->get( x, y ) == LASERBBT) break;
      directionChanged = TRUE;
      refl += 1;
    }
    if (gameBoard->get( x+srx, y+sry ) == BALLBBT) {
      type = REFLECTION;
      if (gameBoard->get( x, y ) == LASERBBT) break;
      directionChanged = TRUE;
      refl +=2;
    }
    // turn to the right
    if (refl == 1) d = (d + 1) % 4;
    // turn to the left
    if (refl == 2) if ((d -= 1) < 0) d += 4; 
    // turn back -- no need to trace again the same way
    if (refl == 3) break;
    if (!directionChanged) {
      x += scx;
      y += scy;
    }
  }
  return type;
}

/*
   Remaps the gameBoard to its graphic representation.
*/

void KBBGame::remap( RectOnArray *gam, RectOnArray *gra )
{
  int i, j;
  for (j = 0; j < (gam->height()); j++) {
    for (i = 0; i < (gam->width()); i++) {
      switch (gam->get( i,j )) {
      case BALLBBT: if (tutorial) { gra->set( i,j, WBALLBBG ); break; }
      case INNERBBT: gra->set( i,j, INNERBBG ); break;
      case OUTERBBT: gra->set( i,j, OUTERBBG ); break;
      case LASERBBT: gra->set( i,j, LASERBBG ); break;
      default: gra->set( i,j, OUTERBBG );
      }
    }
  }
}

/*
   Processes the user input.
*/

void KBBGame::gotInputAt( int col, int row, int state )
{
  RectOnArray *r = gr->getGraphicBoard();
  int type = r->get( col, row );
  int x, y;
  int ex, ey;
  int w = gameBoard->width() - 2;
  int h = gameBoard->height() - 2;

  if (state & LeftButton) {
    switch (type) {
    case WBALLBBG: // because of the tutorial mode
    case INNERBBG:
      r->set( col, row, TBALLBBG ); 
      ballsPlaced++;
      break;
    case MARK1BBG:
      r->set( col, row, INNERBBG );
      break;
    case TBALLBBG:
      r->set( col, row, INNERBBG );
      ballsPlaced--;
      break;
    case LASERBBG:
      int endX, endY, result;
      result = traceRay( col, row, &endX, &endY );
      r->set( col, row, LFIREBBG );
      //tqDebug( "%d %d", endX, endY ); 
      if (col == 1) x = 0; else
      if (col == w) x = w + 1;
      else x = col;

      if (row == 1) y = 0; else
      if (row == h) y = h + 1;
      else y = row;

      switch (result) {
      case DETOUR:
	r->set( endX, endY, LFIREBBG );
	r->set( x, y, detourCounter );
	if (endX == 1) ex = 0; else
	  if (endX == w) ex = w + 1;
	  else ex = endX;
	if (endY == 1) ey = 0; else
	  if (endY == h) ey = h + 1;
	  else ey = endY;
	r->set( ex, ey, detourCounter-- );
	gr->updateElement( x, y );
	gr->updateElement( ex, ey );
	gr->updateElement( endX, endY );
	setScore( score+2 );
	break;
      case REFLECTION:
	r->set( x, y, RLASERBBG );
	gr->updateElement( x, y );
	setScore( score+1 );
	break;
      case HIT:
	r->set( x, y, HLASERBBG );
	gr->updateElement( x, y );
	setScore( score+1 );
	break;
      case WRONGSTART:
	tqDebug( "Wrong start?! It should't happen!!" );
	break;
      }
      break;
    }
  } else if (state & RightButton) {
    switch (type) {
    case INNERBBG:
      r->set( col, row, MARK1BBG ); 
      break;
      /*case MARK1BBG:
	r->set( col, row, INNERBBG ); 
      break;*/
    }
  }
  gr->updateElement( col, row );
  updateStats();
}

#include "kbbgame.moc"
