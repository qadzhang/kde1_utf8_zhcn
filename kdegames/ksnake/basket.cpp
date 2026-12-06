//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <qwidget.h>
#include <qpixmap.h>
#include <qlist.h>

#include <stdlib.h>

#include "basket.h"
#include "board.h"
#include "pixServer.h"
#include "qtimer.h"

Kaffee::Kaffee(int pos)
{
    p = pos;
    t = Red;
    int r = random() % 40000;
    QTimer::singleShot( r, this, SLOT(golden()) );
    dirty = TRUE;
}

void Kaffee::golden()
{
    dirty = TRUE;
    t = (t == Red ? Golden : Red);
    int r = random() % 40000;
    QTimer::singleShot( r, this, SLOT(golden()) );
}

Basket::Basket(Board *b, PixServer *p)
{
    board = b;
    pixServer = p;
    list = new QList<Kaffee>;
    list->setAutoDelete( TRUE );
}

void Basket::clear()
{
    if( !list->isEmpty())
	list->clear();
}

/* ┌─ What: 随机撒 10 个苹果到「第 2 行以下」的空格上
   │ Why  : 原代码是「没凑够 10 个就一直随机」，空格不够 10 个时永远凑不够——
   │         死循环，界面整个冻住。触发条件：restartTimer() 每隔一阵就追加 10 个
   │         （不清旧的），没人吃的话苹果越积越多；或者自定义关卡的空格本来就很少
   │ Who  : Rattler::init()（开局）、Rattler::restartTimer()（进度条走完、电脑蛇逃出）
   │ When : 开局与每次计时器重置
   │ Where: ksnake/basket.cpp
   │ How  : 伪代码——
   │         最多随机试 4000 次（10 个苹果、每个平均 400 次的机会）：
   │           随机下标在界内、是空格、且在第 2 行以下 → 放一个苹果，计数加一
   │           已够 10 个 → 提前结束
   │         试满还不满 10 个 → 有多少算多少 */
void Basket::newApples()
{
    int x;
    int i = 0;
    int tries = 0;

    while(i < 10 && tries < 4000) {
	tries++;
	x =  random() % board->size();
	if ((unsigned)x < board->size() && board->isEmpty(x) && x > BoardWidth+4) {
	    Kaffee *g = new Kaffee(x);
	    board->set(x, Apple);
	    list->append(g);
	    i++;
	}
    }
}

void Basket::repaint(bool dirty )
{
    Kaffee *g;
    for ( g  = list->first(); g != 0; g = list->next()) {
	if (dirty) {
	    pixServer->draw(g->position(), ApplePix, (int)g->type());
	    if (g->dirty)
		g->dirty = FALSE;
	}
	else
	    if (g->dirty) {
		pixServer->draw(g->position(), ApplePix, (int)g->type());
		g->dirty = FALSE;
	    }
    }
}

Fruits Basket::eaten(int i)
{
    Kaffee *g;
    Fruits f = Red;

    for (g = list->first(); g != 0; g = list->next() )
	{
	    if (g->position() == i) {
		f = g->type();
		list->remove(g);
		break;
	    }
	}
    if (list->isEmpty())
	emit openGate();

    return f;
}

#include "basket.moc"
