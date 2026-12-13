/* See the file ChangeLog for log */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <stddef.h>
#include <dirent.h>
#include <errno.h>
#include <math.h>


#include <qdir.h>
#include <qtimer.h>
#include <qtooltip.h>
#include <qrect.h>
#include <qmsgbox.h>
#include <qclipbrd.h>

#include <kapp.h>
#include <kwm.h>

#include "root.h"
#include "kfmprops.h"
#include "kfmdlg.h"
#include "kfmpaths.h"
#include "kfmexec.h"
#include "utils.h"
#include "config-kfm.h"
#include "kfmw.h"

#include <string.h>

#include <klocale.h>
#include <ksimpleconfig.h>

#define root KRootWidget::getKRootWidget()

KRootWidget* KRootWidget::pKRootWidget = 0L;

KRootWidget::KRootWidget( QWidget *parent, const char *name ) : QWidget( parent, name )
{

    gridwidth  = (oldgridwidth = DEFAULT_GRID_WIDTH);
    gridheight = (oldgridheight = DEFAULT_GRID_HEIGHT);

    KConfig *config = KApplication::getKApplication()->getConfig();

    if ( config )
    {
         config->setGroup("KFM Root Icons");
	 /* [2026-09-07] 默认 1=透明勾边（掩码同光栅化器修复后） */
	 iconstyle = config->readNumEntry( "Style", 1 );
	 showHidden = config->readBoolEntry( "ShowHidden", DEFAULT_SHOW_HIDDEN_ROOT_ICONS );
	 //CT 12Nov1998
	 labelColor = config->readColorEntry( "Foreground", &DEFAULT_ICON_FG );
	 iconBgColor = config->readColorEntry( "Background", &DEFAULT_ICON_BG );

	 if ( labelColor == iconBgColor ) tqDebug("Icon colors identical");
	 //CT

	 config->setGroup( "KFM Misc Defaults" ); // Why in that group ? Used for KRootWidget only...
	 gridwidth = config->readNumEntry( "GridWidth", DEFAULT_GRID_WIDTH );
         gridheight = config->readNumEntry( "GridHeight", DEFAULT_GRID_HEIGHT );
    }

    rootDropZone = new KDNDDropZone( this , DndURL );
    connect( rootDropZone, SIGNAL( dropAction( KDNDDropZone *) ),
	     this, SLOT( slotDropEvent( KDNDDropZone *) ) );
    KApplication::getKApplication()->setRootDropZone( rootDropZone );

    popupMenu = new QPopupMenu();
    connect( popupMenu, SIGNAL( activated( int )),
	     this, SLOT( slotPopupActivated( int )) );

    menuNew = new KNewMenu();

    noUpdate = false;

    pKRootWidget = this;

    desktopDir = "file:" + KFMPaths::DesktopPath();
    if ( desktopDir.right(1) != "/" )
	desktopDir += "/";

    connect( KIOServer::getKIOServer(), SIGNAL( notify( const char *) ),
    	     this, SLOT( slotFilesChanged( const char *) ) );
    connect( KIOServer::getKIOServer(), SIGNAL( mountNotify() ),
	     this, SLOT( update() ) );

    icon_list.setAutoDelete( true );
    layoutList.setAutoDelete( true );

    update();

    /* ┌─ [KDE1 Revival 2026] 登录期图标错位的确定性自愈
     * │  What : 启动 4 秒后再跑一次 update()，按布局文件重申全部图标位置
     * │  Why  : 会话启动是三方竞态（startkde 拉起 kfm/kpanel/kwm 相差
     * │        仅 1-2 秒）——实测同一布局文件在部分登录中图标被挪到
     * │        错误网格（主文件夹漂到第 2 列等，且此后不再自愈，用户
     * │        每次登录都可能看到乱序桌面，手动"刷新桌面"才能复位）。
     * │        竞态窗口内谁动了图标（kwm 对 icon 窗的 manage/装饰处理
     * │        与 kfm 的 Phase2 落位交错）难以根治于单点，改为在
     * │        kwm/kpanel 稳定后统一重申布局——update() 幂等（Phase2
     * │        按 URL 匹配重放布局文件），重复执行无副作用。
     * │  Who  : KRootWidget 构造（即 kfm 桌面初始化）尾部的单次定时器。
     * │  When : kfm 启动后 4 秒，一次性；此后的刷新桌面路径不变。
     * │  Where: kdebase/kfm/root.cpp；实测 2026-09-19（r0/r1 对照）。
     * │  How  : QTimer::singleShot → update()；届时图标窗均已就位，
     * │        Phase1 全部 findIcon 命中、Phase2 逐条按文件复位。
     * └─────────────────────────────────────────────────────────────── */
    QTimer::singleShot( 4000, this, SLOT(update()) );
}

void KRootWidget::setRootGridParameters(int _gridwidth ,int _gridheight)
{
    oldgridwidth  = gridwidth;
    oldgridheight = gridheight;

    // better do some sanity checking ... -- Bernd
    if(_gridwidth < 0  || _gridwidth > DEFAULT_GRID_MAX)
        _gridwidth = DEFAULT_GRID_WIDTH;
    if(_gridheight < 0  || gridheight > DEFAULT_GRID_MAX)
        _gridheight = DEFAULT_GRID_HEIGHT;

    gridwidth     = _gridwidth;
    gridheight    = _gridheight;

    if(gridwidth != oldgridwidth || gridheight != oldgridheight)
        rearrangeIcons();
}

void KRootWidget::setRootIconStyle(int newiconstyle)
{
    if(newiconstyle != iconstyle)
    {
        iconstyle = newiconstyle;
        KRootIcon *icon;
        for ( icon = icon_list.first(); icon != 0L; icon = icon_list.next() )
            icon->update();
    }
}

//CT 12Nov 1998
void KRootWidget::setRootIconColors(QColor &fg, QColor &bg) {
    bool changed = false; 
    if (fg != labelColor) 
    { 
        changed = true;
        labelColor = fg;
    }
    if (bg != iconBgColor) 
    {
        changed = true;
        iconBgColor = bg;
    }
    if (!changed)
        return;
    KRootIcon *icon;
    for ( icon = icon_list.first(); icon != 0L; icon = icon_list.next() )
        icon->update();
}
//CT

void KRootWidget::showHiddenFiles( bool show )
{
    if( show != showHidden ){
        showHidden = show;
        update(); 
    }   
}

/** Reads and applies configuration from config file */
void KRootWidget::configure(KConfig * config) {
    config->setGroup("KFM Root Icons");
    bool show = config->readBoolEntry( "ShowHidden", DEFAULT_SHOW_HIDDEN_ROOT_ICONS );
    showHiddenFiles( show );

    setRootIconStyle( config->readNumEntry( "Style", 1 ) );
    QColor labelColor = config->readColorEntry( "Foreground", &DEFAULT_ICON_FG );
    QColor iconBgColor = config->readColorEntry( "Background", &DEFAULT_ICON_BG );

    setRootIconColors( labelColor, iconBgColor );

    config->setGroup( "KFM Misc Defaults" ); // Why in that group ? Used for KRootWidget only...
    int gridwidth = config->readNumEntry( "GridWidth", DEFAULT_GRID_WIDTH );
    int gridheight = config->readNumEntry( "GridHeight", DEFAULT_GRID_HEIGHT );

    setRootGridParameters(gridwidth, gridheight);
}

bool KRootWidget::isBindingHardcoded( const char *_txt )
{
    if ( strcmp( klocale->getAlias(ID_STRING_CD), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_NEW_VIEW), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_COPY), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_DELETE), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_MOVE_TO_TRASH), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_PASTE), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_OPEN_WITH), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_CUT), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_MOVE), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_PROP), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_LINK), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_OPEN), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_TRASH), _txt ) == 0 )
	return true;
    if ( strcmp( klocale->getAlias(ID_STRING_ADD_TO_BOOMARKS), _txt ) == 0 )
	return true;

    return false;
}

void KRootWidget::slotPopupActivated( int _id )
{
    if ( popupMenu->text( _id ) == 0 )
	return;

    // Text of the menu entry
    QString txt = popupMenu->text( _id );

    // Is this some KFM internal stuff ?
    if ( isBindingHardcoded( txt ) )
	return;

    // Loop over all selected files
    char *s;
    for ( s = popupFiles.first(); s != 0L; s = popupFiles.next() )
    {
	// Run the action 'txt' on every single file
	KMimeBind::runBinding( s, txt );
    }
    unselectAllIcons();
}

