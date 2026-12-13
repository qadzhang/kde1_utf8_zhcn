/*

 $Id$

 KNotes -- Notes for the KDE project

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
*/



//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "timer.h"
#include "knotes.h"
#include <kwm.h>


extern KApplication* 	mykapp;
extern DefStruct 	postitdefaults;

void MyTimer::start(){

  startTimer(1000);

}

void MyTimer::stop(){

  killTimers();
  /* [KDE1 Revival 2026-12] killTimers() 把补响用的定时器一并停掉了：记下的定时器号随之作废，
     不清零的话下一次 ring() 以为它还在走、不再重起，闹钟到点就只响一声 */
  ringId = 0;

}
/* ┌─ [KDE1 Revival 2026-12] 闹钟到点：响铃三声，不阻塞事件循环
// │  What : 立即响一声，另两声各隔一秒由专用定时器补响
// │  Why  : 原来在到期处理里 QApplication::beep(); sleep(1) 连做三次：sleep 期间整个 knotes 进程
// │        （所有便签都在这一个进程里）不处理任何事件——不重画、不响应输入，连提醒框都晚两秒才出来
// │  Who  : MyTimer::timerEvent（到期处理）对每个到期的闹钟各调用一次
// │  When : 闹钟到期
// │  How  : 伪代码：响一声 → 还差两声 → 起一个 1 秒的定时器（已在响则只把剩余次数补足为两声）
// │          定时器到点（timerEvent 里按定时器号分辨）：再响一声、剩余次数减一；响够就停掉定时器 */
void MyTimer::ring()
{
  QApplication::beep();
  if ( ringLeft < 2 )
    ringLeft = 2;
  if ( !ringId )
    ringId = startTimer( 1000 );
}

void MyTimer::timerEvent( QTimerEvent *e ){

  if ( e->timerId() == ringId ) {
    QApplication::beep();
    if ( --ringLeft <= 0 ) {
      killTimer( ringId );
      ringId = 0;
    }
    return;
  }

  this->stop();

  QDateTime qdt = QDateTime::currentDateTime();

  //  printf("In Timer counter:%d\n",KPostit::AlarmList.count());

  AlarmEntry* entry;
  /* ┌─ [KDE1 Revival 2026-12] 闹钟到期处理：先收集到期条目，再逐条提醒并从闹钟表里拿掉
  // │  What : 找出到期的闹钟，提醒用户，然后把这些条目从 KPostit::AlarmList 移除
  // │  Why  : 原来一边用 QListIterator 遍历闹钟表，一边 delete entry 并 remove(entry)：被删的
  // │        正是迭代器所在的节点，随后的 ++it 解引用已释放的内存——提醒框一关程序就崩溃，
  // │        全部便签都在这一个进程里，没保存的编辑随之丢失
  // │  Who  : MyTimer::timerEvent（到时触发的槽）
  // │  When : 计时器到点
  // │  How  : 伪代码：第一遍：遍历闹钟表，到期的条目收进临时表（临时表只存指针，不负责删除）
  // │        → 第二遍：对临时表里的每一条：响铃、找到或新建对应便签并置前、弹提醒框；
  // │        然后在闹钟表里定位到它、take() 取走（不删除对象），最后 delete */
  QList<AlarmEntry> expired;
  for(KPostit::AlarmList.first(); (entry = KPostit::AlarmList.current()); KPostit::AlarmList.next()) {
    if(entry->dt < qdt)
      expired.append(entry);
  }

  for(expired.first(); (entry = expired.current()); expired.next()) {

    {

      ring();


      // now we need to reset the Caption of the PostitWindow whose
      // alarm expired

      bool exists = FALSE;

      KPostit *t = 0;

      for(KPostit::PostitList.first();KPostit::PostitList.current();
	    KPostit::PostitList.next()){
	
	if(
	   KPostit::PostitList.current()->name == entry->name
	   ){
	
	  exists = TRUE;
	  t = KPostit::PostitList.current();
	  t->setCaption(QString(klocale->translate("Note: ")) +
			KPostit::PostitList.current()->name);
	  t->label->setText(KPostit::PostitList.current()->name);

	  if( KPostit::PostitList.current()->hidden == true){
	    KPostit::PostitList.current()->hidden = false;
	    if(KPostit::PostitList.current()->propertystring != (QString) "")
		KPostit::PostitList.current()->setGeometry(KWM::setProperties(KPostit::PostitList.current()->winId(),
				 KPostit::PostitList.current()->propertystring));
	
	  }
	  KPostit::PostitList.current()->show();
	  KWM::activate(KPostit::PostitList.current()->winId());
	}

      }

      if(!exists){


	// if this particular kpostit note widget is not alive yet, create it.
	t = new KPostit (NULL,NULL,0,
			 entry->name);
	t->setCaption(QString(klocale->translate("Note: ")) + entry->name);
	t->label->setText(entry->name);
	t->show ();
	KPostit::PostitList.append( t );

      }

      QString str;
      /* [KDE1 Revival 2026-12] 提醒框的正文原来写死英文、没送交翻译；格式串走 kde_sprintf */
      str = kde_sprintf(klocale->translate("Alarm for KNote:\n\n%s"), entry->name.data());

      /* [KDE1 Revival 2026-12] 提醒框的标题原来写死英文，没送交翻译 */
      QMessageBox::information(
			       t,
			       klocale->translate("Alarm"),
			       str.data()
			       );


      KPostit::AlarmList.find(entry);	/* [KDE1 Revival 2026-12] 从闹钟表里取走这一条（不删除对象）… */
      KPostit::AlarmList.take();
      delete entry;			/* …再释放对象。原来的先后顺序反过来且在遍历中删除 */

    }

  }

  this->start();

}



void SaveTimer::start(){

  startTimer(15*60*1000);

}

void SaveTimer::stop(){

  killTimers();

}
void SaveTimer::timerEvent( QTimerEvent * ){

    for( KPostit::PostitList.first();
	 KPostit::PostitList.current();
	 KPostit::PostitList.next()
	 ){

      KPostit::PostitList.current()->savenotes();

    }

}

