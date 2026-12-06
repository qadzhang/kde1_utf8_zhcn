//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11] flock 单实例锁 + 中文路径模板复制修正

#include <qdir.h>

#include "kbind.h"
#include "kfmgui.h"
#include "root.h"
#include "kfmserver.h"
#include "kfmpaths.h"
#include "kmimemagic.h"
#include "kfmw.h"
#include "utils.h"
#include "config-kfm.h"

// needed for InitStatic call:
#include "htmlcache.h"
#include "kfmview.h"
#include "kiojob.h"

#include <kapp.h>
#include <unistd.h>
#include <html.h>
#include <qmsgbox.h>
#include <qtimer.h>
#include <kwm.h> // for sendKWMCommand. David.
#include <kfm.h> // for isKFMRunning()

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/Xos.h>
#undef index  /* TQt3 迁移：Xos 的 index 宏炸 TQListBox::index 等方法名 */

#include <sys/types.h>
#include <dirent.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/signal.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/file.h>

#ifdef HAVE_PATHS_H
#include <paths.h>
#endif

#ifndef _PATH_TMP
#define _PATH_TMP "/tmp/"
#endif

void autostart();
void testDir( const char*, bool );
void testDir2( const char* );
void testDir3( const char* );

void sig_handler( int signum );
void sig_term_handler( int signum );

#include <klocale.h>

void testDir3( const char *_name )
{
    DIR *dp;
    dp = opendir( _name );
    if ( dp == NULL )
	::mkdir( _name, S_IRWXU );
    else
	closedir( dp );
}

void testDir2( const char *_name )
{
    DIR *dp;
    QString c = kapp->localkdedir();
    c += _name;
    dp = opendir( c.data() );
    if ( dp == NULL )
	::mkdir( c.data(), S_IRWXU );
    else
	closedir( dp );
}

void testDir( const char *_name, bool showMsg = FALSE )
{
  DIR *dp;
  dp = opendir( _name );
  if ( dp == NULL )
  {
    QString m = _name;
    if ( m.right(1) == "/" )
      m.truncate( m.length() - 1 );
    
    if (showMsg)
        QMessageBox::information( 0, klocale->translate("KFM Information"), 
                                  klocale->translate("Creating directory:\n") + m );
    ::mkdir( m, S_IRWXU );
  }
  else
    closedir( dp );
}


void copyDirectoryFile(const char *filename, const QString& dir)
{
    if (!QFile::exists(dir + "/.directory")) {
        // [KDE1 Revival 2026] 路径加单引号防空格/中文目录断词（对齐 kfmpaths
        // 同款修复；sprintf 的 %s 参数走 fromUtf8，中文路径本身不乱码）
        // 目标目录可能尚不存在（回收站对齐 freedesktop 标准后位于
        // ~/.local/share/Trash/files，全新用户首次登录时还没有）→ 先 mkdir -p
        QString cmd;
        cmd.sprintf( "mkdir -p '%s' && cp '%s/kfm/%s' '%s/.directory'", dir.data(),
                     kapp->kde_datadir().data(), filename, dir.data() );
        system( cmd.data() );
    }
}


// ┌─ [KDE1 Revival 2026] kfm 单实例锁（与 kdelibs/kfmlib/kfm.cpp 同一文件、同一算法）
// │  What : 启动第一件事就以 flock 独占 $HOME/.kde/share/apps/kfm/lock.<displayName>；
// │        拿不到即"已有 kfm 在运行"，立即退出（拉起方带 -d 时静默）
// │  Why  : ① 1999 年的"是否已在运行"检测要等完整初始化 KApplication 之后才能做，
// │           客户端自愈/登录竞态拉起的每个多余 kfm 都白付一遍启动开销；放在最前，
// │           多余实例在毫秒级退出。② 原检测靠"pid 文件 + 连旧套接字"：刚崩溃的
// │           kfm 尚未退完时监听套接字仍在，替身会连上而误判"已有人"，随即退出——
// │           kfm 崩溃后就此永久死亡（真机 2026-11-26 实测：K 菜单全部失灵）。
// │           flock 由内核随进程退出自动释放，等待最多 3 秒即等旧实例完全退场。
// │  Who  : kfm 进程自身；锁句柄常驻不关（生命周期=进程）
// │  When : main() 入口，KApplication 构造之前
// │  Where: kdebase/kfm/main.cpp
// │  How  : 伪代码：逐级 mkdir -p $HOME/.kde/share/apps/kfm →
// │          open(O_RDWR|O_CREAT,0600) → 每 50ms 试一次 flock(LOCK_EX|LOCK_NB)，
// │          至多 3 秒：成功 → 保留句柄返回 1；超时 → 关句柄返回 0；
// │          open 失败（家目录只读等）→ 无法加锁，返回 1 放行
static int kfmLockFd = -1;

