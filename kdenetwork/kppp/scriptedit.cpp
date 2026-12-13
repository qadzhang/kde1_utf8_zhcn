
/*
 *            kPPP: A front end for pppd for the KDE project
 *
 * $Id$
 * 
 *              Copyright (C) 1997 Bernd Johannes Wuebben 
 *                      wuebben@math.cornell.edu
 *
 * based on EzPPP:
 * Copyright (C) 1997  Jay Painter
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this program; if not, write to the Free
 * Software Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "scriptedit.h"
#include <kapp.h>
#include <qlayout.h>

ScriptEdit::ScriptEdit( QWidget *parent, const char *name )
  : QWidget(parent, name)
{
  QHBoxLayout *tl = new QHBoxLayout(this, 0, 10);

  st = new QComboBox(this, "st");
  /* [KDE1 Revival 2026-12] What：登录脚本命令类型的 14 个下拉项改为经翻译目录交付（原来写死英文，
   * 中文界面里下拉框全是英文）。
   * Why：它们是给用户选的界面文字；类型一律按 currentItem() 的序号判定（枚举 Expect…Save 与
   * 下拉项一一对应），不比较文字，翻译不影响行为。脚本列表框里显示的仍是写进配置、交给
   * modemcommands.cpp 解释的命令关键字（edit.cpp 的 stl->insertItem("Expect") 等），那是数据，不译。
   * When：每次构造脚本编辑行时 */
  st->insertItem(i18n("Expect"));
  st->insertItem(i18n("Send"));
  st->insertItem(i18n("Pause (sec)"));
  st->insertItem(i18n("Hangup"));
  st->insertItem(i18n("Answer"));
  st->insertItem(i18n("Timeout (sec)"));
  st->insertItem(i18n("Password"));
  st->insertItem(i18n("ID"));
  st->insertItem(i18n("Prompt"));
  st->insertItem(i18n("PWPrompt"));
  st->insertItem(i18n("LoopStart"));
  st->insertItem(i18n("LoopEnd"));
  st->insertItem(i18n("Scan"));
  st->insertItem(i18n("Save"));
  connect(st, SIGNAL(activated(int)), SLOT(setType(int)));
  st->setMinimumSize(st->sizeHint());
  st->setFixedHeight(st->sizeHint().height());

  se = new QLineEdit(this, "se");
  se->setGeometry(120, 5, 140, 25);
  se->setMaxLength(50);
  connect(se, SIGNAL(returnPressed()), SLOT(seReturnPressed()));

  se->setFixedHeight(se->sizeHint().height());
  se->setMinimumWidth(se->sizeHint().width());
  tl->addWidget(st, 3);
  tl->addWidget(se, 7);

  setType(0);

  tl->activate();
}


void ScriptEdit::setEnabled(bool b) {
  se->setEnabled(b);
  st->setEnabled(b);
}

void ScriptEdit::seReturnPressed() {
  emit returnPressed();
}


const char *ScriptEdit::text() {
  return se->text();
}

void ScriptEdit::setText(const char *t) {
  se->setText(t);
}


int ScriptEdit::type() {
  return st->currentItem();
}

void ScriptEdit::setType(int i) {
  switch(i) {
  case Expect:
    se->setText("");
    se->setEnabled(TRUE);
    break;

  case Send:
    se->setText("");
    se->setEnabled(TRUE);
    break;

  case Pause:
    se->setText("");
    se->setEnabled(TRUE);
    break;

  case Hangup:
    se->setText("");
    se->setEnabled(FALSE);
    break;

  case Answer:
    se->setText("");
    se->setEnabled(FALSE);
    break;

  case Timeout:
    se->setText("");
    se->setEnabled(TRUE);
    break;

  case Password:
    se->setText("");
    se->setEnabled(TRUE);
    break;

  case ID:
    se->setText("");
    se->setEnabled(TRUE);
    break;

  case Prompt:
    se->setText("");
    se->setEnabled(TRUE);
    break;

  case PWPrompt:
    se->setText("");
    se->setEnabled(TRUE);
    break;

  case LoopStart:
    se->setText("");
    se->setEnabled(TRUE);
    break;

  case LoopEnd:
    se->setText("");
    se->setEnabled(TRUE);
    break;

  case Scan:
    se->setText("");
    se->setEnabled(TRUE);
    break;

  case Save:
    se->setText("password");
    se->setEnabled(FALSE);
    break;

  default: break;
  }
}

#include "scriptedit.moc"