void KRootWidget::openPopupMenu( QStrList &_urls, const QPoint &_point )
{
	// please note that this code is strongly related to
	// kfmman.cpp: void KFMManager::openPopupMenu( ... )

  if ( _urls.count() == 0 ){
    unselectAllIcons();
    return;
  }

    char *s;
    for ( s = _urls.first(); s != 0L; s = _urls.next() )
    {
	KURL u( s );
	if ( u.isMalformed() ){
	  unselectAllIcons();
	  return;
	}
    }

    popupMenu->clear();
    // store the mouse position. (Matthias)
    popupMenuPosition = QCursor::pos();

    bool isdir = (KIOServer::isDir( _urls ) == 1);
    bool istrash = KIOServer::isTrash( _urls );

    /* [KDE1 Revival 2026] Trash.kdelnk 图标特判：回收站桌面图标是
     * Type=Application 的 .kdelnk（Exec=kfmclient1 folder %u trash:/），
     * 而 isTrash 只认指向回收站目录的 file: URL——对 .kdelnk 判否，
     * 右键落进普通文件菜单（"清空回收站"永不出现，实测 T09）。
     * 读条目 Exec 含 trash:/ 即视为回收站图标（该文件由 kfmpaths
     * 铺设为默认图标，内容可控）。 */
    if ( !istrash && _urls.count() == 1 ) {
	KURL tu( _urls.first() );
	if ( strcmp( tu.protocol(), "file" ) == 0 && !tu.hasSubProtocol() ) {
	    QString tp = tu.path();
	    if ( tp.right(7) == ".kdelnk" || tp.right(8) == ".desktop" ) {
		KSimpleConfig cfg( tp, true );
		cfg.setGroup( "KDE Desktop Entry" );
		if ( QString( cfg.readEntry( "Exec" ) ).contains( "trash:/" ) )
		    istrash = true;
	    }
	}
    }

    if ( istrash )
    {
	bool isempty = true;
        DIR *dp;
        struct dirent *ep;
	/* [KDE1 Revival 2026] 空置检查改用回收站真实路径：原实现 opendir
	 * (_urls.first()+5) 只在 URL 直指回收站目录时成立，.kdelnk 图标
	 * 路径是文件、opendir 必败（isempty 恒 true，"清空"永可用） */
        dp = opendir( KFMPaths::TrashPath() );
	if ( dp )
	{
	    ep=readdir( dp );
	    ep=readdir( dp );      // ignore '.' and '..' dirent
	    if ( readdir( dp ) == 0L ) // third file is NULL entry -> empty directory
		isempty = false;
	    closedir( dp );
	}

	int id;
	id = popupMenu->insertItem( klocale->getAlias(ID_STRING_OPEN), this,
				    SLOT( slotPopupNewView() ) );
	id = popupMenu->insertItem( klocale->getAlias(ID_STRING_TRASH), this,
				    SLOT( slotPopupEmptyTrash() ) );
	if ( !isempty )
	    popupMenu->setItemEnabled( id, false );
    }
    else if ( isdir )
    {
	int id;
        /* Commented out the open with for directories. David. */
	/* id = popupMenu->insertItem( klocale->getAlias(ID_STRING_OPEN_WITH),
				    this, SLOT( slotPopupOpenWith() ) );
	popupMenu->insertSeparator();
        */

        id = popupMenu->insertItem( klocale->translate("&New"), menuNew );
        popupMenu->insertSeparator();

	id = popupMenu->insertItem( klocale->getAlias(ID_STRING_OPEN), this,
				    SLOT( slotPopupNewView() ) );
	popupMenu->insertSeparator();
	id = popupMenu->insertItem(  klocale->getAlias(ID_STRING_COPY), this,
				    SLOT( slotPopupCopy() ) );
	if ( KIOServer::supports( _urls, KIO_Write ) && KfmView::clipboard->count() != 0 )
	    id = popupMenu->insertItem( klocale->getAlias( ID_STRING_PASTE ),
					this, SLOT( slotPopupPaste() ) );
	id = popupMenu->insertItem(  klocale->getAlias(ID_STRING_MOVE_TO_TRASH),  this,
				    SLOT( slotPopupTrash() ) );
	id = popupMenu->insertItem(  klocale->getAlias(ID_STRING_DELETE),
				     this, SLOT( slotPopupDelete() ) );
    }
    else
    {
	int id;
	id = popupMenu->insertItem( klocale->getAlias(ID_STRING_OPEN_WITH),
				    this, SLOT( slotPopupOpenWith() ) );
	popupMenu->insertSeparator();
	id = popupMenu->insertItem( klocale->getAlias(ID_STRING_COPY), this,
				    SLOT( slotPopupCopy() ) );
	id = popupMenu->insertItem( klocale->getAlias(ID_STRING_MOVE_TO_TRASH),  this,
				    SLOT( slotPopupTrash() ) );
	id = popupMenu->insertItem( klocale->getAlias(ID_STRING_DELETE), this,
				    SLOT( slotPopupDelete() ) );
    }

    popupFiles.copy( _urls );
    menuNew->setPopupFiles( _urls );

    QStrList bindings;
    QStrList bindings2;
    QStrList bindings3;
    QList<QPixmap> pixlist;
    QList<QPixmap> pixlist2;
    QList<QPixmap> pixlist3;

    // Get all bindings matching all files.
    for ( s = _urls.first(); s != 0L; s = _urls.next() )
    {
	// If this is the first file in the list, assume that all bindings are ok
	if ( s == _urls.getFirst() )
	{
	    KMimeType::getBindings( bindings, pixlist, s, isdir );
	}
	// Take only bindings, matching all files.
	else
	{
	    bindings2.clear();
	    pixlist2.clear();
	    KMimeType::getBindings( bindings2, pixlist2, s, isdir );
	    char *b;
	    QPixmap *p = pixlist.first();
	    bindings3.clear();
	    pixlist3.clear();
	    // Look thru all bindings we have so far
	    for ( b = bindings.first(); b != 0L; b = bindings.next() )
	    {
		// Does the binding match this file, too ?
		if ( bindings2.find( b ) != -1 )
		{
		    // Keep these entries
		    bindings3.append( b );
		    pixlist3.append( p );
		}
		p = pixlist.next();
	    }
	    pixlist = pixlist3;
	    bindings = bindings3;
	}
	if( bindings.isEmpty() )
	    break;
    }

    // Add all bindings to the menu
    if ( !bindings.isEmpty() )
    {
	popupMenu->insertSeparator();

	char *str;
	QPixmap *p = pixlist.first();
	for ( str = bindings.first(); str != 0L; str = bindings.next() )
	{
	    if ( p != 0L && !p->isNull() )
		popupMenu->insertItem( *p, str );
	    else
		popupMenu->insertItem( str );
	    p = pixlist.next();
	}
    }

    if ( _urls.count() == 1 )
    {
	popupMenu->insertSeparator();
	popupMenu->insertItem( klocale->getAlias(ID_STRING_PROP),
			       this, SLOT( slotPopupProperties() ) );
    }

    popupMenu->popup( _point );
}

void KRootWidget::openURL( const char *_url )
{
    KFMExec *e = new KFMExec();
    e->openURL( _url );
}

void KRootWidget::moveIcons( QStrList &_urls, QPoint &p )
{
    if ( _urls.first() == 0L )
	return;

    QRect area = getWindowRegion();

    int gx = area.width() / gridwidth;
    int gy = area.height() / gridheight;

    /* [KDE1 Revival 2026] 落点语义重写：图标停在鼠标松开位置。
     * 1999 年原逻辑按"鼠标位移量换算网格增量 + 半格放大取整"平移
     * 图标（保形移动），抓在图标中部时落点恒偏半个图标、四舍五入
     * 方向不一——用户实测"鼠标松开后图标没有停在松开位置"。
     * 改为：以松开点直接换算目标网格（首发图标），其余被拖图标
     * 保持与首发图标的原有相对网格偏移（保形语义保留）。 */
    int base_x = ( p.x() - area.x() ) / gridwidth;
    int base_y = ( p.y() - area.y() ) / gridheight;
    if ( base_x < 0 ) base_x = 0;
    if ( base_y < 0 ) base_y = 0;
    if ( base_x >= gx ) base_x = gx - 1;
    if ( base_y >= gy ) base_y = gy - 1;

    int anchor_x = -1, anchor_y = -1;
    {
	/* [KDE1 Revival 2026] 删除一段遗留的空循环（遍历图标表但循环体为
	 * 空，重写落点逻辑时残留的废代码） */
	KRootIcon *a;
	/* 取第一个被拖图标的原网格作锚（保形基准） */
	char *u0 = _urls.first();
	for ( a = icon_list.first(); a != 0L; a = icon_list.next() ) {
	    if ( strcmp( a->getURL(), u0 ) == 0 ) {
		anchor_x = a->gridX(); anchor_y = a->gridY();
		break;
	    }
	}
    }


      /*
       * The following code
       *
       * - forces the formation of the icons to be kept, that means if you move
       *   three icons in a row you still have three in a row after moving
       *
       * - forces the order of the icons you move to be kept
       *
       * - doesn't allow the user to move icons off the screen
       *
       * I hope this makes it more intuitive to use       -- Stefan Westerfeld
       */

    // first, mark the icons as being moved, so that they do not occupy
    // the space for our move operation, where icons can only be moved
    // to free space (before this, you could never move an icon to the
    // position it was before

    char *s;
    for ( s = _urls.first(); s != 0L; s = _urls.next() )
    {
      KRootIcon* icon = findIcon( s );
      if( icon != 0L )
	icon->startmove();
    }

    // find a free space where the icons can be put
    int deltax, deltay, minscore = 10000000, score, mdx=0, mdy=0;

    for ( deltax = -3; deltax <= 3; deltax++)
    {
        for ( deltay = -3; deltay <= 3; deltay++ )
	{
	    score = deltax*deltax+deltay*deltay;

     	    for ( s = _urls.first(); s != 0L; s = _urls.next() )
	    {
  		KRootIcon* icon = findIcon( s );
          	if (icon)
  		{
  		    // do not let them drop off the screen

             	    int ix = base_x + ( icon->gridX() - anchor_x ) + deltax;
             	    if ((ix < 0) || (ix >= gx)) score += 1000;
	
           	    int iy = base_y + ( icon->gridY() - anchor_y ) + deltay;
           	    if ((iy < 0) || (iy >= gy)) score += 1000;

                    // do not allow them to be put upon other icons
           	    if ( isPlaceUsed(ix,iy) ) score += 1000;
		}
	    }
	    if (score < minscore)
	    {
		minscore = score;
		mdx = deltax;
		mdy = deltay;
	    }
	}
    }

    // if there is no free space, better don't even try to move ;)
    if (minscore >= 1000)
    {
	mdx = 0;
	mdy = 0;
    }

    // now really move them and make them "visible" again for space checking
    for ( s = _urls.first(); s != 0L; s = _urls.next() )
    {
	KRootIcon* icon = findIcon( s );
        if (icon)
	{
            int ix = base_x + ( icon->gridX() - anchor_x ) + mdx;
            int iy = base_y + ( icon->gridY() - anchor_y ) + mdy;

	    icon->setGridX( ix );
	    icon->setGridY( iy );
	    {   /* 宽标签越界钳制，同 update() 处注释 */
		int k1cx = area.x() + gridwidth * ix
		    + ( gridwidth - icon->QWidget::width() ) / 2;
		if ( k1cx < area.x() )
		    k1cx = area.x();
		icon->move( k1cx,
			    area.y() + gridheight * iy
			    + ( gridheight - icon->QWidget::height() ) ); }
	    icon->endmove();
	}
    }

    saveLayout();
    unselectAllIcons();
}

void KRootWidget::selectIcons( QRect &_rect )
{
  KRootIcon *icon;
  for ( icon = icon_list.first(); icon != 0L; icon = icon_list.next() )
    if ( icon->geometry().intersects( _rect ) )
      icon->select( TRUE );
}

void KRootWidget::unselectAllIcons( )
{
  KRootIcon *icon;
  for ( icon = icon_list.first(); icon != 0L; icon = icon_list.next() )
    icon->select( FALSE );
}

