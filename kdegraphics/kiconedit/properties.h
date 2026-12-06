/*  
    kiconedit - a small graphics drawing program the KDE.

    Copyright (C) 1998 Thomas Tanghus (tanghus@kde.org)

    This program is free software; you can redistribute it and/or
    modify it under the terms of the GNU General Public
    License as published by the Free Software Foundation; either
    version 2 of the License, or (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    General Public License for more details.

    You should have received a copy of the GNU Library General Public License
    along with this library; see the file COPYING.LIB.  If not, write to
    the Free Software Foundation, Inc., 59 Temple Place - Suite 330,
    Boston, MA 02111-1307, USA.
*/  

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef __PROPS_H__
#define __PROPS_H__

#include <qlist.h>
#include <qwidget.h>
#include <qimage.h>
#include <kaccel.h>
#include <ktoolbar.h>
#include <kmenubar.h>
#include <kstatusbar.h>
#include "knew.h"

class KIconEditProperties;

#define props(x) KIconEditProperties::getProperties(x)


struct Properties
{
  /* [KDE1 Revival 2026-11-30] 这里原来还有一个 KAccel *keys：全部窗口共用第一个窗口的那份 KAccel。
   * KAccel 的快捷键只对它所属的窗口生效，且它是第一个窗口的子对象——第一个窗口一关，其余窗口
   * 的快捷键就全部失效，关它们时还去写已释放的对象。现在每个窗口自己持有一份（KIconEdit::keys） */
  QDict<KKeyEntry> keydict;
  QList<KIconTemplate> *tlist;
  QStrList *recentlist;
  QString backgroundpixmap;
  QColor backgroundcolor;
  QWidget::BackgroundMode backgroundmode;
  bool showgrid;
  bool pastetransparent;
  bool showrulers;

  // initial settings from config
  KToolBar::BarPosition maintoolbarpos;
  KToolBar::BarPosition drawtoolbarpos;
  KMenuBar::menuPosition menubarpos;
  int maintoolbartext;
  int drawtoolbartext;
  int maintoolbarstat;
  int drawtoolbarstat;
  int statusbarstat;

  // save pointers for easy access
  /* [KDE1 Revival 2026-11-30] 下面四个是「最后回填过的那个窗口」的部件：写配置之前由 KIconEdit::writeConfig
   * 用当前窗口的部件回填，窗口析构时若还指着它就清空。别处不要拿着它们用——多窗口时它们随时指着
   * 别的窗口（或空）；要用就用自己窗口的成员 */
  KToolBar *maintoolbar;
  KToolBar *drawtoolbar;
  KMenuBar *menubar;
  KStatusBar *statusbar;

  int winwidth;
  int winheight;
  int gridscaling;
};

class KIconEditProperties : public QObject
{
  Q_OBJECT
public:
  KIconEditProperties(QWidget *);
  ~KIconEditProperties();

  /**
  * The QList must not be deleted! Delete the object instead as it automatically
  * deletes the list when there are no more instances.
  */
  static struct Properties *getProperties(QWidget*);
  static void saveProperties(QWidget*);

protected:
  static struct Properties *pprops;
  static int instances;
};


#endif //__PROPS_H__



