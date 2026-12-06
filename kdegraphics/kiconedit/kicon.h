/*
    KDE Icon Editor - a small icon drawing program for the KDE.
    Copyright (C) 1998  Thomas Tanghus (tanghus@kde.org)

    This program is free software; you can redistribute it and/or
    modify it under the terms of the GNU General Public
    License as published by the Free Software Foundation; either
    version 2 of the License, or (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    General Public License for more details.

    You should have received a copy of the GNU Library General Public License
    along with this library; see the file COPYING.LIB.  If not, write to
    the Free Software Foundation, Inc., 59 Temple Place - Suite 330,
    Boston, MA 02111-1307, USA.
*/  

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef __KICON_H__
#define __KICON_H__

#include <qdir.h>
#include <qobject.h>
#include <qimage.h>
#include <qfile.h>
#include <qfileinf.h>
#include <kfm.h>
#include <kapp.h>
#include <kmsgbox.h>
#include <kfiledialog.h>
#include "kcolorgrid.h"
#include "utils.h"

#include <stdio.h>
#include <errno.h>
#include <assert.h>
#include <unistd.h>

#ifdef HAVE_CONFIG_H
#include "../config.h"
#endif

#if HAVE_FCNTL_H && !HAVE_FLOCK
#include <fcntl.h>
#endif

#ifdef HAVE_STDC_HEADERS
#include <stdlib.h>
#endif
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/file.h>


class KIcon : public QObject
{
  Q_OBJECT
public:
  KIcon(QObject*, const QImage*, const char *filename = 0L);
  ~KIcon();

  bool isLocal() { return local; }
  QString backup() { return _backup; }
  QString url() { return _url; }

public slots:
  void open(const QImage*, const char *xpm = 0);
  void promptForFile(const QImage*);
  void checkUnNamedBackup(const QImage *image);
  bool save(const QImage*, const char *filename = 0);
  void saveBackup(const QImage*, const char *filename = 0);
  bool saveAs(const QImage*);
  void cleanup();

signals:
  void newmessage( const char*);
  void newname(const char*);
  void opennewwin(const char*);
  void loaded(QImage *);
  void saved();

protected:
  bool initKFM(bool allowrestart = true);
  void closeKFM();
  FILE *lock(const char*);
  bool unlock(FILE*);

  bool local;
  QString _url, _backup, _lastdir;
  /* [KDE1 Revival 2026-11-30] 打开时这张图的图像格式（TQt 的格式名，如 PNG / GIF）：保存时目标文件
   * 的扩展名认不出来，就沿用这个格式，免得把原文件整个换成别的格式（见 kicon.cpp 的 save） */
  QString _format;
  KFM *kfm;
  FILE *f;
};

#endif //__KICON_H__
