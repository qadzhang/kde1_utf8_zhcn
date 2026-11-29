/* This file is part of the KDE libraries
    Copyright (C) 1997 Torben Weis (weis@kde.org)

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
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11] 服务器无响应时自动重启 kfm 守护进程；等待就绪；告警用中文

#include <stdlib.h>
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <sys/file.h>

#include <qdir.h>
#include <qstring.h>
#include <qmessagebox.h>
#include <qapplication.h>
#include <qeventloop.h> // TQEventLoop::processEvents(ExcludeUserInput)

#include "kfm.h"
#include <kapp.h>
#include <kstring.h>

QString displayName()
{
  // note: We can not rely on DISPLAY. If KDE is started by
  // KDM, DISPLAY will be something like ":0", but this is
  // not unique if we start KDE several times in a network

  QString d = QString(getenv("DISPLAY"));

  int i = d.find( ':' );
  if ( i != -1 )
    d[i] = '_';
  if (i==0)
    {
      // we are running local, so add the hostname
      char name[25];

      if (gethostname(name, 25) == 0)
	d = name + d;
    }

  if ( d.find( '.' ) == -1 )
    d += ".0";

  return d;
}

// ┌─ [KDE1 Revival 2026] kfm 单实例锁（与 kdebase/kfm/main.cpp 同一文件、同一算法）
// │  What : flock 独占锁文件 $HOME/.kde/share/apps/kfm/lock.<displayName>；
// │        kfmInstanceLocked() 非阻塞探测是否有 kfm 进程持有该锁
// │  Why  : 1999 年靠"pid 文件 + kill(pid,0) + 连 IPC 套接字"判断 kfm 是否在跑，
// │        三种现实都会误判：① 崩溃的 kfm 是会话首进程的子进程、无人回收而成为
// │        僵尸——kill(pid,0) 对僵尸恒成功；② 刚崩溃的进程退出尚未完成，监听套接字
// │        仍在，connect 会成功；③ /proc 里 pid 被别的进程复用。实测（2026-11-26）：
// │        kfm 段错误后其自带的"拉替身"逻辑因此判成"已有 kfm 在运行"而退出，kfm
// │        从此永久死亡——K 菜单/面板启动全部程序都要经 kfm，整个桌面随即瘫痪。
// │        flock 由内核维护，持有者进程一退出（含崩溃、被杀）即自动释放，无陈旧态。
// │  Who  : KFM::init（kfmlib 客户端）与 kfm main()（服务端）共用
// │  When : 客户端构造 KFM 对象、决定是否拉起 kfm 之前；服务端启动的第一件事
// │  Where: kdelibs/kfmlib/kfm.cpp
// │  How  : 伪代码——
// │          路径 = $HOME/.kde/share/apps/kfm/lock. + displayName()
// │          探测：open(O_CREAT) → flock(LOCK_EX|LOCK_NB)：成功即空闲，立刻解锁关闭；
// │                失败（EWOULDBLOCK）即有实例在运行
// └──────────────────────────────────────────────────────────────────────────
static QString kfmInstanceLockPath()
{
    const char *home = getenv( "HOME" );
    QString d = QString( home ? home : "" );
    d += "/.kde/share/apps/kfm/lock.";
    d += displayName();
    return d;
}

static bool kfmInstanceLocked()
{
    QString p = kfmInstanceLockPath();
    int fd = open( p.data(), O_RDWR | O_CREAT, 0600 );
    if ( fd < 0 )
        return false;                    // 无法探测时按"未锁"处理，走后续 IPC 检测
    bool busy = ( flock( fd, LOCK_EX | LOCK_NB ) != 0 );
    if ( !busy )
        flock( fd, LOCK_UN );
    close( fd );
    return busy;
}

// ┌─ What : 判断 pid 是否为"活着的普通进程"（存在且不是僵尸）
// │  Why  : 僵尸进程 kill(pid,0) 恒成功，1999 年的存活判断因此对已崩溃的 kfm 失效
// │ How  : kill 探测存在性 → 读 /proc/<pid>/stat，comm 之后的第一个字符为 'Z' 即僵尸；
// │        无 /proc（非 Linux）时只按 kill 的结果
static bool kfmPidAlive( int pid )
{
    if ( pid <= 0 || kill( pid, 0 ) != 0 )
        return false;
    QString p;
    p.sprintf( "/proc/%d/stat", pid );
    FILE *f = fopen( p.data(), "r" );
    if ( f == 0L )
        return true;
    char buf[ 600 ];
    int n = (int)fread( buf, 1, sizeof( buf ) - 1, f );
    fclose( f );
    buf[ n < 0 ? 0 : n ] = 0;
    const char *rp = strrchr( buf, ')' );   // comm 可含空格与括号，以最后一个 ')' 为界
    return !( rp && rp[1] == ' ' && rp[2] == 'Z' );
}

// ┌─ [KDE1 Revival 2026] kfm 自愈辅助（供 KFM::init 的自愈重启使用）
// │  What : spawnKfmDaemon 按 $KDEDIR/bin 解析并后台拉起 kfm -d；
// │        waitForKfmDaemon 以 20ms 步长轮询并处理调用方事件（排除用户输入），至多 15 秒
// │  Why  : 见 KFM::init 头注释——kfm 掉线后桌面菜单/图标全失效，需要自动恢复；
// │        不用 fork+execl 是为避开库内 fork 与宿主应用 SIGCHLD 回收逻辑的竞态
// │        （shell 后台化即 DontCare）。
// │        [2026-11-26] 拉起前先探测单实例锁：已有 kfm 在运行或正在启动时不拉起。
// │        此前会话登录时 kpanel/krootwm/kcontrol 等客户端各构造一次 KFM 对象、
// │        各拉起一个 kfm -d（实测一次登录拉起 100 余个 kfm 进程，每个都完整
// │        初始化 KApplication 后才在"是否已在运行"处退出）——既拖慢登录，又在
// │        高负载下制造多实例竞态。等待上限 3 秒→15 秒：机器负载高时 kfm 启动
// │        可能超过 3 秒，原上限下自愈"超时"后调用方静默失败（点了没反应）。
// │  How  : 伪代码——
// │          单实例锁被持有 → 返回（不拉起）；
// │          否则 system("$KDEDIR/bin/kfm -d &") 立即返回；
// │          等待：轮询读 pid 文件，pid 存活且单实例锁被持有 → 就绪
static void spawnKfmDaemon()
{
    if ( kfmInstanceLocked() )
        return;               // 已有 kfm 在运行或正在启动：不再拉起
    QString cmd = "kfm -d &";	// 退回 PATH（startkde 包装环境 PATH 已含）
    const char *kdedir = getenv( "KDEDIR" );
    if ( kdedir != 0L && kdedir[0] != 0 )
    {
	QString abs = QString( kdedir ) + "/bin/kfm";
	if ( access( abs.data(), X_OK ) == 0 )
	    cmd = abs + " -d &";
    }
    if (!KFM::isSilent()) tqWarning("KFM: 未运行，正在自动重启 kfm 守护进程");
    system( cmd.data() );
}

static void waitForKfmDaemon( const QString &pidFile )
{
    /* [KDE1 Revival 2026] 等待期间继续处理事件，调用方窗口不再"假死"
     * What : 轮询等待 kfm 就绪（pid 文件存在、pid 存活、单实例锁被持有），上限仍为 15 秒
     * Why  : 1999 年（及本项目 2026-11 之前）的实现是纯 usleep 死等：这段时间里调用方
     *        （kedit/kwrite/kview 的文件对话框、KDir 列目录等）的窗口不能重绘、不能拖动，
     *        kfm 启动慢时用户看到的就是程序无响应；机器负载高时可达 15 秒。
     *        事件处理须排除用户输入（ExcludeUserInput）：否则用户在等待中再次点击会重入
     *        构造 KFM / 再开一个对话框，而 closeEvent 之类"删除对象"的路径若在此时执行，
     *        等待结束后调用栈上的后续代码就会访问已删对象。
     *        不采用隐藏模态窗（downloadInternal 的手法）：模态窗会抢走焦点，而本函数可能
     *        在主窗口显示之前的启动路径上被调用。
     * How  : 伪代码——
     *          每 20ms 一轮（共 750 轮 = 15 秒）：
     *            就绪 → 返回
     *            未就绪 → qApp 存在则 processEvents(ExcludeUserInput)（重绘/定时器/套接字照常）
     *                     → usleep 20ms
     *          超时 → stderr 告警（保持原有的静默开关语义） */
    for ( int i = 0; i < 750; i++ )
    {
	FILE *f = fopen( pidFile.data(), "rb" );
	if ( f != 0L )
	{
	    char buf[64];
	    buf[0] = 0;
	    char *p = fgets( buf, 63, f );
	    fclose( f );
	    int pid = p ? atoi( buf ) : 0;
	    if ( pid > 0 && kfmPidAlive( pid ) && kfmInstanceLocked() )
		return;		// kfm 已就绪
	}
	if ( qApp )
	    qApp->eventLoop()->processEvents( TQEventLoop::ExcludeUserInput );
	usleep( 20 * 1000);	// 20ms
    }
    if (!KFM::isSilent()) tqWarning("KFM: 等待 kfm 守护进程就绪超时（15 秒）");
}

