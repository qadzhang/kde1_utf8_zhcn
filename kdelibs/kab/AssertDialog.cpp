/* -*- C++ -*-
 * A dialog to handle assertions raised in the code.
 * Implementation.
 *
 * the KDE addressbook
 * copyright:  (C) Mirko Sucker, 1998
 * license:    GNU Public License, Version 2
 * mail to:    Mirko Sucker <mirko.sucker@unibw-hamburg.de>
 * requires:   C++-compiler, STL, string class, Qt > 1.40
 *             NANA (for debugging)
 * $Revision: 1.4 $
 */

extern "C" {

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include <signal.h>
#include <string.h>
#include "bug_3d.xpm"
	   }
#include <qmessagebox.h>
#include <qradiobutton.h>
#include <iostream>
#include "AssertDialog.h"
#include "kabapi.h"
#include "debug.h"

AssertDialog::AssertDialog(QWidget* parent, const char* name)
  : AssertDialogData(parent, name),
    action(0),
    file(i18n("(unknown file)")),
    line(i18n("(unknown line number)")),
    condition(i18n("(unknown condition)"))
{
  // ###########################################################################
  string temp;
  QPixmap pixmap((const char**)bug_3d);
  // -----
  connect(kapp, SIGNAL(appearanceChanged()), SLOT(initializeGeometry()));
  // -----
  /* [2026-08-31] 原"i18n(前缀)+appName+句点"三段拼接在中文里组不出通顺
     句（译文只能迁就拼接序）；改为单条 %s 格式串走 kde_sprintf，译文
     可自然表达"程序 kab 存在缺陷"。std::string temp 保留（类成员语义
     不动），经 utf8().data() 显式降回字节串 */
  {
    TQString unified = kde_sprintf(i18n("You have found a bug in %s."),
                                   (const char*)kapp->appName());
    temp = std::string( unified.utf8().data() );
  }
  labelHeadline->setText(temp.c_str());
  // pixmap.load("bug_3d.xpm");
  labelImage->setPixmap(pixmap);
  buttonIgnore=new QRadioButton(bgActions);
  buttonIgnore->setText
    (i18n("Ignore the error, possibly causing much more damage"));
  buttonKill=new QRadioButton(bgActions);
  buttonKill->setText(i18n("Kill the application, loosing all data"));
  buttonMail=new QRadioButton(bgActions);
  buttonMail->setText(i18n("Send an email to the application maintainer"));
  // buttonMail->setEnabled(false);
  buttonOK->setText(i18n("OK"));
  bgActions->setButton(0);
  // -----
  setErrorText();
  initializeGeometry();
  // ###########################################################################
}

AssertDialog::~AssertDialog()
{
  // ###########################################################################
  // ###########################################################################
}

void AssertDialog::initializeGeometry()
{
  // ###########################################################################
  const int Grid=3;
  int cx, cy, x1, y1, x2, y2;
  // ----- 1. measure button group:
  labelHeadline->adjustSize();
  labelImage->adjustSize();
  labelError->adjustSize();
  x2=QMAX(buttonIgnore->sizeHint().width(), 
	  QMAX(buttonKill->sizeHint().width(), 
	       buttonMail->sizeHint().width()))+2*bgActions->frameWidth();  
  // ----- 2. pixmap, headline and error text:
  x1=frameBase->frameWidth()+Grid;
  y1=x1;
  labelHeadline->move(x1, y1);
  labelError->move (x1, y1+2*Grid+labelHeadline->height());
  cx=labelImage->x()+labelImage->width()+3*Grid+2*frameBase->frameWidth();
  if(cx<x2+frameBase->frameWidth()+2*Grid)
    {
      cx=x2+frameBase->frameWidth()+2*Grid;
    }
  labelImage->move(cx-labelImage->width()-x1, y1);
  cy=QMAX(labelImage->height(),
	  2*Grid+labelHeadline->height()+labelError->height())
    +2*Grid+2*frameBase->frameWidth();
  // ----- 2. button group:
  bgActions->setGeometry(x1, cy, cx-2*x1, 5*buttonIgnore->sizeHint().height());
  x2=bgActions->frameWidth()+Grid; 
  x1=bgActions->frameRect().width()-2*Grid;
  y1=buttonIgnore->sizeHint().height();
  y2=x2+y1;
  buttonIgnore->setGeometry(x2, y2, x1, y1);
  y2+=y1;
  buttonKill->setGeometry(x2, y2, x1, y1);
  y2+=y1;
  buttonMail->setGeometry(x2, y2, x1, y1);
  cy+=Grid+bgActions->height();
  // ----- 3. OK button:
  buttonOK->move(frameBase->frameWidth()+Grid, cy);
  cy+=buttonOK->height()+Grid;
  setFixedSize(cx, cy);
  frameBase->setGeometry(0, 0, cx, cy);
  // ###########################################################################
}

