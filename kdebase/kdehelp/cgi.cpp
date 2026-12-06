//----------------------------------------------------------------------------
// Very basic CGI server for kdehelp
//
// This module implements only a fraction of the functionality required
// by a CGI server.  It is really only meant for help searches currently.
//
// Only a fraction of expected env. variables set
// Lots of other shortcomings
//
// Copyright (c) Martin R. Jones 1997


//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <kurl.h>
#include <kapp.h>
#include "cgi.h"

#include <config.h>

#include <klocale.h>

KCGI::KCGI()
{
	query = "";
	script = "";
	pathInfo = "";

	scriptPID = 0;

	connect( &timer, SIGNAL( timeout() ), SLOT( checkScript() ) );
}

bool KCGI::get( const char *_url, const char *_dest, const char *_method )
{
	method = _method;
	method = method.upper();

	QString u = _url;

	// extract query
	int qPos = u.find( '?' );

	if ( qPos > 0 )
		query = u.right( u.length() - qPos - 1 );

	// extract script
	int scriptPos = u.find( "/cgi-bin" );

	if ( scriptPos < 0 )
		return false;

	if ( qPos > 0 )
		script = u.mid( scriptPos, qPos - scriptPos );
	else
		script = u.right( u.length() - scriptPos );

	// extract path info
	int pathPos = script.find( '/', 9 );

	if ( pathPos >= 0 )
	{
		pathInfo = script.right( script.length() - pathPos - 1 );
		script.truncate( pathPos );
	}

	/* printf( "Script: %s\n", script.data() );
	printf( "Query: %s\n", query.data() );
	printf( "Path Info: %s\n", pathInfo.data() ); */

	KURL url( _dest );

	if ( url.isMalformed() )
	{
	    printf( klocale->translate("CGI: Destination URL malformed: %s\n"),
		    _dest );
	    return false;
	}

	destFile = url.path();

	return runScript();
}

bool KCGI::runScript()
{
    /* ┌─ [KDE1 Revival 2026] 不经 shell 执行 CGI 脚本（1999 原生缺陷：popen 命令串注入）
     * │  What : 子进程里把脚本路径规范化后限制在 kde_cgidir 之下且必须是普通可执行文件，
     * │        然后 execve 直接运行：stdout 重定向到 destFile，POST 查询串写入临时文件作为 stdin
     * │  Why  : 原码把 URL 里 /cgi-bin 之后的子串原样拼进 popen 的 "/bin/sh -c" 命令串——
     * │        帮助页里一个 file:/x/cgi-bin/a;touch /tmp/pwned; 链接即可以用户身份执行任意命令；
     * │        destFile 亦来自 URL 路径，原码同样未经引用
     * │  Who  : KCGI::get → runScript（helpwin 的 runCGI 路径）
     * │  When : 用户打开含 cgi-bin 的 file: URL
     * │  Where: kdebase/kdehelp/cgi.cpp
     * │  How  : 伪代码（父进程先算好全部字符串再 fork；父进程只 fork 后启动 checkScript 定时器收尸，GUI 线程不阻塞）：
     * │          1. 路径 = kde_cgidir + script 去掉 "/cgi-bin" 前缀 → 子进程内 realpath 规范化（基准目录同样 realpath：
     * │             KDEDIR 含符号链接时未规范化的前缀会把合法脚本全部误判为 404）
     * │             必须以 cgidir 开头且紧跟 '/'、stat 为普通文件、可执行；任一不满足 → 写 404 页
     * │          2. stdout → destFile（O_TRUNC）；stdin → POST 查询串的临时文件（mkstemp 后立刻 unlink）或 /dev/null
     * │          3. 设 QUERY_STRING / PATH_INFO（原环境不变）→ execl(脚本)；exec 失败同样写 404 页
     * └─────────────────────────────────────────────────────────────────────────── */
    /* 字符串运算（KApplication::kde_cgidir、TQString 拼接）一律放在 fork 之前的父进程里做：
       子进程里只调用 libc 的 async-signal-safe 一族（open/dup2/realpath/stat/execl/_exit），
       避免 TQt3-mt 环境下 fork 后在子进程里 malloc 撞上别的线程持有的分配器锁 */
    QString base = KApplication::kde_cgidir();
    if ( base.right( 1 ) != "/" )
	base += "/";
    QString path = base + script.right( script.length() - 8 );	// 去掉 "/cgi-bin"
    QCString baseC = base.utf8();
    QCString pathC = path.utf8();
    QCString destC = destFile.utf8();
    QCString queryC = query.utf8();
    QCString pathInfoC = pathInfo.utf8();

    if ( ( scriptPID = fork() ) == 0 )
    {
	const char *nf = "<HTML><HEAD><TITLE>Error 404</TITLE></HEAD><BODY><h2>Error 404</h2>URL not found</BODY></HTML>";

	int out = open( destC.data(), O_WRONLY | O_CREAT | O_TRUNC, 0644 );
	if ( out < 0 )
	    _exit( 1 );
	dup2( out, STDOUT_FILENO );
	close( out );

	/* 1. 校验脚本路径（realpath 后必须落在规范化后的 cgidir 之内） */
	char real[ PATH_MAX ], realBase[ PATH_MAX ];
	struct stat st;
	bool ok = realpath( pathC.data(), real ) != 0
		  && realpath( baseC.data(), realBase ) != 0;
	if ( ok )
	{
	    size_t baseLen = strlen( realBase );
	    ok = strncmp( real, realBase, baseLen ) == 0
		 && real[ baseLen ] == '/'
		 && stat( real, &st ) == 0 && S_ISREG( st.st_mode )
		 && access( real, X_OK ) == 0;
	}
	if ( !ok )
	{
	    ssize_t ignored = write( STDOUT_FILENO, nf, strlen( nf ) ); (void)ignored;
	    _exit( 0 );
	}

	/* 2. stdin：POST 查询串经临时文件喂入（本进程即将 exec，没人再写管道） */
	int in = open( "/dev/null", O_RDONLY );
	if ( method == "POST" )
	{
	    char tmpl[] = "/tmp/kdehelpcgiXXXXXX";
	    int tf = mkstemp( tmpl );
	    if ( tf >= 0 )
	    {
		unlink( tmpl );			// 已打开即可用，名字随即消失，无人能抢占
		const char *q = queryC.data();
		size_t len = q ? strlen( q ) : 0;
		while ( len > 0 )
		{
		    ssize_t w = write( tf, q, len );
		    if ( w <= 0 )
			break;
		    q += w; len -= (size_t)w;
		}
		lseek( tf, 0, SEEK_SET );
		if ( in > 0 ) close( in );
		in = tf;
	    }
	}
	dup2( in, STDIN_FILENO );
	if ( in > 0 )
	    close( in );

	/* 3. 环境与 exec */
	if ( method == "GET" )
	    setenv( "QUERY_STRING", queryC.data(), TRUE );
	setenv( "PATH_INFO", pathInfoC.data(), TRUE );
	execl( real, real, (char *)0 );

	ssize_t ignored = write( STDOUT_FILENO, nf, strlen( nf ) ); (void)ignored;
	_exit( 0 );
    }

    timer.start( 250 );

    return true;
}

void KCGI::checkScript()
{
	int status;

	if ( waitpid( scriptPID, &status, WNOHANG ) != 0 )
	{
		timer.stop();
		scriptPID = 0;
		emit finished();
	}
}

KCGI::~KCGI()
{
	if ( scriptPID > 0 )
		kill( scriptPID, SIGKILL );
}

#include "cgi.moc"
