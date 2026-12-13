/*
 * bg.cpp.  Part of the KDE Project.
 *
 * Copyright (C) 1997 Martin Jones
 *               1998 Matej Koss
 *
 * $Id: bg.cpp,v 1.33.2.9 1999/09/04 15:04:00 dmuell Exp $
 *
 *
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11-25] 壁纸落地统一发布（_XROOTPMAP_ID + _KDE1_WALLPAPER_SERIAL）供
//   会话合成器取壁纸；纯色背景改走像素图路径

//----------------------------------------------------------------------------

#include <stdlib.h>

#include <X11/Xatom.h>
/* [KDE1 Revival 2026] kbg_root_size 用 XGetGeometry；Xlib 头必须在 TQt
 * 头之后包含——Xlib 的 Unsorted 等宏会破坏 TQDir 的枚举名 */

#include <qimage.h>
#include <qfile.h>
#include <qpainter.h>
#include <qstring.h>
#include <qpmcache.h>
#include <qdir.h>

#include <kapp.h>
#include <kpixmap.h>
#include <kstring.h>
#include <kwm.h>
#include <kurl.h>
#include <kprocess.h>

#include <X11/Xlib.h> /* [KDE1 Revival 2026] kbg_root_size 用 XGetGeometry；
 Xlib 头须在 TQt 头之后——其 Unsorted 等宏会破坏 TQDir 枚举名 */

#include "bg.h"
#include "bg.moc"
#include "config-kbgndwm.h"

//----------------------------------------------------------------------------


KBackground::KBackground()
{
  wpMode = Tiled;
  gfMode = Flat;
  orMode = Portrait;

  bgPixmap = 0;
  applied = false;

  hasPm = false;
  bUseWallpaper = false;

  timerRandom = 0;
  randomDesk = 0;
  desk = 0;

  useDir = false;
}


KBackground::~KBackground()
{
  /* [KDE1 Revival 2026] 析构原为空：渲染结果 bgPixmap 若尚未被 timerEvent 应用
   * （startTimer(0) 已排、尚未触发）就随对象销毁而泄漏 */
  if ( bgPixmap )
    delete bgPixmap;
  bgPixmap = 0;
}



void KBackground::setImmediately( const char *_wallpaper, int mode )
{
  hasPm = false;
  color1 = QColor(black);
  gfMode=Flat;
  orMode=Portrait;
  wpMode = mode;
  bUseWallpaper = true;

  KURL url = _wallpaper;
  wallpaper = url.path();

  hasPm = true;
  apply();

  QString command;
  command << "kbgwm_change_" << desk;
  KWM::sendKWMCommand( command.data() );
}


/*
 * Read the settings from desktoXprc
 */
