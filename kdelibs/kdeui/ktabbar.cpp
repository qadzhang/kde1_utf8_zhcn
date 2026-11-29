/*  This file is part of the KDE Libraries
    Copyright (C) 1998 Thomas Tanghus (tanghus@earthling.net)

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Library General Public
    License as published by the Free Software Foundation; either
    version 2 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Library General Public License for more details.

    You should have received a copy of the GNU Library General Public License
    along with this library; see the file COPYING.LIB.  If not, write to
    the Free Software Foundation, Inc., 59 Temple Place - Suite 330,
    Boston, MA 02111-1307, USA.
*/  
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11-28] 内层 TQTabBar 下移 2 像素：TQt3 选中的标签上移绘制，原布局把它的上缘连同页名文字裁掉

/* ┌─ What : 内层 TQTabBar 顶部预留的像素数
// │  Why  : TQt3 把「选中的标签页」向上多画 PM_TabBarTabShiftVertical（通常 2 像素），
// │        使它高出未选中的标签。1999 年 Qt1 没有这个位移，KTabBar 把内层 TQTabBar
// │        紧贴 y=0 且高度恰为其 sizeHint——选中的标签连同页名文字的上缘因此被裁掉
// │        2 像素（中文字形的顶部横笔画看得最明显，见控制中心各模块的标签栏）。
// │  How  : 内层标签栏整体下移这么多像素，外层高度相应加高，底边位置保持不变。 */
#define KSPEC_TAB_TOP_PAD 2

#include "ktabbar.h"

struct KTabBarProtected
{
    QTabBar *qtab;
    QWidget *tabw;
    KTabButton *right;
    KTabButton *left;
    bool rightscroll;
    bool leftscroll;
    int tpos;
    int t_width;
    int tw_width;
    int tw_height;
    int tw_start;
};

KTabBar::KTabBar(QWidget *parent, const char *name)
 : QWidget(parent, name)
{

  init();
}

KTabBar::~KTabBar()
{
  //tqDebug("KTabBar - destructor");

  //tqDebug("KTabBar - destructor done");
}

void KTabBar::init()
{
  ptab = new KTabBarProtected;
  ptab->tpos = 0;
  ptab->leftscroll = ptab->rightscroll = false;
  ptab->tabw = new QWidget(this);
  ptab->qtab = new QTabBar(ptab->tabw);

  ptab->left = new KTabButton(LeftArrow, this);
  connect( ptab->left, SIGNAL(clicked()), SLOT( leftClicked()) );

  ptab->right = new KTabButton(RightArrow, this);
  connect( ptab->right, SIGNAL(clicked()), SLOT( rightClicked()) );

  connect( ptab->qtab, SIGNAL(selected(int)), SLOT( emitSelected(int)) );

  //tqDebug("init - done");
}

QTabBar *KTabBar::getQTab()
{
  return ptab->qtab;
}

QSize KTabBar::sizeHint()
{
  /* [KDE1 Revival 2026] 高度多留 KSPEC_TAB_TOP_PAD 像素，见该常量处的说明 */
  return ptab->qtab->sizeHint() + QSize(0, KSPEC_TAB_TOP_PAD);
}

int KTabBar::addTab( QTab *tab )
{
  return ptab->qtab->addTab( tab );
}

void KTabBar::setTabEnabled( int tab, bool enable )
{
  ptab->qtab->setTabEnabled( tab, enable );
}

bool KTabBar::isTabEnabled( int tab )
{
  return ptab->qtab->isTabEnabled( tab );
}

int KTabBar::currentTab()
{
  return ptab->qtab->currentTab();
}

QTab *KTabBar::tab( int tab )
{
  return ptab->qtab->tab( tab );
}

int KTabBar::keyboardFocusTab()
{
  return ptab->qtab->keyboardFocusTab();
}

void KTabBar::setCurrentTab(int tab)
{
  ptab->qtab->setCurrentTab(tab);
}

void KTabBar::setCurrentTab(QTab *tab)
{
  ptab->qtab->setCurrentTab(tab);
}

void KTabBar::leftClicked()
{
  if(ptab->tpos == (0-(2*JUMP)))
    ptab->tpos += (2 * JUMP);
  else
    ptab->tpos += JUMP;
  QResizeEvent e(size(), size());
  resizeEvent(&e);
  emit scrolled( RightArrow );
}

