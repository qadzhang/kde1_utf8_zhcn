/*
 * kbgndwm.cpp. Part of the KDE project.
 *
 * Copyright (C) 1997 Martin Jones
 *               1998 Matej Koss
 *
 */

//----------------------------------------------------------------------------

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <qpmcache.h>

#include <kwm.h>
#include <kprocess.h>
#include <kstring.h>
#include <qapp.h> /* [KDE1 Revival 2026] qt_xdisplay/qt_xrootwin（分辨率监视用） */
#include "kbgndwm.h"
#include "config-kbgndwm.h"

#include "kbgndwm.moc"

//----------------------------------------------------------------------------
/* ┌─ What : 桌面号 → desktops[] 数组下标的钳制
 * │  Why  : kbgndwm 的背景表固定 MAX_DESKTOPS(8) 项（kcmdisplay 的设置面板也只配
 * │        8 个桌面），而 kwm 允许 kwmrc 把 NumberOfDesktops 设到 32。手改配置后
 * │        切到第 9 个及以后的桌面，KWM::currentDesktop()-1 直接下标即堆越界读写
 * │        （desktops[d].getName()/apply()...）。DeskNum 来自配置文件，同样不可信。
 * │        超出范围的桌面统一借用第 8 项（最后一项）的背景，负值借第 1 项
 * │  Who  : 构造器 / desktopChange / commandReceived / toggleOneDesktop 里所有
 * │        current / desktop 的赋值点
 * │  When : 每次由 KWM::currentDesktop() 或配置值换算数组下标时
 * │  Where: kbgndwm.cpp
 * │  How  : 伪代码：d < 0 → 0；d >= MAX_DESKTOPS → MAX_DESKTOPS-1；否则 d */
static inline int kbgDeskIndex( int d )
{
  if ( d < 0 )
    return 0;
  if ( d >= MAX_DESKTOPS )
    return MAX_DESKTOPS - 1;
  return d;
}
//----------------------------------------------------------------------------

