/* Yo Emacs, this -*- C++ -*-
 *******************************************************************
 *******************************************************************
 *
 *
 * KREVERSI
 *
 *
 *******************************************************************
 *
 * A Reversi (or sometimes called Othello) game
 *
 *******************************************************************
 *
 * created 1997 by Mario Weilguni <mweilguni@sime.com>
 *
 *******************************************************************
 *
 * This file is part of the KDE project "KREVERSI"
 *
 * KREVERSI is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * KREVERSI is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with KREVERSI; see the file COPYING.  If not, write to
 * the Free Software Foundation, 59 Temple Place - Suite 330,
 * Boston, MA 02111-1307, USA.
 *
 *******************************************************************
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "playsound.h"
#include <stdlib.h>
#include <kapp.h>

QString SOUNDDIR;

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#ifdef HAVE_MEDIATOOL

KAudio *audio = 0;

bool initAudio() {
  if(audio == 0) {
    audio = new KAudio();
    SOUNDDIR = kapp->kde_datadir() + "/kreversi/sounds/";

    if(audio == 0)
      return FALSE;

    if(audio->serverStatus() != 0) {
      // ┌─ What : 音频服务器不可用时释放刚建的 KAudio 对象，再把指针置空
      // │  Why  : 原来直接 audio = 0，对象泄漏；之后每点一次「声音」开关（initAudio 再 new 一个）
      // │         都再漏一个。现代系统上通常没有 kaudioserver/mediatool 在运行，启用声音时走的多半
      // │         就是这条分支。
      // │  Who  : initAudio（App 构造函数读 Sound 配置、Options→Sound 菜单）
      // │  When : 连接音频服务器失败时
      // │  Where: playsound.cpp 的全局 audio 指针
      // │  How  : 伪代码——delete audio → audio = 0 → 返回 FALSE
      delete audio;
      audio = 0;
      return FALSE;
    }

    return TRUE;
  } else
    return FALSE;
}

bool playSound(const char *s) {
  if(!audio)
    return FALSE;
  
  // look in SOUNDDIR
  if(audio->play((char *)(SOUNDDIR + s).data())) {

    return TRUE;
  }
    
  return FALSE;
}

bool soundSync() {
//   if(audio)
//     audio->sync();

  return (bool)(audio != 0);
}

bool audioOK() {
  return (bool)(audio != 0);
}

bool doneAudio() {
  if(audio) {
    delete audio;
    audio = 0;
    return TRUE;
  } else
    return FALSE;
}

bool syncPlaySound(const char *s) {
  // to be done
  return playSound(s);
}

#else
bool initAudio() {return FALSE;}
bool doneAudio() {return FALSE;}
bool playSound(const char *) {return FALSE;}
bool syncPlaySound(const char *) {return FALSE;}
bool soundSync() {return FALSE;}
bool audioOK() {
  return FALSE;
}

#endif