void KRootWidget::getSelectedURLs( QStrList &_list )
{
  KRootIcon *icon;
  for ( icon = icon_list.first(); icon != 0L; icon = icon_list.next() )
      if ( icon->isSelected() )
	  _list.append( icon->getURL() );
}

QString KRootWidget::getSelectedURLs()
{
    QStrList list;
    getSelectedURLs( list );

    QString erg( "" );

    bool first = TRUE;
    char *s;
    for ( s = list.first(); s != 0L; s = list.next() )
    {
	if ( !first )
	    erg += "\n";
	erg += s;
	first = FALSE;
    }

    return erg;
}

void KRootWidget::saveLayout()
{
    KRootIcon *icon;

    QString file = kapp->localkdedir();
    file += "/share/apps/kfm/desktop";

    FILE *f = fopen( file.data(), "w" );
    if ( f != 0 )
    {
	for ( icon = icon_list.first(); icon != 0L; icon = icon_list.next() )
	    fprintf( f, "%s;%i;%i\n",icon->getURL(),icon->gridX(),icon->gridY() );
	
	fclose( f );
    }
}

KRootIcon* KRootWidget::findIcon( const char *_url )
{
    KRootIcon *icon;

    for ( icon = icon_list.first(); icon != 0L; icon = icon_list.next() )
    {
	if ( strcmp( icon->getURL(), _url ) == 0 )
	    return icon;
    }

    return 0L;
}

KRootLayout* KRootWidget::findLayout( const char *_url )
{
    KRootLayout *lay;

    for ( lay = layoutList.first(); lay != 0L; lay = layoutList.next() )
    {
	if ( strcmp( lay->getURL(), _url ) == 0 )
	    return lay;
    }
    return 0L;
}

QPoint KRootWidget::findFreePlace()
{
    // Matthias
    // use the window area to layout the icons
    QRect area = getWindowRegion();

    int gx = area.width() / gridwidth;
    int gy = area.height() / gridheight;

    bool ok = false;
    int x = 0, y = 0;
    while ( !ok && x < gx )
    {
	y = 0;
	while ( !ok && y < gy )
	{
	    bool found = false;
	    QListIterator<KRootIcon> it( icon_list );
	    for ( ; it.current(); ++it )
		if ( it.current()->gridX() == x && it.current()->gridY() == y )
		    found = true;
	    // No icon on this place ?
	    if ( !found )
		return QPoint( x, y );
	    y++;
	}
	x++;
    }

    return QPoint( 0, 0 );
}

QPoint KRootWidget::findFreePlace( int x, int y )
{
    // Matthias
    // use the window area to layout the icons
    QRect area = getWindowRegion();

    int gx = area.width() / gridwidth;
    int gy = area.height() / gridheight;

    int offset;
    for ( offset = 1; offset < gx; offset++ )
    {
	int j;
	if ( x - offset >= 0 && x - offset < gx )
	    for ( j = y - offset; j <= y + offset; j++ )
		if ( !isPlaceUsed( x - offset, j ) && j > 0 && j < gy )
		    return QPoint( x - offset, j );
	if ( x + offset >= 0 && x + offset < gx )
	    for ( j = y - offset; j <= y + offset; j++ )
		if ( !isPlaceUsed( x + offset, j ) && j > 0 && j < gy )
		    return QPoint( x + offset, j );
	if ( y - offset >= 0 && y - offset < gy )
	    for ( j = x - offset + 1; j <= x + offset - 1; j++ )
		if ( !isPlaceUsed( j, y - offset ) && j > 0 && j < gx )
		    return QPoint( j, y - offset );
	if ( y + offset >= 0 && y + offset < gy )
	    for ( j = x - offset + 1; j <= x + offset - 1; j++ )
		if ( !isPlaceUsed( j, y + offset ) && j > 0 && j < gx )
		    return QPoint( j, y + offset );
    }

    return QPoint( 0, 0 );
}

bool KRootWidget::isPlaceUsed( int x, int y )
{
    QListIterator<KRootIcon> it( icon_list );
    for ( ; it.current(); ++it )
	if ( it.current()->gridX() == x && it.current()->gridY() == y
		&& !it.current()->isbeingmoved())
	    return true;

    return false;
}

void KRootWidget::rearrangeIcons()
{
  // Call this method after a gridwidth gridheight change
  // The algorithm is O(n^3) rather then the optimal O(n*log(n))
  // but I don't think anyone has a 1000 desktop icons and
  // it's better to be simple so that anyone can easily make
  // modifications.
  // -- Bernd

    QRect area = getWindowRegion();
    
    int my = area.height() / oldgridheight;
    int mx = area.width() / oldgridwidth;

    QList<KRootIcon> new_icon_list;
    new_icon_list.setAutoDelete(false);

    KRootIcon *icon = 0;

    // Create a sorted list of icons. This way the
    // rearrangement keeps the order of the icons somehow.
    int x, y;
    for ( x = 0; x <= mx; x++ )
    {
	for ( y = 0; y <= my; y++ )
	{
	  for (icon_list.first() ; (icon = icon_list.current()) ; icon_list.next() )
	    if ( icon->gridX() == x && icon->gridY() == y )
	    {
	      new_icon_list.append(icon);
	    }
	}
    }

    int ny = area.height() / gridheight;
    int nx = area.width() / gridwidth;

    int k = icon_list.count();

    // Let's check whether we would enter a valid state ...
    // This happens if there is not enough space for all icons.
    if ( ( k / ny ) >= nx )
    {
      // No good ..
      // The new grid dimension would move some icons off the current
      // visible desktop  --- let's recover.

      gridwidth = oldgridwidth;
      gridheight = oldgridheight;

      KConfig *config = KApplication::getKApplication()->getConfig();

      config->setGroup( "KFM Misc Defaults" );	
      config->writeEntry( "GridWidth", gridwidth );
      config->writeEntry( "GridHeight", gridheight );
      QMessageBox::warning( 0, klocale->translate( "Error"),
			    klocale->translate("Cannot execute request.\n"\
			     "New root grid dimensions would move some icons\n"\
			     "off the desktop.") );
      return;
    }

    int i;
    for(icon = new_icon_list.first(),i = 0; icon; icon = new_icon_list.next(),i++)
    {
	y = i % ny;
	x = i / ny;
	
	icon->setGridX( x );
	icon->setGridY( y );
	{   /* 宽标签越界钳制，同 update() 处注释 */
	    int k1cx = area.x() + gridwidth * x +
		( gridwidth - icon->QWidget::width() ) / 2;
	    if ( k1cx < area.x() )
		k1cx = area.x();
	    icon->move( k1cx,
			area.y() + gridheight * y +
			( gridheight - icon->QWidget::height() ) ); }
    }

    saveLayout();
}