KBGndManager::KBGndManager( KWMModuleApplication * )
  : QWidget(0, "", 0)
{
  QPixmapCache::clear();

  docked = false;

  this->setGeometry( -100,-100, 10, 10);

  readSettings();

  // [KDE1 Revival 2026] 分辨率热变更监视起表：以 X 级真值（XGetGeometry）
  // 初始化基准几何，之后每 1 秒 timerEvent 比对（机制与边界见 kbgndwm.h
  // 的 5W1H 注释）。放在 readSettings 之后、applyDesktop 之前，首次
  // 渲染即用真值尺寸
  {
    Window root_ret; int x_ret, y_ret;
    unsigned int rw, rh, border, depth;
    if ( XGetGeometry( qt_xdisplay(), qt_xrootwin(), &root_ret,
		       &x_ret, &y_ret, &rw, &rh, &border, &depth ) ) {
      last_root_w = (int) rw;
      last_root_h = (int) rh;
    } else {
      last_root_w = QApplication::desktop()->width();
      last_root_h = QApplication::desktop()->height();
    }
    startTimer( 1000 ); /* 分辨率感知轮询（无画布需维护，1s 足够） */
  }

  /* [2026-09-04] 画布方案整体移除：曾以全屏 override_redirect 画布窗
   * 承载壁纸（模拟 KDE3 kdesktop），但 KDE3 的前提是图标与壁纸同窗
   * （kdesktop 一个窗口），而 KDE1 图标在 kfm 独立窗——画布沦为与
   * 图标窗争层的纯壁纸层，其 erase-pixmap 又与 QPixmapCache 隐式共享
   * X 句柄，缓存回收后暴露修复填出垃圾纯色（真机与 +bs Xvfb 均复现
   * K 菜单开合后桌面大面积纯色化）。回归 KDE1 原生架构：壁纸=根窗
   // X 背景（服务端填充），落地见 bg.cpp kbg_apply_wallpaper。 */

  desktops = new KBackground [ MAX_DESKTOPS ];

  for ( int i = 0; i < MAX_DESKTOPS; i++ )
    desktops[i].readSettings( i, oneDesktopMode, desktop );

  if ( oneDesktopMode )
    current = kbgDeskIndex( desktop );       /* [KDE1 Revival 2026] 桌面号钳制，见 kbgDeskIndex */
  else
    current = kbgDeskIndex( KWM::currentDesktop() - 1 );

  // popup menu for right mouse button
  popup_m = new QPopupMenu();
  CHECK_PTR( popup_m );
  popup_m->setCheckable( TRUE );

  popup_m->insertItem(i18n("Display Settings"), this, SLOT(displaySettings()));
  popup_m->insertItem(i18n("Background Settings"), this, SLOT(settings()));
  popup_m->insertSeparator();
  o_id = popup_m->insertItem(i18n("Common Background"), this, SLOT(toggleOneDesktop()));
  popup_m->insertSeparator();
  popup_m->insertItem(i18n("Undock"), this, SLOT(setUndock()));

  popup_m->setItemChecked( o_id, oneDesktopMode );

  // popup menu for display modes
  modePopup = new QPopupMenu();
  CHECK_PTR( modePopup );

  modePopup->insertItem(i18n("Tiled") );
  modePopup->insertItem(i18n("Mirrored") );
  modePopup->insertItem(i18n("CenterTiled") );
  modePopup->insertItem(i18n("Centred") );
  modePopup->insertItem(i18n("CentredBrick") );
  modePopup->insertItem(i18n("CentredWarp") );
  modePopup->insertItem(i18n("CentredMaxpect") );
  modePopup->insertItem(i18n("SymmetricalTiled") );
  modePopup->insertItem(i18n("SymmetricalMirrored") );
  modePopup->insertItem(i18n("Scaled") );
  connect( modePopup, SIGNAL( activated( int ) ),
	   this, SLOT( slotModeSelected( int ) ) );

  // setup icon
  QString pixdir = KApplication::kde_icondir();
  pixmap = TQPixmap( (pixdir + "/logo.xpm").ascii() );  /* TQt3 迁移 */

  KDNDDropZone *myDropZone = new KDNDDropZone(this, DndURL);
  connect( myDropZone, SIGNAL( dropAction( KDNDDropZone *) ),
	   this, SLOT( slotDropEvent( KDNDDropZone *) ) );

  applyDesktop( current );

  QString command;
  if ( oneDesktopMode )
    command = "kbgwm_change";
  else
    command << "kbgwm_change_" << current;
  KWM::sendKWMCommand( command.data() );

}


void KBGndManager::setUndock()
{
  KConfig config2(KApplication::kde_configdir() + "/kcmdisplayrc",
		  KApplication::localconfigdir() + "/kcmdisplayrc");

  undock(); // first undock to set docked variable
  config2.setGroup( "Desktop Common" );
  config2.writeEntry( "Docking", docked );
}


void KBGndManager::slotDropEvent( KDNDDropZone *zone)
{
  QStrList & list = zone->getURLList();
  wallpaper = list.first();

  int x = this->x();
  int y = this->y();

  modePopup->popup(QPoint(x, y));
  modePopup->exec();
}


void KBGndManager::slotModeSelected( int mode )
{
  if ( ! wallpaper.isEmpty() )
    desktops[current].setImmediately( wallpaper, mode + 1 );
}


void KBGndManager::desktopChange( int d )
{
  if ( oneDesktopMode )
    {
      //tqDebug( "One desktop mode");
      return;
    }

  d = kbgDeskIndex( KWM::currentDesktop() - 1 );   /* [KDE1 Revival 2026] 桌面号钳制，见 kbgDeskIndex */

  //tqDebug( "Changing to desktop %d", d+1 );

  if ( desktops[current].getName() == desktops[d].getName() )
    {
      //tqDebug( "Desktops identical" );
      current = d;
      return;
    }

  if ( current != d )
    cacheDesktop();

  applyDesktop( d );

  current = d;
}



