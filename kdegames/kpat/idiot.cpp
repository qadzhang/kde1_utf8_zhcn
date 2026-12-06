/***********************-*-C++-*-********

  idiot.cpp  implements a patience card game

     Copyright (C) 1995  Paul Olav Tvete

 * Permission to use, copy, modify, and distribute this software and its
 * documentation for any purpose and without fee is hereby granted,
 * provided that the above copyright notice appear in all copies and that
 * both that copyright notice and this permission notice appear in
 * supporting documentation.
 *
 * This file is provided AS IS with no warranties of any kind.  The author
 * shall have no liability with respect to the infringement of copyrights,
 * trade secrets or any patents by this file or any part thereof.  In no
 * event will the author be liable for any lost revenue or profits or
 * other special, indirect and consequential damages.


//
// 4 positions, remove lowest card(s) of suit 
//


****************************************/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <qapp.h>
#include "idiot.h"

Idiot::Idiot( QWidget* parent, const char* name)
  : dealer(parent,name)
{

  for ( int Play   = 1; Play <= 4; Play++) {
    Card::setAddFlags(Play, Card::addSpread );
    Card::setRemoveFlags(Play, Card::disallow);
  }

  deck = new Deck (210, 10, this);

  // override standard Deck definition
  Card::setAddFlags(DeckType, Card::disallow);
  Card::setRemoveFlags(DeckType, Card::disallow);

  away = new cardPos(-100, -100, this, 5);
  Card::setAddFlags(5, Card::disallow);
  Card::setRemoveFlags(5, Card::disallow);

  for(int i=0; i<4; i++) {
    play[i] = new cardPos(10+100*i, 150, this, i+1);
    connect( play[i] , SIGNAL(nonMovableCardPressed(int)), 
	     SLOT(handle(int)) );
  }

  connect( deck , SIGNAL(nonMovableCardPressed(int)), 
	   SLOT(deal()) );

  deal();
}

void Idiot::show() {
  for(int i=0; i<4; i++) {
    play[i]-> show() ;
  }
}

void Idiot::undo() {
  Card::undoLastMove();
}

void Idiot::restart() {
  deck->collectAndShuffle();

  deal();
}

Idiot::~Idiot() {
  delete deck;

  for(int i=0; i<4; i++)
    delete play[i];
}

inline bool higher(Card *c1, Card *c2) {
  return c1->Suit()==c2->Suit() && c1->ValueA() < c2->ValueA();
}

inline void moveCard(Card *c1, Card *c2) {
  c1->remove();
  c2->add(c1);
}

bool Idiot::handle(int pile) {
  pile--;

  if (!play[pile]) 
    return FALSE;

  // ┌─ What : 点击空牌堆时直接返回，不进入 moveCard
  // │  Why  : 空牌堆的 top() 就是占位符自己（cardPos，empty=TRUE）。若它是编号最小的空堆，
  // │         下面 "else if (!play[n]->next())" 成立，moveCard(c, play[n]) 把占位符加到自身
  // │         （nextPtr/prevPtr 都指向自己），Card::moveTo 沿 nextPtr 无限递归，当场栈溢出；
  // │         若还有编号更小的空堆，占位符被挂到那个空堆下面，两条牌堆链从此错乱
  // │  Who  : Idiot 的四个牌堆（nonMovableCardPressed 信号）→ 本槽
  // │  When : 用户左键点击已经出空的牌堆（顶牌被移走后空堆很常见）
  // │  Where: kdegames/kpat/idiot.cpp
  // │  How  : 伪代码——
  // │           若 该牌堆没有后继 → 返回 FALSE（无牌可动）
  // │           否则按原逻辑处理顶牌
  if (!play[pile]->next())
    return FALSE;

  Card *c = play[pile]->top();
  bool Ok = TRUE;

  if ( higher(c, play[0]->top()) ||
       higher(c, play[1]->top()) ||
       higher(c, play[2]->top()) ||
       higher(c, play[3]->top()) )
    moveCard(c,away);
  else if (!play[0]->next())
    moveCard(c,play[0]);
  else if (!play[1]->next())
    moveCard(c,play[1]);
  else if (!play[2]->next())
    moveCard(c,play[2]);
  else if (!play[3]->next())
    moveCard(c,play[3]);
  else  
    Ok = FALSE;

  return Ok;
}

void Idiot::deal() {
  if (deck->next())
    for (int i = 0; i < 4; i++ )
      play[i]->add(deck->getCard(), FALSE, TRUE);
}

QSize Idiot::sizeHint() const {
  return QSize(540, 476);
}

#include "idiot.moc"
