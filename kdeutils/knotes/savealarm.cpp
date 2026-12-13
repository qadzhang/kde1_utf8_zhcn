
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
#include "knotes.h"
#include <ksavefile.h>


bool savealarms(){

  QString alarmfile;
  alarmfile = KApplication::localkdedir();
  alarmfile += "/share/apps/knotes/xyalarms/knotesalarms";

  /* [KDE1 Revival 2026-12] 改经 KSaveFile 保存：先写同目录的临时文件，写全了再改名覆盖，
     闹钟表不会因为写到一半失败而残缺（见 kdelibs/kdecore/ksavefile.h） */
  KSaveFile savefile(alarmfile);

#ifdef MYDEBUG  
  printf("save: %s\n",alarmfile.data());
#endif

  QFile *filep = savefile.open();
  if( !filep ) {
    return FALSE;
  }

  QDataStream d(filep);
  
  d << (short)KPostit::AlarmList.count();

  for( KPostit::AlarmList.first();  KPostit::AlarmList.current(); 
       KPostit::AlarmList.next()){

    d << KPostit::AlarmList.current()->name;
    d << KPostit::AlarmList.current()->dt;

  }

  
  /* [KDE1 Revival 2026-12] 保存结果以 I/O 状态为准：磁盘满/配额超限时文件只写进去一部分，
     原来却照常回报成功，闹钟表静默丢失；finalize() 关闭文件、核对 I/O 状态、再改名到位，
     任一步失败都算没存上（同 knotes.cpp 的 savenotes） */
  return savefile.finalize();
}

bool readalarms(){

  QString alarmfile;

  alarmfile = KApplication::localkdedir();
  alarmfile += "/share/apps/knotes/xyalarms/knotesalarms";

  QFile file(alarmfile.data());

#ifdef MYDEBUG  
  printf("save: %s\n",alarmfile.data());
#endif

  if( !file.open( IO_ReadOnly )) {
    return FALSE;
  }

  QDataStream d(&file);
  
  short int count;
  QString sname;
  QDateTime sdt;
  AlarmEntry *entry;

  d >>  count ;

  /* ┌─ [KDE1 Revival 2026-12] 读闹钟文件要核对数据流状态
  // │  What : 条数取负按 0 处理；每读一条之前先看数据流是否已到头，短于条数声称的就停
  // │  Why  : 原实现完全信任文件里的条数：文件损坏/被截断时 count 可能是任意值，循环照跑
  // │        count 次，每次从已到头的流里「读」出空名与无效日期的条目塞进闹钟表——启动后
  // │        要么弹一串「便笺文件不存在」的更正框，要么到期处理拿空名当便签名新建便笺
  // │  When : 每次启动（readalarms）
  // │  How  : 伪代码：count < 0 → 0；循环内每条开读前 数据流已到头 → 停止；
  // │        名字为空的条目不收（没有便笺可对应） */
  if ( count < 0 )
      count = 0;

  for( int i = 0 ; i < count ; i++){

    if ( d.atEnd() )
        break;

    sname = "";

    d >> sname;
    d >> sdt;

    if ( sname.isEmpty() )
        continue;

    //    printf("%s\n",sname.data());
    
    entry 	= new AlarmEntry;
    entry->name = sname;
    entry->dt 	= sdt;

    KPostit::AlarmList.append(entry);

    
  }

  
  file.close();

  return TRUE;
}
