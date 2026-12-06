/***********************-*-C++-*-********

  computation.h  implements a patience card game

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
// This one was discussed on the newsgroup rec.games.abstract
//
****************************************/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <kapp.h>
#include <qcombo.h>
#include "rnd.h"
#include "computation.h"
#include "global.h"

const int Computation::Store = 1;
const int Computation::Target1 = 2;
const int Computation::Target2 = 3;
const int Computation::Target3 = 4;
const int Computation::Target4 = 5;

Card *Computation::getCardByValue( char v ) {
  Card* p;

  p = &d;
  while (p && p->Value() != v)
    p = p->next();

  if (p) {
    p->unlink();
    return p;
  }
  return 0;
}

void Computation::changeDiffLevel( int l ) {
  //if areYouSure() ....
  diffLevel = l - 4;
  restart();
}

void Computation::initByDiffLevel() {
  int used[4] = {0, 0, 0, 0};
  Rnd rand;
  int i;
    
  int n = (5 - diffLevel) % 5;   // How many cards do we give?

  while ( n-- ){
    // ┌─ What : 随机挑 1~4 中的一个牌值，下标夹在 0..3
    // │  Why  : Rnd::rInt(Range) 实现是 random()%(Range+1)，返回 0..Range（含端点），
    // │         rInt(4) 会取到 4：used[4] 越出 int used[4] 的栈上写穿，且 getCardByValue(5)
    // │         取出的 5 在 switch 里没有分支，被摘离牌堆后无处安放——牌局少一张牌
    // │  Who  : Computation 按难度开局（Easy/Hard 各档）→ initByDiffLevel
    // │  When : 新局与每次 restart；难度档位给牌数 ≥ 1 时
    // │  Where: kdegames/kpat/computation.cpp
    // │  How  : 伪代码——循环 { i = 随机 0..3 } 直到 used[i] 为 0；标记 used[i]
    do {
      i = rand.rInt(3);
    } while ( used[i] );
    used[i] = 1;

    Card* p = getCardByValue( i+1 );
    p->turnTop();
    switch (i+1) {
    case 1: p01.add(p); break; 
    case 2: p02.add(p); break; 
    case 3: p03.add(p); break; 
    case 4: p04.add(p); break; 
      // default: panic
    }
  }
}

Computation::Computation( QWidget *parent, const char *name )
  :dealer( parent, name), 

   d(10, 100, this),
   p01(110, 10, this, Target1),
   p02(210, 10, this, Target2),
   p03(310, 10, this, Target3),
   p04(410, 10, this, Target4),
   p11(110, 150, this, Store),
   p12(210, 150, this, Store),
   p13(310, 150, this, Store),
   p14(410, 150, this, Store)

{  

  QComboBox *cb = new QComboBox( this, "comboBox" );
  cb->insertItem( i18n("Easy 4") );
  cb->insertItem( i18n("Easy 3") );
  cb->insertItem( i18n("Easy 2") );
  cb->insertItem( i18n("Easy 1") );
  cb->insertItem( i18n("Normal") );
  cb->insertItem( i18n("Hard 1") );
  cb->insertItem( i18n("Hard 2") );
  cb->insertItem( i18n("Hard 3") );
  cb->insertItem( i18n("Hard 4") );
  cb->insertItem( i18n("Hard 5") );

  cb->setCurrentItem(4);
  diffLevel = 0;
    
  cb->setGeometry( 10, 30, 120, 30 );
  cb->setAutoResize( TRUE );
  cb->show();
  connect( cb, SIGNAL(activated(int)), SLOT(changeDiffLevel(int)) );

  Card::setAddFlags(Store, Card::addSpread);
  Card::setRemoveFlags(Store, Card::several);
  Card::setAddFun(Store, 0);

  Card::setAddFlags(Target1, Card::several);
  Card::setRemoveFlags(Target1, Card::disallow);
  Card::setAddFun(Target1, &step1);

  Card::setAddFlags(Target2, Card::several);
  Card::setRemoveFlags(Target2, Card::disallow);
  Card::setAddFun(Target2, &step2);

  Card::setAddFlags(Target3, Card::several);
  Card::setRemoveFlags(Target3, Card::disallow);
  Card::setAddFun(Target3, &step3);

  Card::setAddFlags(Target4, Card::several);
  Card::setRemoveFlags(Target4, Card::disallow);
  Card::setAddFun(Target4, &step4);

  Card::setLegalMove(DeckType, Store);

  Card::setLegalMove(DeckType, Target1);
  Card::setLegalMove(Store, Target1);

  Card::setLegalMove(DeckType, Target2);
  Card::setLegalMove(Store, Target2);

  Card::setLegalMove(DeckType, Target3);
  Card::setLegalMove(Store, Target3);

  Card::setLegalMove(DeckType, Target4);
  Card::setLegalMove(Store, Target4);
}

Computation::~Computation() {
  // ┌─ What : 析构一开始就结束进行中的拖动（等价于把被拖的牌放回原处）
  // │  Why  : 本类的牌堆 p01..p14 是值成员，析构顺序在值成员 Deck d 之前。拖动进行中
  // │         （鼠标按着时按 Ctrl+K 等玩法快捷键、或 Ctrl+Q 退出）dill 被删除，
  // │         等 ~Deck 调 Card::stopMoving() 把 mov 放回 source 时，source 若是牌堆占位符
  // │         （被拖的正是某牌堆最底一张时），它已随成员析构释放——释放后使用。
  // │         其余玩法都是先 delete deck 再删牌堆，没有这个问题
  // │  Who  : pWidget::actionNewGame / pWidget 析构 → delete dill
  // │  When : Computation 对象析构
  // │  Where: kdegames/kpat/computation.cpp
  // │  How  : 伪代码——先 Card::stopMoving()（此时各成员都还活着），再走默认的成员析构
  stopActivity();
}

void Computation::restart() {
  //diffLevel++;
  d.collectAndShuffle();
  initByDiffLevel();
  show();
}

void Computation::show() {
  d.show();   
  p01.show();
  p02.show();
  p03.show();
  p04.show();
  p11.show();
  p12.show();
  p13.show();
  if (diffLevel <= 0) {
    p14.show();
    p14.setEnabled(TRUE);
  }
  else {
    p14.hide();
    p14.setEnabled(FALSE);
  }
}

bool Computation::step1( const Card* c1, const Card* c2)  {
  return (c2->Value() % 13 == (c1->Value() + 1) % 13)
    && (c2->next() ? step1( c2, c2->next()) : TRUE);
}

bool Computation::step2( const Card* c1, const Card* c2) {
  return (c2->Value() % 13 == (c1->Value() + 2) % 13)
    && (c2->next() ? step2( c2, c2->next()) : TRUE);
}

bool Computation::step3( const Card* c1, const Card* c2) {
  return (c2->Value() % 13 == (c1->Value() + 3) % 13)
    && (c2->next() ? step3( c2, c2->next()) : TRUE);
}

bool Computation::step4( const Card* c1, const Card* c2) {
  return (c2->Value() % 13 == (c1->Value() + 4) % 13)
    && (c2->next() ? step4( c2, c2->next()) : TRUE);
}

QSize Computation::sizeHint() const {
  return QSize(540, 476);
}

#include "computation.moc"