void KRootWidget::update()
{
    if ( noUpdate )
	return;

    // Area where we can place icons
    QRect area = getWindowRegion();

    KURL u ( KFMPaths::DesktopPath() ); // KURL::KURL adds a file:

    if ( u.isMalformed() )
    {
	tqWarning("%s", klocale->translate("Internal Error: desktopDir is malformed"));
	return;
    }

    DIR *dp;
    struct dirent *ep;

    dp = opendir( u.path() );

    if ( dp == NULL )
    {
	tqWarning(klocale->translate("ERROR: Could not read desktop directory '%s'"), desktopDir.data());
	exit(1);
    }

    /**
     * Create every icon that is not on the screen but on the file system
     */

    QList<KRootIcon> found_icons;
    found_icons.setAutoDelete( false );
    /* [KDE1 Revival 2026] 图标集合增删标志：update() 仅在集合变化时回写布局（见尾部注释） */
    bool k1_icons_changed = false;

    // go thru all files in ~/Desktop.
    while ( ( ep = readdir( dp ) ) != 0L )
    {
	// We are not interested in '.' and '..'
	if ( strcmp( ep->d_name, "." ) != 0 && strcmp( ep->d_name, ".." ) != 0 )
	{
	    KRootIcon *icon;

	    /* [KDE1 Revival 2026] 不做 encodeURL：图标 URL 保持原始字节串。
	     * 1999 年文件名纯 ASCII，encodeURL 是空操作；XDG 中文桌面目录
	     * （~/桌面）引入后此行把图标 URL 变成 %XX 形态，而 desktopDir、
	     * 布局文件、拖放目录判定全是原始形态——strcmp 处处失配，图标
	     * 拖动被误路由到"复制"分支（真机图标拖不动的主因之一）。
	     * TQt3 setCodecForCStrings=UTF-8 下原始 UTF-8 字节串全程一致。 */
	    QString file = ep->d_name;
	    file.insert(0, desktopDir);

	    icon = findIcon( file.data() );
	    	
	    // This icon is missing on the screen, so we have to create it.
	    if ( icon == 0L )
	    {
              KURL u(file);
              QString tmp = u.filename();
              //ckeck if hidden files shall be shown
              if( tmp.left(1) != "." || showHidden ) 
	      {
		KRootIcon *icon = 0L;
		icon = new KRootIcon( file, -200, -200 );
		
		// Do we have some information about where to locate the new icon ?
		KRootLayout *lay = findLayout( file );
		if ( lay )
		{
		    int x = lay->getX();
		    int y = lay->getY();
		    // is the location already used ?
		    if ( isPlaceUsed( x, y ) )
		    {
			// Find a free place next to this location
			QPoint p = findFreePlace( x, y );
			x = p.x();
			y = p.y();
		    }
		
		    icon->setGridX( x );
		    icon->setGridY( y );
		    {   /* [KDE1 Revival 2026] 宽标签越界钳制：标签宽于网格时居中偏移为负，
	    * 图标会被推出区域左缘（实测 215px 宽钉钉标签算出 x=-63 半个身子
	    * 悬在屏幕外）——偏移为负时贴齐区域左缘 */
	    int k1cx = area.x() + gridwidth * x
		+ ( gridwidth - icon->QWidget::width() ) / 2;
	    if ( k1cx < area.x() )
		k1cx = area.x();
	    icon->move( k1cx,
			area.y() + gridheight * y
			+ ( gridheight - icon->QWidget::height() ) ); }
		    // This information is no longer needed
		    layoutList.remove( lay );
		}
		
		icon_list.append( icon );
		found_icons.append( icon );
		k1_icons_changed = true;
	      }
	    }	
	    else  // Icon is already there
	    {
              KURL u(file);
              QString tmp = u.filename();
	      if( tmp.left(1) != "." || showHidden ) {
		icon->updatePixmap();
		found_icons.append( icon );
              }
	      else 
                //remove hidden files if they just got disabled
		icon_list.removeRef( icon );
	    }
	}
    }
    (void) closedir( dp );

    /**
     * Place icons as described in the config file
     */

    // Find correct places for the icons
    QString file = kapp->localkdedir();
    file += "/share/apps/kfm/desktop";

    FILE *f = fopen( file.data(), "r" );
    if ( f != 0 )
    {
	// Loop over every entry
	char buffer[1024];
	while ( !feof( f ) )
	{
	    buffer[ 0 ] = 0;
	    fgets( buffer, 1024, f );
	    if ( buffer[ 0 ] != 0 )
	    {
		const char *p = buffer;
		char *p2 = (char*)strchr( p, ';' );
		// TQt3 迁移防御：desktop 布局文件的最后一行可能无分号（fwrite 后 fgets
		// 常带回结尾残行），1999 年原代码未判 NULL 直接 *p2++=0 必崩
		if ( p2 == 0 ) break;
		*p2++ = 0;
		QString u = p;
		p = p2;
		p2 = (char*)strchr( p, ';' );
		if ( p2 == 0 ) break;
		*p2++ = 0;
		int x = atoi( p );
		p = p2;
		int y = atoi( p );

		// Do we have such an icon
		KRootIcon* icon = findIcon( u );
		if ( icon )
		{
		    icon->setGridX( x );
		    icon->setGridY( y );
		    {   /* [KDE1 Revival 2026] 宽标签越界钳制：标签宽于网格时居中偏移为负，
	    * 图标会被推出区域左缘（实测 215px 宽钉钉标签算出 x=-63 半个身子
	    * 悬在屏幕外）——偏移为负时贴齐区域左缘 */
	    int k1cx = area.x() + gridwidth * x
		+ ( gridwidth - icon->QWidget::width() ) / 2;
	    if ( k1cx < area.x() )
		k1cx = area.x();
	    icon->move( k1cx,
			area.y() + gridheight * y
			+ ( gridheight - icon->QWidget::height() ) ); }
		}
	    }
	}
	fclose( f );
    }

    /* [KDE1 Revival 2026] 坏布局指纹自愈（5W1H）
     * ┌─ What : 图标数超过一列容量却全部 gridX 相同 → 判定为坏区域
     * │        时代固化的退化布局，调用 rearrangeIcons() 按当前网格
     * │        容量列优先重排（装满一列自动换列）。
     * │ Why  : 真机分辨率变化后 kpanel 写出坏工作区域，update() 曾把
     * │        全部图标挤进第 0 列并经 saveLayout 固化到布局文件；区域
     * │        钳制修复后布局文件里的坏坐标依然存在——不清理则每次
     * │        刷新都恢复成"挤成一列"（用户真机实测症状）。合法布局
     * │        不可能"同列数量 > 一列容量"（列优先装箱会自动换列），
     * │        故该指纹误报率为零。
     * │ Who  : KRootWidget::update() 每次刷新桌面时的布局读取结果。
     * │ When : 布局文件读取循环结束后、图标增删处理之前，一次性执行。
     * │ Where: kdebase/kfm/root.cpp update() 中段。
     * │ How  : 统计 gridX 相同的图标数（按第 0 列统计，与坏区域时代
     * │        findFreePlace 从 (0,0) 起找位的产物吻合）；gy=区域高可
     * │        容行数；同列数 > gy 且区域可容 ≥2 列（gx≥2）即重排。
     * └─────────────────────────────────────────────────────────────── */
    {
	int gy_capacity = area.height() / gridheight;
	int gx_capacity = area.width() / gridwidth;
	int col0 = 0;
	KRootIcon *scan;
	for ( scan = icon_list.first(); scan != 0L; scan = icon_list.next() )
	    if ( scan->gridX() == 0 )
		col0++;
	if ( gx_capacity >= 2 && col0 > gy_capacity ) {
	    tqWarning( "KRootWidget: 检测到退化布局（%d 个图标挤在首列，"
		       "单列容量 %d），按当前网格重排", col0, gy_capacity );
	    rearrangeIcons();
	}
    }

    /**
     * Delete all icons on the screen that appear not in the file system.
     */

    QList<KRootIcon> remove_list;
    KRootIcon *icon;
    for ( icon = icon_list.first(); icon != 0L; icon = icon_list.next() )
	if ( found_icons.findRef( icon ) == -1 )
	    remove_list.append( icon );

    for ( icon = remove_list.first(); icon != 0L; icon = remove_list.next() ) {
	icon_list.remove( icon );
	k1_icons_changed = true;
    }

    /**
     * Correct the position of all icons which are not on the visible part of the screen.
     */

    // Find every icon that is not on the screen.
    for ( icon = icon_list.first(); icon != 0L; icon = icon_list.next() )
    {
	// Is the icon misplaced ?
	if ( icon->gridX() == -1 || icon->gridY() == -1 || icon->gridX() * gridwidth + icon->QWidget::width() > area.width() ||
	     icon->gridY() * gridheight + icon->QWidget::height() > area.height() )
	{
	    QPoint p = findFreePlace();
	    icon->setGridX( p.x() );
	    icon->setGridY( p.y() );
	    {   /* 宽标签越界钳制，同 update() 处注释 */
		int k1cx = area.x() + gridwidth * p.x()
		    + ( gridwidth - icon->QWidget::width() ) / 2;
		if ( k1cx < area.x() )
		    k1cx = area.x();
		icon->move( k1cx,
			    area.y() + gridheight * p.y()
			    + ( gridheight - icon->QWidget::height() ) ); }
	}
    }

    /* [KDE1 Revival 2026] update() 不再无条件回写布局文件（错位固化毒源根治）：
     * 原 saveLayout() 把本次 update 读入/换算后的内存位置立即写盘——启动
     * 竞态期间任何一次被扰动的几何（图标被 kwm/kpanel 装框挪动、区域未就绪
     * 的换算错位）都会被固化为"用户的布局"，下次登录忠实复现错位，且
     * 4 秒布局重申也会把错位再次写盘。现在仅当桌面图标集合发生变化
     * （新增/删除图标）时才保存（新图标需要落位记录）；纯位置换算不落盘。
     * 用户显式动作（拖动/排列/属性更名）仍各自保存。 */
    if ( k1_icons_changed )
	saveLayout();
}

void KRootWidget::slotDropEvent( KDNDDropZone *_zone )
{
    // check if dropped data is an URL
    if ( _zone->getDataType() != DndURL )
    {
      QMessageBox::warning( 0, klocale->translate( "KFM Error" ),
			    klocale->translate("ERROR: You may only drop URLs") );
      return;
    }

    dropZone = _zone;
    dropFileX = _zone->getMouseX();
    dropFileY = _zone->getMouseY();

    popupMenu->clear();

    QStrList & list = _zone->getURLList();
    char *s = list.first();
    KURL u( s );
    if ( !u.isMalformed() )
    {
	// Did we just move root icons ?
	/* [KDE1 Revival 2026] 编码源兜底：拖放数据可能来自仍走 encodeURL
	 * 的路径（kfm 视图等），其目录段是 %XX 形态；先解码再与 RAW 的
	 * desktopDir 比较，中文目录下的"移动 vs 复制"路由不再误判 */
	QString k1_dropdir = u.directoryURL();
	KURL::decodeURL( k1_dropdir );
	if ( strcmp( k1_dropdir.data(), desktopDir.data() ) == 0 )
	{
	    QPoint p( _zone->getMouseX(), _zone->getMouseY() );
	    moveIcons( list, p );
	    return;
	}
    }

    bool nested = false;
    // Test wether the destination includes the source
    QString url( KIOServer::canonicalURL( KFMPaths::DesktopPath() ) );
    for ( s = list.first(); s != 0L; s = list.next() )
    {
	if ( !KIOServer::testDirInclusion( s, url ) )
	    nested = true;
    }
    // -- sven: only copy from "file:/tmp/kmail*" start ---
    {
      char *s;
      bool attachment = false;
      for ( s = _zone->getURLList().first(); s != 0L; s = _zone->getURLList().next() )
	if (strstr (s, "file:/") != 0 && strstr(s, "tmp/kmail") != 0 )
	  attachment = true;
      if (attachment)
      {
	if (KIOServer::supports( desktopDir.data(), KIO_Write ) && !nested )
	{
	  popupMenu->insertItem( klocale->getAlias( ID_STRING_COPY ),
				 this, SLOT( slotDropCopy() ) );
	  popupMenu->popup( QPoint( dropFileX, dropFileY ) );
	}
	else
	  tqWarning("%s", klocale->translate("ERROR: Can not accept drop"));
	return;
      }
    }
    // -- sven: only copy from "file:/tmp/kmail*" end ---
    int id = 1;
    // Ask wether we can read from the dropped URL.
    if ( KIOServer::supports( _zone->getURLList(), KIO_Read ) &&
	 KIOServer::supports( desktopDir.data(), KIO_Write ) && !nested )
	id = popupMenu->insertItem( klocale->getAlias( ID_STRING_COPY ), this, SLOT( slotDropCopy() ) );
    // Ask wether we can read from the URL and delete it afterwards
    if ( KIOServer::supports( _zone->getURLList(), KIO_Read ) &&
	 KIOServer::supports( _zone->getURLList(), KIO_Delete ) &&
	 KIOServer::supports( desktopDir.data(), KIO_Write ) && !nested )
	id = popupMenu->insertItem( klocale->getAlias( ID_STRING_MOVE ), this, SLOT( slotDropMove() ) );
    // We can link everything on the local file system
    if ( KIOServer::supports( desktopDir.data(), KIO_Link ) )
	id = popupMenu->insertItem( klocale->getAlias( ID_STRING_LINK ), this, SLOT( slotDropLink() ) );
    if ( id == -1 )
    {
        tqWarning("%s", klocale->translate("ERROR: Can not accept drop"));
	return;
    }

    popupMenu->popup( QPoint( dropFileX, dropFileY ) );
}

