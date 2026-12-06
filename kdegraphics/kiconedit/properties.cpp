/*
    KDE Icon Editor - a small graphics drawing program for the KDE
    Copyright (C) 1998  Thomas Tanghus (tanghus@kde.org)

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
#include "debug.h"
#include "properties.h"


struct Properties *KIconEditProperties::pprops = 0;
int KIconEditProperties::instances = 0;

KIconEditProperties::KIconEditProperties(QWidget *parent) : QObject()
{
  instances++;
  //tqWarning("KIconEditProperties: instances %d", instances);
  if(pprops)
    return;

  tqWarning("KIconEditProperties: reading properties");

  pprops = new Properties;

  pprops->recentlist = new QStrList(true);
  CHECK_PTR(pprops->recentlist);
  pprops->recentlist->setAutoDelete(true);

  // [KDE1 Revival 2026-11-30] KAccel 不再放在这里共享：每个 KIconEdit 窗口自己建一份（见 properties.h）

  KConfig *config = kapp->getConfig();

  config->setGroup( "Files" );
  int n = config->readListEntry("RecentOpen", *pprops->recentlist);
  tqWarning("Read %i recent files", n);

  config->setGroup( "Appearance" );

  // restore geometry settings
  QString geom = config->readEntry( "Geometry", "620x450" );
  if ( !geom.isEmpty() )
    sscanf( geom, "%dx%d", &pprops->winwidth, &pprops->winheight );

  pprops->maintoolbartext = config->readNumEntry( "MainToolBarText", 0 );
  pprops->drawtoolbartext = config->readNumEntry( "DrawToolBarText", 0 );

  pprops->maintoolbarstat = config->readBoolEntry( "ShowMainToolBar", true );
  pprops->drawtoolbarstat = config->readBoolEntry( "ShowDrawToolBar", true );
  pprops->statusbarstat = config->readBoolEntry( "ShowStatusBar", true );

  /* [KDE1 Revival 2026-11-30] 部件指针先置空：第一次写配置之前它们指向谁由 KIconEdit::writeConfig 回填 */
  pprops->maintoolbar = 0;
  pprops->drawtoolbar = 0;
  pprops->menubar = 0;
  pprops->statusbar = 0;

  pprops->maintoolbarpos = (KToolBar::BarPosition)config->readNumEntry( "MainToolBarPos", KToolBar::Top);
  pprops->drawtoolbarpos = (KToolBar::BarPosition)config->readNumEntry( "DrawToolBarPos", KToolBar::Left);
  //statusbarpos = config->readNumEntry( "StatusBarPos", KStatusBar::Bottom);
  pprops->menubarpos = (KMenuBar::menuPosition)config->readNumEntry( "MenuBarPos", KMenuBar::Top);

  pprops->backgroundmode = (QWidget::BackgroundMode)config->readNumEntry( "BackgroundMode", QWidget::FixedPixmap);
  tqWarning("Reading bgmode: %d", (int)pprops->backgroundmode);
  pprops->backgroundcolor = config->readColorEntry( "BackgroundColor", &gray);
  pprops->backgroundpixmap = config->readEntry("BackgroundPixmap", "");

  tqWarning("BackgroundPixmap: %s", pprops->backgroundpixmap.data());

  config->setGroup( "Grid" );
  pprops->pastetransparent = config->readBoolEntry( "PasteTransparent", false );
  pprops->showgrid = config->readBoolEntry( "ShowGrid", true );
  pprops->gridscaling = config->readNumEntry( "GridScaling", 10 );
  pprops->showrulers = config->readBoolEntry( "ShowRulers", true );
}

KIconEditProperties::~KIconEditProperties()
{
  instances--;
  tqWarning("KIconEditProperties: instances %d", instances);
  if(instances == 0)
  {
    tqWarning("KIconEditProperties: Deleting properties");
    if(pprops->recentlist)
      delete pprops->recentlist;
    delete pprops;
    tqWarning("KIconEditProperties: Deleted properties");
  }
}

struct Properties *KIconEditProperties::getProperties(QWidget *parent)
{
  KIconEditProperties p(parent);
  return p.pprops;
}

void KIconEditProperties::saveProperties(QWidget *parent)
{
  KIconEditProperties p(parent);
  pprops = p.pprops;
  KConfig *config = kapp->getConfig();

  // [KDE1 Revival 2026-11-30] 快捷键由各窗口自己的 KAccel 写（KIconEdit::writeConfig）

  config->setGroup( "Files" );
  tqWarning("Writing %d recent files", pprops->recentlist->count());
  config->writeEntry("RecentOpen", *pprops->recentlist);

  config->setGroup( "Appearance" );
  QString geom;
  geom.sprintf( "%dx%d", pprops->winwidth, pprops->winheight );
  config->writeEntry( "Geometry", geom );

  tqWarning("Writing bgmode: %d", (int)pprops->backgroundmode);
  config->writeEntry("BackgroundMode", (int)pprops->backgroundmode);
  config->writeEntry("BackgroundColor", pprops->backgroundcolor);
  config->writeEntry("BackgroundPixmap", pprops->backgroundpixmap);

  /* [KDE1 Revival 2026-11-30] 工具栏 / 菜单栏 / 状态栏的可见性与位置：读的是「最后回填过的窗口」的部件
     （回填见 KIconEdit::writeConfig）。指针为空 = 那个窗口已经关了、还没有别的窗口回填过：
     这几项不写，保留配置里原有的值——原来不判空，关后开的窗口、再关先开的窗口时读的是已释放的对象 */
  if(pprops->maintoolbar)
    config->writeEntry("ShowMainToolBar", pprops->maintoolbar->isVisible());
  if(pprops->drawtoolbar)
    config->writeEntry("ShowDrawToolBar", pprops->drawtoolbar->isVisible());
  if(pprops->statusbar)
    config->writeEntry("ShowStatusBar", pprops->statusbar->isVisible());

  config->writeEntry("MainToolBarText", pprops->maintoolbartext);
  config->writeEntry("DrawToolBarText", pprops->drawtoolbartext);

  if(pprops->maintoolbar)
    config->writeEntry("MainToolBarPos", (int)pprops->maintoolbar->barPos());
  if(pprops->drawtoolbar)
    config->writeEntry("DrawToolBarPos", (int)pprops->drawtoolbar->barPos());
  if(pprops->menubar)
    config->writeEntry("MenuBarPos", (int)pprops->menubar->menuBarPos());

  config->setGroup( "Grid" );
  config->writeEntry("PasteTransparent", pprops->pastetransparent);
  config->writeEntry("ShowGrid", pprops->showgrid);
  config->writeEntry("GridScaling", pprops->gridscaling);
  config->writeEntry("ShowRulers", pprops->showrulers);
}


#include "properties.moc" /* [KDE1 Revival 2026] TQt3 moc linkage */
