// This file has been created by ipcc.pl.
// (c) Torben Weis
//     weis@stud.uni-frankfurt.de

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <errno.h>
#include <sys/ioctl.h>
#include <unistd.h>

/* [KDE1 Revival 2026] 单条 IPC 消息 body 的长度上限（kfm/kioserver 共用同一数值） */
#define KFM_IPC_MAX_BODY (16 * 1024 * 1024)

#include "kfmserver_ipc.h"
#include "utils.h"

#ifdef HAVE_PATHS_H
#include <paths.h>
#endif

#ifndef _PATH_TMP
#define _PATH_TMP "/tmp/"
#endif

KfmIpcServer::KfmIpcServer()
{
    // Keep in sync with the same in main.cpp!
    QString idir;
    idir.sprintf(_PATH_TMP"/kfm_%i_%i%s",(int)getuid(),(int)getpid(),displayName().data());
    
    serv_sock = new KServerSocket( idir.data() );
    if ( serv_sock->socket() < 0 )
    {
	fprintf( stderr, "ERROR: Could not establish server socket\n");
	exit(1);
    }
    connect( serv_sock, SIGNAL( accepted(KSocket*) ), 
	    this, SLOT( slotAccept(KSocket*) ) );
}

void KfmIpcServer::slotAccept( KSocket *_sock )
{
    KfmServIpc * p = new KfmServIpc( _sock );
    emit newClient( p );
}

KfmIpcServer::~KfmIpcServer()
{
    delete serv_sock;
}

KfmServIpc::KfmServIpc( KSocket *_sock )
{
    bHeader = TRUE;
    cHeader = 0;
    pBody = 0L;

    connect( _sock, SIGNAL( readEvent(KSocket*) ), this, SLOT( readEvent(KSocket*) ) );
    connect( _sock, SIGNAL( closeEvent(KSocket*) ), this, SLOT( closeEvent(KSocket*) ) );
    _sock->enableRead( TRUE );
    data_sock = _sock;
}

KfmServIpc::~KfmServIpc()
{
    data_sock->enableRead( FALSE );
    delete data_sock;
    if ( pBody != 0L )
	free( pBody );
}

void KfmServIpc::closeEvent( KSocket * )
{
    // ┌─ [KDE1 Revival 2026] delete this → deleteLater（use-after-free 根治）
    // │  What : 客户端断开（kpanel 每次 K 菜单点击后 delete KFM 即断连）时，
    // │        把本连接对象的销毁推迟到事件循环而非当场 delete
    // │  Why  : parse() 内可能打开模态 QMessageBox（如 kdelnk 缺 Type= 的
    // │        错误框）进入嵌套事件循环——此刻对端 EOF 到达，socket 通知在
    // │        嵌套循环里触发 closeEvent，原 delete this 会把仍在
    // │        readEvent→parse 调用栈上的对象连同其 QSocketNotifier 一并
    // │        释放，返回栈展开即踩已释放内存（kfm 崩溃/半死，之后 K 菜单
    // │        全部静默失效的根源）。deleteLater 由事件循环在栈展开后销毁
    // │  Who  : 本类及其派生 KFMClient 的全部断连/协议错误路径（本文件
    // │        readEvent 各错误分支、kioserver_ipc/kfmclient_ipc 同族同步修）
    // │  When : 每个客户端连接的生命周期终点
    // │  How  : 投递 DeferredDelete 事件 → 嵌套栈安全展开 → 事件循环删除
    // └───────────────────────────────────────────────────────────────────
    deleteLater();
    return;
}