static QString kfmInstanceLockPath()
{
    const char *home = getenv( "HOME" );
    QString d = QString( home ? home : "" );
    d += "/.kde/share/apps/kfm/lock.";
    d += displayName();
    return d;
}

static int kfmAcquireInstanceLock( int waitMS )
{
    QString p = kfmInstanceLockPath();
    // 逐级建目录（KApplication 尚未构造，不能用它的新建目录工具）
    {
	QString prefix;
	int pos = 0;
	while ( ( pos = p.find( '/', pos + 1 ) ) != -1 ) {
	    prefix = p.left( pos );
	    ::mkdir( prefix.data(), 0700 );
	}
    }
    int fd = open( p.data(), O_RDWR | O_CREAT, 0600 );
    if ( fd < 0 )
	return 1;
    for ( int t = 0 ; ; t += 50 ) {
	if ( flock( fd, LOCK_EX | LOCK_NB ) == 0 ) {
	    kfmLockFd = fd;
	    return 1;
	}
	if ( t >= waitMS ) {
	    close( fd );
	    return 0;
	}
	usleep( 50 * 1000 );
    }
}

void InitStaticMembers()
{
    /*
     * hack to get static classes up and running even with C++-Compilers
     * Systems where a constructor of a class element declared static
     * would never get called (Aix, Alpha,...). In the next versions these
     * elements should disappear.
     */
    KMimeBind::InitStatic();
    KMimeType::InitStatic();
    HTMLCache::InitStatic();
    KfmGui::InitStatic();
    KfmView::InitStatic();
    KIOJob::InitStatic();
}

