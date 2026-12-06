//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <stdlib.h>

#include <qstring.h>
#include <qwidget.h>

#include "snake.h"
#include "board.h"
#include "pixServer.h"

int opposite[4] = { S, N , W, E };

int emptySq[4][4]={
    { N, E, W, N },
    { S, W, E, S },
    { E, N, S, E },
    { W, S, N, W }
};

Snake::Snake(Board *b, PixServer *p, Gate g, PixMap x)
{
    list.setAutoDelete( TRUE );
    pixServer = p;
    board = b;
    gate  = g;
    pixmap = x;
}

void Snake::updateSamy()
{
    int x = tail();
    while ( x > 0)
	*list.at(x) = *list.at(--x);
}

void Snake::zero()
{
    for ( Samy *sam = list.first(); sam != 0; sam = list.next() ) {
	board->set(sam->index, empty);
	pixServer->erase(sam->index);
    }
}

void Snake::appendSamy()
{
    Samy *sam = new Samy;
    list.append(sam);

    int x = tail();
    while ( x > 0)
	*list.at(x) = *list.at(--x);

    grow--;
}

void Snake::reset(int index, int border)
{

    Samy *sam = list.first();

    switch (border) {
    case N:
	sam->pixmap = (tail() == 0 ? HtailUp : HeadUp);
	break;
    case S:
	sam->pixmap = (tail() == 0 ? HtailDown : HeadDown);
	break;
    case E:
	sam->pixmap = (tail() == 0 ? HtailRight : HeadRight);
	break;
    case W:
	sam->pixmap = (tail() == 0 ? HtailLeft : HeadLeft);
	break;
    }

    sam->index = index;
    sam->direction  = border;

    if (tail() > 1) {

	sam = list.next();

	if (sam->direction == border) {
	    if (border == N || border == S)
		sam->pixmap = BodyVt;
	    else
		sam->pixmap = BodyHz;
	}
	else {
	    if (border == W && sam->direction == S
		|| border == N && sam->direction == E)
		sam->pixmap = AngleNw;
	    if (border == E && sam->direction == S
		|| border == N && sam->direction == W)
		sam->pixmap = AngleNe;
	    if(border == W && sam->direction == N
	       || border == S && sam->direction == E)
		sam->pixmap = AngleSw;
	    if(border == E && sam->direction == N
	       || border == S && sam->direction == W)
		sam->pixmap = AngleSe;
	}


    } //end if (tail() > 1)

    if (tail() > 0) {

	sam = list.last();

	switch (list.at(tail()-1)->direction) {
	case N:
	    sam->pixmap = TailUp;
	    break;
	case S:
	    sam->pixmap = TailDown;
	    break;
	case E:
	    sam->pixmap = TailRight;
	    break;
	case W:
	    sam->pixmap = TailLeft;
	    break;
	}
    }
}

void Snake::repaint( bool dirty)
{
    int x = 0;
    for ( Samy *sam = list.first(); sam != 0; sam = list.next(), x++) {
	if (sam->index != OUT ) {
	    if(!dirty && x > 1 && x < tail())
		continue;
	    pixServer->draw(sam->index, pixmap, sam->pixmap);
		}
    }
    if (!growing() && hold != OUT && hold != gate) {
	pixServer->erase(hold);
    }
}


CompuSnake::CompuSnake( Board *b, PixServer *p)
    : Snake( b, p, NORTH_GATE, CompuSnakePix )
{
    init();
}

bool CompuSnake::init()
{
    if( !list.isEmpty()) {
	list.clear();
    }

    int index = NORTH_GATE;
    int length = 12;
    grow = 0;
    hold = OUT;

    if ( !board->isBrick(gate) ) return FALSE;

    Samy *sam;
    for ( int x = 0; x < length; x++) {
	board->set(index, snake);
	sam = new Samy;
	sam->direction = S;
	sam->index = index;
	sam->pixmap = (x == 0 ? HeadDown : BodyVt);
	list.append(sam);
	index = -1;
    }
    return TRUE;
}

bool CompuSnake::permission()
{
    if( list.isEmpty() ){

	if ( hold != OUT) {
	    emit killed();
	    hold = OUT;
	}

	if(board->isBrick(gate)){
	    static int  skip = 12;
	    if (skip < 12) {
		skip++;
		return FALSE;
	    } else {
		skip = 0;
		return init();
	    }
	}
	else return FALSE;
    }
    else return TRUE;
}