void KBackground::readSettings( int num, bool one, int onedesk )
{
  hasPm = false;

  desk = num;
  oneDesktopMode = one;
  oneDesk = onedesk;

  QString tmpf;
  ksprintf( &tmpf, "/desktop%drc", num);

  KConfig config(KApplication::kde_configdir() + tmpf,
		  KApplication::localconfigdir() + tmpf);

  config.setGroup( "Common" );
  randomMode = config.readBoolEntry( "RandomMode", DEFAULT_ENABLE_RANDOM_MODE );

  if ( randomMode ) {
    if ( !timerRandom ) {
      timerRandom = new QTimer( this );
      connect(timerRandom, SIGNAL(timeout()), SLOT(randomize()));
    }
    timerRandom->stop();
    timerRandom->start( config.readNumEntry( "Timer",
                                            DEFAULT_RANDOM_TIMER ) * 1000 );
    int count = config.readNumEntry( "Count", DEFAULT_RANDOM_COUNT );
    bool inorder = config.readBoolEntry( "InOrder", DEFAULT_RANDOM_IN_ORDER);
    useDir = config.readBoolEntry( "UseDir", DEFAULT_RANDOM_USE_DIR );

    if ( useDir ) {
      QString tmpd = config.readEntry( "Directory", KApplication::kde_wallpaperdir());
      QDir d( tmpd, "*", QDir::Name, QDir::Readable | QDir::Files );

      // TQt3 迁移：entryList 值语义——成员列表承接
      k1entrylist.clear();
      { QStringList k1sl = d.entryList();
        for (unsigned k1i = 0; k1i < k1sl.count(); ++k1i) k1entrylist.append( k1sl[k1i] ); }
      QStrList *list = &k1entrylist;

      count = list->count();
      if ( inorder ) {
        randomDesk = config.readNumEntry( "Item", DEFAULT_DESKTOP );
	randomDesk++;
	if ( randomDesk >= count ) randomDesk = DEFAULT_DESKTOP;
      } else if ( count > 0 ) {
        randomDesk = random() % count;
      }

      color1 = QColor(DEFAULT_COLOR_1);
      gfMode = DEFAULT_COLOR_MODE;
      orMode = DEFAULT_ORIENTATION_MODE;
      wpMode = DEFAULT_WALLPAPER_MODE;
      bUseWallpaper = true;

      wallpaper = d.absPath() + "/" + list->at( randomDesk );
      /* [KDE1 Revival 2026] 缓存键弃 sprintf：TQt3 的 QString::sprintf 的
       * %s 不遵循 codecForCStrings，中文壁纸名的 UTF-8 字节被按 latin-1
       * 拼装成乱码键——虽映射单提不碰撞、但极难调试；改 QString 拼接
       * （number/setNum 走 UTF-16，data() 输出一致 UTF-8） */
      name = wallpaper + "_" + TQString::number( wpMode ) + "_"
	   + TQString::number( gfMode ) + "_" + TQString::number( orMode )
	   + "#" + TQString().sprintf( "%02x%02x%02x", color1.red(), color1.green(), color1.blue() )
	   + "#" + TQString().sprintf( "%02x%02x%02x", color2.red(), color2.green(), color2.blue() )
	   + "#";

      hasPm = true;

      // this is mainly for kpager, so that we can at anytime find out how desktop
      //          really looks
      config.writeEntry( "Item", randomDesk );
      config.sync();

      return;
    }
    else if ( inorder ) {
      randomDesk = config.readNumEntry( "Item", DEFAULT_DESKTOP );
      randomDesk++;
      if ( randomDesk >= count ) randomDesk = DEFAULT_DESKTOP;
    }
    else if ( count > 0 ) {
      randomDesk = random() % count;
    }
    else {
      randomDesk = DEFAULT_DESKTOP;
    }
  }
  else {
    if(timerRandom) {
      delete timerRandom;
      timerRandom = 0;
    }
    randomDesk = DEFAULT_DESKTOP;
  }

  // this is mainly for kpager, so that we can at anytime find out how desktop
  //          really looks
  config.writeEntry( "Item", randomDesk );
  config.sync();

  ksprintf( &tmpf, "Desktop%d", randomDesk);
  config.setGroup( tmpf );

  QString str;

  str = config.readEntry( "Color1", DEFAULT_COLOR_1 );
  color1.setNamedColor( str );

  str = config.readEntry( "Color2", DEFAULT_COLOR_2 );
  color2.setNamedColor( str );

  gfMode = DEFAULT_COLOR_MODE;
  str = config.readEntry( "ColorMode", "unset" );
  if ( str == "Gradient" ) {
      gfMode = Gradient;
      hasPm = true;
  }
  else if (str == "Pattern") {
    gfMode = Pattern;
    QStrList strl;
    config.readListEntry("Pattern", strl);
    uint size = strl.count();
    if (size > 8) size = 8;
    uint i = 0;
    for (i = 0; i < 8; i++)
      pattern[i] = (i < size) ? QString(strl.at(i)).toUInt() : 255;
  }

  orMode = DEFAULT_ORIENTATION_MODE;
  str = config.readEntry( "OrientationMode", "unset" );
  if ( str == "Landscape" )
    orMode = Landscape;

  wpMode = DEFAULT_WALLPAPER_MODE;
  str = config.readEntry( "WallpaperMode", "unset" );
  if ( str == "Mirrored" )
    wpMode = Mirrored;
  else if ( str == "CenterTiled" )
    wpMode = CenterTiled;
  else if ( str == "Centred" )
    wpMode = Centred;
  else if ( str == "CentredBrick" )
    wpMode = CentredBrick;
  else if ( str == "CentredWarp" )
    wpMode = CentredWarp;
  else if ( str == "CentredMaxpect" )
    wpMode = CentredMaxpect;
  else if ( str == "SymmetricalTiled" )
    wpMode = SymmetricalTiled;
  else if ( str == "SymmetricalMirrored" )
    wpMode = SymmetricalMirrored;
  else if ( str == "Scaled" )
    wpMode = Scaled;

  wallpaper = DEFAULT_WALLPAPER;
  bUseWallpaper = config.readBoolEntry( "UseWallpaper", DEFAULT_USE_WALLPAPER );
  if ( bUseWallpaper )
    wallpaper = config.readEntry( "Wallpaper", DEFAULT_WALLPAPER );

  /* [KDE1 Revival 2026] 同上：缓存键 sprintf→QString 拼接（中文壁纸名
   * UTF-8 安全） */
  name = wallpaper + "_" + TQString::number( wpMode ) + "_"
       + TQString::number( gfMode ) + "_" + TQString::number( orMode )
       + "#" + TQString().sprintf( "%02x%02x%02x", color1.red(), color1.green(), color1.blue() )
       + "#" + TQString().sprintf( "%02x%02x%02x", color2.red(), color2.green(), color2.blue() )
       + "#";

  QString tmp;
  for (int i = 0; i < 8; i++) {
    tmp.sprintf("%02x", pattern[i]);
    name += tmp;
  }

  hasPm = true;

}


