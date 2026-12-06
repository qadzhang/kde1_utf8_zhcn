//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)

/* [KDE1 Revival 2026] close_range() 声明在 glibc 的 __USE_GNU 下（kfmCloseFdsFrom 用）；
   本工程的编译命令行本就带 _GNU_SOURCE，这里只做兜底 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <qdir.h>
#include "utils.h"
#include <stdlib.h>
#include <sys/stat.h>
#include <kfm.h>
#include <errno.h>
#include <limits.h>
#include <sys/resource.h>
#include <unistd.h>

#include <kurl.h>

/* ┌─ [KDE1 Revival 2026] fork 子进程的描述符卫生（close_range，一次系统调用）
 * │  What : 关闭所有 >= lowfd 的文件描述符
 * │  Why  : 1999 年的写法按 RLIMIT_NOFILE 从高到低逐个 close：本机 ulimit -n 为 1048576，
 * │        每次 fork 子进程空转一百万次系统调用（实测 92ms）——kfm 启动每个程序
 * │        （KMimeBind::runCmd）、每次开启新内核（KfmGui::slotWebEngine）都要付这笔延迟
 * │  Who  : KMimeBind::runCmd 的子进程（lowfd=3）、KfmGui::slotWebEngine 的 webview 子进程（lowfd=4）
 * │  When : fork 之后、exec 之前（子进程内）
 * │  Where: kdebase/kfm/utils.cpp，声明在 utils.h
 * │  How  : 伪代码：
 * │          close_range(lowfd, ~0U, 0) 成功 → 返回        // Linux 5.9+，glibc 2.34+ 封装
 * │          失败（老内核 ENOSYS）→ 回落到原逐个 close 循环（上限仍取 rlim_cur）
 * └─────────────────────────────────────────────────────────────────────────── */
void kfmCloseFdsFrom( int lowfd )
{
    if ( close_range( (unsigned int)lowfd, ~0U, 0 ) == 0 )
        return;
    struct rlimit rlp;
    if ( getrlimit( RLIMIT_NOFILE, &rlp ) != 0 )
        return;
    int fd = (int)rlp.rlim_cur;
    while ( fd > lowfd ) {
        ::close( fd );
        fd--;
    }
}

/* ┌─ [KDE1 Revival 2026] Exec 占位符单遍展开（替换文本不回扫）
 * │  What : 自左向右扫描 cmd，遇到 ph[] 表里的两字符占位符（如 "%u"）就用 rep[] 对应文本替换，
 * │        扫描位置跳到替换文本之后；表外的 '%' 序列原样保留
 * │  Why  : 1999 年的写法是 while(find(%u)) replace(...)：每轮都从串首重找，文件名本身含
 * │        "%u"/"%c" 等字样时替换进去的文本又被命中，字符串指数扩张直至 kfm OOM 卡死
 * │        （拖一个名为 "%u.txt" 的文件到应用图标即触发）；各占位符串行替换还会把前一轮
 * │        插入文本里的另一占位符二次替换。单遍扫描只处理原始串里的占位符，两类问题一并消除，
 * │        对不含占位符字样的文件名结果与原实现逐字相同
 * │  Who  : KMimeBind::runBinding、KDELnkMimeType::runAsApplication、openWithOldApplication
 * │  When : 组装命令行时
 * │  Where: kdebase/kfm/utils.cpp，声明在 utils.h
 * │  How  : 伪代码：
 * │          pos = 0
 * │          循环：c = cmd 从 pos 起找到的下一个 '%'；找不到 → 结束
 * │                c+1 越界或 cmd[c+1] 不在表里 → pos = c + 1，继续
 * │                命中第 j 项 → cmd.replace(c, 2, rep[j])；pos = c + rep[j] 长度（跳过替换文本）
 * │          返回 cmd
 * └─────────────────────────────────────────────────────────────────────────── */
QString expandExecPlaceholders( const QString &cmd, const char **ph, const QString *rep, int n )
{
    QString result = cmd;
    int pos = 0;
    while ( pos < (int)result.length() ) {
        int c = result.find( '%', pos );
        if ( c < 0 || c + 1 >= (int)result.length() )
            break;
        int j;
        for ( j = 0; j < n; j++ ) {
            if ( ph[j][0] == '%' && ph[j][1] != 0 && ph[j][2] == 0
                 && result.at( c + 1 ) == ph[j][1] )
                break;
        }
        if ( j < n ) {
            result.replace( c, 2, rep[j] );
            pos = c + (int)rep[j].length();
        } else {
            pos = c + 1;
        }
    }
    return result;
}

