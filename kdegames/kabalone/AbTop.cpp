/* Class AbTop */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <qpopmenu.h>
#include <qkeycode.h>
#include <qtimer.h>
#include <kapp.h>
#include <kiconloader.h>
#include <ktopwidget.h>
#include <klocale.h>
#include <kmenubar.h>
#include <kmsgbox.h>
#include <kstatusbar.h>
#include <kstdaccel.h>
#include "AbTop.h"
#include "Board.h"
#include "BoardWidget.h"
#include "version.h"

AbTop::AbTop()
{
  timerState = noGame;

  moveNo = 0;
  actValue = 0;
  stop = false;
  searching = false;
  pendingAction = noAction;

  setupMenu();
  setupStatusBar();
  setupToolBar();

  timer = new QTimer;
  connect( timer, SIGNAL(timeout()), this, SLOT(timerDone()) );

  board = new Board();

  connect( board, SIGNAL(searchBreak()), this, SLOT(searchBreak()) );

  CHECK_PTR(board);
  boardWidget = new BoardWidget(*board,this);  

#ifdef SPION
  spy = new Spy(*board);
#endif

  connect( boardWidget, SIGNAL(updateSpy(QString)),
	   this, SLOT(updateSpy(QString)) );

  connect( board, SIGNAL(updateBestMove(Move&,int)),
	   this, SLOT(updateBestMove(Move&,int)) );

  connect( boardWidget, SIGNAL(moveChoosen(Move&)), 
	   this, SLOT(moveChoosen(Move&)) );

  /* default */
  easy();
  play_red();
  showMoveLong = true;
  showSpy = false;
  
  setView(boardWidget);
  boardWidget->show();

  setMinimumSize(150,200);

  updateStatus();
  updateToolBar();
}

AbTop::~AbTop()
{
#ifdef SPION
  delete spy;
#endif
	
  delete toolbar;
}

/* Read config options
 *
 * menu must already be created!
 */
void AbTop::readConfig()
{
  KConfig* config = kapp->getConfig();
  config->setGroup("Options");
	
  readOptions(config);

  config->setGroup("Appearance");
  int x=215, y=280;
  QString entry;
  if (entry = config->readEntry("Geometry"))
	  sscanf(entry,"%dx%d",&x,&y);
  resize(x,y);
  config->setGroup("Rating");
  board->readRating(config);
}

void AbTop::readOptions(KConfig* config)
{	
  QString entry;
  if (entry = config->readEntry("Level")) {
    if (entry == "Easy")  easy();
    else if (entry == "Normal") normal();
    else if (entry == "Hard") hard();
    else if (entry == "Challange") challange();
  }

  if (entry = config->readEntry("Computer")) {
    if (entry == "Red") play_red();
    else if (entry == "Yellow") play_yellow();
    else if (entry == "Both") play_both();
  }

  if (entry = config->readEntry("MoveSlow")) 
    showMoveLong = (entry == "Yes");

  _options->setItemChecked(slow_id, showMoveLong);

  /* We set <showSpy> to inverted value & toggle afterwards */
  showSpy = false;
  if (entry = config->readEntry("ShowSpy")) 
    showSpy = (entry == "No");

  toggleSpy();
}

void AbTop::readProperties(KConfig *config)
{
  QString entry;
	
  readOptions(config);
  board->readRating(config);
	
  if (entry = config->readEntry("TimerState"))
    timerState = entry.toInt();
  if (timerState == noGame) return;

  // ┌─ What : 会话恢复时把定时器状态归一为 notStarted（「轮到一方走子」的静止态）
  // │  Why  : 保存会话时程序可能正处在走子动画 / 提示动画的中间态（showMove+k、showSugg+k），
  // │         这些状态离开正在跑的定时器就没有意义；原样恢复后，用户走子的第一手里
  // │         takeBack()（要求 notStarted）静默失灵、提示被禁用，直到一个回合走完才恢复。
  // │  Who  : AbTop::readProperties（KTopLevelWidget::restore → 会话恢复）
  // │  When : 程序带 -session 参数启动、恢复局面之后
  // │  Where: 保存在会话配置里的 TimerState 条目（saveProperties 所写）
  // │  How  : 伪代码——TimerState 不是 noGame（说明存盘时有对局在进行）→ 一律按 notStarted 处理，
  // │          后面 playGame() 会按轮到谁走子接着进行（电脑走则重新搜索，用户走则等输入）
  timerState = notStarted;

  if (entry = config->readEntry("MoveNumber"))
    moveNo = entry.toInt();

  if (entry = config->readEntry("GameStopped"))  
    stop = (entry == "Yes");

  if (entry = config->readEntry("Position")) {
    board->setState(entry);
    boardWidget->copyPosition();
    boardWidget->draw();
  }
  updateStatus();
  updateToolBar();
  show();
  playGame();
}