void KBackground::randomize()
{
    doRandomize( TRUE );
}


void KBackground::doRandomize(bool fromTimer)
{
  if ( randomMode ) {
    readSettings( desk, oneDesktopMode, oneDesk );

    QString command;
    if ( oneDesktopMode )
      command = "kbgwm_change";
    else
      command << "kbgwm_change_" << desk;
    
    KWM::sendKWMCommand( command.data() );

    if ( ( oneDesktopMode && desk == oneDesk ) ||
	 ( !oneDesktopMode && desk == ( KWM::currentDesktop() - 1 ) ) )
      apply();

    return;
  }
  if (!fromTimer) {
      KShellProcess proc;
      proc << "kcmdisplay";
      proc.start(KShellProcess::DontCare);
  }
}

/* [KDE1 Revival 2026] 屏幕真实尺寸（壁纸"背影"残留根治的基石）
 * ┌─ What : 经 XGetGeometry 直查根窗当前几何
 * │  Why  : TQt3 底座最初以 -no-xrandr 构建（2026-12 起底座启用 XRandr，见 build.sh，desktop() 缓存会随分辨率更新；直查根窗的做法保留——不依赖缓存刷新的时机），QApplication::desktop() 的宽高是
 * │        构造时刻的一次性缓存（qdesktopwidget_x11.cpp 的 d->rects），
 * │        热改分辨率后永不过期——壁纸按旧尺寸渲染，根窗背景随
 * │        弹出菜单关闭等暴露重填时错位平铺，形成桌面"背影"
 * │        （用户 2026-09-01 截图实测：1280 壁纸平铺出 1920 桌面）。
 * │  Who  : KBackground::apply() 全部渲染尺寸；kbgndwm.cpp 的
 * │        分辨率监视定时器同源
 * │  When : 每次 apply 渲染前调用
 * │  Where: bg.cpp（文件局部）
 * │  How  : XGetGeometry( qt_xdisplay(), qt_xrootwin() )；失败才回退
 * │        desktop() 缓存
 * └────────────────────────────────────────────────────────────── */
/* [KDE1 Revival 2026, 2026-09-04] 壁纸落地架构（回归 KDE1 原生根窗背景）
 * ┌─ What : 壁纸渲染结果经 kbg_apply_wallpaper 统一上屏：深拷贝进
 * │        文件级持久 QPixmap，设为根窗的 X 背景像素图
 * │        （XSetWindowBackgroundPixmap）并 XClearArea 整屏填充，
 * │        同时保留 Qt 层 desktop()->setBackgroundPixmap 与
 * │        _XROOTPMAP_ID 属性（kfm 透明等消费方仍读根窗）。
 * │  Why  : KDE3 的桌面架构是 kdesktop「壁纸+图标合一窗」（bgmanager
 * │        的 m_pDesktop->setErasePixmap+repaint），twin 的 DesktopLayer
 * │        只为这一个窗口兜底（twin/layers.cpp）——不存在"壁纸窗与
 * │        图标窗分离"的层。本项目曾引入 kbgndwm 全屏画布窗模拟
 * │        kdesktop，但 KDE1 的图标在 kfm 独立窗、不在画布里，画布
 * │        沦为纯壁纸层：菜单等弹窗盖过画布后，画布只能靠 Qt
 * │        erase-pixmap 客户端自修复——而该 pixmap 与 QPixmapCache
 * │        /apply 的 bgPixmap 隐式共享 X 句柄，缓存回收或
 * │        timerEvent 的 delete bgPixmap 之后即为悬垂句柄，暴露修复
 * │        填出垃圾纯色（真机与 +bs Xvfb 均复现：K 菜单开合后桌面
 * │        大面积纯色化/菜单鬼影）。KDE1 原生架构即壁纸=根窗背景：
 * │        服务端直接从背景像素图填充，零客户参与，弹窗关闭的
 * │        区域恢复是服务器保证的原子的重铺，任何驱动上都不可能
 * │        出鬼影（XFCE 的根背景同理）。持久化深拷贝杜绝根窗背景
 * │        引用已释放的 X 像素图（ESETROOT 类工具同款做法）。
 * │  Who  : KBackground::apply() 各分支与延迟渲染 timerEvent
 * │  When : 每次渲染结果产生时
 * │  Where: bg.cpp 文件局部
 * │  How  : 伪代码：
 * │          1. kbg_root_pm = pm.copy()   ← 深拷贝，所有权终身持有
 * │          2. XSetWindowBackgroundPixmap(根窗, kbg_root_pm.handle())
 * │          3. XClearArea(根窗, 整屏, exposures=False) ← 服务端即时填充
 * │          4. qApp->desktop()->setBackgroundPixmap(kbg_root_pm)
 * │             （Qt 侧簿记，保证与 X 层一致）
 * │          5. setPixmapProperty 用 kbg_root_pm 的句柄（属性不悬垂）
 * └────────────────────────────────────────────────────────────── */
