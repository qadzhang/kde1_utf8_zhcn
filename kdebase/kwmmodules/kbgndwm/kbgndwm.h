/*
 * kbgndwm.h.  Part of the KDE Project.
 *
 * Copyright (C) 1997 Martin Jones
 *               1998 Matej Koss
 *
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef __KBGNDWM_H__
#define __KBGNDWM_H__

//----------------------------------------------------------------------------

#include <stdlib.h>
#include <stdio.h>

#include <kwmmapp.h>
#include <drag.h>

#include <X11/X.h>
#include <X11/Xlib.h>

#include "bg.h"

//----------------------------------------------------------------------------

#define MAX_DESKTOPS 8

//----------------------------------------------------------------------------


class KBGndManager: public QWidget
{

  Q_OBJECT

public:
  KBGndManager( KWMModuleApplication * );

protected:
  void applyDesktop( int d );
  void cacheDesktop();
  void readSettings();

  void paintEvent(QPaintEvent *e);

  /* [KDE1 Revival 2026] 分辨率热变更监视（"桌面背影残留"根治）
   * ┌─ What : 2 秒周期比对根窗实际几何，变化即清壁纸缓存并重渲染重铺
   * │  Why  : kbgndwm 只在启动/换桌面时渲染壁纸，且渲染尺寸曾取
   * │        QApplication::desktop() 的构造期缓存——热改分辨率后壁纸
   * │        尺寸过期，弹出菜单关闭等暴露区按错位平铺重填，形成
   * │        "背影"（用户 2026-09-01 报障实测）。TQt3 最初的 -no-xrandr 构建
   * │        无事件可收，只能周期直查 XGetGeometry 真值（2026-12 起底座启用
   * │        XRandr，轮询保留作兜底）。
   * │  Who  : KBGndManager 自身；渲染尺寸由 bg.cpp kbg_root_size 提供
   * │  When : 构造时 startTimer(2000)；timerEvent 内几何未变则直接返回
   * │  Where: kbgndwm.h/.cpp
   * │  How  : 伪代码——
   * │        1. XGetGeometry 取根窗 w/h；与上次记录相同 → 返回
   * │        2. 不同 → 记录新值 → QPixmapCache::clear()（旧尺寸渲染
   * │           结果全部作废）→ applyDesktop(current) 重渲染重设
   * │           根窗背景 → 画布 resize + 换背景 → XClearArea 全屏重填
   * └────────────────────────────────────────────────────────────── */
  virtual void timerEvent( QTimerEvent * );
  int last_root_w, last_root_h;

  /* [2026-09-04] 画布成员随画布方案移除（回归根窗背景架构，
   * 见 kbgndwm.cpp 构造器注释与 bg.cpp kbg_apply_wallpaper） */

public slots:
  void desktopChange( int );
  void commandReceived( QString );
  void toggleOneDesktop();

  void timeclick();
  void slotDropEvent( KDNDDropZone * );
  void slotModeSelected( int mode );
  void setUndock();

private slots:
  void mousePressEvent(QMouseEvent *e);
  void displaySettings();
  void settings();
  void dock();
  void undock();

private:
  KWMModuleApplication* kwmmapp;
  QPopupMenu *popup_m;
  QPopupMenu *modePopup;
  QPixmap pixmap;

  KBackground *desktops;
  int current;

  bool oneDesktopMode;
  int desktop;

  bool docked;

  int o_id;

  QString wallpaper;
};



//----------------------------------------------------------------------------

#endif
