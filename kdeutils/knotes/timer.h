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
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef __KPOSTIT_TIMER__
#define __KPOSTIT_TIMER__

#include <qapp.h>

class MyTimer : public QObject{

public:
  MyTimer(){
    startTimer( 1000 );
    /* [KDE1 Revival 2026-12] 补响用的定时器还没起 */
    ringId = 0;
    ringLeft = 0;
  }

protected:
  virtual void timerEvent( QTimerEvent * );

public:
  void start();
  void stop();
  /* [KDE1 Revival 2026-12] 闹钟到点时响铃三声（第一声立即响，后两声各隔一秒，见 timer.cpp） */
  void ring();

private:
  int ringId;
  int ringLeft;
};

class SaveTimer : public QObject{

public:
  SaveTimer(){
    startTimer(15*60* 1000 ); // 15 Minutes
  }

protected:
  virtual void timerEvent( QTimerEvent * );

public:
  void start();
  void stop();
};

#endif