void KRootWidget::slotDropCopy()
{
    // Calculate grid position for files
    QRect area = getWindowRegion();
    int x = ( dropFileX - area.x() ) / gridwidth;
    int y = ( dropFileY - area.y() ) / gridheight;

    // Create a job
    KIOJob * job = new KIOJob();

    // Create layout hints. This way we know later, where to place the icons
    // for the files we want to copy now.
    char *s;
    for ( s = dropZone->getURLList().first(); s != 0L; s = dropZone->getURLList().next() )
    {
	QString tmp = KIOServer::getDestNameForCopy( s );
        KURL::encodeURL(tmp);
        tmp.insert(0, desktopDir);
	layoutList.append( new KRootLayout( tmp, x, y ) );
    }

    job->copy( dropZone->getURLList(), desktopDir.data() );
}

void KRootWidget::slotDropMove()
{
    // Calculate grid position for files
    QRect area = getWindowRegion();
    int x = ( dropFileX - area.x() ) / gridwidth;
    int y = ( dropFileY - area.y() ) / gridheight;

    // Create a job
    KIOJob * job = new KIOJob();

    // Create layout hints. This way we know later, where to place the icons
    // for the files we want to copy now.
    char *s;
    for ( s = dropZone->getURLList().first(); s != 0L; s = dropZone->getURLList().next() )
    {
	QString tmp = KIOServer::getDestNameForCopy( s );
        KURL::encodeURL(tmp);
        tmp.insert(0, desktopDir);
	layoutList.append( new KRootLayout( tmp, x, y ) );
    }

    job->move( dropZone->getURLList(), desktopDir.data() );
}

void KRootWidget::slotDropLink()
{
    // Calculate grid position for files
    QRect area = getWindowRegion();
    int x = ( dropFileX - area.x() ) / gridwidth;
    int y = ( dropFileY - area.y() ) / gridheight;

    // Create a job
    KIOJob * job = new KIOJob();

    // Create layout hints. This way we know later, where to place the icons
    // for the files we want to copy now.
    char *s;
    for ( s = dropZone->getURLList().first(); s != 0L; s = dropZone->getURLList().next() )
    {
	QString tmp = KIOServer::getDestNameForLink( s );
        KURL::encodeURL(tmp);
        tmp.insert(0, desktopDir);
	layoutList.append( new KRootLayout( tmp, x, y ) );
    }

    job->link( dropZone->getURLList(), desktopDir.data() );
    unselectAllIcons();
}

void KRootWidget::slotFilesChanged( const char *_url )
{
    QString tmp = _url;
    if ( tmp.right(1) != "/" )
	tmp += "/";

    if ( tmp == desktopDir )
    {
	update();
	return;
    }

    // Calculate the path of the trash bin
    QString d = KFMPaths::TrashPath();

    KURL u( _url );
    if ( u.isMalformed() )
	return;

     QString path = u.path();
     if ( path.right(1) != "/" )
     	 path += "/";
    // Update the icon for the trash bin ?
    if ( strcmp( u.protocol(), "file" ) == 0L &&
	 KFMPaths::TrashPath() == path )
    {
	KRootIcon *icon;
	// Find the icon representing the trash bin
	for ( icon = icon_list.first(); icon != 0L; icon = icon_list.next() )
	{
	    path = icon->getURL();
	    if ( path.right(1) != "/" )
		path += "/";
	    QString path2 = QString("file:") + KFMPaths::TrashPath();
	    if ( path2 == path )
		icon->updatePixmap();
	}
    }
}

void KRootWidget::slotPopupOpenWith()
{
    OpenWithDlg l( klocale->translate("Open With:"), "", this, true );
    if ( l.exec() )
    {
      KMimeBind *bind = l.mimeBind();
      if ( bind )
      {
	const char *s;
	for( s = popupFiles.first(); s != 0L; s = popupFiles.next() )
	  bind->runBinding( s );
	unselectAllIcons();
	return;
      }

      QString pattern = l.getText();
      if ( pattern.length() == 0 ) {
	unselectAllIcons();
	return;
      }
    }
    else{
	unselectAllIcons();
	return;
    }

    QString cmd;
    cmd = l.getText();
    cmd += " ";

    QString tmp;

    char *s;
    for ( s = popupFiles.first(); s != 0L; s = popupFiles.next() )
    {
	cmd += "\"";
	/* [KDE1 Revival 2026] 修复 1999 原生 bug：循环变量 s 从未使用，
	 * "打开方式"对多选文件的每一个都引用 popupFiles.first()——第一个
	 * 文件被引用 N 次、其余文件全部丢失 */
	KURL file = s;
	if ( strcmp( file.protocol(), "file" ) == 0L )
	{
	    tmp = KIOServer::shellQuote( file.path() );
	    cmd += tmp.data();
	}
	else
	{
	    tmp = KIOServer::shellQuote( file.url().data() );
	    cmd += tmp.data();
	}
	cmd += "\" ";
    }

    KMimeBind::runCmd( cmd.data() );
    unselectAllIcons();
}

void KRootWidget::slotPopupProperties()
{
    if ( popupFiles.count() != 1 )
    {
	tqWarning("%s", klocale->translate("ERROR: Can not open properties for multiple files") );
	return;
    }

    Properties *p = new Properties( popupFiles.first() );
    connect( p, SIGNAL( propertiesChanged( const char *, const char * ) ), this,
	     SLOT( slotPropertiesChanged( const char *, const char* ) ) );

    connect( p, SIGNAL( propertiesCancel() ), this,
	     SLOT( slotPropertiesCancel() ) );

    saveLayout();
}

void KRootWidget::slotPropertiesCancel(){

    unselectAllIcons();
}

void KRootWidget::slotPropertiesChanged( const char *_url, const char *_new_name )
{
    unselectAllIcons();
    // Check for renamings.
    if ( _new_name != 0L )
    {
	KRootIcon *icon = findIcon( _url );
	if ( icon == 0L )
	  return;
	
	icon->rename( _new_name );
	saveLayout();
    }
}

void KRootWidget::slotPopupPaste()
{
    if ( popupFiles.count() != 1 )
    {
        QMessageBox::warning( (QWidget*)0, klocale->translate("KFM Error"),
                              klocale->translate("Can not paste into multiple directories") );
        return;
    }

    // Check wether we drop a directory on itself or one of its children
    int nested = 0;
    char *s;
    for ( s = KfmView::clipboard->first(); s != 0L; s = KfmView::clipboard->next() )
    {
        int j;
        if ( ( j = testNestedURLs( s, popupFiles.first() ) ) )
            if ( j == -1 || ( j > nested && nested != -1 ) )
                nested = j;
    }

    if ( nested == -1 )
    {
        QMessageBox::warning( (QWidget*)0, klocale->translate( "KFM Error" ),
                              klocale->translate("ERROR: Malformed URL") );
        return;
    }
    if ( nested == 2 )
    {
        QMessageBox::warning( (QWidget*)0, klocale->translate( "KFM Error" ),
                              klocale->translate("ERROR: You dropped a URL over itself") );
        return;
    }
    if ( nested == 1 )
    {
        QMessageBox::warning( (QWidget*)0, klocale->translate( "KFM Error" ),
                              klocale->translate("ERROR: You dropped a directory over one of its children") );
        return;
    }

    KIOJob * job = new KIOJob;
    job->copy( (*KfmView::clipboard), popupFiles.first() );
}

void KRootWidget::slotPopupCopy()
{
    KfmView::clipboard->clear();
    char *s;
    for ( s = popupFiles.first(); s != 0L; s = popupFiles.next() )
	KfmView::clipboard->append( s );
    QApplication::clipboard()->setText(popupFiles.first()); // first URL in the system clipboard 
}

void KRootWidget::slotPopupTrash()
{
    KIOJob * job = new KIOJob;

    QString dest = "file:" + KFMPaths::TrashPath();
    job->setOverWriteExistingFiles( true );
    job->move( popupFiles, dest );

}

void KRootWidget::slotPopupDelete()
{
    KIOJob * job = new KIOJob;

    bool ok = !QMessageBox::warning( 0, klocale->translate("KFM Warning"),
				  klocale->translate("Do you really want to delete the selected file(s)?\n\nThere is no way to restore them."),
				  klocale->translate("Yes"),
				  klocale->translate("No") );

    if ( ok )
	job->del( popupFiles );

}

void KRootWidget::slotPopupNewView()
{
    char *s;
    for ( s = popupFiles.first(); s != 0L; s = popupFiles.next() )
    {
	KfmGui *m = new KfmGui( 0L, 0L, s );
	m->show();
    }
    unselectAllIcons();
}

void KRootWidget::slotPopupEmptyTrash()
{
    QString d = KFMPaths::TrashPath();
    QStrList trash;

    DIR *dp;
    struct dirent *ep;
    unselectAllIcons();

    dp = opendir( d );
    if ( dp )
    {
	while ( ( ep = readdir( dp ) ) != 0L )
	{
	    if ( strcmp( ep->d_name, "." ) != 0L && strcmp( ep->d_name, ".." ) != 0L && strcmp( ep->d_name, ".directory" ) != 0L )
	    {
		QString trashFile( ep->d_name );
		trashFile.prepend (d);
		KURL::encodeURL ( trashFile );    // make proper URL (Hen)
		trashFile.prepend ("file:");
		trash.append( trashFile.data() );
	    }
	}
	closedir( dp );
    }
    else
    {
	QMessageBox::warning( 0, klocale->translate( "KFM Error"),
			      klocale->translate( "Could not access Trash Bin") );
	return;
    }

    KIOJob * job = new KIOJob;
    job->del( trash );
}

