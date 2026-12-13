/* -*- c++ -*- */
/***************************************************************************
 *                                 KAView.h                                *
 *                            -------------------                          *
 *                         Header file for KArchie                         *
 *                  -A programm to display archie queries                  *
 *                                                                         *
 *                KArchie is written for the KDE-Project                   *
 *                         http://www.kde.org                              *
 *                                                                         *
 *   Copyright (C) Oct 1997 J�rg Habenicht                                 *
 *                  E-Mail: j.habenicht@europemail.com                     *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   * 
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          * 
 *                                                                         *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the Free Software           *
 *   Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.             *
 *                                                                         *
 ***************************************************************************/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef KAVIEW_H
#define KAVIEW_H

#include <qdialog.h>
//#include <qlistbox.h> 
#include <ktablistbox.h>
//#include <qframe.h> 
#include <qgrpbox.h> 

#include "KAQuery.h"

class QBoxLayout;
class QLabel;
//class QGroupBox;
class QFrame;
class KAViewLEdit;
class KAViewList;
class KLined;
class QPixmap;
class QPopupMenu;

class KAViewSearchterm: public QGroupBox
{
  // class with one Lineeditor to get the searchterm.
  // is not vertical sizeable, is horizontal sizeable
Q_OBJECT
public:
KAViewSearchterm( QWidget *parent=0, const char *name=0 );
~KAViewSearchterm();

  const char *getText() const;

signals:
  void sigTextSelected();
  
protected:
  void drawContents( QPainter * );

private:

  KLined *searchterm;
  QLabel *searchlabel;
  //  QGroupBox *searchbox;
  //  QPixmap *searchFilePix, *searchPathPix, *searchHostPix;

  static const int offsetwidth;
  static const char searchFilePixName[];
  static const char searchPathPixName[];
  static const char searchHostPixName[];

private slots:
  void slotReturnPressed() { /*tqDebug("KAViewSearchterm::slotReturnPressed");*/ emit sigTextSelected(); }

};

class KAViewList: public KTabListBox
{
Q_OBJECT
public:
KAViewList( QWidget *parent=0, const char *name=0, WFlags f=0 );
~KAViewList();

  /* lists the files from the query result */
  void displayFileList( KAQueryList &fileList );

signals:
  void sigOpenFileSelected();
  void sigOpenDirSelected();
  void sigGetFileSelected();

protected:
  //  virtual void mousePressEvent(QMouseEvent *);

private:
  QPopupMenu *filemenu;

private slots:
  void slotPopupMenu(int, int);
  void slotFileOpen();
  void slotFileOpenDir();
  void slotFileGet();

};

class KAViewFiletype: public QFrame
{
  // class with host, path and filename, filesize, filemode, filename.
  // is not vertical sizeable, is horizontal sizeable
Q_OBJECT
public:
KAViewFiletype( QWidget *parent=0, const char *name=0, WFlags f=0, bool allowLines=TRUE );
~KAViewFiletype();

  void displayQueryFile( const KAQueryFile &rFile );
  void setFileDateWidth( int width )
  { filedatewidth = width; }
  
protected:
  void drawContents( QPainter * );

private:

  QLabel *filename,
    *filesize,
    *filemode,
    *filedate,
    *path,
    *host;
  QLabel *filenamelabel,
    *filesizelabel,
    *filemodelabel,
    *filedatelabel,
    *pathlabel,
    *hostlabel;
  QFrame *filenamebox,
    *filesizebox,
    *filemodebox,
    *filedatebox,
    *pathbox,
    *hostbox;

  int filedatewidth;

  static const int offsetwidth = 5;
  static const int boxoffsetwidth = 2;
};


/* [KDE1 Revival 2026-12] 这个类是主窗口里的视图容器，不是对话框。原来从 QDialog 派生：TQt3 里带父窗口的
   QDialog 一律是独立的顶层窗口，不会被父窗口带着显示、也不随父窗口布局——画布因此从来不出现
   （karchie 打开后只有工具栏和状态栏，上机巡检的截图与窗口树实锤）。改回普通的子部件 */
class KAView : public QWidget // Fenster zum rummalen
{
Q_OBJECT
public:
KAView( QWidget *parent=0, const char *name=0, bool modal=FALSE, WFlags f=0 );
~KAView();

  KAViewSearchterm &getSearchterm() { return *searchterm; }
  KAViewList &getList() { return *list; }
  KAViewFiletype &getFiletype() { return *filetype; }

  /* calls KAViewList::displayFileList(...) */
  void newFileList( KAQueryList &fileList );

public slots:
  void slotShowFileDiscriptor( bool );
  void slotListFileSelected( int index );
  inline void slotListFileSelected( int index, int /*column*/ );

private:

  QBoxLayout  *box;
  KAViewSearchterm *searchterm;
  KAViewList  *list;
  KAViewFiletype *filetype;

  KAQueryList *fList;
};

void 
KAView::slotListFileSelected( int index, int /*column*/ )
{ slotListFileSelected(index); }

#endif
