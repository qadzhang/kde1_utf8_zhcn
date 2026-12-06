//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "ball.h"
#include "board.h"
#include "pixServer.h"

int bounce[8][8]={
    { NE, NW, SE, SW, N, E, S, W },
    { SE, SW, NE, NW, S, E, N, W },
    { NW, NE, SW, SE, N, W, S, E },
    { SW, SE, NW, NE, S, W, N, E },
    { NE, NW, SE, SW, N, E, S, W },
    { SE, SW, NE, NW, S, E, N, W },
    { NW, NE, SW, SE, N, W, S, E },
    { SW, SE, NW, NE, S, W, N, E }
};

Ball::Ball(Board *b, PixServer *p)
{
    board = b;
    pixServer = p;

    int i = BoardWidth+1;
    while( !board->isEmpty(i) ) i++;
    hold = index = i;
    board->set(index, Balle);
    next = SE;
}

void Ball::zero()
{
    board->set(index, empty);
    pixServer->erase(index);
}

void Ball::nextMove()
{
    hold = index;
    board->set(hold, empty);

    /* ┌─ What: 球按反弹表依次试 8 个方向，走到第一个「蛇头或空格」的邻格
       │ Why  : Board::isEmpty() 对界外下标也返回 TRUE，所以 getNext() 给出 OUT
       │         （-1，表示这一步出界）时原代码照样当空格走——球走出棋盘后 index
       │         停在 -1，下一帧从 getNext(-1) 算出的顶角格「冒」回来。出界应当
       │         和撞墙一样处理：这个方向不通，换下一个方向。
       │         25 个内置关卡四周边界都是墙，球碰不到边；只有用户放进
       │         ~/.kde/share/apps/ksnake 的自制关卡（边界留了口子）会走到这里
       │ Who  : Ball::nextMove()（Rattler::timerEvent 每帧调用）
       │ When : 每帧
       │ Where: ksnake/ball.cpp
       │ How  : 伪代码——
       │         清掉自己原来占的格子 →
       │         按反弹表取方向 d，算邻格 nextSq →
       │           nextSq 是 OUT → 跳过；否则是蛇头或空格 → 移过去，结束 →
       │         8 个方向都不通 → 本帧不动 */
    for ( int x = 0; x < 8 ; x++) {
	int d = bounce[next][x];
	int nextSq = board->getNext(d, index);

	if (nextSq != OUT && (board->isHead(nextSq) || board->isEmpty(nextSq))) {
	    next = d;
	    index = nextSq;
	    board->set(index, Balle);
	    break;
	}
    }
}

void Ball::repaint()
{
    static int i = 0;
    static bool rotate = TRUE;

    pixServer->erase(hold);
    pixServer->draw(index, BallPix, i);

    if (rotate)
	if (++i > 3) i=0;

	rotate = !rotate;
}