KFM::KFM()
{
    flag = 0;
    ok = FALSE;
    ipc = 0L;
    allowRestart = FALSE;
    modal_hack_widget = 0;

    init();
}

KFM::~KFM()
{
    if ( ipc )
	delete ipc;
}              


bool KFM::download(const QString & src, QString & target){
  KURL u (src);
  if (u.isLocalFile() && !u.hasSubProtocol()){
    // file protocol. We do not need the network
    target = u.path();
    return true;
  }
  KFM* kfm = new KFM;
  bool result = kfm->downloadInternal(src,target);
  delete kfm;
  return result;
}

QStrList* KFM::tmpfiles = 0;

void KFM::removeTempFile(const QString & name){
  if (!tmpfiles)
    return;
  if (tmpfiles->contains(name)){
    unlink(name);
    tmpfiles->remove(name);
  }
}

bool KFM::downloadInternal(const QString & src, QString & target){
  if (target.isEmpty()){
    target = tmpnam(0);
    if (!tmpfiles)
      tmpfiles = new QStrList;
    tmpfiles->append(qstrdup(target.data()));
  }
  download_state = true; // success

  /* this is a bit tricky. We use a faked modal dialog to be able to
     process the download syncronious. For the user it will look
     (almost) as if the kfm-dialog is the modal dialog of your
     application. After show() we will also enter a local event loop
     within Qt. The modal_hack_widget will be hidden and destroyed in
     the finish slot. This will implictly exit the local event loop
     in addition (Matthias) 
  */
  modal_hack_widget = new QWidget(0,0,WType_Modal);
  modal_hack_widget->setGeometry(-10,-10,2,2);
  copy(src, target);
  modal_hack_widget->show();
  qApp->enter_loop();
  return download_state; 
}