QRect KRootWidget::getWindowRegion()
{
    QRect area = KWM::getWindowRegion(KWM::currentDesktop());

    /* [KDE1 Revival 2026] 工作区域坏值防御（5W1H）
     * ┌─ What : 区域宽/高不足四个网格格（或为负）时弃用，回退全屏几何。
     * │ Why  : 工作区属性由 kpanel 经 1999 年 doGeometry 公式写入，其中
     * │        混用 desktop() 过期缓存与面板参考几何——真机热改分辨率
     * │        （VirtualBox 自适应客户机尺寸）后可写出极小/负值区域
     * │        （底座启用 XRandr 后缓存会更新，但工作区要等面板重启才重算，防御照留）。
     * │        update()/findFreePlace() 按坏区域排图标：全部图标被判
     * │        "越界"而挤进一列甚至叠于 (0,0)，且 saveLayout 立即把坏
     * │        布局写盘固化（用户真机"刷新桌面后图标挤在一起"实测）。
     * │ Who  : 本项目所有桌面图标布局路径（update/rearrange/move）。
     * │ When : 每次取工作区域时；只挡坏值，正常区域零影响。
     * │ Where: KRootWidget::getWindowRegion()，kdebase/kfm/root.cpp。
     * │ How  : 宽或高 < 4*gridwidth 即视为损坏（正常工作区至少容纳
     * │        多列图标）；回退值用 QApplication::desktop() 的几何——
     * │        底座启用 XRandr 后它随分辨率更新，即便没更新也是启动时的
     * │        合法整屏尺寸，绝不至于把图标压进一格。
     * └─────────────────────────────────────────────────────────────── */
    if ( area.width() < 4 * gridwidth || area.height() < 4 * gridheight ) {
	tqWarning( "KRootWidget: 工作区域 %d x %d 异常，回退全屏几何排布图标",
		   area.width(), area.height() );
	area = QApplication::desktop()->geometry();
    }

    // check for mac menubar (ettrich)
    KConfig config;
    config.setGroup("KDE");
    if (config.readEntry("macStyle") == "on")
        area.setTop(area.top() + 30);
    return area;
}

/*********************************************************************
 *
 * KRootIcon
 *
 *********************************************************************/

QPixmap *KRootIcon::link_pixmap = 0;
QPixmap *KRootIcon::ro_pixmap = 0;

KRootIcon::KRootIcon( const char *_url, int _x, int _y ) :
    KDNDWidget( 0L, 0L, WStyle_Customize | WStyle_NoBorder )
{
    grid_x = -1;
    grid_y = -1;

    beingmoved = false;
    bSelected = FALSE;

    popupMenu = new QPopupMenu();

    url = _url;

    KMimeType *typ = KMimeType::getMagicMimeType( url );
    pixmap = typ->getPixmap( url );
    init();
    initToolTip();
    dropZone = new KDNDDropZone( this , DndURL);
    connect( dropZone, SIGNAL( dropAction( KDNDDropZone *) ), this, SLOT( slotDropEvent( KDNDDropZone *) ) );

    // connect( drop_zone, SIGNAL( dropEnter( KDNDDropZone *) ), this, SLOT( slotDropEnterEvent( KDNDDropZone *) ) );
    // connect( drop_zone, SIGNAL( dropLeave( KDNDDropZone *) ), this, SLOT( slotDropLeaveEvent( KDNDDropZone *) ) );


    // Matthias
    // keep root icons lowered
    // ┌─ [KDE1 Revival 2026] 装饰属性写入时机与取值的迁移修正
    // │  What : 把 KWM 装饰属性（desktopIcon|noFocus）的写入移到 show() 之前
    // │  Why  : ①时机——Qt1 的 show() 是惰性 map（真正映射发生在事件循环），
    // │        原"show() 后写属性"实际执行成"先写属性后 map"，kwm manage()
    // │        总能读到 desktopIcon；TQt3 的 show() 同步映射，写入被 MapRequest
    // │        反超，kwm 读到默认值 normalDecoration → 图标窗口被当普通窗口
    // │        通知给任务栏（kpanel 列出 "kfm <2>…<9>" 假条目）。
    // │        ②取值——补 noFocus 位：kwm 对含 noFocus 的窗口置
    // │        hidden_for_modules 并主动向模块发 WIN_REMOVE（manager.C 装饰
    // │        变更路径；kwm.h 文档明示 kpager 即此用法）。活体实验验证：
    // │        写 1280 后任务栏条目应声消失，纯 1024 则不消失。
    // │  How  : winId() 触发窗口创建（不映射）→ 属性就位 → show()
    KWM::setDecoration(winId(), KWM::desktopIcon | KWM::noFocus);

    setGeometry( _x - pixmapXOffset, _y, width, height );
    show();
    lower();

    connect( kapp, SIGNAL( kdisplayFontChanged() ), this, SLOT( slotFontChanged() ) );

    if ( !link_pixmap || !ro_pixmap )
    {
	KIconLoader il;
	link_pixmap = new QPixmap;
	*link_pixmap = il.loadApplicationIcon( "link.xpm" );
	ro_pixmap = new QPixmap;
	*ro_pixmap = il.loadApplicationIcon( "readonly.xpm" );
    }
}

void KRootIcon::initToolTip()
{
    // Does not work due to a Qt bug.
    KMimeType *typ = KMimeType::getMagicMimeType( url.data() );
    QString com = typ->getComment( url.data() );

    if ( !com.isEmpty() )
	QToolTip::add( this, com.data() );
}

void KRootIcon::initFilename()
{
    // first calculate the default
    file = url.mid( url.findRev( "/" ) + 1, url.length() );
    if ( file.find( ".kdelnk" ) == ((int)file.length()) - 7 )
	file = file.left( file.length() - 7 );
    else if ( file.find( ".desktop" ) == ((int)file.length()) - 8 )
	file = file.left( file.length() - 8 );
    KURL::decodeURL( file );
    // This changes "%2f" to "/"
    // Just for a nicer display
    decodeFileName( file );

    // the following code is taken out of kbind.cpp, where nearly
    // the same is run before this.
    // I didn't want to introduce new member functions, so it exists
    // twice
    QString decoded = url;

    QString n = decoded.data() + 5;

    // ┌─ [KDE1 Revival 2026] .kdelnk 桌面图标的本地化显示名
    // │  What : 对 .kdelnk 文件图标读取其 [KDE Desktop Entry] 的 Name
    // │        （KConfig 自动按 KLocale::language() 匹配 Name[zh_CN.UTF-8]
    // │        等语言键，回落无语言后缀的 Name，再回落文件名）
    // │  Why  : 1999 年原逻辑只对「目录」图标读 .directory 的 Name，
    // │        .kdelnk 文件图标一律显示文件名——全面中文化后
    // │        Home/Trash/Templates 等系统图标的 Name[zh_CN] 无法生效
    // │  When : 每个桌面图标构造时（initFilename）
    // │  How  : 只读 KSimpleConfig 打开 .kdelnk → readEntry("Name", 文件名)
    // └──────────────────────────────────────────────────────────────────┘
    /* [KDE1 Revival 2026] .kdelnk 与现代 .desktop 双格式：后缀两种都认，
     * 组先按 1999 的 [KDE Desktop Entry] 读，键空则切 [Desktop Entry]
     *（钉钉 com.alibabainc.dingtalk.desktop 等现代条目由此显示
     * Name=钉钉 而非原始文件名；与 kbind.cpp openKConfig 同配方） */
    if ( n.right( 7 ) == ".kdelnk" || n.right( 8 ) == ".desktop" )
    {
      QFile f( n );
      if ( f.open( IO_ReadOnly ) )
      {
        f.close();
        KSimpleConfig sc( n, true );	/* 只读，避免 KConfig 写回副作用 */
        sc.setGroup( "KDE Desktop Entry" );
        if ( sc.readEntry( "Name" ).isNull() )
	    sc.setGroup( "Desktop Entry" );
        file = sc.readEntry( "Name", file );
        return;
      }
    }

    QDir dir(n); // no static method available
    if (dir.exists()) // a directoy
    {	
      n += "/.directory";

      QFile f( n );
      if ( !f.open( IO_ReadOnly ) )
	return;
      f.close();

      KConfig sc(n);
      sc.setGroup("KDE Desktop Entry");
      file = sc.readEntry("Name", file);
    }
}

