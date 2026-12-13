
/*

 $Id$

 KPostit -- postit Notes for the KDE project

 Copyright (C) Bernd Johannes Wuebben
               wuebben@math.cornell.edu
	       wuebben@kde.org

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.

 (klocale->translate stuff added by didier Belot <dib@avo.fr>)

 */


//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "alarm.h"
#include "timer.h"
#include "knotes.h"
#include <qlayout.h>

extern KApplication* 	mykapp;
extern DefStruct 	postitdefaults;
extern MyTimer* 	mytimer;

AlarmDlg::AlarmDlg(KPostit *parent, const char *name)
    : QDialog(parent, name,TRUE){


    postit = parent;
    alarm_is_on = FALSE;

    for(postit->AlarmList.first();postit->AlarmList.current();postit->AlarmList.next()){
      if (postit->AlarmList.current()->name == postit->name){

	alarm_is_on = TRUE;
	qdt = postit->AlarmList.current()->dt;
	break;
      }
    }

    this->setFocusPolicy(QWidget::StrongFocus);

    QString str;
    // [KDE1 Revival 2026] 翻译格式串走 kde_sprintf：TQString::sprintf 对 UTF-8 译文按字节升位会乱码
    str = kde_sprintf(klocale->translate("Alarm Timer for: %s"),postit->name.data());

    frame1 = new QGroupBox(str.data(), this, "frame1");

    /* ┌─ [KDE1 Revival 2026-12] 设置闹钟对话框改由布局摆放
    // │  What : 日期时间区放进分组框；对话框是「分组框 + 底部一行按钮」的纵向布局，窗口大小取布局的提示
    // │  Why  : 原实现把坐标写死（对话框固定 330×160，日期时间区钉在对话框纵坐标 20 处，分组框高 115），
    // │        是按 1999 年 12 点位图字体排的。现在的界面字体一行 24 像素：分组框标题的字形一直伸到纵坐标 30，
    // │        从 20 开始的日期时间区把标题盖掉大半，只剩顶上几个像素；两行字段连小箭头按钮要 100 多像素，
    // │        分组框里放不下，最下面一行箭头压在边框上。各部件的尺寸随字体与语言变，只有布局算得准
    // │  Who  : KPostit::setAlarm（便签菜单「设置闹钟...」）
    // │  When : 构造时建一次布局，显示时由布局定出窗口大小
    // │  Where: kdeutils/knotes/alarm.cpp、alarm.h（resizeEvent 里的手工摆位随之去掉）
    // │  How  : 伪代码：分组框用自带的纵向布局（标题下方留出空档，条目间距 8）→ 日期时间区建成分组框的
    // │          子部件、加进这个布局 → 对话框：纵向布局（边距 10、间距 10）放分组框，再接一行横向布局：
    // │          弹簧 + 「设置」+「取消」 → 窗口标题沿用菜单项的那条译文 */
    frame1->setColumnLayout(0, Qt::Vertical);
    frame1->layout()->setSpacing(8);

    if(alarm_is_on)
      spins = new  BWDateTime(qdt, frame1, "spins");
    else
      spins = new  BWDateTime(QDateTime::currentDateTime(), frame1, "spins");
    frame1->layout()->add(spins);


    if(alarm_is_on)
      ok = new QPushButton(klocale->translate("Unset"), this, "mail");
    else
      ok = new QPushButton(klocale->translate("Set"), this, "mail");

    connect(ok, SIGNAL(clicked()), this, SLOT(ok_slot()));

    cancel = new QPushButton(klocale->translate("Cancel"), this, "cancel");
    connect(cancel, SIGNAL(clicked()), this, SLOT(cancel_slot()));

    QVBoxLayout *top = new QVBoxLayout(this, 10, 10);
    top->addWidget(frame1);
    QHBoxLayout *buttons = new QHBoxLayout(top);
    buttons->addStretch(1);
    buttons->addWidget(ok);
    buttons->addWidget(cancel);
    setCaption(klocale->translate("Alarm ..."));

}


void AlarmDlg::focusInEvent( QFocusEvent *){

  //    recipient->setFocus();

}

void AlarmDlg::cancel_slot(){
  reject();
}

void AlarmDlg::ok_slot(){

  if(alarm_is_on){
    alarm_is_on = FALSE;

    mytimer->stop();
    for(postit->AlarmList.first();postit->AlarmList.current();postit->AlarmList.next()){
      if (postit->AlarmList.current()->name == postit->name){

	//	delete postit->AlarmList.current();
	postit->AlarmList.remove(postit->AlarmList.current());
	postit->setCaption(postit->name.data());
	break;
      }
    }
    mytimer->start();
    reject();
    return;
  }


  if(checkDateTime()){
    accept();
  }
  return;
}


QDateTime AlarmDlg::getDateTime(){
  
  return mydatetime;

}

bool AlarmDlg::checkDateTime(){

  QDateTime rdt;

  if(!spins->checkDateTime())
    return FALSE;

  rdt = spins->getDateTime();

  /* ┌─ [KDE1 Revival 2026-12] 「已错过」按分钟比
  // │  What : 只在所选时间（只填得到时与分）早于「当前这一分钟」时才判为已错过
  // │  Why  : 对话框缺省填的是打开那一刻的时:分:00。用户什么都不改、直接点「设置」，这时秒数已经走过去了，
  // │        原实现拿它同带秒的当前时刻比，一律判成「已经错过了约定的时间」——缺省值永远设不上，
  // │        不往后拨一分钟就被拒绝。按分钟比之后，选的正是当前这一分钟时闹钟当场就响（定时器每秒查一次到期）
  // │  Who  : AlarmDlg::ok_slot（「设置」）
  // │  When : 用户点「设置」、闹钟原本没开
  // │  How  : 伪代码：取当前时刻、秒归零 → 所选时间早于它 → 弹提示、返回 FALSE */
  QDateTime now = QDateTime::currentDateTime();
  now.setTime( QTime( now.time().hour(), now.time().minute(), 0 ) );
  if( rdt < now){

    QMessageBox::warning(
			 this,
			 klocale->translate("Sorry"),
	   klocale->translate("I am afraid you already missed your appointment.")
			 );
    return FALSE;
  }

  mydatetime = rdt;
  return TRUE;

}
#include "alarm.moc"