void KFM::init()
{
    QString file = KApplication::localkdedir() + "/share/apps/kfm/pid";
    file += displayName();

    // ┌─ [KDE1 Revival 2026] kfm 掉线自愈（非阻塞重启）+ 错误非模态化
    // │  What : kfm 未运行/pid 失效时自动拉起 kfm -d 并短轮询等待，
    // │        替换 1999 年 allowRestart 门控 + system("kfm -d &")+sleep(10)
    // │        的阻塞重启；magic 文件异常改 stderr 告警（原为模态弹窗）
    // │  Why  : kfm 一旦崩溃/退出，桌面所有 K 菜单启动、桌面图标刷新全部
    // │        静默失效（用户只能注销重登）。原实现 sleep(10) 冻结调用方
    // │        UI，且 allowRestart 从未被任何调用方置位——自愈路径实际是
    // │        死代码；模态弹窗则会把 kpanel 冻在嵌套事件循环里
    // │  Who  : kpanel（K 菜单/面板按钮）、krootwm（桌面图标双击）、
    // │        任何经 KFM 类发起 IPC 的调用方
    // │  When : 每个 KFM 对象构造（init）且 kfm 不在运行时，至多自愈一次
    // │  Where: kdelibs/kfmlib/kfm.cpp；拉起路径按 $KDEDIR/bin 解析绝对
    // │        路径（与 kcmdisplay 的 KProcess 拉起修复同思路）
    // │  How  : 伪代码——
    // │        1. pid 文件缺失或 pid 不存活 且 本对象未自愈过：
    // │             fork+exec kfm -d（不阻塞 shell，DontCare 语义）
    // │             → 最多轮询 15 秒等 pid 文件出现、pid 存活且单实例锁被持有
    // │             → flag=1 防递归，重走 init 一次
    // │        2. magic 文件缺失/损坏：tqWarning 到 stderr 后返回
    // │           （不再 QMessageBox——调用方在点击路径上不能被模态框冻住）
    // └───────────────────────────────────────────────────────────────────
    // Try to open the pid file
    FILE *f = fopen( file.data(), "rb" );
    if ( f == 0L )
    {
	// Did we already try to start a new kfm ?
	if ( flag == 0 )
	{
	    // Try to start a new kfm (self-heal, non-blocking)
	    flag = 1;
	    spawnKfmDaemon();
	    waitForKfmDaemon( file );
	    init();
	    return;
	}

	if (!silent) tqWarning("ERROR: KFM is not running");
	return;
    }

    // Read the PID
    char buffer[ 1024 ];
    buffer[0] = 0;
    fgets( buffer, 1023, f );
    int pid = atoi( buffer );
    if ( pid <= 0 )
    {
	if (!silent) tqWarning("ERROR: Invalid PID");
	fclose( f );
	return;
    }

    // Is the PID ok ?
    /* [KDE1 Revival 2026] 存活判断排除僵尸：崩溃的 kfm 是会话首进程的子进程、
     * 无人回收，kill(pid,0) 对僵尸恒成功，原判断因此永远认为 kfm 还活着 */
    if ( !kfmPidAlive( pid ) )
    {
	// Did we already try to start a new kfm ?
	if ( flag == 0 )
	{
	    flag = 1;
	    // Try to start a new kfm (self-heal, non-blocking)
	    fclose( f );
	    spawnKfmDaemon();
	    waitForKfmDaemon( file );
	    init();
	    return;
	}

	if (!silent) tqWarning("ERROR: KFM crashed");
	fclose( f );
	return;
    }

    // Read the socket's name
    buffer[0] = 0;
    fscanf(f, "%s", buffer); 
    fclose( f );
    char * slot = strdup( buffer );
    if ( slot == (void *) 0 )
    {
	if (!silent) tqWarning("ERROR: Invalid Slot");
	return;
    }
    
    // Connect to KFM
    ipc = new KfmIpc( slot );
    free(slot);

    connect( ipc, SIGNAL( finished() ), this, SLOT( slotFinished() ) );
    connect( ipc, SIGNAL( error( int, const char* ) ),
	     this, SLOT( slotError( int, const char* ) ) );
    connect( ipc, SIGNAL( dirEntry( const char*, const char*, const char*, const char*, const char*, int ) ),
	     this, SLOT( slotDirEntry( const char*, const char*, const char*, const char*, const char*, int ) ) );

    // Read the password
    QString fn = KApplication::localkdedir() + "/share/apps/kfm/magic";
    f = fopen( fn.data(), "rb" );
    if ( f == 0L )
    {
	// [KDE1 Revival 2026] 模态弹窗改 stderr 告警：本函数运行在 kpanel
	// 点击路径上，模态框会把面板冻在嵌套事件循环里（且无助于恢复）
	if (!silent) tqWarning("KFM Error: You dont have the file %s\n"
			       "Could not do Authorization", fn.data());
	return;
    }
    char *p = fgets( buffer, 1023, f );
    fclose( f );
    if ( p == 0L )
    {
	if (!silent) tqWarning("KFM Error: The file %s is corrupted\n"
			       "Could not do Authorization", fn.data());
	return;
    }

    ipc->auth( buffer );

    /* [KDE1 Revival 2026] 连接结果即"服务器是否在"的最终判据：pid 活着却连不上
     * （陈旧 pid 文件/pid 被复用/服务器正在退出）按"kfm 不在"处理——原先无条件
     * 置 ok=TRUE，调用方随后在 test() 里因未连接静默返回，且永不触发自愈 */
    if ( !ipc->isConnected() )
    {
	delete ipc;
	ipc = 0L;
	ok = FALSE;
	if (!silent) tqWarning("KFM: 服务器无响应（陈旧的 pid 文件或套接字）");
	if ( flag == 0 )
	{
	    flag = 1;
	    spawnKfmDaemon();
	    waitForKfmDaemon( file );
	    init();
	}
	return;
    }

    ok = TRUE;
}

