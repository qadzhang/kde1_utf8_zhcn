//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <qrect.h>

#include "board.h"

#define BrickSize 16

Board::Board(int s)
  :QArray<int> (s)
{
  sz = s;
}

void Board::index(int i)
{
  row = i/BoardWidth;
  col = i-(row*BoardWidth);
}

bool Board::inBounds(int i)
{
  return ( i < 0 || i > sz-1 ? FALSE : TRUE);
}

void Board::set(int i, Square sq)
{
  if (inBounds(i))
    at(i) = sq;
}

QRect Board::rect(int i)
{
  index(i);
  return (QRect(col*BrickSize, row*BrickSize, BrickSize, BrickSize));
}

bool Board::isEmpty(int i)
{
  if (inBounds(i))
    return (at(i) == empty ? TRUE : FALSE);
  return TRUE;
}

bool Board::isBrick(int i)
{
  if (inBounds(i))
    return (at(i) == brick ? TRUE : FALSE);
  return FALSE;
}

bool Board::isApple(int i)
{
  if (inBounds(i))
    return (at(i) == Apple ? TRUE : FALSE);
  return FALSE;
}

bool Board::isHead(int i)
{
  if (inBounds(i))
    return (at(i) == head ? TRUE : FALSE);
  return FALSE;
}

bool Board::isSnake(int i)
{
  if (inBounds(i))
    return (at(i) == snake ? TRUE : FALSE);
  return FALSE;
}

/* ┌─ What: 求下标 i 的格子朝方向 n 走一步后的下标，出界返回 OUT（-1）
   │ Why  : 原代码南向三个分支（SW/S/SE）的下界写成 row < sz-BoardWidth。
   │         sz = 35*35，这个数是 1190，而 row 只是 0..34 的行号——条件恒成立，
   │         最下一行朝南走不会返回 OUT，而是得到 1225 起的越界下标。球和电脑蛇
   │         拿到越界下标后照样当空格走过去（isEmpty() 对界外返回 TRUE），贴着
   │         底边移动的球会消失一帧再从别处冒出来
   │ Who  : Ball::nextMove / CompuSnake::nextMove / SamySnake::nextMove /
   │         PixServer::drawBrick 都通过它取邻格
   │ When : 每次移动、每块砖的绘制
   │ Where: ksnake/board.cpp；棋盘是 BoardWidth x BoardWidth
   │ How  : 伪代码——
   │         row = i / 35，col = i % 35
   │         北向：row == 0（即 i < 35）→ OUT；南向：row == 34 → OUT
   │         西向：col == 0 → OUT；东向：col == 34 → OUT
   │         斜向同时满足两个方向的条件；其余按 i ± 35 / ± 1 计算
   │         南向的下界用 i + BoardWidth <= sz - 1 判断（Board 是 QArray<int>(sz)，
   │         size() 就是 sz），不再拿行号去和格子总数比 */
int Board::getNext(int n, int i)
{
  index(i);
  bool lastRow = (i + BoardWidth > sz - 1);

  switch(n)
    {
    case NW:
      return( i >= BoardWidth && col > 0 ? (i-BoardWidth)-1 : OUT);
    case N:
      return( i >= BoardWidth ? i-BoardWidth : OUT );
    case NE:
      return( i >= BoardWidth && col < BoardWidth-1 ? (i-BoardWidth)+1 : OUT);
    case W:
      return(col > 0 ? i-1 : OUT );
    case E:
      return(col < BoardWidth-1 ? i+1 : OUT );
    case SW:
      return( !lastRow && col > 0 ? (i+BoardWidth)-1 : OUT);
    case S:
      return( !lastRow ? i+BoardWidth : OUT );
    case SE:
      return( !lastRow && col < BoardWidth-1 ? (i+BoardWidth)+1 : OUT);
    default:
      return OUT;
    }
}
