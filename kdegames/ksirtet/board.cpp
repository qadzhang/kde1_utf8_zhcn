//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "board.h"
#include "dialogs.h"
#include "dbutton.h"

#include <stdio.h>
#include <unistd.h>

#include <qtimer.h>
#include <qkeycode.h>
#include <qpainter.h>
#include <qlabel.h>
#include <qmsgbox.h>

#include <kapp.h>
#include <kmsgbox.h>

#include "board.moc"


const uint blinkLineTime = 150;
const uint dropDownTime = 10;

Board::Board( KAccel * parentkaccel, QWidget *p, const char *name )
: QFrame( p, name ), kacc( parentkaccel )
{
    setFrameStyle( QFrame::Panel | QFrame::Sunken );
    setPalette(black);

    multiGame = FALSE;
    net_obj = 0;                 /* [2026-12] 未联机时保持为空，不再是不确定的值 */
    wasWaitingAfterLine = FALSE; /* [2026-12] 见 pause() */
    /* [KDE1 Revival 2026-12] 已消行数从 0 起算。原来它要到联机对局的第一个定时周期走完才清零，
       而每个周期一开始就把它的当前值作为「我消了几行」发给服务器——客户端联机后发出的第一帧
       带的是一个未初始化的栈/堆垃圾值，服务器把它当赠行广播给别的玩家：是个很大的正数时，
       对手一开局就被塞满整屏。回归用例 t_ksirtet_net_client 抓到过 0xdbc7a6ba。
       oldFullLines 同理：updateRemoved() 第一次累加时拿它当「上一次的满行数」相减，未初始化时
       把垃圾值并进已消行数 */
    removedLines = 0;
    oldFullLines = 0;
    timer = new QTimer(this);
    paint = new QPainter(this);
    connect( timer, SIGNAL(timeout()), SLOT(timeout()) );

    colors[0].setRgb(200,100,100);
    colors[1].setRgb(100,200,100);
    colors[2].setRgb(100,100,200);
    colors[3].setRgb(200,200,100);
    colors[4].setRgb(200,100,200);
    colors[5].setRgb(100,200,200);
    colors[6].setRgb(218,170,  0);
    colors[7].setRgb(100,100,100);
    colors[8].setRgb(  0,  0,  0);

    state = NoGame;
    updateTimeoutTime();   /* Sets timeoutTime */

    msg = new QLabel(this);
    msg->setFrameStyle( QFrame::Panel | QFrame::Sunken );
    msg->setAlignment(AlignCenter);

    pb = new QPushButton(this);
    connect( pb, SIGNAL(clicked()), SLOT(buttonClick()) );

    /* configuration & highscore initialisation */
    kconf = kapp->getConfig();
    isConfigWritable =
	(kapp->getConfigState()==KApplication::APPCONFIG_READWRITE);
	
    /* if the entries do not exist : create them */
    kconf->setGroup(HS_GRP);
    QString str1, str2;
    for (int i=0; i<NB_HS; i++) {
	str1.sprintf("%s%i", HS_NAME_KEY, i);
	if ( !kconf->hasKey(str1) )
	    kconf->writeEntry((const char*)str1, (const char*)i18n("Anonymous"));
	str2.sprintf("%s%i", HS_SCORE_KEY, i);    
	if ( !kconf->hasKey(str2) )
	    kconf->writeEntry((const char*)str2, 0);
    }

    /* show the midbutton with "start game" */
    midbutton(FALSE);
}


Board::~Board()
{
	delete timer;
	delete paint;
}


void Board::buttonClick()
{
  if(pb->isVisible()) {
    if (state==Paused) 
      pause();
    else 
      startGame();
  }
}