void KFM::refreshDesktop()
{
    if ( !test() )
	return;
    
    ipc->refreshDesktop();
}

void KFM::sortDesktop()
{
    if ( !test() )
	return;
    
    ipc->sortDesktop();
}

void KFM::configure()
{
  if ( !test() )
    return;
  ipc->configure();
}

void KFM::openURL()
{
    if ( !test() )
	return;
    
    ipc->openURL( "" );
}

void KFM::openURL( const char *_url )
{
    if ( !test() )
	return;
    
    ipc->openURL( _url );
}

void KFM::list( const char *_url )
{
    if ( !test() )
	return;
    
    ipc->list( _url );
}

void KFM::refreshDirectory( const char *_url )
{
    if ( !test() )
	return;
    
    ipc->refreshDirectory( _url );
}

void KFM::openProperties( const char *_url )
{
    if ( !test() )
	return;
    
    ipc->openProperties( _url );
}

void KFM::exec( const char *_url, const char *_binding )
{
    if ( !test() ) {
	return;
    }
    ipc->exec( _url, _binding );
}

void KFM::copy( const char *_src, const char *_dest )
{
    if ( !test() )
	return;
    
    ipc->copy( _src, _dest );
}

void KFM::move( const char *_src, const char *_dest )
{
    if ( !test() )
	return;
    
    ipc->move( _src, _dest );
}

