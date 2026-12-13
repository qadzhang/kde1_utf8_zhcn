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

 This class is based on a class taken from
 qtremind - an X windows appoint reminder program.
 Copyright (C) 1997  Tom Daley

 (klocale->translate stuff added by didier Belot <dib@avo.fr>)

*/


//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "bwdatetime.h"
#include <qlayout.h>
#include <kapp.h>


BWDateTime:: BWDateTime(QDateTime qdt, QWidget *parent, const char *name)
  : QWidget(parent, name){

   date_notvalid = FALSE;
   time_notvalid = FALSE;

   /* ┌─ [KDE1 Revival 2026-12] 日期时间字段改由网格布局摆放
   // │  What : 两行网格——第一行是「日期、月份、年份」三组标签与数字框，第二行是「时间」标签、
   // │        时与分两个数字框、并排的上午/下午单选
   // │  Why  : 原实现把每个部件的坐标与尺寸写死（标签 40 像素宽、数字框之间留 50 像素、单选叠成上下两个），
   // │        是按 1999 年 12 点位图字体的度量排的。现在的界面字体一行 24 像素、一个汉字 16 像素：
   // │        中文标签「日期：」本身就有 48 像素，盖在后面的数字框上；时与分两个数字框挨在一起没有间隔；
   // │        上午/下午两个单选叠在同一个 27 像素高的格子里，各分到 13 像素，文字被裁掉一半。
   // │        标签的宽度还随界面语言变（英文 "Day:" 是 32 像素），写死的坐标没法同时满足各种语言
   // │  Who  : AlarmDlg（设置闹钟对话框）里的日期时间区
   // │  When : 构造时建一次布局，之后由布局随字体与语言自动重排
   // │  Where: kdeutils/knotes/bwdatetime.cpp
   // │  How  : 伪代码：建 2 行 6 列的网格（边距 10、间距 8）→
   // │          第一行：日期标签(0,0) 日(0,1) 月份标签(0,2) 月(0,3) 年份标签(0,4) 年(0,5) →
   // │          第二行：时间标签(1,0) 时(1,1) 分(1,2)，单选组横跨第 3~5 列 →
   // │          标签靠右垂直居中、数字框靠左垂直居中；单选组内部用横向布局把两个单选并排 */

   daylabel = new QLabel(klocale->translate("Day:"),this);

   day= new QtedSetInt(1, 31,  qdt.date().day(),QtedSetInt::RightJustified, this);

   monthlabel = new QLabel(klocale->translate("Month:"),this);

   month = new QtedSetInt(1, 12,  qdt.date().month(),
			  QtedSetInt::RightJustified, this);

   yearlabel = new QLabel(klocale->translate("Year:"),this);

   year  = new QtedSetInt(1, 3000,qdt.date().year(),
			  QtedSetInt::RightJustified, this);


   int myhour = qdt.time().hour();

   if (myhour > 12)
     myhour -= 12;
   if (myhour == 0)
     myhour = 12;

   timelabel = new QLabel(klocale->translate("Time:"),this);
   hour  = new QtedSetInt(1, 12  ,myhour,
			  QtedSetInt::RightJustified, this);
   minute= new QtedSetInt(0, 59,  qdt.time().minute() ,
			  QtedSetInt::ZeroFilled, this);


   ampm = new QButtonGroup(this);
   /* 按钮组是不带标题的分组框，缺省带一圈凹陷边框：两个单选盖住了它的大部分，只在中缝里露出两小段横线
      （沙箱截图实测）。它只用来把两个单选编成互斥的一组，不需要边框 */
   ampm->setFrameStyle(QFrame::NoFrame);

   am = new QRadioButton(i18n("AM"), ampm);
   pm = new QRadioButton(i18n("PM"), ampm);

   if(qdt.time().hour() < 12){

     pm->setChecked(FALSE);
     am->setChecked(TRUE);

   }
   else{

     pm->setChecked(TRUE);
     am->setChecked(FALSE);

   }

   QHBoxLayout *ampmLayout = new QHBoxLayout(ampm, 0, 12);
   ampmLayout->addWidget(am);
   ampmLayout->addWidget(pm);

   QGridLayout *grid = new QGridLayout(this, 2, 6, 10, 8);
   grid->addWidget(daylabel, 0, 0, AlignRight | AlignVCenter);
   grid->addWidget(day, 0, 1, AlignLeft | AlignVCenter);
   grid->addWidget(monthlabel, 0, 2, AlignRight | AlignVCenter);
   grid->addWidget(month, 0, 3, AlignLeft | AlignVCenter);
   grid->addWidget(yearlabel, 0, 4, AlignRight | AlignVCenter);
   grid->addWidget(year, 0, 5, AlignLeft | AlignVCenter);
   grid->addWidget(timelabel, 1, 0, AlignRight | AlignVCenter);
   grid->addWidget(hour, 1, 1, AlignLeft | AlignVCenter);
   grid->addWidget(minute, 1, 2, AlignLeft | AlignVCenter);
   grid->addMultiCellWidget(ampm, 1, 1, 3, 5, AlignLeft | AlignVCenter);

}


void BWDateTime::setTime(QDateTime dt) {

   day	->value(dt.date().day());
   month->value(dt.date().month());
   year	->value(dt.date().year());

   int myhour = dt.time().hour();

   if (myhour > 12)
     myhour -= 12;

   hour	->value(myhour);
   minute->value(dt.time().minute());
   
   /* [KDE1 Revival 2026-12] 下午时段应选中 PM：原写法 pm->setChecked(FALSE) 只是取消勾选，
      单选组里原先选中的 AM 原样留着，时间被悄悄当成上午 */
   if(dt.time().hour() < 12){
     am->setChecked(TRUE);
     pm->setChecked(FALSE);
   }
   else{
     pm->setChecked(TRUE);
     am->setChecked(FALSE);
   }

}



bool BWDateTime::checkDateTime(){

 QDate rdate;
 QTime rtime;

 time_notvalid = FALSE;
 date_notvalid = FALSE;

 int myhour = hour->value();

 if(pm->isChecked() && (myhour != 12)) // 12 pm is 12 hours
   myhour += 12;

 if(!pm->isChecked() && (myhour ==12)) //12 am is 0 hours
   myhour = 0; 

 if(QTime::isValid(myhour,minute->value(),0)){
    rtime.setHMS(myhour,minute->value(),0);
  }
  else{
    QMessageBox::warning(
			 this,
			 klocale->translate("Sorry"),
			 klocale->translate("The Time you selected is invalid")
			 );

    time_notvalid = TRUE;
    return FALSE;

  }

  if(QDate::isValid(year->value(),month->value(),day->value())){
    rdate.setYMD(year->value(),month->value(),day->value());
  }
  else{
    QMessageBox::warning(
			 this,
			 klocale->translate("Sorry"),
			 klocale->translate("The Date you selected is invalid")
			 );

    date_notvalid = TRUE;
    return FALSE;
  }


  QDateTime rdt(rdate,rtime);
  mydatetime = rdt;

  return TRUE;

}

QDateTime BWDateTime::getDateTime(void) { 

  checkDateTime();

  return mydatetime; 
}

