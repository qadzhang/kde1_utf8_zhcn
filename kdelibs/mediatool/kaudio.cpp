/* This file is part of the KDE libraries
    Copyright (C) 1997 Christian Esken (esken@kde.org)

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Library General Public
    License as published by the Free Software Foundation; either
    version 2 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Library General Public License for more details.

    You should have received a copy of the GNU Library General Public License
    along with this library; see the file COPYING.LIB.  If not, write to
    the Free Software Foundation, Inc., 59 Temple Place - Suite 330,
    Boston, MA 02111-1307, USA.
*/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <unistd.h>
#include <string>
#include <qcstring.h>
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif
#include "kaudio.h"

#ifdef HAVE_SYSENT_H
#include <sysent.h>
#endif

using namespace std;

#define maxFnameLen 256

KAudio::KAudio() : QObject()
{
  char		ServerId[256];
  char		KMServerCidFile[maxFnameLen];
  const char    kasFileName[]="/.kaudioserver";
  char		*tmpadr;
  FILE		*KMServerCidHandle;
  MediaCon	m;

  ServerContacted = false;
  WAVname         = 0L;
  autosync        = false;
  finishTimer     = 0;


  /*********************************************************************************
   * Read in audio player id (This is NOT a pid, but a communication connection id)
   *********************************************************************************/
  tmpadr= getenv("HOME");
  int homePathLen = strlen(tmpadr);

  if ( (homePathLen+strlen(kasFileName)+1 ) >= maxFnameLen ) {
    cerr <<  "HOME path too long.\n";
    return;
  }
  strcpy(KMServerCidFile,tmpadr);
  strcpy(KMServerCidFile+homePathLen,kasFileName);

  KMServerCidHandle = fopen(KMServerCidFile,"r");
  if (KMServerCidHandle == 0L)
    {
      cerr << "PID could not get read.\n";
      return;
    }

  fscanf(KMServerCidHandle,"%s\n",ServerId);
  fclose (KMServerCidHandle);



  /************* connect audio player ******************************/
  MdConnect(atoi(ServerId), &m);
  if ( m.shm_adr == 0L )
    {
      cerr << "Could not find media master.\n";
      return;
    }
  /************* query for chunk adresses **************************/
  FnamChunk = (MdCh_FNAM*)FindChunkData(m.shm_adr, "FNAM");
  if (!FnamChunk)
    {
      cerr << "No FNAM chunk.\n";
      return;
    }
  IhdrChunk = (MdCh_IHDR*)FindChunkData(m.shm_adr, "IHDR");
  if (!IhdrChunk)
    {
      cerr << "No IHDR chunk.\n";
      return;
    }
  KeysChunk = (MdCh_KEYS*)FindChunkData(m.shm_adr, "KEYS");
  if (!KeysChunk)
    {
      cerr << "No KEYS chunk.\n";
      return;
    }
  StatChunk = (MdCh_STAT*)FindChunkData(m.shm_adr, "STAT");
  if (!StatChunk)
    {
      cerr << "No STAT chunk.\n";
      return;
    }


  MdConnectInit();

  ServerContacted = true;
}




bool KAudio::play()
{
  if (!ServerContacted)
    return false;

  EventCounterRaise( &(KeysChunk->play) ,1);
  KeysChunk->sync_id += 3; // sync helper (esp. for maudio)
  if (autosync)
    sync();
  return true;
}

bool KAudio::play(QString& filename)
{
  if (!ServerContacted)
    return false;

  setFilename(filename);
  FileNameSet( FnamChunk, WAVname);
  return play();
}


bool KAudio::play(const char *filename)
{
  if (!ServerContacted)
    return false;

  setFilename(filename);
  FileNameSet( FnamChunk, WAVname);
  return play();
}

bool KAudio::setFilename(QString& filename)
{
  if (!ServerContacted)
    return false;

  // [KDE1 Revival 2026] 按字节串长度分配：原实现按 length()（UTF-16 码元数）malloc、按 strcpy 复制
  // (const char*)filename（经 codecForCStrings 即 UTF-8 字节）——中文路径 1 码元 3 字节，堆溢出
  // （kasteroids/ksmiletris 以 QString 左值调 play() 即走此重载）。改为先取 UTF-8 字节串（与原
  // (const char*) 转换在本项目全局编码下等价），按其长度（含终止符）分配后再释放旧值；分配失败
  // 则保留旧文件名并返回 false，不让 WAVname 变成 NULL 被 FileNameSet 解引用
  QCString fnbytes = filename.utf8();
  char *myCopy = (char *)malloc( fnbytes.size() );
  if ( !myCopy )
    return false;
  memcpy( myCopy, fnbytes.data(), fnbytes.size() );

  if (WAVname  != 0L )
    ::free(WAVname);
  WAVname = myCopy;

  return true;
}
bool KAudio::setFilename(const char *filename)
{
  if (!ServerContacted)
    return false;

  char *myCopy = (char*)malloc(strlen(filename)+1);
  if ( !myCopy ) // [KDE1 Revival 2026] 原实现不检查 malloc，失败即 strcpy(NULL)
    return false;
  strcpy(myCopy,filename);

  if (WAVname  != 0L )
    free(WAVname);
  WAVname = myCopy;

  return true;
}


bool KAudio::stop()
{
  if (!ServerContacted)
    return false;

  EventCounterRaise(&(KeysChunk->stop) ,1);
  return true;
}

void KAudio::setAutosync(bool autosync)
{
  this->autosync = autosync;
}

void KAudio::sync()
{
  while ( StatChunk->sync_id != KeysChunk->sync_id )
    usleep(10*1000);
}

int KAudio::serverStatus()
{
  return !ServerContacted;
}

void KAudio::setSignals(bool sigs)
{
  if (sigs) {
    if (!finishTimer) {
      finishTimer = new QTimer(this);
      connect   ( finishTimer, SIGNAL(timeout()), this , SLOT(checkFinished()) );
      finishTimer->start(100);
      currentId = KeysChunk->sync_id;
    }
  }
  else {
    if (finishTimer) {
      disconnect( finishTimer );
      finishTimer->stop();
      delete finishTimer;
      finishTimer = 0;
    }
  }
}

void KAudio::checkFinished()
{
  if ( StatChunk->sync_id == currentId ) {
    // There is no point in emitting a signal now.
    // Either we played no sound after setSignals(true) or we signalled already
    return;
  }
  if ( StatChunk->sync_id == KeysChunk->sync_id ) {
    emit playFinished();
    // Copy the sync_id, so we see, that we have signalled the id already
    currentId = KeysChunk->sync_id;
  }
}

#include "kaudio.moc"