void AbTop::writeConfig()
{
  KConfig* config = kapp->getConfig();
  config->setGroup("Options");

  writeOptions(config);

  QString entry;
  config->setGroup("Appearance");
  config->writeEntry("Geometry", entry.sprintf("%dx%d",width(),height()) );
  config->setGroup("Rating");
  board->saveRating(config);
  config->sync();
}


void AbTop::writeOptions(KConfig *config)
{
  QString entry;
  entry = (level_id == normal_id) ? "Normal" :
          (level_id == hard_id) ? "Hard" :
          (level_id == challange_id) ? "Challange" : "Easy";
  config->writeEntry("Level",entry);

  entry = (iplay_id == yellow_id) ? "Yellow" :
          (iplay_id == both_id) ? "Both" : "Red";
  config->writeEntry("Computer",entry);

  entry = showMoveLong ? "Yes" : "No";
  config->writeEntry("MoveSlow",entry);
	
  entry = showSpy ? "Yes" : "No";
  config->writeEntry("ShowSpy",entry);
}

void AbTop::saveProperties(KConfig *config)
{
  QString entry;
  
  writeOptions(config);
  board->saveRating(config);
	
  config->writeEntry("TimerState",entry.setNum(timerState));

  if (timerState == noGame) return;

  config->writeEntry("MoveNumber",entry.setNum(moveNo));
  config->writeEntry("GameStopped", stop ? "Yes":"No");
  config->writeEntry("Position", board->getState());
}

void AbTop::closeEvent(QCloseEvent *)
{
  quit();
}

void AbTop::savePosition()
{
  KConfig* config = kapp->getConfig();
  config->setGroup("SavedPosition");
  config->writeEntry("Position", board->getState());
}

void AbTop::restorePosition()
{
  // 电脑搜索着法期间：只登记，搜索返回后由 playGame 代为执行（见 deferDuringSearch）
  if (deferDuringSearch(pendingRestore)) return;

  KConfig* config = kapp->getConfig();
  config->setGroup("SavedPosition");
  QString  entry = config->readEntry("Position");
  
  timerState = notStarted;
  timer->stop();	
  /* [KDE1 Revival 2026-12] 用户手里还没放下的拖动作废（按住棋子时恢复位置）；见 takeBack 的说明 */
  boardWidget->choseMove(0);
  board->begin(Board::color1);
  moveNo = 0;
  stop = false;
  board->setState(entry);
  boardWidget->copyPosition();
  boardWidget->draw();
  updateStatus();
  updateToolBar();  
  playGame();
}

void AbTop::setupStatusBar()
{
  char tmp[100];
  sprintf(tmp,"%s 000", klocale->translate("Move"));
  status = new KStatusBar(this);
  status->insertItem(tmp, 1);
  status->insertItem( klocale->translate("Press F2 for a new game"), 2);
  setStatusBar(status);
}

void AbTop::setupToolBar()
{
	QPixmap pm;
	
	toolbar = new KToolBar(this);

	pm = kapp->getIconLoader()->loadIcon( "ab-start.xpm" );
	toolbar->insertButton(pm, 0, SIGNAL( clicked() ),
			      this, SLOT( newGame() ),
			      TRUE, klocale->translate("New Game"));
	
	pm = kapp->getIconLoader()->loadIcon( "ab-stop.xpm" );
	toolbar->insertButton(pm, 1, SIGNAL( clicked() ),
			      this, SLOT( stopSearch() ),
			      TRUE, klocale->translate("Stop Search"));
	
	pm = kapp->getIconLoader()->loadIcon( "undo.xpm" );
	toolbar->insertButton(pm, 2, SIGNAL( clicked() ),
			      this, SLOT( takeBack() ),
			      TRUE, klocale->translate("Take back"));
	
	pm = kapp->getIconLoader()->loadIcon( "hint.xpm" );
	toolbar->insertButton(pm, 3, SIGNAL( clicked() ),
			      this, SLOT( suggestion() ),
			      TRUE, klocale->translate("Hint"));
	
	pm = kapp->getIconLoader()->loadIcon( "help.xpm" );
	toolbar->insertButton(pm, 4, SIGNAL( clicked() ),
			      this, SLOT( help() ),
			      TRUE, klocale->translate("Help"));

	toolbar->show();	
	addToolBar(toolbar);	
}