void CompuSnake::nextMove()
{
    if (!permission()) return;

    Samy *sam = list.first();
    int  index = sam->index;
    int  dir = sam->direction;
    static bool varies = FALSE;


    bool found = FALSE;

	for ( int x = 0; x < 4 ; x++) {
	    int next = board->getNext(x, sam->index);
	    if (board->isApple(next)){
		index = next;
		dir = x;
		found = TRUE;
		grow+=6;
		emit score(FALSE, index);
		break;
	    }
	}

    if(!found)
	for ( int x = 0; x < 4 ; x++) {
	    int sq = emptySq[sam->direction][x];
	    if (varies && (x > 0 && x < 3))
		sq = opposite[sq];
	    int next = board->getNext(sq, sam->index);
	    if (findEmpty(next, x)) {
		index = next;
		dir = sq;
		found = TRUE;
		break;
	    }
	}
    varies = !varies;

    if(!found) {
	hold = list.last()->index;
	if (board->isSnake(hold)) board->set(hold, empty);
	removeSamy();
    }
    else
	if(growing())
	    appendSamy();
	else
	    if (!growing() && found) {
		hold = list.last()->index;
		if (board->isSnake(hold)) board->set(hold, empty);
		updateSamy();
	    }

    if( !list.isEmpty()) {
	board->set(index, snake);
	reset(index, dir);
    }

    if ( hold == gate)
	out();
}

bool CompuSnake::findEmpty(int i, int it)
{
    bool found = FALSE;
    bool change = FALSE;
    static int s_random =  random() % BoardWidth/2;
    static int moves  = 0;

    if (moves > s_random) {
	s_random =  random() % BoardWidth/2;
	moves  = 0;
	change = TRUE;
    }

    found =  (   (  board->isEmpty(i) && it > 0)
		 || (  board->isEmpty(i) && !change && it == 0) );

    moves++;
    change = FALSE;
    return found;
}

void CompuSnake::removeSamy()
{
    list.remove();
    grow = 0;
}

void CompuSnake::out()
{
    emit closeGate( gate );

    if( list.isEmpty() )
	return;

    if(list.first()->index == OUT) {
	emit restartTimer();
	list.clear();
    }
}

SamySnake::SamySnake( Board *b, PixServer *p)
    : Snake( b, p, SOUTH_GATE, SamyPix )
{

}

void SamySnake::init()
{
    if( !list.isEmpty()) {
	list.clear();
    }
    Samy *sam;

    int index = SOUTH_GATE;
    int length = 12;
    grow = 0;
    hold = 0;

    for ( int x = 0; x < length; x++) {
	board->set(index, head);
	sam = new Samy;
	sam->direction = N;
	sam->index = index;
	sam->pixmap = (x == 0 ? HeadUp : BodyVt);
	list.append(sam);
	index = -1;
    }

}

samyState SamySnake::nextMove(int direction)
{
    Samy *sam = list.first();

    if(!board->isHead(sam->index) && sam->index != OUT)
	return ko;

    if ( direction == opposite[sam->direction])
	direction = sam->direction;

    if(sam->index == gate || sam->index == OUT )
	direction = N;

    if (sam->index == NORTH_GATE) {
	emit goingOut();
	direction = N;
    }

    int index = board->getNext(direction, sam->index);

    /* ┌─ What: 玩家蛇的蛇头从棋盘内的格子走到界外，判为撞死
       │ Why  : isEmpty() 对界外下标返回 TRUE，蛇走到边上会走出棋盘：蛇头变成 OUT
       │         后每帧都被强制朝北、永远停在 OUT，蛇不见了，球和电脑蛇照跑，这一局
       │         既输不了也过不了，只能手动开新局。唯一的合法出界是从北门出去（上面
       │         已把方向改成朝北），出门过程中蛇头保持 OUT。
       │         25 个内置关卡四周边界都是墙，蛇碰不到边；只有用户放进
       │         ~/.kde/share/apps/ksnake 的自制关卡会走到这里。南边原来因 getNext()
       │         的下界笔误得到的是越界下标（下一帧蛇头不在棋盘数据上，判死），
       │         getNext() 修正后那里也返回 OUT，所以要在这一并处理，否则南边出界
       │         从「判死」变成「卡住」
       │ Who  : SamySnake::nextMove()（Rattler::timerEvent 每帧调用）
       │ When : 每帧
       │ Where: ksnake/snake.cpp
       │ How  : 伪代码——
       │         新位置是 OUT，且蛇头此刻还在棋盘内（既不在北门、也不是出门中的 OUT）
       │         → 返回 ko（Rattler 据此走 newTry） */
    if (index == OUT && sam->index != NORTH_GATE && sam->index != OUT)
	return ko;

    if (board->isApple(index)) {
	grow+=6;
	emit score(TRUE, index);
    }
    else if (!board->isEmpty(index))
	return ko;

    if(growing())
	appendSamy();
    else {
	hold = list.last()->index;
	board->set(hold, empty);
	updateSamy();
    }

    board->set(sam->index, snake);
    reset(index, direction);
    board->set(index, head);

    if ( hold == gate)
	emit closeGate( gate );
    else if ( hold == NORTH_GATE)
	return out;

    return ok;
}

#include "snake.moc"