void Board::midbutton(bool game_over)
{
	char spa[50];
	char sre[50];
	int sw, sh, sw2, sh2;

	if (state==Paused) {
		sprintf(spa, "%s", i18n("Game paused"));
		QFontMetrics fm = msg->fontMetrics();
		sw = fm.width(spa) + 10;
		sh = fm.height() + 10;
		
		sprintf(sre, "%s", i18n("Press to resume"));
		QFontMetrics fm2 = pb->fontMetrics();
		sw2 = fm2.width(sre) + 10;
		sh2 = fm2.height() + 10;
		
		msg->setGeometry( (BOARD_W - sw)/2, (BOARD_H - sh-sh2)/3, sw, sh );
		msg->setText(spa);
		msg->show();
		
		pb->setGeometry( (BOARD_W - sw2)/2, 2*(BOARD_H - sh-sh2)/3, sw2, sh2 );
		pb->setText(sre);
		pb->show();
		return;
	}

	msg->hide();
	if (game_over) {
		sprintf(spa, "%s", i18n("Game over"));
		QFontMetrics fm = msg->fontMetrics();
		sw = fm.width(spa) + 15;     
		sh = fm.height() + 15;
		sprintf(sre,  "%s", i18n("Press Return to replay"));
	} else {
		sw = 0;
		sh = 0;
		sprintf(sre, "%s", i18n("Press to start game"));
	}
	
	QFontMetrics fm2 = pb->fontMetrics();
	sw2 = fm2.width(sre) + 10;
	sh2 = fm2.height() + 10;
	
	if (game_over) {
		msg->setGeometry( (BOARD_W - sw)/2, (BOARD_H - sh-sh2)/3, sw, sh );
		msg->setText(spa);     
		msg->show();
	}
	
	pb->setGeometry( (BOARD_W - sw2)/2, 2*(BOARD_H - sh-sh2)/3, sw2, sh2 );
	pb->setText(sre);
	pb->show();
}


void Board::showBoard()
{
  state = Playing;
  setPieceMovingKeys(TRUE);
  msg->hide();
  pb->hide();
  GenericTetris::showBoard();
}


void Board::startGame()
{
	showBoard();
	GenericTetris::startGame();
	/* Note that the timer is started by updateLevel! */

	// ┌─ What : 联机对局中开新局时，按联机周期把定时器重新拉起来
	// │  Why  : updateLevel 只在单人模式下启动定时器（联机周期由 NetObject 给出）。联机对局里
	// │         本方堆满后的 gameOver 会停表，按提示「按 Return 重玩」走到的就是这里——原来
	// │         定时器不会重启：方块不再下落，也不再有网络收发，对方等不到消息即整局散场。
	// │  Who  : buttonClick（Return / 开始按钮）、KAccel 的 New game、弹出菜单的 Restart、
	// │         initMultiGame（随后它自己再启动一次，结果相同）
	// │  When : 联机模式下开新局
	// │  Where: Board::startGame
	// │  How  : 伪代码——
	// │           若 multiGame 且 net_obj 有效 → timer->start(net_obj->getTimeout())
	if ( multiGame && net_obj ) timer->start(net_obj->getTimeout());
}


void Board::endMultiGame()
{
	// 说明见 board.h 的声明处。
	if ( multiGame ) {
		if ( state != NoGame ) gameOver();  /* 进行中的联机对局：按 GameOver 收场，不记高分 */
		else stopGame();
		multiGame = FALSE;
	}
	net_obj = 0;
}


void Board::stopGame()
{
	timer->stop();
	setPieceMovingKeys(FALSE);
}


void Board::setPieceMovingKeys( bool activate )
{
    kacc->setItemEnabled("Move left", activate);
    kacc->setItemEnabled("Move right", activate);
    kacc->setItemEnabled("Drop down", activate);
    kacc->setItemEnabled("One line down", activate);
    kacc->setItemEnabled("Rotate left", activate);
    kacc->setItemEnabled("Rotate right", activate);
}