void KBGndManager::commandReceived( QString com )
{
  if ( com == "kbgwm_reconfigure" )
    {
      //tqDebug( "Got background reload event" );

      QString oldName = desktops[current].getName();

      KConfig config2(KApplication::kde_configdir() + "/kcmdisplayrc",
		      KApplication::localconfigdir() + "/kcmdisplayrc");

      config2.setGroup( "Desktop Common" );
      oneDesktopMode = config2.readBoolEntry( "OneDesktopMode", DEFAULT_ENABLE_COMMON_BGND );
      popup_m->setItemChecked( o_id, oneDesktopMode );
 
      desktop = config2.readNumEntry( "DeskNum", DEFAULT_DESKTOP );
      if ( config2.readBoolEntry( "Docking", DEFAULT_ENABLE_DOCKING ) )
        dock(); 
      else
	undock();

      for ( int i = 0; i < MAX_DESKTOPS; i++ )
	desktops[i].readSettings( i, oneDesktopMode, desktop );

      if ( oneDesktopMode )
	current = kbgDeskIndex( desktop );    /* [KDE1 Revival 2026] 桌面号钳制，见 kbgDeskIndex */
      else
	current = kbgDeskIndex( KWM::currentDesktop() - 1 );

      applyDesktop( current );

      QString command;
      if ( oneDesktopMode )
	command = "kbgwm_change";
      else
	command << "kbgwm_change_" << current;
      KWM::sendKWMCommand( command.data() );
    }
}



void KBGndManager::applyDesktop( int d )
{
  desktops[d].apply();
}



/* [KDE1 Revival 2026] 分辨率热变更监视（5W1H 见 kbgndwm.h 声明处）
 * How  : ① XGetGeometry 直查根窗真值（TQt3 最初的 -no-xrandr 构建下 desktop()
 *          缓存永不过期，不可作依据；2026-12 起底座启用 XRandr 后缓存会更新，
 *          直查根窗仍最直接）；② 与上次记录相同 → 返回；
 *        ③ 不同 → 记录新值 → QPixmapCache::clear()（缓存里全是旧尺寸
 *          的渲染结果，必须全部作废）→ applyDesktop(current) 按新
 *          尺寸重渲染并重设根窗背景 → ④ XClearArea 全屏清填：
 *          服务器立即用新背景 pixmap 重铺整个根窗，残留的旧壁纸
 *          "背影"当场消失，无需等下一次暴露 */
void KBGndManager::timerEvent( QTimerEvent * )
{
  Window root_ret;
  int x_ret, y_ret;
  unsigned int rw, rh, border, depth;
  if ( !XGetGeometry( qt_xdisplay(), qt_xrootwin(), &root_ret,
		      &x_ret, &y_ret, &rw, &rh, &border, &depth ) )
    return;
  /* [2026-09-04] 画布压底已移交 kwm 桌面层协议（KWM_KEEP_AT_BOTTOM，
   * 见构造器注释），此处只做分辨率热变更监测 */
  if ( (int) rw == last_root_w && (int) rh == last_root_h )
    return;

  fprintf( stderr, "kbgndwm: 屏幕分辨率已变更为 %dx%d，壁纸按新尺寸重渲染\n",
	   (int) rw, (int) rh );
  last_root_w = (int) rw;
  last_root_h = (int) rh;

  /* [KDE1 Revival 2026] 分辨率热变更：清缓存 → 按新尺寸重渲染并设根窗
   * 背景（KBackground::apply 内部经 kbg_apply_wallpaper：X 背景像素图
   * + XClearArea 服务端整屏填充）→ 根窗再整屏清填一次兜底。 */
  QPixmapCache::clear();
  applyDesktop( current );
  XClearArea( qt_xdisplay(), qt_xrootwin(),
	      0, 0, 0, 0,  /* 0 宽高 = 整窗 */
	      False );    /* 纯填充，无需暴露 */
  XFlush( qt_xdisplay() );
}

