
/******************************************************

  Patience.cpp -- support classes for patience type card games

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

NB!

unimplemented flags: alsoFaceDown




*******************************************************/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "patience.h"
#include "rnd.h"
#include <stdio.h>


const long Deck::n = 52;


/*
 *    General support class for patience type card games
 *
 *    Card -- basic class
 *
 *    CardTable -- place to put cards
 *
 */
CardTable::CardTable( QWidget *parent, const char *name ) 
  :QWidget(parent, name)
{

  setBackgroundColor(darkGreen);
  setMouseTracking(TRUE);
  show();
}

CardTable::~CardTable() {
}

void CardTable::mouseMoveEvent (QMouseEvent* e) {
  Card::mouseMoveHandle(e->pos());
}

void CardTable::mousePressEvent (QMouseEvent*) {
  Card::stopMovingIfResting();
}

Card* Deck::getCard() {
  Card* c;

  c = next();  // Dealing from bottom of deck ....
  if (c) c->unlink();
  // ┌─ What : 从牌堆发牌后作废「撤销」记录（mov/source 清零）
  // │  Why  : 撤销记录只认「最后一次拖动的牌及其来源牌堆」。重开（restart）、Grandf/Mod3 的
  // │         Redeal 等内部发牌之后，被记录的那张牌位置已变、上面还可能压了新发的牌；
  // │         此时选「Undo」，undoLastMove() 会把它从所在牌堆中间摘走（链在此截断，
  // │         其上的牌全部丢失），再硬放到旧来源牌堆上——牌局被悄悄损坏。
  // │         Klondike/MicroSolitaire/Napoleon 的发牌槽早已各自调 dont_undo，这里统一兜住
  // │         所有经牌堆发牌的路径（getCard 与 collectAndShuffle）
  // │  Who  : 各玩法的 deal()/dealNext()/redeal() 与 restart()
  // │  When : 每次从牌堆取牌
  // │  Where: kdegames/kpat/patience.cpp
  // │  How  : 伪代码——取下一张 → 摘链 → 若当前没有拖动进行则 mov = source = 0 → 返回
  Card::dont_undo();
  return c;
}


Deck::Deck( int x, int y, CardTable* parent, int m ) 
  : cardPos(x, y, parent, DeckType), f(parent), mult (m)
{ 
  deck = new Card * [mult*n];
  CHECK_PTR (deck); 
  makedeck(); 
  shuffle(); 
  addToDeck(); 
}


void Deck::makedeck() {
  int i=0;

  setAddFlags(DeckType, Card::disallow);
  setRemoveFlags(DeckType, Card::noSendBack);
  show();
  for ( Card::Suits s = Card::Clubs; s <=  Card::Spades ; s++)
    for ( Card::Values  v = Card::Ace; v <= Card::King; v++)
      for ( int m = 0; m < mult; m++)
        (deck[i++] = new Card(v, s, f))->show();
}

Deck::~Deck() {
  unlinkAll();
  clearAllFlags();
  
  for (int i=0; i < mult*n; i++)
    delete deck[i];
}

void Deck::collectAndShuffle() { 
  unlinkAll(); 
  Card::dont_undo();  // 重开后上一局的撤销记录作废（理由见 getCard 上方说明）
  shuffle(); 
  addToDeck(); 
}


void Deck::setSendBack(cardPos* c ) { 
  sendBackPos = c; 
}


// Shuffle deck, assuming all cards are in deck[]
void Deck::shuffle() {
  //  Something is rotten...
  Rnd R;

  Card* t;
  long z;
  for (int i = mult*n-1; i >= 1; i--) {
    z = R.rInt(i);
    t = deck[z]; 
    deck[z] = deck[i]; 
    deck[i] = t;
  }
}

// add cards in deck[] to Deck
void Deck::addToDeck() {
  Card *c = this;
  for (int i = 0; i < mult*n; i++) {
    c->add( deck[i], TRUE, FALSE );
    c = deck[i];
  }
}

// unlink all cards 
void Deck::unlinkAll() {
  Card::stopMoving();
  
  for (int i=0; i < mult*n; i++)
    deck[i]->unlink();
}


dealer::dealer( QWidget *parent , const char *name )
  :CardTable(parent, name)
{
}

dealer::~dealer() {
}

void dealer::stopActivity() { 
  Card::stopMoving(); 
}

QSize dealer::sizeHint() const {
  // just a dummy size
  fprintf(stderr, "kpat: dealer::sizeHint() called!\n");
  return QSize(100, 100);
}

void dealer::undo() { 
  Card::undoLastMove(); 
}

#include "patience.moc"
