/*
 * klangcombo.cpp - A combobox to select a language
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
//   [2026-11] 语言条目收 QString、语言名不再经 gettext（自称是静态数据）；条目高度按字体行高；国旗图标按去后缀的标签查找

#include <qpainter.h>
#include <qpixmap.h>
#include <qbitmap.h>
#include <kiconloader.h>
#include <kapp.h>


#include "klangcombo.h"
#include "klangcombo.moc"


/* 显示用的标签：去掉字符集后缀（zh_CN.UTF-8 → zh_CN），下拉框里更简洁 */
static QString kspec_display_tag(const QString &tag)
{
  int dot = tag.find('.');
  return dot < 0 ? tag : tag.left(dot);
}

KLanguageCombo::~KLanguageCombo ()
{
}


KLanguageCombo::KLanguageCombo (QWidget * parent, const char *name)
  : QComboBox(parent, name)
{
}


/* [KDE1 Revival 2026] 参数改为 QString；语言名不再经 gettext 翻译——调用方传进来的
 * 已是该语言的自称（静态数据），而「默认语言」那一项已由调用方翻译好 */
void KLanguageCombo::insertLanguage(const QString &lang)
{
  QPainter p;

  QString output = language(lang) + " (" + kspec_display_tag(tag(lang)) + ")";

  /* [KDE1 Revival 2026] 条目高度按当前字体的一行高度算（至少 16 像素）：1999 年写死
   * 16 像素，在今天的 CJK 字体（Noto Sans CJK 行高更大）下中文会被削掉上半截 */
  QFontMetrics fm = fontMetrics();
  int h = fm.height() > 16 ? fm.height() : 16;
  int w = fm.width(output) + 30;

  QPixmap pm(w, h);

  /* 国旗图标的文件名是 1999 年的标签（不带字符集后缀，个别还是旧编码名）：
   * zh_CN.UTF-8 → flag_zh_CN.GB2312.gif、zh_TW.UTF-8 → flag_zh_TW.Big5.gif、
   * ja_JP.UTF-8 → flag_ja.gif、default → flag_C.gif；找不到就不画（不影响功能） */
  KIconLoader iconLoader;
  QString base = kspec_display_tag(tag(lang));
  QString iconName = "flag_" + base;
  if (base == "zh_CN")
    iconName = "flag_zh_CN.GB2312";
  else if (base == "zh_TW")
    iconName = "flag_zh_TW.Big5";
  else if (base == "default")
    iconName = "flag_C";
  QPixmap flag(iconLoader.loadIcon(iconName + ".gif"));
  
  pm.fill(colorGroup().background());
  p.begin(&pm);

  p.drawText(24,0,w-24,h,AlignLeft | AlignVCenter,output);
  if (!flag.isNull())
    p.drawPixmap(1,(h - flag.height()) / 2,flag);
  p.end();

  insertItem(pm);
}


QString KLanguageCombo::tag(const char *lang)
{
  QString tag(lang);

  int pos = tag.find(";");
  if (pos == -1)
    return "";
  else
    return tag.left(pos);
}


QString KLanguageCombo::language(const char *lang)
{
  QString name(lang);

  int pos = name.find(";");
  if (pos == -1)
    return name;
  else
    return name.right(name.length()-pos-1);
}