void KBGndManager::cacheDesktop()
{
  // cache current desktop
  if ( desktops[current].hasPixmap() )
    {
      desktops[current].cancel();

      if ( qApp->desktop()->backgroundPixmap() == 0L )
	return;

      if ( !desktops[current].isApplied() )
	return;

      if ( !QPixmapCache::find( desktops[current].getName() ) )
	{
	  QPixmap *pm = new QPixmap;
	  *pm = *qApp->desktop()->backgroundPixmap();
	  if ( !QPixmapCache::insert( desktops[current].getName(), pm ) )
	    delete pm;
	}
    }
}


void KBGndManager::readSettings()
{

  KConfig config2(KApplication::kde_configdir() + "/kcmdisplayrc",
		  KApplication::localconfigdir() + "/kcmdisplayrc");

  config2.setGroup( "Desktop Common" );
  oneDesktopMode = config2.readBoolEntry( "OneDesktopMode", DEFAULT_ENABLE_COMMON_BGND );
  desktop = config2.readNumEntry( "DeskNum", DEFAULT_DESKTOP );

  if ( config2.readBoolEntry( "Docking", DEFAULT_ENABLE_DOCKING ) )
    dock();

  int cache = config2.readNumEntry( "CacheSize", DEFAULT_CACHE_SIZE );

  if ( cache < 128 )
    cache = 128;
  if ( cache > 10240 )
    cache = 10240;

  QPixmapCache::setCacheLimit( cache );

}


void KBGndManager::timeclick()
{
  desktops[current].doRandomize();
}


void KBGndManager::toggleOneDesktop()
{
  oneDesktopMode = !oneDesktopMode;
  desktop = kbgDeskIndex( KWM::currentDesktop() - 1 );   /* [KDE1 Revival 2026] 桌面号钳制，见 kbgDeskIndex */

  KConfig config2(KApplication::kde_configdir() + "/kcmdisplayrc",
		  KApplication::localconfigdir() + "/kcmdisplayrc");

  config2.setGroup( "Desktop Common" );
  config2.writeEntry( "OneDesktopMode", oneDesktopMode );
  config2.writeEntry( "DeskNum", desktop );
  config2.sync();

  popup_m->setItemChecked( o_id, oneDesktopMode );

  for ( int i = 0; i < MAX_DESKTOPS; i++ )
    desktops[i].setOneDesktop( oneDesktopMode, desktop );

  if ( oneDesktopMode )
    current = kbgDeskIndex( desktop );       /* [KDE1 Revival 2026] 桌面号钳制，见 kbgDeskIndex */
  else
    current = kbgDeskIndex( KWM::currentDesktop() - 1 );

  applyDesktop( current );

  KWM::sendKWMCommand( "kbgwm_change" );
}


void KBGndManager::paintEvent (QPaintEvent *e)
{
  (void) e;

  bitBlt(this, 0, 0, &pixmap);
}


void KBGndManager::mousePressEvent(QMouseEvent *e)
{
  if ( e->button() == LeftButton )
    timeclick();
  else if ( e->button() == RightButton ) {
    // open popup menu on right mouse button
    int x = e->x() + this->x();
    int y = e->y() + this->y();

    popup_m->popup(QPoint(x, y));
    popup_m->exec();
  }
}

void KBGndManager::displaySettings()
{
  KShellProcess proc;
  proc << "kcmdisplay";
  proc.start(KShellProcess::DontCare);
}


void KBGndManager::settings()
{
  KShellProcess proc;
  proc << "kcmdisplay background";
  proc.start(KShellProcess::DontCare);
}


void KBGndManager::dock()
{
  if (!docked) {

    // prepare panel to accept this widget
    KWM::setDockWindow (this->winId());

    // that's all the space there is
    this->setFixedSize(24, 24);

    // finally dock the widget
    this->show();

    docked = true;
  }
}

void KBGndManager::undock()
{
  if (docked) {

    // the widget's window has to be destroyed in order
    // to undock from the panel. Simply using hide() is
    // not enough (seems to be necessary though).

    this->hide();

    this->destroy(true, true);

    // recreate window for further dockings
    this->create(0, true, false);

    docked = false;
  }
}