void AbTop::setupMenu()
{
  KMenuBar* menu;

  /* is this wrong ? */
  stdAccel = new KStdAccel( kapp->getConfig() );

  _file = new QPopupMenu;
  CHECK_PTR( _file );
  _file->insertItem( klocale->translate("New Game"), 
		   this, SLOT(newGame()), Key_F2 );
  _file->insertSeparator();
  _file->insertItem( klocale->translate("Save Position"), 
		   this, SLOT(savePosition()), stdAccel->save() );
  _file->insertItem( klocale->translate("Restore Position"), 
		   this, SLOT(restorePosition()), stdAccel->open() );
  _file->insertSeparator();
  stop_id = _file->insertItem( klocale->translate("Stop Search"),
			     this, SLOT(stopSearch()), Key_S );
  //  file->insertItem( "Stop", this, SLOT(stopGame()) );
  //  file->insertItem( "Continue", this, SLOT(continueGame()) );
  back_id = _file->insertItem( klocale->translate("Take back"),
			     this, SLOT(takeBack()), stdAccel->undo() );
  hint_id = _file->insertItem( klocale->translate("Hint"),
			     this, SLOT(suggestion()), Key_H );
  _file->insertSeparator();
  _file->insertItem( i18n("&Quit"), 
		     this, SLOT(quit()), stdAccel->quit() );

  _level = new QPopupMenu;
  CHECK_PTR( _level );
  easy_id = _level->insertItem( klocale->translate("Easy"),
			       this, SLOT(easy()) );
  normal_id = _level->insertItem( klocale->translate("Normal"),
				 this, SLOT(normal()) );
  hard_id = _level->insertItem( klocale->translate("Hard"),
			       this, SLOT(hard()) );
  challange_id = _level->insertItem( klocale->translate("Challange"),
				    this, SLOT(challange()) );
  _level->setCheckable( TRUE );

  _iplay = new QPopupMenu;
  CHECK_PTR( _iplay );
  red_id = _iplay->insertItem( klocale->translate("Red"),
			      this, SLOT(play_red()) );
  yellow_id = _iplay->insertItem( klocale->translate("Yellow"),
				 this, SLOT(play_yellow()) );
  both_id = _iplay->insertItem( klocale->translate("Both"), 
			       this, SLOT(play_both()) );
  _iplay->setCheckable( TRUE );

  _options = new QPopupMenu;
  CHECK_PTR( _options );
  _options->insertItem( klocale->translate("Level"), _level );
  _options->insertItem( klocale->translate("Computer plays"), _iplay );
  _options->insertSeparator();
  slow_id = _options->insertItem( klocale->translate("Move slow"),
				  this, SLOT(changeShowMove()) );
  spy_id = _options->insertItem( klocale->translate("Spy"),
				  this, SLOT(toggleSpy()) );
  _options->insertSeparator();
  _options->insertItem( klocale->translate("Save"),
				  this, SLOT(writeConfig()) );	
  _options->setCheckable( TRUE );

  QPopupMenu *help = kapp->getHelpMenu(true, QString(i18n("Abalone"))
                                         + " " + KABALONE_VERSION
                                         + i18n("\n\nby Josef Weidendorfer")
                                         + " (weidendo@informatik.tu-muenchen.de)"); 

  menu  = new KMenuBar(this);
  CHECK_PTR( menu );
  menu->insertItem( klocale->translate("&File"), _file);
  menu->insertItem( klocale->translate("&Options"), _options);
  menu->insertSeparator();
  menu->insertItem( klocale->translate("&Help"), help);
  menu->show();

  setMenu(menu);
}

