//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <stdlib.h>

#include <qbitmap.h>
#include <qimage.h>
#include <qstring.h>

#include <kapp.h>

#include "level.h"
#include "board.h"
#include "bitmaps.h"
#include "levels.h"

const uchar *numbers[10] = { zero_bits, one_bits, two_bits,
			     three_bits, four_bits, five_bits,
			     six_bits, seven_bits, eight_bits, nine_bits
};

/* ┌─ What: 构造关卡对象：记下棋盘，关卡号从 1 起，画开场画面
   │ Why  : 原代码没有给 lev 赋初值（未初始化的成员）。开场演示期间不会用到它，
   │         但「开新局」之前任何一次 create(Room) 都会拿它当关卡号去取图
   │ Who  : Rattler 构造时 new Level(board)
   │ When : 仅构造时一次
   │ Where: ksnake/level.cpp
   │ How  : lev = 1（第一关），随后照旧画 Intro */
Level::Level(Board *b)
{
    board = b;
    lev = 1;
    create(Intro);
}

void Level::up()
{
    if (lev < leV->max())
	lev++;
}

/* ┌─ What: 设置关卡号，并夹到实际存在的关卡范围内
   │ Why  : room 来自配置的 StartingRoom，配置被手改或自定义关卡文件被删后
   │         可能超出 1..max()；不夹的话 create(Room) 取图越界。关卡目录为空时
   │         max() 为 0，lev 取 0：list 的第 0 项是占位路径，加载出来是空图，
   │         等于一间空房间，不会崩
   │ Who  : Rattler::restart()（开新局时 level->set(room)）
   │ When : 每次开新局
   │ Where: ksnake/level.cpp
   │ How  : 伪代码——
   │         top = leV->max()
   │         l < 1 → 取 1；l > top → 取 top；否则取 l（top 为 0 时结果为 0） */
void Level::set(int l)
{
    int top = leV->max();
    lev = (l < 1) ? 1 : (l > top ? top : l);
}

void Level::create(Img img)
{
    switch(img){
    case Banner:
	createBanner();
	break;
    case Room:
	createRoom();
	break;
    case Intro:
	makeImageFromData(intro_bits);
	break;
    case GameOver:
	makeImageFromData(gameover_bits);
	break;
    }
}

void Level::createRoom()
{
    QImage image = leV->getImage(lev);
    initBoard(image);
}

void Level::makeImageFromData(const uchar *buf)
{
    QBitmap bitmap(35, 35, buf, TRUE);
    QImage image = bitmap.convertToImage();
    initBoard (image);
}

void Level::initBoard(QImage image)
{
    int index = 0;
    uchar *b;

    for ( int y = 0;y < image.height();y++ ) {
	b = image.scanLine(y);
	for ( int x = 0;x < image.width();x++ ) {

	    if ( image.bitOrder() == QImage::BigEndian ) {
		if (((*b >> (7 - (x & 7))) & 1) == 1)
		    board->set(index, brick);
		else board->set(index, empty);
	    } else {
		if (((*b >> (x & 7)) & 1) == 1)
		    board->set(index, brick);
		else board->set(index, empty);
	    }

	    if ( (x & 7) == 7 )
		b++;
	    index++;
	}
    }
}

void Level::createBanner()
{
    makeImageFromData(level_bits);

    QString num;
    num.sprintf("%d", lev);
    if(lev < 10) num.insert(0,'0');

    QString left = num.left(1);
    QString right = num.right(1);

    doNumber ( 606, numbers[left.toInt()] );
    doNumber ( 614, numbers[right.toInt()] );
}

void Level::doNumber(int beginAt, const uchar *buf)
{
    QBitmap bitmap(7, 9, buf, TRUE);
    QImage image = bitmap.convertToImage();

    int index = beginAt;
    uchar *b;

    for ( int y = 0;y < image.height();y++ ) {
	b = image.scanLine(y);
	for ( int x = 0;x < image.width();x++ ) {

	    if ( image.bitOrder() == QImage::BigEndian ) {
		if (((*b >> (7 - (x & 7))) & 1) == 1)
		    board->set(index, brick);
	    } else {
		if (((*b >> (x & 7)) & 1) == 1)
		    board->set(index, brick);
	    }

	    if ( (x & 7) == 7 )
		b++;
	    index++;
	}

	index += 28;
    }
}