void KRootIcon::init()
{
    initFilename();
    QPainter p;
    p.begin( this );

    // Select font
    bIsLink = FALSE;
    QFont myfont( font() );
    KURL u( url );
    if ( !u.isMalformed() && strcmp( u.protocol(), "file" ) == 0 && !u.hasSubProtocol() )
    {
      struct stat lbuff;
      lstat( u.path(), &lbuff );
      if ( S_ISLNK( lbuff.st_mode ) )
      {
	myfont.setItalic( TRUE );
	p.setFont( myfont );
	bIsLink = TRUE;
      }
    }

    // To avoid killing performance, assume that the supported charset of the
    // font doesn't change (usually holds true).
    static KCharsetConverter *converter = new KCharsetConverter(klocale->charset());
    const KCharsetConversionResult conversion = converter->convert(file);
    myfont = conversion.font(myfont);
    p.setFont(myfont);

    int ascent = p.fontMetrics().ascent();
    int descent = p.fontMetrics().descent();
    int width = p.fontMetrics().width( conversion );

    int w = width;
    if ( pixmap->width() > w )
    {
	w = pixmap->width() + 8;
	textXOffset = ( w - width ) / 2;
	pixmapXOffset = 4;
    }
    else
    {
	w += 8;
	textXOffset = 4;
	pixmapXOffset = ( w - pixmap->width() ) / 2;
    }

    pixmapYOffset = 2;
    textYOffset = pixmap->height() + 5 + ascent + 2;

    p.end();

    mask.resize( w, pixmap->height() + 5 + ascent + descent + 4 );
    mask.fill( color0 );
    QPainter p2;
    p2.begin( &mask );

    p2.setFont( myfont );

    if ( root->iconStyle() == 1 && !bSelected ) {
	/* [KDE1 Revival 2026, 2026-09-07] 透明标签掩码与绘制同光栅化器
	 *（首字笔划裁剪根治）
	 * ┌─ What : 标签掩码改为"Xft 像素图渲染 9 向文字 → 亮度阈值化
	 * │        → QBitmap"，掩码像素与 paintEvent 实际绘制逐点对齐。
	 * │  Why  : 此前掩码直接向 1bpp 位图 drawText——Qt3 对位图走非
	 * │        Xft 光栅化路径，CJK 字形的原点/侧轴承与屏幕上的 Xft
	 * │        抗锯齿绘制不一致，首字左侧笔划被形状掩码裁掉（真机
	 * │        "主"字左半不显示）。现代工具包（KDE3 kdesktop 单图标
	 * │        视图控件、xfdesktop 单表面 pango）不做逐字形掩码，
	 * │        以 alpha 通道保证形状与绘制对齐；本项目保留 KDE1 逐
	 * │        图标异形窗架构，等价物即"同一 Xft 光栅化 + 阈值化"。
	 * │  Who  : KRootIcon::init()（全部 Style=1 透明标签图标）
	 * │  When : 每个图标构造/图标变更时
	 * │  Where: kdebase/kfm/root.cpp
	 * │  How  : 伪代码：
	 * │          1. 建与标签区同尺寸的 QPixmap，黑底
	 * │          2. 以 paintEvent 同款字体、同款 9 向偏移画白字
	 * │            （含描边偏移并集，即掩码应有的覆盖范围）
	 * │          3. convertToImage 后逐像素阈值（亮度>127 置 1）
	 * │            生成 QBitmap，替换 p2 直接敲字的掩码
	 * └────────────────────────────────────────────────────────────── */
	QPixmap k1lab( w, mask.height() );
	k1lab.fill( black );
	QPainter k1lp;
	k1lp.begin( &k1lab );
	k1lp.setFont( myfont );
	k1lp.setPen( white );
	/* 与 paintEvent 完全同款绘制：经 (const char*) 取 QString 再画
	 * ——KCharsetConversionResult 对象版 drawText 是另一条绘制路径
	 * （按 charset 分段换字体），首段 CJK 左半笔划会被裁掉（真机
	 * "主"字左半不显示的根因）；QString 版路径完好（Style=0 完整
	 * 显示即其证）。掩码与绘制必须同路径同光栅化，对齐才有意义。 */
	QString k1txt( (const char*)conversion );
	for ( int k1dx = -1; k1dx <= 1; k1dx++ )
	    for ( int k1dy = -1; k1dy <= 1; k1dy++ )
		k1lp.drawText( textXOffset + k1dx, textYOffset + k1dy,
			       k1txt );
	k1lp.end();
	TQImage k1img = k1lab.convertToImage();
	QBitmap k1bm( w, mask.height() );
	TQImage k1mi = k1bm.convertToImage(); /* 目标 1bpp 模板 */
	for ( int k1y = 0; k1y < k1img.height(); k1y++ )
	    for ( int k1x = 0; k1x < k1img.width(); k1x++ )
		k1mi.setPixel( k1x, k1y,
			       ( tqGray( k1img.pixel( k1x, k1y ) ) > 127 )
			       ? 1 : 0 );
	k1bm.convertFromImage( k1mi );
	bitBlt( &mask, 0, 0, &k1bm );
	/* p2 不 end：掩码的图标位图部分（下方 pixmap->mask() 组合）
	 * 仍由 p2 完成 */
    }
    else
      p2.fillRect( textXOffset-1, textYOffset-ascent-1, width+2, ascent+descent+2, color1 );

    if ( pixmap->mask() == 0L )
	p2.fillRect( pixmapXOffset, pixmapYOffset, pixmap->width(), pixmap->height(), color1 );
    else
	p2.drawPixmap( pixmapXOffset, pixmapYOffset, *pixmap->mask() );

    if ( bIsLink && link_pixmap && link_pixmap->mask() != 0 )
    {
	p2.setRasterOp( OrROP );
	p2.drawPixmap( pixmapXOffset, pixmapYOffset, *link_pixmap->mask() );
    }

    p2.end();

    // ┌─ [KDE1 Revival 2026] 图标窗口背景改 NoBackground（遮挡后变黑根治）
    // │  What : 桌面图标窗口不再以颜色作 X 背景像素（原 setBackgroundColor，
    // │        默认值是 config-kfm.h 的 DEFAULT_ICON_BG=black），改为
    // │        NoBackground——服务端对暴露区不做任何预填充
    // │  Why  : 图标窗是 XShape 异形窗（形状=图标位图掩码∪文字像素）。
    // │        弹窗/窗口划过后服务端按窗口背景像素填充暴露区再发 Expose，
    // │        kfm 若因任何原因（进程忙/事件延迟）未即时重绘，暴露区就以
    // │        黑色背景像素形态滞留——即"图标变黑"报障（X.Org 明示暴露
    // │        重绘责任在客户端，背景像素只是临时衬底）。paintEvent 本就
    // │        完整重绘形状内全部可见内容（bitBlt 图标+fillRect 文字带+
    // │        drawText），无需服务端衬底
    // │  Who  : kfm 桌面全部 KRootIcon（Style=1 透明标签与 Style=0 通用）
    // │  When : init() 计算完形状掩码后（与原 setBackgroundColor 同位置）
    // │  Where: kdebase/kfm/root.cpp
    // └───────────────────────────────────────────────────────────────────
    setBackgroundMode( NoBackground );

    this->width = w;
    this->height = pixmap->height() + 5 + ascent + descent + 4;
}

void KRootIcon::slotDropEvent( KDNDDropZone *_zone )
{	
    QPoint p( _zone->getMouseX(), _zone->getMouseY() );

    QStrList & list = _zone->getURLList();

    // Dont drop icons on themselves.
    if ( list.count() != 0 )
    {
	char *s;
	for ( s = list.first(); s != 0L; s = list.next() )
	{
	    if ( strcmp( s, url.data() ) == 0 )
	    {
		root->moveIcons( list, p );
		return;
	    }
	}
    }

    if ( KIOServer::isTrash( url.data() ) )
    {
	KIOJob * job = new KIOJob;

	QString dest = "file:" + KFMPaths::TrashPath();
	job->move( list, dest );
	return;
    }

    dropPopupMenu( _zone, url.data(), &p );
}

void KRootIcon::resizeEvent( QResizeEvent * )
{
    // [KDE1 Revival 2026] 空掩码防护：构造早期（init() 之前）若先收到
    // resize，mask 尚为 0x0——以空位图 ShapeSet 会把形状清成全透
    // （图标整体消失）。仅在掩码有效时设置形状。
    if ( !mask.isNull() )
	XShapeCombineMask( x11Display(), winId(), ShapeBounding, 0, 0, mask.handle(), ShapeSet );
    /* ┌─ [KDE1 Revival 2026] 输入形状＝全矩形（“有的图标拖不动”根治）
     * │  What : 显式把 Input 形状设为覆盖整个窗口的单个矩形；
     * │         Bounding 形状仍为掩码（视觉异形保留）。
     * │  Why  : 只设 Bounding 形状时，输入命中区默认＝Bounding——
     * │         字形间隙、位图透明角、图标与标签之间的空隙全部
     * │         点击穿透到根窗（变框选）。不同图标的掩码实心度不同，
     * │         造成“有的图标能拖着走、有的拖不动”的随机体验。
     * │         X Shape 扩展对 Input 与 Bounding 是两个独立通道，
     * │         Input 设全矩形后点击/拖动命中区恒定＝窗口矩形。
     * │         （2026-09-08 曾撤销过一次 Input 方案，当时的“点击
     * │         穿透”实为 kwm 对图标窗的按钮被动抓取吞事件所致——
     * │         本次已同步在 kwm doButtonGrab 对 desktopIcon 窗免抓
     * │         取，两修配套生效；见 kwm/client.C 注释。）
     * │  When : resizeEvent（窗口尺寸变化后），与 Bounding 同步维护。
     * │  How  : XShapeCombineRectangles(ShapeInput, 全窗口单矩形,
     * │         ShapeSet)。
     * └────────────────────────────────────────────────────────── */
    {
	XRectangle k1inputRect;
	k1inputRect.x = 0; k1inputRect.y = 0;
	k1inputRect.width  = (unsigned short)QWidget::width();
	k1inputRect.height = (unsigned short)QWidget::height();
	XShapeCombineRectangles( x11Display(), winId(), ShapeInput, 0, 0,
				 &k1inputRect, 1, ShapeSet, Unsorted );
    }
}

void KRootIcon::paintEvent( QPaintEvent * )
{
    bitBlt( this, pixmapXOffset, pixmapYOffset, pixmap );

    if ( bIsLink && link_pixmap )
	bitBlt( this, pixmapXOffset, pixmapYOffset, link_pixmap );

    QPainter p;
    p.begin( this );

    // To avoid killing performance, assume that the supported charset of the
    // font doesn't change (usually holds true).
    static KCharsetConverter *converter = new KCharsetConverter(klocale->charset());
    const KCharsetConversionResult conversion = converter->convert(file);
    const QString converted = (const char*)conversion;
    p.setFont(conversion.font(p.font()));

    int ascent = p.fontMetrics().ascent();
    int descent = p.fontMetrics().descent();
    int width = p.fontMetrics().width( converted.data() );

    QColor fillColor;

    if ( bSelected )
	fillColor = kapp->selectColor;
    else
	fillColor = root->iconBackground();

    p.fillRect( textXOffset-1, textYOffset-ascent-1, width+2,
	ascent+descent+2, fillColor );

    if ( bSelected ) {
	p.setPen( kapp->selectTextColor );
    } else {
	/* [KDE1 Revival 2026] 透明标签勾边：先以 8 向 1px 深色描边铺底，
	 * 再画主体色文字——经典 KDE1 桌面图标标签的白字黑边效果；
	 * 掩码已在 init() 同步外扩，描边笔画不会被形状裁掉 */
	if ( root->iconStyle() == 1 ) {
	    QColor edge( 0, 0, 0 );
	    p.setPen( edge );
	    for ( int k1dx = -1; k1dx <= 1; k1dx++ )
		for ( int k1dy = -1; k1dy <= 1; k1dy++ )
		    if ( k1dx || k1dy )
			p.drawText( textXOffset + k1dx,
				    textYOffset + k1dy, converted );
	}
	p.setPen( root->labelForeground() );
    }

    QFont myfont( p.font() );
    if ( bIsLink )
    {
      myfont.setItalic( TRUE );
      p.setFont( myfont );
    }
    p.drawText( textXOffset, textYOffset, converted );

    if ( bSelected )
    {
//      p.setRasterOp( NotEraseROP );
//      p.fillRect( pixmapXOffset, pixmapYOffset, pixmap->width(), pixmap->height(), blue );
	QBrush b( kapp->selectColor, Dense4Pattern );
        p.fillRect( pixmapXOffset, pixmapYOffset, pixmap->width(), pixmap->height(), b );
    }

    p.end();
}