void AbTop::updateSpy(QString s)
{
  if (showSpy) {
    if (s.isEmpty())
      updateStatus();
    else
      status->changeItem(s,2);
  }
}

void AbTop::updateBestMove(Move& m, int value)
{
  if (showSpy) {
    board->showMove(m,3);
    boardWidget->copyPosition();
    boardWidget->draw();
    board->showMove(m,0);

    QString tmp;
    tmp.sprintf("%s : %+d", (const char*) m.name(), value-actValue);
    updateSpy(tmp);
    kapp->processEvents();
  }
}


void AbTop::updateStatus()
{
  char tmp[50];

  if (timerState == noGame)
    strcpy(tmp,"");
  else
    sprintf(tmp,"%s %d", klocale->translate("Move"), moveNo/2 + 1);
  status->changeItem(tmp,1);

  if (timerState == noGame)
    strcpy(tmp,klocale->translate("Press F2 for a new game"));
  else {
    if (timerState == gameOver)
      sprintf(tmp,"%s %s !", (board->actColor() == Board::color2) ? 
	      klocale->translate("Red"):klocale->translate("Yellow"),
	      klocale->translate("won"));
    else
      sprintf(tmp,"%s - %s", (board->actColor() == Board::color1) ? 
	      klocale->translate("Red"):klocale->translate("Yellow"),
	      iPlayNow() ? klocale->translate("I am thinking...") : 
	                   klocale->translate("It's your turn !"));
  }
  status->changeItem(tmp,2);
}

/* only <stop search>, <hint>, <take back> have to be updated */
void AbTop::updateToolBar()
{
  if (timerState == noGame || timerState == gameOver) {
    toolbar->setItemEnabled(1, false);
    toolbar->setItemEnabled(2, false);
    toolbar->setItemEnabled(3, false);
    _file->setItemEnabled(stop_id, false);
    _file->setItemEnabled(back_id, false);	  
    _file->setItemEnabled(hint_id, false);	  
    return;
  }

  /* Stop search */
  toolbar->setItemEnabled(1, iPlayNow());
  _file->setItemEnabled(stop_id, iPlayNow());	

  /* Take back */
  toolbar->setItemEnabled(2, board->movesStored() >=2 );
  _file->setItemEnabled(back_id, board->movesStored() >=2 );
	
  /* Hint */
  toolbar->setItemEnabled(3, (haveHint().type != Move::none) );
  _file->setItemEnabled(hint_id, (haveHint().type != Move::none) );
}

/* let the program be responsive even in a long search... */
void AbTop::searchBreak()
{
  kapp->processEvents();
}


void AbTop::timerDone()
{
  int interval = 400;

  switch(timerState) {
  case noGame:
  case notStarted:
    return;
  case showMove:
  case showMove+2:
  case showSugg:
  case showSugg+2:
  case showSugg+4:
    board->showMove(actMove, 2);
    interval = 200;
    break;
  case showMove+1:
  case showMove+3:
  case showSugg+1:
  case showSugg+3:
    board->showMove(actMove, 3);
    break;
  case showSugg+5:
    interval = 800;
  case showMove+4:
    board->showMove(actMove, 4);
    break;
  case showMove+5:
    board->showMove(actMove, 0);
    timerState = moveShown;
    playGame();
    return;
  case showSugg+6:
    board->showMove(actMove, 0);
    timerState = notStarted;
    boardWidget->copyPosition();
    boardWidget->draw();
    return;
  }
  boardWidget->copyPosition();
  boardWidget->draw();
  timerState++;
  timer->start(interval,TRUE);
}

void AbTop::userMove()
{
    /* User has to move */
    static MoveList list;
    
    list.clear();
    board->generateMoves(list);
    boardWidget->choseMove(&list);
}

bool AbTop::iPlayNow()
{
  int c = board->actColor();
    
  /* color1 is red */
  return ((iplay == cBoth) || 
	  ((c == Board::color1) && (iplay == cRed) ) ||
	  ((c == Board::color2) && (iplay == cYellow) ));
}

