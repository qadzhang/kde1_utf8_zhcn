//
//  kmenuedit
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
#include <qmenubar.h>
#include <qaccel.h>
#include <qpainter.h>
#include <qdrawutl.h>
#include <qscrbar.h>				// qDrawArrow
#include <qapp.h>

#include "cpopmenu.h"

#include "cpopmenu.moc"

/*****************************************************************************
  CPopupMenu member functions
 *****************************************************************************/

CPopupMenu::CPopupMenu( QWidget *parent, const char *name )
    : QPopupMenu( parent, name )
{

    setMouseTracking(TRUE);
}

int CPopupMenu::getRightHeight()
{
  int i, j = count();
  int h = 0;
  for( i = 0; i < j; i++)
    {
      h += itemHeight(i);  /* TQt3 迁移 */
    }
  return h+4;
}

int CPopupMenu::getRightWidth()
{
  // doesn't work, because cellWidth() doesn't work
  int i, j = count();
  int w = 0;
  for( i = 0; i < j; i++)
    {
      /* TQt3 迁移：QPopupMenu 的 cellWidth 体系已删——用字体度量近似 */
      { TQString k1txt = text(i); 
        int k1w = fontMetrics().width( k1txt ) + 20; if( w < k1w ) w = k1w; }
    }
  return w+4;
}

void CPopupMenu::mousePressEvent( QMouseEvent *e )
{
  if( !rect().contains( e->pos() ) )
    {
      return;
    }
  QPopupMenu::mousePressEvent( e);
  return;
}

void CPopupMenu::hide()
{
  releaseMouse();
  QPopupMenu::hide();
}

void CPopupMenu::setActItem( int it)
{
  actItem = it;
}

