/*
 * locale.h
 *
 * Copyright (c) 1998 Matthias Hoelzer (hoelzer@physik.uni-wuerzburg.de)
 *
 * Requires the Qt widget libraries, available at no cost at
 * http://www.troll.no/
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */


//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11] 语言选择重做：单一语言下拉框，只列出已安装译文的语言（见 locale.cpp 头部）

#ifndef __KLOCALECONFIG_H__
#define __KLOCALECONFIG_H__


#include <kcontrol.h>
#include <qgrpbox.h>
#include <qstringlist.h>
#include <qvaluelist.h>

#include "klangcombo.h"


class KLocaleConfig : public KConfigWidget
{
  Q_OBJECT

public:

  KLocaleConfig( QWidget *parent=0, const char *name=0);
  ~KLocaleConfig( );

  /* [KDE1 Revival 2026] 扫描译文目录，列出确实装了译文的语言（见 locale.cpp 头部说明） */
  void installedLanguages();

public slots:

  void loadSettings();
  void applySettings();
  void defaultSettings();
    
private:

  KLanguageCombo *combo;
  QGroupBox *gbox;

  /* 下拉框条目 → 写进配置的语言标签：前两项固定为 default（跟随登录语言）与 en（英文） */
  QStrList comboTags;
  /* 已安装语言：代表标签 / 自称 / 该语言的全部目录名（三表同序） */
  QStringList langTags, langNames;
  QValueList<QStringList> langVariants;
  bool changedFlag;

private slots:

  void changed(int);
 
};


#endif