int main( int argc, char ** argv )
{
    /* [KDE1 Revival 2026] 单实例锁——必须在 KApplication 之前（见上） */
    if ( kfmAcquireInstanceLock( 3000 ) != 1 ) {
	if ( !( argc > 1 && strchr( argv[1], 'd' ) != 0 ) )
	    tqWarning("KFM is already running");
	return 0;
    }


    /* [KDE1 Revival 2026] 全局双击间隔 800ms（默认 500）：容纳 VNC/
     * 远程转发链路的点击间隔抖动；桌面图标与文件视图双击同享 */
    TQApplication::setDoubleClickInterval( 800 );

    // kfm uses lots of colors, especially when browsing the web
    // The call below helps for 256-color displays
    // Kudos to Nikita V. Youshchenko !
    //QApplication::setColorSpec( QApplication::ManyColor );

    KApplication a( argc, argv, "kfm" );

    testDir2( "" );
    testDir2( "/share" );    
    testDir2( "/share/config" );
    testDir2( "/share/apps" );
    testDir2( "/share/apps/kfm" );
    testDir2( "/share/apps/kfm/tmp" );
    testDir2( "/share/apps/kfm/bookmarks" );
    testDir2( "/share/icons" );
    testDir2( "/share/icons/mini" );
    testDir2( "/share/applnk" );
    testDir2( "/share/mimelnk" );

    QString c;
    // Clean this directory
    /* [KDE1 Revival 2026] 路径加单引号（与下方安装模板的 cp 同款）：主目录含空格时（现代系统常见的
       "名 姓" 账户）未引用的路径被 shell 断词，清理落空、桌面图标配置拷贝失败且无任何提示 */
    c.sprintf("rm -f '%s/share/apps/kfm/tmp/'*", kapp->localkdedir().data() );
    system( c );

    FILE *f2;
    c = kapp->localkdedir();
    c += "/share/apps/kfm/desktop";
    f2 = fopen( c.data(), "rb" );
    if ( f2 == 0L )
    {
	QString cmd;
	cmd.sprintf( "cp '%s/desktop' '%s/share/apps/kfm/desktop'", kapp->kde_configdir().data(), kapp->localkdedir().data() );
	system( cmd.data() );
    }
    else
	fclose( f2 );
    
    // Check if kfm is already running
    // [KDE1 Revival 2026] 中文更正：1999 年的"是否已在运行"检测（KFM 对象连旧 IPC 套接字）
    // 已由入口处的 flock 单实例锁取代：旧法对"刚崩溃尚未退完"的前身会误判为
    // 已在运行，见 kfmAcquireInstanceLock 注释。
    KFM::setSilent(true);
    
    KFMPaths::initPaths();

    testDir3( KFMPaths::CachePath() );

    (void)new KIOServer(); // Deleted by sig_term_handler and slotQuit

    InitStaticMembers();

    // Test for existing Templates
    bool bTemplates = true;

    DIR* dp = opendir( KFMPaths::TemplatesPath().data() );
    if ( dp == NULL )
	bTemplates = false;
    else
      closedir( dp );

    bool bNewRelease = false;

    KConfig* kfmconfig = a.getConfig(); 
    kfmconfig->setGroup("Version");
    int versionMajor = kfmconfig->readNumEntry("KDEVersionMajor", 0);
    int versionMinor = kfmconfig->readNumEntry("KDEVersionMinor", 0);
    int versionRelease = kfmconfig->readNumEntry("KDEVersionRelease", 0);

    if( versionMajor < KDE_VERSION_MAJOR )
        bNewRelease = true;
    else if( versionMinor < KDE_VERSION_MINOR )
             bNewRelease = true;
         else if( versionRelease < KDE_VERSION_RELEASE ) 
                  bNewRelease = true;

    if( bNewRelease ) {
      kfmconfig->writeEntry("KDEVersionMajor", KDE_VERSION_MAJOR );
      kfmconfig->writeEntry("KDEVersionMinor", KDE_VERSION_MINOR );
      kfmconfig->writeEntry("KDEVersionRelease", KDE_VERSION_RELEASE );
      kfmconfig->sync();
    }   

    signal(SIGCHLD,sig_handler);
    // TQt3 迁移：Qt1 时代 QApplication 构造默认忽略 SIGPIPE，TQt3 不再代劳——
    // kioslave 写已关闭管道时触发 SIGPIPE 致 kfm 主进程整体崩溃，显式忽略之
    signal(SIGPIPE, SIG_IGN);
    
    // Test for directories
    testDir( KFMPaths::DesktopPath(), TRUE );
    copyDirectoryFile("directory.desktop", KFMPaths::DesktopPath());
    testDir( KFMPaths::TrashPath() );
    copyDirectoryFile("directory.trash", KFMPaths::TrashPath());
    testDir( KFMPaths::TemplatesPath() );
    copyDirectoryFile("directory.templates", KFMPaths::TemplatesPath());
    testDir( KFMPaths::AutostartPath() );
    copyDirectoryFile("directory.autostart", KFMPaths::AutostartPath());

    testDir( kapp->kde_appsdir() );
    testDir( kapp->kde_mimedir() );

    if ( !bTemplates )
    {
	/* Not very useful dialog box. Commented out. David.
           QMessageBox::information( 0, klocale->translate("KFM Information"),
           klocale->translate("Installing Templates") );
        */
	/* [KDE1 Revival 2026] 路径加单引号：数据目录/模板目录含空格时 cp 断词、模板目录静默为空
	   （TQt3 的 QString::sprintf 对 %s 实参走 fromUtf8，中文路径本身不乱码） */
	QString cmd;
	cmd.sprintf("cp '%s/kfm/Desktop/Templates/'* '%s/'",
		    kapp->kde_datadir().data(), KFMPaths::TemplatesPath().data() );
	system( cmd.data() );
        KWM::sendKWMCommand("krootwm:refreshNew");
    }
    else if( bNewRelease ) 
         {
	   int btn = QMessageBox::information( 0, 
                     i18n("KFM Information"),
                     i18n("A new KDE version has been installed.\nThe Template files may have changed.\n\nWould you like to install the new ones?"),
                     i18n("Yes"), i18n("No") );
           if( !btn ) {
             QString cmd;
	      cmd.sprintf("cp '%s/kfm/Desktop/Templates/'* '%s/'",
	    	          kapp->kde_datadir().data(),
                         KFMPaths::TemplatesPath().data() );
      	      system( cmd.data() );
              KWM::sendKWMCommand("krootwm:refreshNew");
           }
         }
    
    // Initialize the KMimeMagic stuff
    KMimeType::initKMimeMagic();
    
    KHTMLWidget::registerFormats();
    
    KFMServer ipc;
    
    QString file = kapp->localkdedir();
    file += "/share/apps/kfm/pid";
    file += displayName();
    
    FILE *f = fopen( file.data(), "wb" );
    if ( f == 0L )
    {
	debugT("ERROR: Could not write PID file\n");
	exit(1);
    }
    // Keep in sync with the same in kfmserver_ipc.cpp!
    QString idir;
    idir.sprintf(_PATH_TMP"/kfm_%i_%i%s\n",(int)getuid(),(int)getpid(),displayName().data());
    fprintf( f, "%i\n%s\n", (int)getpid(),idir.data() );
    fclose( f );

    // Stephan: alias some translated string to find them faster
    klocale->aliasLocale("Open", ID_STRING_OPEN);
    klocale->aliasLocale("Cd", ID_STRING_CD);
    klocale->aliasLocale("New View", ID_STRING_NEW_VIEW);
    klocale->aliasLocale("Copy", ID_STRING_COPY);
    klocale->aliasLocale("Delete", ID_STRING_DELETE);
    klocale->aliasLocale("Move to Trash", ID_STRING_MOVE_TO_TRASH);
    klocale->aliasLocale("Paste", ID_STRING_PASTE);
    klocale->aliasLocale("Open with", ID_STRING_OPEN_WITH);
    klocale->aliasLocale("Cut", ID_STRING_CUT);
    klocale->aliasLocale("Move", ID_STRING_MOVE);
    klocale->aliasLocale("Properties", ID_STRING_PROP);
    klocale->aliasLocale("Link", ID_STRING_LINK);
    klocale->aliasLocale("Empty Trash Bin", ID_STRING_TRASH);
    klocale->aliasLocale("Add to Bookmarks", ID_STRING_ADD_TO_BOOMARKS );
    klocale->aliasLocale("Save settings for this URL", ID_STRING_SAVE_URL_PROPS );
    klocale->aliasLocale("Show Menubar", ID_STRING_SHOW_MENUBAR );
    klocale->aliasLocale("Up", ID_STRING_UP );
    klocale->aliasLocale("Back", ID_STRING_BACK );
    klocale->aliasLocale("Forward", ID_STRING_FORWARD );
    
    int arg = 1;
    
    if ( argc > arg )
	if ( argv[arg][0] == '-' )
	{
	    if ( strchr( argv[arg], 'w' ) != 0L )
		KfmGui::rooticons = false;
	    if ( strchr( argv[arg], 's' ) != 0L )
		KfmGui::sumode = true;
	}
    if (getuid() == 0)       // Am I root?
      KfmGui::sumode = true; // Yes; then act as one (sven)
    
    KMimeType::init();
    
    Kfm kfm;
    a.setMainWidget( &kfm );

    if ( KfmGui::rooticons )
	(void)new KRootWidget(); // Deleted by sig_term_handler and slotQuit
    
    if ( KfmGui::rooticons == false )
    {
	QString home = "file:";
	home += QDir::homeDirPath().data();
	KfmGui *m = new KfmGui( 0L, 0L, home.data() );
	m->show();
    }
    
    Window root = DefaultRootWindow( a.getDisplay() );
    Window win = kfm.winId();
    Atom atom = XInternAtom( a.getDisplay(), "DndRootWindow", False );    
    XChangeProperty( a.getDisplay(), root, atom, XA_STRING, 32,
		     PropModeReplace, (const unsigned char*)(&win), 1);
    
    unsigned char *Data;
    unsigned long Size;
    Atom    ActualType;
    int     ActualFormat;
    unsigned long RemainingBytes;
    
    XGetWindowProperty(a.getDisplay(),root,atom,
		       0L,4L,
		       false,AnyPropertyType,
		       &ActualType,&ActualFormat,
		       &Size,&RemainingBytes,
		       &Data);

    if ( Data != 0L )
      win = *((Window*)Data);
    else
      win = 0L;
	
    bool as = true;
    
    if ( argc > arg )
      if ( strcmp( argv[arg++], "-na" ) == 0 )    
	as = false;
    
    if ( as )
      autostart();
    
    QTimer timer;
    if ( argc < 2 || strcmp( argv[1], "-debug" ) != 0L )
    {
      signal(SIGTERM,sig_term_handler);
      // Install SIGSEGV handler only if KFM worked for at least one minute.
      // This hopefully avoids endless loops of crashes and restarts.
      QObject::connect( &timer, SIGNAL( timeout() ), pkfm, SLOT( slotInstallSegfaultHandler() ) );
      timer.start( 60000, true );
    }
    
    return a.exec();
}

void sig_handler( int )
{
    int pid;
    int status;
    
    while( 1 )
    {
	debugT("SIGNAL HANDLER called\n");
	
	pid = waitpid( -1, &status, WNOHANG );
	if ( pid <= 0 )
	{
	    // Reinstall signal handler, since Linux resets to default after
	    // the signal occured ( BSD handles it different, but it should do
	    // no harm ).
	    signal( SIGCHLD, sig_handler );
	    return;
	}
    }
}

void sig_term_handler( int )
{
  printf("###################### TERM: Deleting sockets ###################\n");

  if ( pkfm->isGoingDown() )
    return;
  
  // Save cache and stuff and delete the sockets ...
  pkfm->slotSave();
  pkfm->slotShutDown();

  // Delete root widget and kioserver instances. David.
  if (KRootWidget::getKRootWidget()) delete KRootWidget::getKRootWidget();
  if (KIOServer::getKIOServer()) delete KIOServer::getKIOServer();
  
  exit(1);
}