void AssertDialog::setFile(string f)
{
  // ###########################################################################
  file=f;
  setErrorText();
  // ###########################################################################
}

void AssertDialog::setLine(string l)
{
  // ###########################################################################
  line=l;
  setErrorText();
  // ###########################################################################
}

void AssertDialog::setCondition(string c)
{
  // ###########################################################################
  condition=c;
  setErrorText();
  // ###########################################################################
}

void AssertDialog::setErrorText()
{
  // ###########################################################################
  string temp;
  // -----
  temp=std::string(i18n("The following condition failed:\n"))
    +std::string(i18n("In file "))+file+std::string(i18n(", line "))+line+(std::string)":\n"
    +condition;
  labelError->setText(temp.c_str());
  initializeGeometry();
  // ###########################################################################
}

void AssertDialog::setAction(int i)
{
  // ###########################################################################
  action=i;
  bgActions->setButton(i);
  // ###########################################################################
}

int AssertDialog::getAction()
{
  // ###########################################################################
  return action;
  // ###########################################################################
}

void evaluate_assertion(bool condition, const char* file, int line, 
			const char* cond_text)
{
  // ###########################################################################
  char buffer[64];
  KabAPI *api;
  static int InProcess; // initialized to 0
  string subject;
  // ----- do the evaluation first to save run time:
  if(condition)
    {
      return;
    }
  // ----- assertions inside this functions will not be evaluated (!!):
  if(InProcess!=0)
    { 
      return;
    }
  InProcess=1;
  // ----- no do it:
  api=new KabAPI;
  if(api->init()!=KabAPI::NoError) 
    { 
      cerr << "Assertion handler: intern error, aborting." << endl;
      raise(SIGABRT);
    }
  sprintf(buffer, "%i", line);
  AssertDialog dialog;
  dialog.setMailAddress(AuthorEmailAddress.c_str());
  dialog.setFile(file);
  dialog.setLine(buffer);
  dialog.setCondition(cond_text);
  dialog.exec();
  switch(dialog.getAction())
    {
    case 0: { // ignore the failure
      break;
    }
    case 2: { // send mail to author
      subject=(std::string)"["+std::string(kapp->appName().ascii())+(std::string)"]"
	+(std::string)" assertion failed (file "+file
	+(std::string)", line "+(string)buffer
	+(std::string)"): "+cond_text;
      if(!dialog.getMailAddress().empty())
	{
	  if(api->sendEmail(dialog.getMailAddress(), subject)
	     !=KabAPI::NoError)
	    {
	      QMessageBox::information
		(0, i18n("Error handling error"),
		 i18n("Could not send message."));
	    }
	} else {
	  QMessageBox::information
	    (0, i18n("Error handling error"),
	     i18n("The author did not publish an email address."));
	}
      break;
    }
    default: // kill the app
      raise(SIGABRT);
      return; // never reached, I suppose
    }
  // ----- remove trash:
  delete api; 
  InProcess=0;
  // ###########################################################################
}

void AssertDialog::setMailAddress(const char* address)
{
  // ###########################################################################
  if(address)
    { // careful with Null pointers!
      email=address;
    } else {
      email="";
    }
  // ###########################################################################
}

const string& AssertDialog::getMailAddress()
{
  // ###########################################################################
  return email;
  // ###########################################################################
}

// #############################################################################
// MOC OUTPUT FILES:
#include "AssertDialog.moc"
#include "AssertDialogData.moc"
// #############################################################################