void KfmServIpc::readEvent( KSocket * )
{
    if ( bHeader )
    {
	int n;
    next:
	if ( ( n = read( data_sock->socket(), headerBuffer + cHeader, 1 ) ) < 0 )
        {
	  if ( errno == EINTR )
	    goto next;
	  fprintf( stderr, "ERROR: KIOSlaveIPC::readEvent\n");
	  deleteLater();
	  return;
        }

	if ( headerBuffer[ cHeader ] == ' ' )
	{
	    bHeader = FALSE;
	    cHeader = 0;
	    bodyLen = atoi( headerBuffer );
	    cBody = 0;
	    /* ┌─ [KDE1 Revival 2026] IPC 长度上限与分配检查（1999 原生缺陷）
	     * │  What : bodyLen 超过 KFM_IPC_MAX_BODY 直接断开；malloc 失败也断开
	     * │  Why  : bodyLen 来自对端，原码对最多 10 位数字直接 malloc(bodyLen+1) 且不查结果——
	     * │        本地客户端发一个 "999999999 " 就令桌面进程申请 1GB；分配失败时 pBody 为 NULL，
	     * │        随后 read(NULL) 仅报错
	     * │  Who  : 本类的全部连接；kfmserver_ipc.cpp / kioserver_ipc.cpp 同族同步修
	     * │  When : 解析完消息头时
	     * │  Where: kdebase/kfm/kfmserver_ipc.cpp（由 ipcc.pl 生成后手工维护）
	     * │  How  : 上限 16MB（最大的合法消息是成百上千个路径的 copy/move，远低于此）
	     * └──── */
	    if ( bodyLen <= 0 || bodyLen > KFM_IPC_MAX_BODY )
	    {
	    	tqWarning("KfmServIpc::readEvent: Invalid header (bodyLen=%d)", bodyLen);
	    	deleteLater();
	    	return;
	    }
	    if ( pBody != 0L )
	    	free( pBody );
	    pBody = (char*)malloc( bodyLen + 1 );
	    if ( pBody == 0L )
	    {
	    	tqWarning("KfmServIpc::readEvent: malloc(%d) failed", bodyLen + 1);
	    	deleteLater();
	    	return;
	    }
	}
	else if ( cHeader + n == 10 )
	{
	    fprintf( stderr, "ERROR: Too long header\n");
	    deleteLater();
	    return;
	}
	else
	{
	    if ( !isdigit( headerBuffer[ cHeader ] ) )
	    {
		fprintf( stderr, "ERROR: Header must be an int\n");
		deleteLater();
		return;
	    }

	    cHeader += n;
	    return;
	}
    }
	
    int n;
    /* [KDE1 Revival 2026] 只读 socket 里已到达的字节（FIONREAD），没有就返回等下一次 readEvent：
       原码 read(fd, pBody, 剩余长度) 在对端只发了消息头时会阻塞 GUI 线程直到对端再写或关闭；
       body 分多次 readEvent 续读，cBody 记录进度（原逻辑已有，只是从未真正走到） */
    for (;;)
    {
    	long avail = 0;
    	if ( ioctl( data_sock->socket(), FIONREAD, &avail ) < 0 || avail <= 0 )
    	    return;
    	if ( avail > (long)( bodyLen - cBody ) )
    	    avail = bodyLen - cBody;
    	if ( ( n = read( data_sock->socket(), pBody + cBody, (size_t)avail ) ) >= 0 || errno != EINTR )
    	    break;
    }
    if ( n < 0 )
    {
    	tqWarning("KfmServIpc::readEvent: body read failed");
    	deleteLater();
    	return;
    }

    if ( n + cBody == bodyLen )
    {
	pBody[bodyLen] = 0;
	bHeader = TRUE;
	parse( pBody, bodyLen );
	return;
    }
    cBody += n;
}

void KfmServIpc::parse( char *_data, int _len )
{
    int pos = 0;
    char *name = read_string( _data, pos, _len );
    if ( name == 0L )
	return;
    _data += pos;
    _len -= pos;
	if ( strcmp( name, "refreshDesktop" ) == 0 ) { parse_refreshDesktop( _data, _len ); } else
	if ( strcmp( name, "refreshDirectory" ) == 0 ) { parse_refreshDirectory( _data, _len ); } else
	if ( strcmp( name, "openURL" ) == 0 ) { parse_openURL( _data, _len ); } else
	if ( strcmp( name, "openProperties" ) == 0 ) { parse_openProperties( _data, _len ); } else
	if ( strcmp( name, "list" ) == 0 ) { parse_list( _data, _len ); } else
	if ( strcmp( name, "exec" ) == 0 ) { parse_exec( _data, _len ); } else
	if ( strcmp( name, "copy" ) == 0 ) { parse_copy( _data, _len ); } else
	if ( strcmp( name, "move" ) == 0 ) { parse_move( _data, _len ); } else
	if ( strcmp( name, "moveClient" ) == 0 ) { parse_moveClient( _data, _len ); } else
	if ( strcmp( name, "copyClient" ) == 0 ) { parse_copyClient( _data, _len ); } else
	if ( strcmp( name, "sortDesktop" ) == 0 ) { parse_sortDesktop( _data, _len ); } else
        if ( strcmp( name, "configure" ) == 0 ) { parse_configure( _data, _len ); } else
	if ( strcmp( name, "auth" ) == 0 ) { parse_auth( _data, _len ); } else
	if ( strcmp( name, "selectRootIcons" ) == 0 ) { parse_selectRootIcons( _data, _len ); } else
		return;
	free_string( name );
}

#include "kfmserver_ipc.moc"