void openWithOldApplication( const char *_cmd, QStrList& _urlList, const char *_workdir )
{
    // Find out wether there are some URL with a
    // protocol != "file"
    // printf("openWithOldApplication : _workdir=%s\n",_workdir);
    bool prot = FALSE;
    char *s;
    for ( s = _urlList.first(); s != 0L; s = _urlList.next() )
    {
	KURL u( s );
	if ( !u.isMalformed() )
	    if ( strcmp( u.protocol(), "file" ) != 0 || u.hasSubProtocol() )
		prot = TRUE;
    }
    
    // Where should we place the files ?
    QString cmd ( _cmd );
    // Did we get information about that ?
    if ( cmd.find( "%f" ) == -1 )
	cmd += " %f";	
    
    // Are there externel files ?
    if ( prot )
    {
	QStrList list;
	list.append( cmd );
	
	for ( s = _urlList.first(); s != 0L; s = _urlList.next() )
	{
	    list.append( s );
	}
	
	KMimeBind::runCmd( "kfmexec", list, _workdir );
    }
    // Only local files
    else
    {	
	QString tmp = "";
	
	char *s;
	for ( s = _urlList.first(); s != 0L; s = _urlList.next() )
	{
	    tmp += "\"";
	    KURL file( s );
	    tmp += KIOServer::shellQuote( file.path() );
	    tmp += "\" ";
	}
	
	/* [KDE1 Revival 2026] 占位符单遍展开：原 while(find("%f")) 在文件名含 "%f" 时
	   无限扩张，说明见 expandExecPlaceholders 块注释 */
	static const char *ph[] = { "%f" };
	const QString rep[] = { tmp };
	cmd = expandExecPlaceholders( cmd, ph, rep, 1 );
	
	// printf("Executing '%s'\n",cmd.data());

	KMimeBind::runCmd( cmd.data(), _workdir );
    }
}

int testNestedURLs( const char *_src, const char *_dest )
{
  // printf("int testNestedURLs( _src=%s, _dest=%s )\n",_src,_dest);
  
    // The quick check
    if ( strcmp( _src, _dest ) == 0 )
	return 2;

    KURL u1( _src );
    KURL u2( _dest );
    if ( u1.isMalformed() || u2.isMalformed() )
	return -1;
    if ( !u1.isLocalFile() || !u2.isLocalFile() )
    {
	// Inclusion ?
	if ( strncmp( _src, _dest, strlen( _src ) ) == 0 )
	    return 1;

	return 0;
    }
    
    QString canonical1;
    QString canonical2;

    // Get the canonical path.
    QDir dir( u1.path() );
    canonical1 = dir.canonicalPath();
    if ( canonical1.isEmpty() )
	canonical1 = u1.path();

    QDir dir2( u2.path() );
    canonical2 = dir2.canonicalPath();
    if ( canonical2.isEmpty() )
	canonical2 = u2.path();
	
    int i = 0;
    
    struct stat buff;
    if ( stat( canonical1, &buff ) == 0 && S_ISDIR( buff.st_mode ) )
	i++;
    if ( stat( canonical2, &buff ) == 0 && S_ISDIR( buff.st_mode ) )
	i++;
    
    // both files
    if ( i == 0 )
    {
      // printf("BOTH files\n");
      return ( strcmp( canonical1, canonical2 ) == 0L ? 2 : 0 );
    }
    
    // One directory and one file ?
    if ( i == 1 )
    {
      // printf("One File\n");
      return 0;
    }
    
    // printf("Two directories\n");
    
    // Both directories
    if ( canonical1.right(1) != "/" )
	canonical1 += "/";
    if ( canonical2.right(1) != "/" )
	canonical2 += "/";
    
    // Are both symlinks equal ?
    if ( strcmp( canonical1, canonical2 ) == 0 )
	return 2;
    if ( strncmp( canonical1, canonical2, canonical1.length() ) == 0 )
	return 1;

    return 0;
}

QString stringSqueeze( const char *str, unsigned int maxlen )
{
    QString s ( str );
    if (s.length() > maxlen) {
        int part = (maxlen-3)/2;
        return QString(s.left(part) + "..." + s.right(part));
    }
    else return s;
}

void encodeFileName( QString& fn )
{
  int i = 0;
  while( ( i = fn.find( "/", i ) ) != -1 )
  {
    fn.replace( i, 1, "%2F" );
  }
}

void decodeFileName( QString& fn )
{
  int i = 0;
  while( ( i = fn.find( "%2F", i ) ) != -1 )
  {
    fn.replace( i, 3, "/" );
  }

  i = 0;
  while( ( i = fn.find( "%2f", i ) ) != -1 )
  {
    fn.replace( i, 3, "/" );
  }
}