void Board::pause()
{
	if (multiGame) return;
	
	switch (state) {
	 case NoGame : break;
	 case Paused :
		/* already in pause : resume game (reactivate the piece-moving keys */
		showBoard();
		// ┌─ What : 暂停发生在消行闪烁阶段时，恢复后把消行流程走完（移除满行、产生新方块）
		// │  Why  : 闪烁阶段（WaitingAfterLine）落下的方块已经贴进棋盘、新方块还没产生，
		// │         currentLine 仍指向那个旧方块。原来的恢复路径只调 removeFullLines() 就重启
		// │         定时器，下一拍 oneLineDown 拿着旧坐标继续走这个已贴盘的方块：
		// │         走不动就再贴一次——棋盘上凭空多出一块，gluePiece 给已占用的格子再累加
		// │         filled[]，该行计数虚高，以后再也凑不满 Width、消不掉。
		// │         普通暂停（没有消行）时 removeFullLines 本来就是空操作，不再调用。
		// │  Who  : Board::pause 的恢复分支；removeFullLines/newPiece 与 timeout() 闪烁收尾一致
		// │  When : 在消行闪烁的约 450ms 窗口内按了 P，再按 P 恢复
		// │  Where: 标志 wasWaitingAfterLine 在进入暂停时记下
		// │  How  : 伪代码——
		// │           若 暂停时在闪烁阶段：removeFullLines()；newPiece()（放不下新方块 → gameOver）
		// │           若multiGame → updateOpponents()；否则 只要没变成 NoGame 就重启定时器
		if (wasWaitingAfterLine) {
			removeFullLines();
			newPiece();
		}
		wasWaitingAfterLine = FALSE;
		if (multiGame) updateOpponents();
        else if (state != NoGame) timer->start(timeoutTime);
		break;
	 default :
		stopGame();
		wasWaitingAfterLine = (state == WaitingAfterLine);
		state = Paused;
		GenericTetris::hideBoard();
		/* [2026-12] 闪烁矩形的横线不是格子内容，hideBoard 只擦有方块的格子；
		 * 暂停前若在闪烁阶段，把棋盘区整块擦净（与擦格子同一支画笔、同一种背景色），
		 * 免得矩形留在空格上。此时 state 已是 Paused，paintEvent 不画，只能在这里直接填 */
		if (wasWaitingAfterLine)
			paint->fillRect(XOFF, YOFF, Width*BLOCK_W, Height*BLOCK_H,
							paint->backgroundColor());
		midbutton(FALSE);
	}
}


void Board::drawSquare(int x, int y, int value)
{
    const int X = XOFF  + x*BLOCK_W;
    const int Y = YOFF  + (y - 1)*BLOCK_H;
	
    drawTetrisButton( paint, X, Y, BLOCK_W, BLOCK_H,
					  value == 0 ? &colors[8] : &colors[value-1] );
}


void Board::drawNextSquare(int x, int y, int value)
{
	emit drawNextSquareSignal(x, y, value == 0 ? 0 : &colors[value-1]);
}


void Board::updateRemoved( int noOfLines )
{
	removedLines += noOfLines - oldFullLines;
	oldFullLines = noOfLines;
    emit updateRemovedSignal( noOfLines );
}


void Board::updateScore(int newScore)
{
	GenericTetris::updateScore(newScore);
    emit updateScoreSignal(newScore);
}


void Board::updateLevel(int newLevel)
{
	GenericTetris::updateLevel(newLevel);
	
	if ( !multiGame ) {
		updateTimeoutTime();
		timer->start(timeoutTime);
	}
	
	emit updateLevelSignal(newLevel);
}


void Board::waitAfterLine()
{
	if ( !multiGame ) {
		lightFullLines(TRUE);
		state = WaitingAfterLine;
		loop = 0;
        timer->start(blinkLineTime, TRUE);
	} else {
		removeFullLines();
		newPiece();
	}
}


void Board::gameOver()
{
	stopGame();
	state = NoGame;

	if ( !multiGame ) 
		setHighScore(getScore());
	else {
//		QString msg = i18n("You suck !");
//		net_obj->gameOver(msg);
	}
	
	midbutton(TRUE);
}


