// -*- C++ -*-

//
//  kjots
//
//  Copyright (C) 1997 Christoph Neerfeld
//  email:  Christoph.Neerfeld@home.ivm.de or chris@kde.org
//
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published by
//  the Free Software Foundation; either version 2 of the License, or
//  (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
//

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#ifndef SubjList_included
#define SubjList_included

#include <qlistbox.h>
#include <qlayout.h>
#include <qpushbt.h>

#include "KJotsMain.h"

class SubjList : public QWidget
{
  Q_OBJECT
public:
  SubjList( QWidget* parent = NULL, const char* name = NULL );
  virtual ~SubjList() {}

  /* [KDE1 Revival 2026] Qt1→Qt3 语义桥：QListBox 内容画在 viewport() 子窗，
   * 外部对包装器/列表的"全量刷新"须经 kde1_full_repaint（见 q1compat.h） */
  void repaintList() { kde1_full_repaint( lb_subj ); }

signals:
  void hidden();
  void entryMoved(int);

public slots:
  void rebuildList( QList<TextEntry> *);
  // [KDE1 Revival 2026] 槽签名 TQString 化：与 textChanged(const TQString&) 连接匹配
  void entryChanged(const TQString &);
  void select( int );

protected slots:
  void hideMyself() { hide(); emit hidden(); }
  void highlighted( int index ) { current = index; emit entryMoved(index); }

protected:
  QListBox         *lb_subj;
  QGridLayout      *top2bottom;
  QPushButton      *b_ok;
  QList<TextEntry> *entrylist;
  int               current;
};

#endif // SubjList_included