/* 根窗背景像素图的终身持有者（深拷贝）。
 * [教训 2026-09-04] 绝不能写成文件级静态 TQPixmap 对象——静态对象在
 * main() 之前构造，彼时 TQApplication 尚未创建，TQPaintDevice 构造函数
 * 直接 tqFatal("Must construct a TQApplication before a TQPaintDevice")，
 * kbgndwm 进程在启动瞬间即退出（真机/沙箱实测：会话内壁纸一变黑、
 * kbgwm_reconfigure 全部无响应）。改用函数内惰性指针：首次调用发生在
 * kbg_apply_wallpaper（壁纸应用路径），此时 TQApplication 必然在场；
 * 刻意不 delete——根窗背景像素图必须活到进程最后一刻。 */
static TQPixmap *kbg_root_pm()
{
  static TQPixmap *pm = 0;
  if ( !pm )
    pm = new TQPixmap;
  return pm;
}

/* ┌─ What : 把"当前根窗背景像素图"对外发布——写 _XROOTPMAP_ID / ESETROOT_PMAP_ID，
 * │        并把 _KDE1_WALLPAPER_SERIAL 加 1
 * │ Why  : 会话合成器 kcompmgr 不再依赖服务器重铺根背景，而是按 _XROOTPMAP_ID
 * │        引用的像素图自己画壁纸（见 kcompmgr.c 头注释）；壁纸每落地一次都
 * │        必须让它知道——像素图号可能复用、仅靠属性值变化判断不可靠，故另有
 * │        单调递增的序号属性兜底。现代工具（picom 等）同样读 _XROOTPMAP_ID。
 * │ Who  : kbg_apply_wallpaper（全部壁纸落地路径的唯一出口）与
 * │        KBackground::setPixmapProperty（1999 原有调用点，转调本函数）
 * │ When : 每次壁纸/纯色/图案应用到根窗之后
 * │ Where: kdebase/kwmmodules/kbgndwm/bg.cpp
 * │ How  : 伪代码：像素图句柄 ← 持久 pixmap → 写两个属性 → 序号 +1 写属性 → 刷新 */
static void kbg_publish_root_pixmap()
{
  Display *Xdisplay = qt_xdisplay();
  Window Xroot = qt_xrootwin();
  Pixmap p = kbg_root_pm()->handle();
  Atom prop_root = XInternAtom(Xdisplay, "_XROOTPMAP_ID", False);
  Atom prop_esetroot = XInternAtom(Xdisplay, "ESETROOT_PMAP_ID", False);
  Atom prop_serial = XInternAtom(Xdisplay, "_KDE1_WALLPAPER_SERIAL", False);
  static unsigned long kbg_serial = 0;

  if(prop_root == None || prop_esetroot == None) return;

  XChangeProperty(Xdisplay, Xroot, prop_root, XA_PIXMAP, 32, PropModeReplace,
                  (unsigned char *) &p, 1);
  XChangeProperty(Xdisplay, Xroot, prop_esetroot, XA_PIXMAP, 32,
                  PropModeReplace, (unsigned char *) &p, 1);
  if ( prop_serial != None ) {
    kbg_serial++;
    XChangeProperty(Xdisplay, Xroot, prop_serial, XA_CARDINAL, 32,
                    PropModeReplace, (unsigned char *) &kbg_serial, 1);
  }
  XFlush( Xdisplay );
}