void Board::timeout()
{
	if ( multiGame ) {
		/* update own status */
		net_obj->ownStatus(Height-nClearLines, removedLines);
	
		/* call net object playTimeout */
		if ( !net_obj->playTimeout(serror) ) {
			timer->stop();
			gameOver();
			/* [2026-12] 网络对局到此散场，清掉联机标志：否则之后开的新局仍按联机模式走——
			 * updateLevel 不启动定时器，单人游戏的方块不会下落，暂停也失效 */
			multiGame = FALSE;
			net_obj->gameOver(serror);
			return;
		}
		
		/* if CLIENT_MODE : restart timer (ajust with the server one) */
		if ( net_obj->isClient() )
			timer->start(net_obj->getTimeout());
		
		/* update names & position of opponents on screen */
		emit updateOpponents();
			
		/* check and place opponent gift :) */
		checkOpponentGift();
			
		removedLines = 0;
	}
	
	switch (state) {
	 case WaitingAfterLine :
		switch (loop) {
		 case 0 :
			lightFullLines(FALSE);
			loop = 1;
			timer->start(blinkLineTime, TRUE);
			break;
		 case 1 :
			lightFullLines(TRUE);
			loop = 2;
			timer->start(blinkLineTime, TRUE);
			break;
		 default :
			lightFullLines(FALSE);
			removeFullLines();
			state = Playing;
			newPiece();
			/* [2026-12] 新方块放不下时 newPiece 已经判 GameOver 并停表，此时不能再拉起定时器
			 * （原来无条件下启动：游戏结束后定时器空转到下一局开始） */
			if (state != NoGame) timer->start(timeoutTime);
		}
		break;
	 default : 
		oneLineDown();
	}
}


void Board::paintEvent(QPaintEvent *e)
{
	if (state == Paused) return;
	
	QRect r = e->rect().intersect(QRect(XOFF, YOFF,
									   width()-2*XOFF, height()-2*YOFF));
	if ( r.isEmpty() ) return;
	
	r.moveBy(-XOFF, -YOFF);
    updateBoard(r.left()/BLOCK_W, r.top()/BLOCK_H,
				r.right()/BLOCK_W, r.bottom()/BLOCK_H);
}


void Board::updateTimeoutTime()
{
    timeoutTime = 1000/(1 + getLevel());
}


void Board::options()
{
	Options(this);
}


void Board::showHighScores()
{
	WHighScores(TRUE, 0, this);
}


void Board::setHighScore(int score)
{
	if ( isConfigWritable ) {
		WHighScores(FALSE, score, this);
		/* save the new score (in the file to be sure it won't be lost) */
		kconf->sync();
	} else
		KMsgBox::message(0, i18n("Warning"), 
						 i18n("Highscores file not writable !"),
						 KMsgBox::EXCLAMATION, i18n("Close"));
}


void Board::initMultiGame(NetObject *net_object)
{
	GenericTetris::clearBoard();
	net_obj = net_object;

	if ( !net_obj->initGame(serror) ) ERROR(serror)
	else {
		/* start game */
		multiGame = TRUE;
		emit showOpponents();
		startGame();
			
		/* start timer */
		timer->start(net_obj->getTimeout());
	}
}


void Board::lightLines(int y, int nb, bool)
{
	paint->setPen(white);
	paint->setRasterOp(XorROP);
	paint->drawRect(XOFF, YOFF + (boardHeight()-y)*BLOCK_H,
					Width*BLOCK_W, nb*BLOCK_H);
	paint->setRasterOp(CopyROP);
}


void Board::pDropDown()
{
	if ( state==WaitingAfterLine ) return;
	if ( multiGame ) { dropDown(); return; };
	
	state = DropDown;
	timer->start(dropDownTime);
	oneLineDown();
}