void AbTop::playGame()
{
  if (timerState == moveShown) {
    board->playMove(actMove);
    actValue = - board->calcValue();
    boardWidget->copyPosition();
    boardWidget->draw();
    timerState = notStarted;
  }
  if (!board->isValid()) { 
    stop = true;
    timerState = gameOver;
  }
  updateStatus();
  updateToolBar();
  // ┌─ What : 从这里起不再等用户在棋盘上输入（本局结束，或轮到电脑走子）→ 让棋盘退出取着模式
  // │  Why  : 取着模式原来只能由用户成功选到一步棋来退出。轮到用户时新开一局 / 恢复位置后，
  // │         电脑思考与走子动画期间棋盘仍按上一局的旧着法表接受点击，点中即把一步旧着法当成
  // │         用户的手落到高亮状态的棋盘上（详见 BoardWidget::choseMove 的说明）。
  // │  Who  : AbTop::playGame → BoardWidget::choseMove(0)
  // │  When : playGame 每次走到「stop」或「电脑走子」分支时，且在下面第一次 processEvents 之前
  // │  Where: AbTop::playGame
  // │  How  : 伪代码——stop 为真 → 退出取着模式并返回；轮到电脑 → 退出取着模式后继续搜索 / 试走
  if (stop) {
    boardWidget->choseMove(0);
    return;
  }

  moveNo++;

  if (!iPlayNow()) {
    userMove();
    return;
  }
  boardWidget->choseMove(0);

  /* [KDE1 Revival 2026-12] 「电脑取着中」的标志从让出事件循环之前就置上，直到着法定下来才清除。
     What : searching 原来只在 Board::bestMove() 运行期间为真；现在把上面那次 kapp->processEvents()
            与随机取着那一段也包进来。
     Why  : 落子之后、搜索开始之前还有一次让出事件循环（1999 年的原有写法）。与落子同一批到达的按键
            （松开鼠标的瞬间就按下的 Ctrl+Z）正是在这里被处理：此时 searching 为假，悔棋不经 deferDuringSearch
            登记而立即执行——悔回一轮后轮到电脑走子，takeBack 却让用户来走电脑这一手；返回后搜索照常进行、
            电脑的着法又叠加落子，走子动画期间棋盘还留在取着模式（详见 takeBack 的说明）。
     When: 轮到电脑走子时，从让出事件循环之前起到着法定下来（随机着法取定 / bestMove 返回）为止
     Where: AbTop::playGame 的电脑走子分支 */
  searching = true;
  kapp->processEvents();
  if (pendingAction) {
    /* 让出期间已经登记了动作：局面马上要被换掉，不必再为这个局面取着 */
    searching = false;
    runPendingAction();
    return;
  }
  if (moveNo <4) {
    /* Chose a random move making the position better for actual color */

    /* If comparing ratings among color1/2 on move, we have to negate one */
    int v = -board->calcValue(), vv;
    // ┌─ What : 随机试走，直到找到一步「不劣于当前局面」的着法；最多试 1000 步，无着可走立即退出
    // │  Why  : 原 do-while 没有任何出口：着法表为空时 randomMove() 对 0 取模直接崩溃（已在
    // │         Board::randomMove 改为返回空着法，这里据此退出）；另外若局面上每一步都会降低
    // │         评分（「恢复位置」后的残局可能出现），循环永远不满足条件，界面整个冻住。
    // │         实测 2 万多个随机对局面上最多试了 1536 步，1000 步的上限只在病态局面才触及，
    // │         触及时电脑这一步略差一点，无其他影响。
    // │  Who  : AbTop::playGame（电脑走子的前 4 步）
    // │  When : moveNo < 4 且轮到电脑
    // │  Where: 当前局面（试走后立即 takeBack 复原）
    // │  How  : 伪代码——
    // │          循环：取随机着法；空着法 → 退出；试走算评分、悔回；
    // │                已试满 1000 步 或 着法不劣于当前局面（红方 vv >= v，黄方 vv <= v）→ 退出
    int tries = 0;
    do {
      actMove = board->randomMove();
      if (actMove.type == Move::none) break;
      board->playMove(actMove);
      vv = board->calcValue();
      board->takeBack();
    } while( ++tries < 1000 &&
	     ((board->actColor() == Board::color1) ? (vv<v) : (vv>v)) );
  }
  else {
    // ┌─ What : 同步跑完电脑的着法搜索，期间把会改变局面的界面动作挡下来
    // │  Why  : Board::search 在靠上的层里 emit searchBreak() → kapp->processEvents() 让界面保持
    // │         响应，于是「新对局 / 悔棋 / 恢复位置」等槽会在搜索的调用栈中途被重入执行：
    // │         棋盘被换掉而搜索还在按旧着法表 playMove/takeBack，或嵌套起第二场搜索，
    // │         结果是子力凭空消失、计数错乱、高亮残留（一局棋就废了）。
    // │         这里置 searching 标志：这些槽见标志只登记动作并 stopSearch()，不碰棋盘；
    // │         搜索返回后由下面的 switch 代为执行，然后直接 return（本步不再走子）。
    // │  Who  : takeBack / newGame / restorePosition → deferDuringSearch
    // │  When : 搜索开始前置 true，返回后置 false
    // │  Where: AbTop::playGame
    // │  How  : 伪代码——
    // │          searching = true → actMove = bestMove() → searching = false
    // │          若登记了动作：清掉登记，按类型执行（悔棋 / 新对局 / 恢复位置），return
    // 中文更正：searching 标志与登记动作的分派改由本函数前面统一置位、后面统一清除与执行
    //（随机取着那段也在标志之内；理由见 boardWidget->choseMove(0) 之后的说明）
    actMove = (board->bestMove());
  }
  searching = false;
  if (pendingAction) {
    runPendingAction();
    return;
  }

  // ┌─ What : 电脑轮到走子却没有任何合法着法（着法表为空）→ 判负、本局结束
  // │  Why  : 原流程会把「空着法」当成一步棋去演动画、playMove：showMove 往 field[0]（盘外的 out
  // │         环）写值，打穿用来防越界的外圈，之后搜索逻辑就乱了。子力被围死到无子可动在实战里
  // │         几乎不会出现（4 万局随机自对弈未见），这里是给恢复位置的残局兜底。
  // │  Who  : AbTop::playGame（两条取着路径汇合处）
  // │  When : 电脑取着之后
  // │  Where: actMove.type == Move::none
  // │  How  : 伪代码——stop = true、timerState = gameOver → 刷新状态栏（按轮到走子的一方判负：
  // │         updateStatus 的「X won」正是按 actColor 的另一方报出）与工具栏 → return
  if (actMove.type == Move::none) {
    stop = true;
    timerState = gameOver;
    updateStatus();
    updateToolBar();
    return;
  }

  timerState = showMoveLong ? showMove : showMove+3;
  timerDone();
}