static void kbg_apply_wallpaper( const TQPixmap &pm )
{
  /* 深拷贝：与缓存/临时 pixmap 的 X 句柄彻底解耦（TQt3 的 copy/detach
   * 均为内部接口；convertFromImage(convertToImage()) 是公开的等值深
   * 拷贝路径——QImage 是纯客户数据，往返必然生成全新 X 像素图，
   * 仅壁纸应用时执行一次，开销可忽略） */
  kbg_root_pm()->convertFromImage( pm.convertToImage() );
  Display *dpy = qt_xdisplay();
  XSetWindowBackgroundPixmap( dpy, qt_xrootwin(), kbg_root_pm()->handle() );
  /* 0 宽高=整窗；exposures=False——纯服务端填充，无需向根窗选择者发暴露 */
  XClearArea( dpy, qt_xrootwin(), 0, 0, 0, 0, False );
  qApp->desktop()->setBackgroundPixmap( *kbg_root_pm() );
  /* [KDE1 Revival 2026] 壁纸落地即对外发布（合成器与现代工具据此取壁纸） */
  kbg_publish_root_pixmap();
  XFlush( dpy );
}

static void kbg_apply_wallpaper_color( const TQColor &c )
{
  /* [KDE1 Revival 2026] 纯色同样走像素图路径：原先只设背景像素、不产生
   * _XROOTPMAP_ID，会话合成器便无从得知纯色背景该画什么（只会沿用上一张
   * 壁纸）。改为用该颜色填充一块 8×8 瓦片设为根窗背景——经典模式下服务器
   * 平铺结果与纯色像素逐点相同；合成模式下合成器按属性取到这块瓦片。
   * 像素值是服务端调色板常量、不存在悬垂问题，这一点仍然成立。 */
  TQPixmap tile( 8, 8 );
  tile.fill( c );
  kbg_apply_wallpaper( tile );
}

static void kbg_root_size( int *w, int *h )
{
    Window root_ret;
    int x_ret, y_ret;
    unsigned int rw, rh, border, depth;
    if ( XGetGeometry( qt_xdisplay(), qt_xrootwin(), &root_ret,
		       &x_ret, &y_ret, &rw, &rh, &border, &depth ) ) {
	*w = (int) rw;
	*h = (int) rh;
    } else {
	*w = QApplication::desktop()->width();
	*h = QApplication::desktop()->height();
    }
}

QPixmap *KBackground::loadWallpaper()
{
  if( !bUseWallpaper ) return 0;

  QString filename;

  if ( wallpaper[0] != '/' )
    {
      filename = KApplication::kde_wallpaperdir() + "/";
      filename += wallpaper;
    }
  else
    filename = wallpaper;

  KPixmap *wpPixmap = new KPixmap;

  if ( wpPixmap->load( filename, 0, KPixmap::LowColor ) == FALSE )
    {
      delete wpPixmap;
      wpPixmap = 0;
    }

  return wpPixmap;
}