void KRootIcon::mousePressEvent( QMouseEvent *_mouse )
{


    // Does the user want to select the icon ?
    if ( _mouse->button() == LeftButton && ( _mouse->state() & ControlButton ) == ControlButton )
    {
      select( !bSelected );
    }
    else if ( _mouse->button() == LeftButton )
    {
	// This might be the start of a drag. So we save
	// the position and set a flag.
	pressed = true;
	press_x = _mouse->pos().x();
	press_y = _mouse->pos().y();
	root->dndStartPos = mapToGlobal( QPoint( press_x, press_y ) );

	/* [KDE1 Revival 2026] 双击打开判定基准（k1_press_* 时间戳字段）已随
	 * 手搓时序判定弃用而移除——双击现由 mouseDoubleClickEvent 承接
	 * （QApplication::setDoubleClickInterval(800) 全局放宽），单击仅选中。
	 * 1999 年为单击即开（openURL 一击触发）；现代桌面约定为单击选中、
	 * 双击打开——且单击即开与拖动操作互相干扰（轻拖被当点击打开窗口、
	 * 遮挡桌面后拖动全废，用户实测"拖两次才能动"）。 */

	select(true);

    }
    else if ( _mouse->button() == RightButton )
    {
	QStrList list;

        if ( !bSelected )
        {
	  // The selected URL is not marked, so unmark the marked ones.
          root->unselectAllIcons();
	  list.append( url.data() );
	  select( true );
	}
	else
        {
	  root->getSelectedURLs( list );
	}

	QPoint p = mapToGlobal( _mouse->pos() );
	root->openPopupMenu( list, p );
    }
    else if ( _mouse->button() == MidButton ){
	root->unselectAllIcons();	
    }

}

/*
 * Called, if the widget initiated a drag, after the mouse has been released.
 */
void KRootIcon::dragEndEvent()
{
    // Used to prevent dndMouseMoveEvent from initiating a new drag before
    // the mouse is pressed again.
    pressed = false;
}

/* [KDE1 Revival 2026] 双击打开（平台机制）
 * ┌─ What : 接管 Qt 的 MouseButtonDblClick（第二击按下时由 TQt3 按
 * │        doubleClickInterval 与内置位移容差自动产生）执行 openURL。
 * │  Why  : 1999 年为单击即开；现代约定单击选中/双击打开。此前手搓
 * │        时序判定在 VNC 转发链路（两击间隔抖动）下不可靠（用户
 * │        实测"双击不一定能打开"）；Qt 平台判定与全部 Qt 应用一致，
 * │        并经 QApplication::setDoubleClickInterval(800) 全局放宽
 * │        （kfm main 启动时设置，文件视图内部双击同享）。
 * │  Who  : 全部桌面图标
 * │  When : 第二击按下时
 * │  Where: kdebase/kfm/root.cpp
 * │  How  : 左键才开；随后 select + openURL（含符号链接目标解析，
 * │        逻辑承自原 dndMouseReleaseEvent 的打开段）
 * └────────────────────────────────────────────────────────────── */
void KRootIcon::mouseDoubleClickEvent( QMouseEvent *_mouse )
{
    if ( _mouse->button() != LeftButton )
	return;
    select( true );

    if ( bIsLink ) {
	KURL u( url );
	char buffer[ 1024 ];
	int n;
	if ( ( n = readlink( u.path(), buffer, 1023 ) ) > 0 ) {
	    QString u2 = "file:";
	    buffer[n] = 0;
	    u2 += buffer;
	    root->openURL( u2 );
	    repaint();
	    return;
	}
    }
    root->openURL( url );
    repaint();
}

void KRootIcon::dndMouseReleaseEvent( QMouseEvent *_mouse )
{

    if (pressed == false)
      return;

    if ( _mouse->button() != LeftButton || ( _mouse->state() & ControlButton ) == ControlButton )
      return;

    /* [KDE1 Revival 2026, 2026-09-07] 单击=仅选中；打开动作整体迁移到
     * mouseDoubleClickEvent（Qt 平台双击判定，见其注释）。手搓时序
     * 判定（时间窗+位移窗）在 VNC 转发链路下仍时灵时不灵，弃用。 */
    pressed = false;
    repaint();
    /* [KDE1 Revival 2026] 其后的旧单击打开逻辑（readlink 解析 + openURL）
     * 已不可达（上方 return），随双击机制化整段移除 */
}



void KRootIcon::dndMouseMoveEvent( QMouseEvent *_mouse )
{
    if ( !pressed )
	return;

    int x = _mouse->pos().x();
    int y = _mouse->pos().y();

    if ( abs( x - press_x ) > Dnd_X_Precision || abs( y - press_y ) > Dnd_Y_Precision )
    {
	QString data = root->getSelectedURLs();

	QPixmap pixmap2;
	// No URL selected ?
	if ( data.isEmpty() )
	    data = url;
	else
	{
	    // Multiple URLs ?
	    if ( data.find( '\n' ) != -1 )
	    {
		QString tmp = kapp->kde_datadir();
		tmp += "/kfm/pics/kmultiple.xpm";
		pixmap2.load( tmp );
		if ( pixmap2.isNull() )
		    tqWarning("KFM: Could not find '%s'\n",tmp.data());
	    }

	    // Proceed with the dragging operation only if the icon in which
	    // the drag started was selected too.
	    bool klicked = false;
	    QStrList _urls;
	    root->getSelectedURLs(_urls);
	    for (char* s = _urls.first(); s; s = _urls.next()) {
	        if (root->findIcon(s) == this) {
	            klicked = true;
	            break;
	        }
	    }
	    if (!klicked)
	        return;
	}

	QPoint p = mapToGlobal( _mouse->pos() );
	QPoint p2 = mapToGlobal( QPoint( press_x, press_y ) );
	int dx = QWidget::x() - p2.x() + pixmapXOffset;
	int dy = QWidget::y() - p2.y() + pixmapYOffset;


	if ( !pixmap2.isNull() ) {
	    // Multiple URLs slected.
	    /* [KDE1 Revival 2026] 字节长度用 strlen：TQt3 QString::length() 是
	     * UTF-16 字符数，中文 URL 按"字符数"当字节数传会让任何按 _size
	     * 拷贝的接收路径在多字节序列中间截断 */
	    startDrag( new KDNDIcon( pixmap2, p.x() + dx, p.y() + dy ), data.data(), strlen( data.data() ), DndURL, dx, dy );
	} else
	    startDrag( new KDNDIcon( *pixmap, p.x() + dx, p.y() + dy ), data.data(), strlen( data.data() ), DndURL, dx, dy );
    }
}

void KRootIcon::updatePixmap()
{
    QPixmap *tmp = pixmap;

    KMimeType *typ = KMimeType::getMagicMimeType( url.data() );
    pixmap = typ->getPixmap( url );

    if ( pixmap == tmp )
	return;

    QToolTip::remove( this );
    initToolTip();

    init();
    setGeometry( x(), y(), width, height );
    resizeEvent( 0L );	// <-- Added by Lars ( 04/06/98 ): fixes bug when changing icon
    repaint();
}

void KRootIcon::rename( const char *_new_name )
{
    int pos = url.findRev( "/" );
    // Should never happen
    if ( pos == -1 )
	return;
    url = url.left( pos + 1 );
    QString tmp = _new_name;
    KURL::encodeURL( tmp );
    url += tmp;

    init();
    setGeometry( x(), y(), width, height );
    repaint();
}

void KRootIcon::select( bool _select )
{
  if ( bSelected == _select )
    return;

  bSelected = _select;

  update();
}

void KRootIcon::update()
{
  init();
  // We changed the mask in init(), so update it here
  resizeEvent( 0L );

  repaint();
}

void KRootIcon::dropPopupMenu( KDNDDropZone *_zone, const char *_dest, const QPoint *_p )
{
printf("dropPopupMenu\n");

    dropDestination = _dest;

    dropZone = _zone;

    KURL u( _dest );

    // Perhaps an executable ?
    // So lets ask wether we can be shure that it is no directory
    // We can rely on this, since executables are on the local hard disk
    // and KIOServer can query the local hard disk very quickly.
    if ( KIOServer::isDir( _dest ) == 0 )
    {
	// Executables or only of interest on the local hard disk
	if ( strcmp( u.protocol(), "file" ) == 0 && !u.hasSubProtocol() )
	{
	    KMimeType *typ = KMimeType::getMagicMimeType( _dest );
	    if ( typ->runAsApplication( _dest, &(_zone->getURLList() ) ) )
		return;
	}
	else
	{
	    // We did not find some binding to execute
          // QMessageBox::warning( 0, klocale->translate("KFM Error"),
	          // 			  klocale->translate("Dont know what to do.") );
	    return;
	}
    }

    popupMenu->clear();

    int id = -1;
    // Ask wether we can read from the dropped URL.
    if ( KIOServer::supports( _zone->getURLList(), KIO_Read ) &&
	 KIOServer::supports( _dest, KIO_Write ) )
	id = popupMenu->insertItem( klocale->getAlias(ID_STRING_COPY),
				    this, SLOT( slotDropCopy() ) );
    // Ask wether we can read from the URL and delete it afterwards
    if ( KIOServer::supports( _zone->getURLList(), KIO_Move ) &&
	 KIOServer::supports( _dest, KIO_Write ) )
	id = popupMenu->insertItem(  klocale->getAlias(ID_STRING_MOVE),
				     this, SLOT( slotDropMove() ) );
    // Ask wether we can link the URL
    if ( KIOServer::supports( _dest, KIO_Link ) )
	id = popupMenu->insertItem(  klocale->getAlias(ID_STRING_LINK),
				     this, SLOT( slotDropLink() ) );
    if ( id == -1 )
    {
      //QMessageBox::warning( 0, klocale->translate("KFM Error"),
	      //		      klocale->translate("Dont know what to do.") );
	return;
    }

    // Show the popup menu
    popupMenu->popup( *_p );
}

void KRootIcon::slotDropCopy()
{
    KIOJob * job = new KIOJob;
    job->copy( dropZone->getURLList(), dropDestination.data() );
    root->unselectAllIcons();
}

void KRootIcon::slotDropMove()
{
    KIOJob * job = new KIOJob;
    job->move( dropZone->getURLList(), dropDestination.data() );
    root->unselectAllIcons();
}

void KRootIcon::slotDropLink()
{
    KIOJob * job = new KIOJob;
    job->link( dropZone->getURLList(), dropDestination.data() );
    root->unselectAllIcons();
}

void KRootIcon::slotFontChanged()
{
    update();
}

KRootIcon::~KRootIcon()
{
    if ( popupMenu )
	delete popupMenu;

    delete dropZone;
}

#include "root.moc"