void KFM::copyClient( const char *_src, const char *_dest )
{
    if ( !test() )
	return;
    
    ipc->copyClient( _src, _dest );
}

void KFM::moveClient( const char *_src, const char *_dest )
{
    if ( !test() )
	return;
    
    ipc->moveClient( _src, _dest );
}

void KFM::selectRootIcons( int _x, int _y, int _w, int _h, bool _add )
{
    //tqWarning( "KFM call: selectRootIcons");
    if ( !test() )
	return;
    //tqWarning( "KFM doing call");
    
    ipc->selectRootIcons( _x, _y, _w, _h, _add );
}

void KFM::slotFinished()
{
  if (modal_hack_widget){
    modal_hack_widget->close(true);
    modal_hack_widget = 0;
    qApp->exit_loop();
  }
  emit finished();
}

bool KFM::test()
{
    if ( ( ipc == 0L || !ipc->isConnected() ) && allowRestart )
    {
	tqWarning( "*********** KFM crashed **************" );
	if ( ipc )
	    delete ipc;
	
	ipc = 0L;
	flag = 0;
	ok = FALSE;

	tqWarning( "KFM recovery" );
	init();
	tqWarning( "KFM recovery done" );
    }

    if ( ipc == 0L )
	tqWarning( "KFM NOT READY");
    
    return ( ipc==0L?false:true );
}

void KFM::allowKFMRestart( bool _allow )
{
    allowRestart = _allow;
}

bool KFM::isKFMRunning()
{
    if ( ipc == 0L ) return FALSE;
    if ( ipc->isConnected() )
	return TRUE;
    return FALSE;
}

void KFM::slotError( int _kerror, const char *_text )
{
  download_state = false;
  emit error( _kerror, _text );
}

void KFM::slotDirEntry(const char* _name, const char* _access, const char* _owner,
		  const char* _group, const char* _date, int _size)
{
  entry.name = _name;
  entry.access = _access;
  entry.owner = _owner;
  entry.group = _group;
  entry.date = _date;
  entry.size = _size;
  emit dirEntry( entry );
}

//static
void KFM::setSilent(bool _silent) { silent = _silent; }
bool KFM::silent = false;

DlgLocation::DlgLocation( const char *_text, const char* _value, QWidget *parent )
        : QDialog( parent, 0L, TRUE )
{

    QLabel *label = new QLabel( _text , this );
    label->adjustSize(); // depends on the text length
    label->move(10,10);

    edit = new QLineEdit( this, 0L );
    connect( edit, SIGNAL(returnPressed()), SLOT(accept()) );

    ok = new QPushButton( i18n("OK"), this );
    connect( ok, SIGNAL(clicked()), SLOT(accept()) );
    ok->adjustSize();

    cancel = new QPushButton( i18n("Cancel"), this );
    connect( cancel, SIGNAL(clicked()), SLOT(reject()) );
    cancel->adjustSize();

    edit->setText( _value );
    edit->setFocus();

    setMinimumSize ( 200, 40+edit->height()+10+ok->height()+10 );
    setGeometry( x(), y(), label->width()+20, 110 );
}

void DlgLocation::resizeEvent(QResizeEvent *e)
{
    QDialog::resizeEvent(e);
    int w = rect().width();
    int h = rect().height();
    edit->setGeometry (10, 40, w-20, 20);
    ok->move( 10, h-10-ok->height() );
    cancel->move( w-10-cancel->width(), h-10-cancel->height() );
}

#include "kfm.moc"