void KBackground::apply()
{
  applied = false;

  // the background pixmap is cached?
  bgPixmap = QPixmapCache::find( name );
  if ( bgPixmap )
    {
      //      tqDebug( "Desktop background found in cache" );
      kbg_apply_wallpaper( *bgPixmap );
      setPixmapProperty( bgPixmap );
      bgPixmap = 0;
      applied = true;
      return;
    }

  QPixmap *wpPixmap = loadWallpaper();

  uint w=0, h=0;

  if (wpPixmap) {
    /* [KDE1 Revival 2026] 渲染尺寸取屏幕真值（kbg_root_size），弃用
       desktop() 过期缓存——否则热改分辨率后壁纸按旧尺寸渲染，
       根窗暴露重填错位成"背影" */
    int render_w = 0, render_h = 0;
    kbg_root_size( &render_w, &render_h );
    w = (uint) render_w;
    h = (uint) render_h;

    bgPixmap = new QPixmap;
  }

  if ( !wpPixmap || (wpMode == Centred) || (wpMode == CentredBrick) ||
       (wpMode == CentredWarp) || ( wpMode == CentredMaxpect) ) {
    if (bgPixmap)
      bgPixmap->resize(w, h);

    KPixmap pmDesktop;
    switch (gfMode) {

    case Gradient:
      {
	int numColors = 4;
	if ( QColor::numBitPlanes() > 8 )
	  numColors = 16;

	if ( orMode == Portrait ) {

		  pmDesktop.resize( 20, (int) h ); /* [KDE1 Revival 2026] 真值 h */
		  pmDesktop.gradientFill( color2, color1, true, numColors );

		} else {
		  pmDesktop.resize( (int) w, 20 ); /* [KDE1 Revival 2026] 真值 w */
		  pmDesktop.gradientFill( color2, color1, false, numColors );
		}

	delete bgPixmap;
	bgPixmap = new QPixmap();
		
	if (! wpPixmap ) {

	  kbg_apply_wallpaper(pmDesktop);
          setPixmapProperty( &pmDesktop );
	  *bgPixmap = pmDesktop;

	} else {
	  bgPixmap->resize(w, h);
		
	  if ( orMode == Portrait ) {
	    for (uint pw = 0; pw <= w; pw += pmDesktop.width())
	      bitBlt( bgPixmap, pw, 0, &pmDesktop, 0, 0,
		      pmDesktop.width(), h);
	  } else {
	    for (uint ph = 0; ph <= h; ph += pmDesktop.height()) {
	      //	      tqDebug("land %d",ph);
	      bitBlt( bgPixmap, 0, ph, &pmDesktop, 0, 0,
		      w, pmDesktop.height());
	    }
	  }
	}

	// background switch is deferred in case the user switches
	// again while the background is loading
	startTimer( 0 );
      }
      break;
	
    case Flat:
      if (wpPixmap ) {
	delete bgPixmap;
	bgPixmap = new QPixmap(w, h);
	bgPixmap->fill( color1 );
      } else {
	kbg_apply_wallpaper_color( color1 );
	applied = true;
      }
      break;
	
    case Pattern:
      {
	QPixmap tile(8, 8);
	tile.fill(color2);
	QPainter pt;
	pt.begin(&tile);
	pt.setBackgroundColor( color2 );
	pt.setPen( color1 );
		
	for (int y = 0; y < 8; y++) {
	  uint v = pattern[y];
	  for (int x = 0; x < 8; x++) {
	    if ( v & 1 )
	      pt.drawPoint(7 - x, y);
	    v /= 2;
	  }
	}
	pt.end();

	delete bgPixmap;
	bgPixmap = new QPixmap();

	if (! wpPixmap ) {
	  kbg_apply_wallpaper(tile);
          setPixmapProperty( &pmDesktop );
	  *bgPixmap = tile;
	  applied = true;
	} else {
	  bgPixmap->resize(w, h);
	  uint sx, sy = 0;
	  while (sy < h) {
	    sx = 0;
	    while (sx < w) {
	      bitBlt( bgPixmap, sx, sy, &tile, 0, 0, 8, 8);
	      sx += 8;
	    }
	    sy += 8;
	  }
	}
	break;
      }
    }
	
  }

  if ( wpPixmap )
    {
	
      if ( ( wpPixmap->width() > (int)w || wpPixmap->height() > (int)h ||
	   wpMode == CentredMaxpect ) &&
	   wpMode != Scaled ) {
	// shrink if image is bigger than desktop or CentredMaxpect
	float sc;
	float S = (float)h / (float)w ;
	float I = (float)wpPixmap->height() / (float)wpPixmap->width() ;
	
	if (S < I)
	  sc= (float)h / (float)wpPixmap->height();
	else
	  sc= (float)w / (float)wpPixmap->width();
	
	QWMatrix scaleMat;
	scaleMat.scale(sc,sc);

	QPixmap tmp2 = wpPixmap->xForm( scaleMat );
	wpPixmap->resize( tmp2.width(), tmp2.height() );
	bitBlt( wpPixmap, 0, 0, &tmp2 );
      }

      switch ( wpMode )
	{

	case Tiled:
	  {
	    bgPixmap->resize( wpPixmap->width(), wpPixmap->height() );
	    bgPixmap->fill( color1 );
	    bitBlt( bgPixmap, 0, 0, wpPixmap );
	  }
	  break;

	case Mirrored:
	  {
	    int w = wpPixmap->width();
	    int h = wpPixmap->height();

	    bgPixmap->resize( w * 2, h * 2);

	    /* quadrant 2 */
 	    bitBlt( bgPixmap, 0, 0, wpPixmap );
	
	    /* quadrant 1 */
	    QWMatrix S(-1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F);
	    QPixmap newp = wpPixmap->xForm( S );
	    bitBlt( wpPixmap, 0, 0, &newp );
	    bitBlt( bgPixmap, w, 0, wpPixmap );

	    /* quadrant 4 */
	    S.setMatrix(1.0F, 0.0F, 0.0F, -1.0F, 0.0F, 0.0F);
	    newp = wpPixmap->xForm( S );
	    bitBlt( wpPixmap, 0, 0, &newp );
	    bitBlt( bgPixmap, w, h, wpPixmap );

	    /* quadrant 3 */
	    S.setMatrix(-1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F);
	    newp = wpPixmap->xForm( S );
	    bitBlt( wpPixmap, 0, 0, &newp );
	    bitBlt( bgPixmap, 0, h, wpPixmap );

	  }
	  break;

	case SymmetricalTiled:
	case SymmetricalMirrored:
	  {
	    int fliph = 0;
	    int flipv = 0;
	    uint w0 = wpPixmap->width();
	    uint h0 = wpPixmap->height();

	    bgPixmap->resize(w, h);

	    if (w == w0) {
	      /* horizontal center line */
	      int y, ay;

	      y = h0 - ((h/2)%h0); /* Starting point in picture to copy */
	      ay = 0;    /* Vertical anchor point */
	      while (ay < (int)h) {
		bitBlt( bgPixmap, 0, ay, wpPixmap, 0, y );
		ay += h0 - y;
		y = 0;
		if ( wpMode == SymmetricalMirrored ) {
		  QWMatrix S(1.0F, 0.0F, 0.0F, -1.0F, 0.0F, 0.0F);
		  QPixmap newp = wpPixmap->xForm( S );
		  bitBlt( wpPixmap, 0, 0, &newp );
		  flipv = !flipv;
		}
	      }
	    }
	    else if (h == h0) {
	      /* vertical centerline */
	      int x, ax;

	      x = w0 - ((w/2)%w0); /* Starting point in picture to copy */
	      ax = 0;    /* Horizontal anchor point */
	      while (ax < (int)w) {
		bitBlt( bgPixmap, ax, 0, wpPixmap, x, 0 );
		ax += w0 - x;
		x = 0;
		if ( wpMode == SymmetricalMirrored ) {
		  QWMatrix S(-1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F);
		  QPixmap newp = wpPixmap->xForm( S );
		  bitBlt( wpPixmap, 0, 0, &newp );
		  fliph = !fliph;
		}
	      }
	    }
	    else {
	      /* vertical and horizontal centerlines */
	      int x,y, ax,ay;

	      y = h0 - ((h/2)%h0); /* Starting point in picture to copy */
	      ay = 0;    /* Vertical anchor point */

	      while (ay < (int)h) {
		x = w0 - ((w/2)%w0);/* Starting point in picture to cpy */
		ax = 0;    /* Horizontal anchor point */
		while (ax < (int)w) {
		  bitBlt( bgPixmap, ax, ay, wpPixmap, x, y );
		  if ( wpMode == SymmetricalMirrored ) {
		    QWMatrix S(-1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F);
		    QPixmap newp = wpPixmap->xForm( S );
		    bitBlt( wpPixmap, 0, 0, &newp );
		    fliph = !fliph;
		  }
		  ax += w0 - x;
		  x = 0;
		}
		if ( wpMode == SymmetricalMirrored ) {
		  QWMatrix S(1.0F, 0.0F, 0.0F, -1.0F, 0.0F, 0.0F);
		  QPixmap newp = wpPixmap->xForm( S );
		  bitBlt( wpPixmap, 0, 0, &newp );
		  flipv = !flipv;
		  if (fliph) {   /* leftmost image is always non-hflipped */
		    S.setMatrix(-1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F);
		    newp = wpPixmap->xForm( S );
		    bitBlt( wpPixmap, 0, 0, &newp );
		    fliph = !fliph;
		  }
		}
		ay += h0 - y;
		y = 0;
	      }
	    }
	  }
	  break;
	
	case CenterTiled:
	  {
	    int i, j, x, y, w0, h0, ax, ay, w1, h1, offx, offy;

	    bgPixmap->resize(w, h);

	    w0 = wpPixmap->width();  h0 = wpPixmap->height();

	    /* compute anchor pt (top-left coords of top-left-most pic) */
	    ax = (w-w0)/2;  ay = (h-h0)/2;
	    while (ax>0) ax = ax - w0;
	    while (ay>0) ay = ay - h0;

	    for (i=ay; i < (int)h; i+=h0) {
	      for (j=ax; j < (int)w; j+=w0) {
		/* if image goes off tmpPix, only draw subimage */
	
		x = j;  y = i;  w1 = w0;  h1 = h0;  offx = offy = 0;
		if (x<0)           { offx = -x;  w1 -= offx;  x = 0; }
		if (x+w1>w0) { w1 = (w0-x); }

		if (y<0)           { offy = -y;  h1 -= offy;  y = 0; }
		if (y+h1>h0)    { h1 = (h0-y); }
	
		bitBlt( bgPixmap, x, y, wpPixmap, offx, offy );
	      }
	    }

	  }
	  break;
		
	case Centred:
	case CentredMaxpect:
	  {
	    bitBlt( bgPixmap, ( w - wpPixmap->width() ) / 2,
		    ( h - wpPixmap->height() ) / 2, wpPixmap, 0, 0,
		    wpPixmap->width(), wpPixmap->height() );
	  }
	  break;
		
	case Scaled:
	  {
	    float sx = (float)w / wpPixmap->width();
	    float sy = (float)h / wpPixmap->height();
			
	    bgPixmap->resize( w, h );
	    bgPixmap->fill( color1 );
			
	    QWMatrix matrix;
	    matrix.scale( sx, sy );
	    QPixmap newp = wpPixmap->xForm( matrix );
	    bitBlt( bgPixmap, 0, 0, &newp );
	  }
	  break;

	case CentredBrick:
	  {
	    int i, j, k;

	    QPainter paint( bgPixmap );
	    paint.setPen( white );
	    for ( i=k=0; i < (int)w; i+=20,k++ ) {
	      paint.drawLine( 0, i, w, i );
	      for (j=(k&1) * 20 + 10; j< (int)w; j+=40)
		paint.drawLine( j, i, j, i+20 );
	    }

	    bitBlt( bgPixmap, ( w - wpPixmap->width() ) / 2,
		    ( h - wpPixmap->height() ) / 2, wpPixmap, 0, 0,
		    wpPixmap->width(), wpPixmap->height() );
	  }
	  break;

	case CentredWarp:
	  {
	    int i;

	    QPainter paint( bgPixmap );
	    paint.setPen( white );
	    for ( i=0; i < (int)w; i+=8 )
	      paint.drawLine( i, 0, w - i, h );
	    for ( i=0; i < (int)h; i+=8 )
	      paint.drawLine( 0, i, w, h - i );

	    bitBlt( bgPixmap, ( w - wpPixmap->width() ) / 2,
		    ( h - wpPixmap->height() ) / 2, wpPixmap, 0, 0,
		    wpPixmap->width(), wpPixmap->height() );
	  }
	  break;
	}

      delete wpPixmap;
      wpPixmap = 0;
	
      // background switch is deferred in case the user switches
      // again while the background is loading
      startTimer( 0 );
    }
}