void KTabBar::rightClicked()
{
  if(ptab->tpos == 0)
    ptab->tpos -= (2 * JUMP);
  else
    ptab->tpos -= JUMP;
  QResizeEvent e(size(), size());
  resizeEvent(&e);
  emit scrolled( LeftArrow );
}

void KTabBar::emitSelected(int tab)
{
  emit selected(tab);
}

void KTabBar::setSizes()
{
  ptab->leftscroll = ptab->rightscroll = false;
  ptab->tw_width = width();
  ptab->t_width = ptab->qtab->sizeHint().width();
  if(ptab->tw_width > ptab->t_width)
    ptab->tw_width = ptab->t_width;
  ptab->tw_height = ptab->qtab->sizeHint().height() + KSPEC_TAB_TOP_PAD;
  ptab->tw_start = 0;
  int r = 0;

  //tqDebug("width: %d - t_width: %d", width(), ptab->t_width);
  //tqDebug("tpos %d", ptab->tpos);

  if(width() >= ptab->t_width)
    ptab->tpos = 0;
  else
  {
    if(ptab->tpos < 0)
    {
      //tqDebug("leftscroll");
      ptab->leftscroll = true;
      ptab->tw_start = ptab->tw_height;
      ptab->tw_width -= ptab->tw_start;
      r = ptab->tw_height;
    }

    if(width() < (ptab->t_width + ptab->tpos + ptab->tw_start))
    {
      //tqDebug("rightscroll");
      ptab->rightscroll = true;
      ptab->tw_width -= ptab->tw_height;
    }
  }
  if(ptab->tw_width > (ptab->t_width+ptab->tpos))
    ptab->tw_width = ptab->t_width + ptab->tpos;
  //tqDebug("tw_width %d", tw_width);
  //tqDebug("\n");
}

void KTabBar::resizeEvent(QResizeEvent *)
{
  //tqDebug("KTabBar, resizing");

  setSizes();

  if(ptab->leftscroll)
  {
    ptab->left->setGeometry( 0, 0, ptab->tw_height, ptab->tw_height);
    ptab->left->show();
  }
  else
    ptab->left->hide();

  if(ptab->rightscroll)
  {
    ptab->right->setGeometry( width()-ptab->tw_height, 0,
                              ptab->tw_height, ptab->tw_height);
    ptab->right->show();
  }
  else
    ptab->right->hide();

  ptab->tabw->setGeometry( ptab->tw_start, 0,
                           ptab->tw_width, ptab->tw_height);
  ptab->qtab->setGeometry( ptab->tpos, KSPEC_TAB_TOP_PAD,
                           ptab->qtab->sizeHint().width(), ptab->tw_height - KSPEC_TAB_TOP_PAD);
  //tqDebug("KTabBar\ntabw: %dx%d\nqtab: %dx%d", tw_width, tw_height,
  //                          qtab->sizeHint().width(), tw_height);

  QPaintEvent pe(geometry());
  paintEvent( &pe );

  //tqDebug("KTabBar, resize - done");
}

void KTabBar::paintEvent(QPaintEvent *)
{
  //tqDebug("KTabBar - painting");

  int end = width()-1;
  int start = ptab->tw_width + ptab->tpos;
  //tqDebug("width: %d - start: %d", width(), start);

  if(ptab->leftscroll)  // if we need a left button we start the tabs at tw_height
    start = ptab->tw_height; // ( tw_height == left->width() )
  //start = 0;
  if(ptab->rightscroll)
    end -= ptab->tw_height;
  //tqDebug("width: %d", width());
  //tqDebug("tw_width: %d", tw_width);
  //tqDebug("tw_start: %d", tw_start);
  //tqDebug("2*tw_height + tw_width: %d", (2*tw_height)+tw_width);
  //tqDebug("start: %d - end: %d", start, end);

  QPainter p;
  // start painting widget
  p.begin(this);
  QPen pen( white, 1 );
  p.setPen( pen );

  // draw bottom line
  if(start < end)
    p.drawLine( start, ptab->tw_height-1, end, ptab->tw_height-1);

  p.end();

  //qtab->repaint();

  //tqDebug("KTabBar - painting done");
}
#include "ktabbar.moc"