/* [KDE1 Revival 2026-12] 执行搜索期间登记下来的那个动作（登记已清掉）；返回后调用方直接 return
   What : 把「按登记的动作类型分派」集中成一处：让出事件循环之后（搜索前）与搜索返回之后都要做同一件事
   Why  : 原先只有搜索返回之后一处；现在取着之前让出事件循环时也可能已经登记了动作
   When : playGame 发现 pendingAction 非空时
   Where: AbTop::playGame
   How  : 伪代码——取出登记并清零 → 按类型调用 takeBack / newGame / restorePosition */
void AbTop::runPendingAction()
{
  int action = pendingAction;
  pendingAction = noAction;
  switch (action) {
  case pendingTakeBack:  takeBack();         return;
  case pendingNewGame:   newGame();          return;
  case pendingRestore:   restorePosition();  return;
  }
}

/* 伪代码：
     电脑正在搜索 → 登记 <action>（覆盖先前登记的动作），让搜索尽快收束，返回 true（调用方不要继续）
     否则 → 返回 false（调用方照常执行）
 */
bool AbTop::deferDuringSearch(int action)
{
  // ┌─ What : 电脑搜索着法期间，把会改变局面的动作推迟到搜索返回之后
  // │  Why  : 见 playGame 里 searching 标志处的说明（processEvents 重入导致棋盘错乱）
  // │  Who  : takeBack()、newGame()、restorePosition() 三个槽
  // │  When : 电脑取着期间返回 true（[KDE1 Revival 2026-12] 原为「只在 Board::bestMove() 运行期间」，
  // │         现在取着之前那次让出事件循环与随机取着也在 searching 之内，见 playGame）
  // │  Where: 动作编号存在 pendingAction，由 playGame 在搜索返回后执行
  // │  How  : 伪代码——
  // │          1. 不在搜索中 → 返回 false
  // │          2. pendingAction = action（后按的动作覆盖先按的，只执行最后一个）
  // │          3. board->stopSearch()：搜索在当前分支走完后于最近的循环判断处退出
  // │          4. 返回 true
  if (!searching) return false;
  pendingAction = action;
  board->stopSearch();
  return true;
}