void KBackground::cancel()
{
  killTimers();
  if ( bgPixmap )
    delete bgPixmap;
  /* [KDE1 Revival 2026] 删后置空（与 timerEvent / apply 一致）：原实现留下悬垂
   * 指针，下次 cancel()/析构若在 apply() 重赋值之前到来即二次删除；渲染被取消
   * 后也不该再被当作「有未应用的渲染结果」 */
  bgPixmap = 0;
}

void KBackground::timerEvent( QTimerEvent * )
{
  killTimers();

  if ( !bgPixmap )
    return;

  kbg_apply_wallpaper( *bgPixmap );
  setPixmapProperty( bgPixmap );
  delete bgPixmap;
  bgPixmap = 0;
  applied = true;
}

void KBackground::setPixmapProperty( QPixmap * )
{
    /* [KDE1 Revival 2026, 2026-09-04] 属性句柄改引文件级持久 pixmap
     * （kbg_root_pm，见 kbg_apply_wallpaper 注释）——此前引用调用方
     * 临时 pixmap 的句柄，QPixmapCache 回收或 bgPixmap delete 后属性
     * 即指向已释放的 X 像素图（kfm 透明等消费方读到悬垂句柄）。
     * 调用时 kbg_apply_wallpaper 已先行执行，kbg_root_pm 即当前根窗
     * 背景真身；参数保留仅维持 1999 年签名兼容。 */
    /* [KDE1 Revival 2026] 实现并入 kbg_publish_root_pixmap（壁纸落地的统一
     * 发布口，含合成器序号属性）；本函数仅保留 1999 年的调用签名。 */
    kbg_publish_root_pixmap();
}


//----------------------------------------------------------------------------

