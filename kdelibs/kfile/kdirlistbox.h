/* This file is part of the KDE libraries
    Copyright (C) 1997, 1998 Richard Moore <rich@kde.org>
                  1998 Stephan Kulow <coolo@kde.org>
                  1998 Daniel Grana <grana@ie.iwi.unibe.ch>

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
#ifndef KDE_KDIRLISTBOX_H
#define KDE_KDIRLISTBOX_H

#include <qlistbox.h>
#include "kfileinfocontents.h"

class KDirListBox : protected QListBox, public KFileInfoContents
{
    Q_OBJECT
	
public:
    KDirListBox( bool acceptFiles, bool s, QDir::SortSpec sorting,
		 QWidget * parent=0, const char * name=0 );
    KDirListBox( bool s, QDir::SortSpec sorting,
		 QWidget * parent=0, const char * name=0 );
    ~KDirListBox() {};
    virtual QWidget *widget() { return this; }
    virtual void setAutoUpdate(bool);

    virtual bool acceptsFiles() { return _acceptFiles; }
    virtual bool acceptsDirs() { return true; }

protected:
    virtual void highlightItem(unsigned int item);
    virtual void keyPressEvent( QKeyEvent * );
    virtual void viewportMousePressEvent ( QMouseEvent * ); /* [KDE1 Revival 2026] Qt3 视口路由 */
    virtual void viewportMouseDoubleClickEvent ( QMouseEvent * );
    virtual void clearView();
    virtual bool insertItem(const KFileInfo *i, int index);
    bool _acceptFiles;
};

#endif