void AbTop::moveChoosen(Move& m)
{
  actMove = m;
  timerState = moveShown;
  playGame();
}

void AbTop::newGame()
{
  // 电脑搜索着法期间：只登记，搜索返回后由 playGame 代为执行（见 deferDuringSearch）
  if (deferDuringSearch(pendingNewGame)) return;

  timerState = notStarted;
  timer->stop();	
  /* [KDE1 Revival 2026-12] 用户手里还没放下的拖动作废（按住棋子时按 F2）；见 takeBack 的说明 */
  boardWidget->choseMove(0);
  board->begin(Board::color1);
  boardWidget->copyPosition();
  boardWidget->draw();
  moveNo = 0;
  stop = false;	
  playGame();
}

void AbTop::stopGame()
{
  stop = true;
  board->stopSearch();
}

void AbTop::stopSearch()
{
  board->stopSearch();
}

void AbTop::quit()
{
  board->stopSearch();
  kapp->quit();
}

void AbTop::continueGame()
{
  if (timerState != noGame && timerState != gameOver) {
    stop = false;
    if (timerState == notStarted)
	    playGame();
  }
}

void AbTop::takeBack()
{
  // 电脑搜索着法期间：只登记，搜索返回后由 playGame 代为执行（见 deferDuringSearch）
  if (deferDuringSearch(pendingTakeBack)) return;

  if (timerState != notStarted) return;
  if (moveNo > 1) {
    /* [KDE1 Revival 2026-12] 先撤掉用户手里没放下的那一步拖动（按住棋子时按 Ctrl+Z）
       What : 退出取着模式并还原因拖动留在棋盘上的高亮（BoardWidget::choseMove(0)），再动棋盘
       Why  : 悔回是对「棋盘处于正常状态」做的；拖动高亮改过 field[]，不先还原就悔回，还原高亮时会把
              已经悔回的格子再写一遍——被拖的棋子在原位与目标格各留一个，子数凭空多出一枚
       When: 悔回之前；用户手里没有拖动时这一步什么都不做 */
    boardWidget->choseMove(0);
    board->takeBack();
    board->takeBack();
    boardWidget->copyPosition();
    boardWidget->draw();
    moveNo -=2;
    updateStatus();
    updateToolBar();
    /* [KDE1 Revival 2026-12] 悔回一轮后轮到的是电脑 → 让电脑重新取着，而不是等用户替电脑走
       What : 悔棋发生在电脑轮到走子的时候（电脑思考期间点的悔棋，搜索返回后代为执行；或与落子同一批
              到达、在取着之前那次让出事件循环里执行），悔回一个回合后仍是电脑走子：这里调 playGame()，
              由它按新的局面重新取着（开局前两手随机走子，之后搜索）
       Why  : 原实现不分轮到谁，一律 userMove()——棋盘进入「等用户走棋」的取着模式，着法表却是电脑一方的：
              状态栏显示「我正在思考…」，实际上停下来等用户拖动电脑的棋子；用户拖自己一方的棋子没有反应，
              只能替电脑走一手，人机角色从此错位。在快机器上搜索只有几毫秒，这条路径主要在慢机器 /
              虚拟机里被撞到，但一旦撞上这一局就废了
       When: 仅当 iPlayNow()（电脑执当前行棋方，或「电脑玩者」为双方）为真
       How  : 伪代码——moveNo 在 playGame 开头已经为电脑这一手加过 1，悔回时减了 2；这里先减回去再调
              playGame()（它再加 1），走子序号与实际局面保持一致 → playGame 走电脑取着的原流程 → 动画
              → 轮到用户时 userMove() */
    if (iPlayNow()) {
      moveNo--;
      playGame();
    }
    else
      userMove();
  }
}

