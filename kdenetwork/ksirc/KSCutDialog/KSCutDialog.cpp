/**********************************************************************

	--- Qt Architect generated file ---

	File: KSCutDialog.cpp
	Last generated: Mon Dec 29 21:40:17 1997

 *********************************************************************/

// Notes:
// We HAVE to delete outrselves, toplevel won't do it.

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include "KSCutDialog.h"
#include <qevent.h>
#include <iostream>  /* TQt3 迁移:老 C++ 头改标准头 */

#define Inherited KSCutDialogData

KSCutDialog::KSCutDialog
(
	QWidget* parent,
	const char* name
)
	:
	Inherited( parent, name )
{
	setCaption( i18n("Cut Window") );
	IrcMLE->setFocus();
}


KSCutDialog::~KSCutDialog()
{
}

void KSCutDialog::closeEvent(QCloseEvent *)
{
  delete this;
}

void KSCutDialog::setText(QString text)
{
  IrcMLE->setText(text);
  IrcMLE->setCursorPosition(IrcMLE->numLines(), 0);
}

void KSCutDialog::scrollToBot()
{
  IrcMLE->setFocus();
  IrcMLE->scrollToBottom();
}

void KSCutDialog::terminate()
{
  close(1);
}

void KSCutDialog::copy()
{
  IrcMLE->copy();  /* TQt3 migration: copyText was Qt1-only, copy() equivalent */
}

#include "KSCutDialog.moc"
