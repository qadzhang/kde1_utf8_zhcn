/*
 * bg.h.  Part of the KDE Project.
 *
 * Copyright (C) 1997 Martin Jones
 *               1998 Matej Koss
 *
 * $Id: bg.h,v 1.9.4.1 1999/07/06 09:43:41 garbanzo Exp $
 *
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#ifndef __BACKGROUND_H__
#define __BACKGROUND_H__

#include <qcolor.h>
#include <qpixmap.h>
#include <qtimer.h>

//----------------------------------------------------------------------------

class KBackground : public QObject
{
  Q_OBJECT
public:
  KBackground();
  ~KBackground();
  // TQt3 迁移：QDir::entryList 值语义——旧指针用法改由成员列表承接
  QStrList k1entrylist;

  void apply();
  // cancel an apply which has not yet been completed
  void cancel();
  void readSettings( int num, bool one, int desknum );
  /* [2026-09-04] setOwnerCanvas/kbg_canvas 随画布方案一并移除：
   * 壁纸回归 KDE1 原生根窗背景架构（bg.cpp kbg_apply_wallpaper 注释） */

  const QString &getName() const
    { return name; }

  bool hasPixmap() const
    { return hasPm; }
  bool isApplied() const
    { return applied; }

  void setOneDesktop( bool one, int onedesk ) {
    oneDesktopMode = one;
    oneDesk = onedesk;
  }

  void setImmediately( const char* _wallpaper, int mode );

    void doRandomize(bool fromTimer = FALSE);

public slots:
  void randomize();

protected:
  QPixmap *loadWallpaper();
  virtual void timerEvent( QTimerEvent * );
  void setPixmapProperty( QPixmap * );

protected:
  enum { Tiled = 1,
	 Mirrored,
	 CenterTiled,
	 Centred,
	 CentredBrick,
	 CentredWarp,
	 CentredMaxpect,
	 SymmetricalTiled,
	 SymmetricalMirrored,
	 Scaled };
  enum { Flat = 1, Gradient, Pattern };
  enum { Portrait = 1, Landscape };

  QString name;

  QString wallpaper;
  QColor  color1;
  QColor  color2;
  int     wpMode;
  int     gfMode;
  int     orMode;

  QTimer *timerRandom;

  uint pattern[8];
  QPixmap *bgPixmap;
  bool    applied;

  bool    hasPm;
  bool bUseWallpaper;

  bool randomMode;
  int randomDesk;

  bool oneDesktopMode;
  int oneDesk;

  bool useDir;

  int desk;
};

//----------------------------------------------------------------------------

#endif