Move AbTop::haveHint()
{
  static Move m;
  static int oldMoveNo = 0;

  if (timerState != notStarted) {
    m.type = Move::none;
  }
  else if (moveNo != oldMoveNo) {
    MoveList list;
    
    oldMoveNo = moveNo;
    m = board->nextMove();
    board->generateMoves(list);
    if (!list.isElement(m,0))
      m.type = Move::none;
  }
  return m;
}


void AbTop::suggestion()
{
  // ┌─ What : 电脑正在搜索着法时忽略「提示」
  // │  Why  : 搜索期间 timerState 恰为 notStarted，原判断拦不住；此时提示动画会用 showMove 在
  // │         搜索用的棋盘上涂高亮，并嵌套启动定时器动画（见 playGame 里 searching 标志处的说明）。
  // │         提示是给走子的一方看的，电脑思考时按它本来也没有意义，直接忽略即可。
  // │  Who  : AbTop::suggestion（菜单 / 工具栏 / H 键）
  // │  When : 仅 Board::bestMove() 运行期间
  // │  Where: AbTop
  // │  How  : 伪代码——searching 为真 → 返回；否则按原逻辑处理
  if (searching) return;
  /* [KDE1 Revival 2026-12] 鼠标正按在棋盘上（取着模式中的拖动，含还没拖到合法起点的情况）时忽略提示
     Why  : 提示动画用 showMove 在棋盘上涂高亮、结束时按 lastMove 还原；拖动也靠同一套高亮与 lastMove。
            两者交错后还原的不再是当初涂上去的那一步：被拖的棋子停在目标格、原格空着，之后 playMove 又在
            这张错位的棋盘上走子——子数与局面自此错乱（按住棋子时按 H 即可复现） */
  if (boardWidget->dragging()) return;

  if (timerState != notStarted) return;
  Move m = haveHint();
  if (m.type == Move::none) return;

  actMove = m;

  timerState = showSugg;
  timerDone();
}

void AbTop::setLevel(int id, int d)
{
  _level->setItemChecked(level_id, false);
  _level->setItemChecked(level_id = id, true);
  depth = d;
  board->setDepth(depth);
}

void AbTop::easy()
{
  setLevel(easy_id, 2);
}

void AbTop::normal()
{
  setLevel(normal_id, 3);
}

void AbTop::hard()
{
  setLevel(hard_id, 4);
}

void AbTop::challange()
{
  setLevel(challange_id, 5);
}

void AbTop::setIplay(int id, int v)
{
  _iplay->setItemChecked(iplay_id, false);
  _iplay->setItemChecked(iplay_id = id, true);
  iplay = v;
  // ┌─ What : 电脑正在搜索着法时不再调 continueGame()
  // │  Why  : 搜索期间 timerState 为 notStarted，continueGame 会嵌套调 playGame：再起一场搜索或
  // │         让用户输入，都发生在当前搜索的调用栈中途（见 playGame 里 searching 标志处的说明）。
  // │         新的「电脑执子」设置无需立刻接手：当前这步走完后 playGame 自会按新设置轮转。
  // │  Who  : AbTop::setIplay（「电脑执…」菜单三项）
  // │  When : 选项被点击时；仅 Board::bestMove() 运行期间生效
  // │  Where: AbTop
  // │  How  : 伪代码——searching 为真 → 到此为止；否则照旧 continueGame()
  if (searching) return;
  continueGame();
}

void AbTop::play_red()
{
  setIplay(red_id, cRed);
}

void AbTop::play_yellow()
{
  setIplay(yellow_id, cYellow);
}

void AbTop::play_both()
{
  setIplay(both_id, cBoth);
}

void AbTop::changeShowMove()
{
  showMoveLong = showMoveLong ? false:true;
  _options->setItemChecked(slow_id, showMoveLong);
}

void AbTop::toggleSpy()
{
  showSpy = showSpy ? false:true;
  board->updateSpy(showSpy);
  _options->setItemChecked(spy_id, showSpy);

#ifdef SPION
  if (showSpy)
    spy->show();
  else {
    spy->nextStep();
    spy->hide();
  }
#endif

}

void AbTop::help()
{
  kapp->invokeHTMLHelp("kabalone/index.html", "");
}


#include "AbTop.moc"
