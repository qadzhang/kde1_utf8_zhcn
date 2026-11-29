// -*-C++-*-
/* This file is part of the KDE libraries
    Copyright (C) 1997 Steffen Hansen (stefh@dit.ou.dk)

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
// KURL
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11-25] filename()/childURL()：TQString 字符下标不再当字节偏移去切
//   data()（中文路径下文件名取错，连带 kfm 隐藏文件判断失效）
// Reference: RFC 1738 Uniform Resource Locators

#include <qdir.h>
#include "kurl.h"
#include <qregexp.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

void KURL::encodeURL( QString& _url ) {

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   [2026-08-29] UTF-8 字节流百分号编码：原实现逐 QChar 取 latin1()，
//   TQt3 的 TQString 为 UTF-16，中文字符 latin1() 得 0 → 编出 %00%00（实测"下载/" → file:.../%00%00/）。
//   改为对 _url.utf8() 字节流编码，编完 fromUtf8 还原。

    int old_length = _url.length();

    if (!old_length)
	return;

    /* [KDE1 Revival 2026] 先取 UTF-8 字节流（每字符最多 3 字节，
       再×3 作最坏情况预算） */
    QCString utf = _url.utf8();
    int utf_len = utf.length();

    // a worst case approximation
    char *new_url = new char[ utf_len * 3 + 1 ];
    int new_length = 0;

    for (int i = 0; i < utf_len; i++)
    {
        static char *safe = "$-._!*(),/"; /* RFC 1738 */
        // '/' added by David, fix found by Michael Reiher

        char t = utf[i];

        if ( (( t >= 'A') && ( t <= 'Z')) ||
             (( t >= 'a') && ( t <= 'z')) ||
             (( t >= '0') && ( t <= '9')) ||
             ( t != 0 && strchr(safe, t))
           )
	{
	    new_url[ new_length++ ] = t;
	}
	else
	{
	    new_url[ new_length++ ] = '%';

	    unsigned char c = ((unsigned char)t) / 16;
	    c += (c > 9) ? ('A' - 10) : '0';
	    new_url[ new_length++ ] = c;

	    c = ((unsigned char)t) % 16;
	    c += (c > 9) ? ('A' - 10) : '0';
	    new_url[ new_length++ ] = c;

	}
    }

    new_url[new_length]=0;
    _url = QString::fromUtf8( new_url );
    delete [] new_url;
}

static uchar hex2int( char _char ) {
    if ( _char >= 'A' && _char <='F')
	return _char - 'A' + 10;
    if ( _char >= 'a' && _char <='f')
	return _char - 'a' + 10;
    if ( _char >= '0' && _char <='9')
	return _char - '0';
    return 0;
}

void KURL::decodeURL( QString& _url ) {

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   [2026-08-29] UTF-8 字节流百分号解码：原实现逐 QChar 取 latin1()，TQt3 的
//   TQString 为 UTF-16，中文字符 latin1() 返回 0（NUL），解码产物在第一个中文
//   字符处被截断（实测 KURL("file:/a/公共").path() 只剩 "/a/"），原始中文 URL
//   导航静默失败的根因。改为对 _url.utf8() 字节流解码，非 ASCII 字节原样透传，
//   解完 fromUtf8 还原；并修正两个 1999 年边界缺陷：孤立 '%'（原越界读 i+1/i+2）、
//   '%' 后非十六进制字符（原 hex2int 得 0 编出假字节）——现均原样保留 '%'。

// ┌─ What : 对 URL 字符串做 %XX 百分号解码（encodeURL 的逆运算）
// │  Why  : URL 传输层只允许 ASCII，中文等非 ASCII 字符以 %XX 十六进制转义；
// │         访问本地文件（kioslave 的 opendir/stat）与界面显示都需要还原字节
// │  Who  : KURL::path()/filename()（kioslave 拿 path() 直接 opendir）；
// │         kfile 文件对话框、kfm 菜单/绑定文件/书签的显示解码共用
// │  When : KURL 构造后首次调用 path()/filename() 时（惰性，结果缓存在
// │         path_part_decoded），或调用方显式调用
// │  Where: kdelibs/kdecore/kurl.cpp；影响一切含非 ASCII 字符的 URL 解码
// │  How  : 见下方伪代码

    // 伪代码：
    //   1. TQString → UTF-8 字节流（utf8()）；空串直接返回
    //   2. 逐字节扫描：
    //        a. 字节为 '%' 且后随两个十六进制字节 → 解出原始字节，前进 3
    //        b. 其他情况（普通字节 / 孤立 '%' / '%' 后不足两字节或非十六进制）
    //           → 原样保留该字节，前进 1
    //   3. 解码产物经 fromUtf8 还原为 TQString（与全局
    //      setCodecForCStrings(UTF-8) 的字符串语义一致，显式调用不依赖该开关）

    TQCString bytes = _url.utf8();
    int old_length = bytes.length();
    if ( !old_length )
	return;

    char *new_url = new char[ old_length + 1 ];
    int new_length = 0;

    for ( int i = 0; i < old_length; i++ )
    {
	char character = bytes[i];
	// 仅当 '%' 后确有两个十六进制字节才解码，否则按普通字符保留
	if ( character == '%' && i + 2 < old_length
	     && isxdigit( (uchar)bytes[i+1] ) && isxdigit( (uchar)bytes[i+2] ) )
	{
	    character = hex2int( bytes[i+1] ) * 16 + hex2int( bytes[i+2] );
	    i += 2;
	}
	new_url[ new_length++ ] = character;
    }
    new_url[ new_length ] = 0;
    _url = TQString::fromUtf8( new_url );
    delete [] new_url;
}

void
KURL::detach()
{
    /* TQt3: TQString is copy-on-write，各部件自动分离；方法仅存源兼容 */
}

KURL::KURL() 
{ 
    malformed = true;
    protocol_part = "";
    host_part = ""; 
    path_part = ""; 
    ref_part = ""; 
    bNoPath = false;
}


KURL::KURL( KURL & _base_url, const char * _rel_url )
{
    QString relURL ( _rel_url );
    // Holds location of <scheme> & <scheme-specific> separator
    int sep_loc = relURL.find (':');
    // Check if relative URL has the same protocol as parent (base URL)	
    bool same_protocol = ( sep_loc <= 0 ) ? false : ( relURL.mid(0, sep_loc) == _base_url.protocol_part );
    // check if "_rel_url" is an absolute URL (RFC 2396).	
    /* [KDE1 Revival 2026] 原为 find("man", 0, false)：TQString::find 的 bool 实参是大小写敏感开关，
     * 它把任何以 man 开头的相对链接（manual.html、manifest.json、Management/ …）都当成绝对 man: URL 去 parse，
     * 无冒号 → malformed，链接打不开；应为 "man:" */
    if (relURL.find(QRegExp("^[a-zA-Z][a-zA-Z0-9\\+\\.\\-]*://")) == 0 || relURL.find("man:", 0, false) == 0 ||
	(relURL.find(QRegExp("^[a-zA-Z][a-zA-Z0-9\\+\\.\\-]*:/?[a-zA-Z0-9%_!~'();:@&=$,\\?\\*\\+\\.\\-]")) == 0 &&
	!same_protocol ))
        parse( _rel_url );
    // Relative URL - starts with a "net_path" (RFC 2396).
    else if ( relURL.find ( "//" ) == 0 )
        parse( _base_url.protocol_part + ":" + _rel_url );
    // Relative URL - all others (RFC 2396)	
    else
    {
        malformed = _base_url.malformed;
        protocol_part = _base_url.protocol_part;
        host_part = _base_url.host_part;
        port_number = _base_url.port_number;
        path_part = _base_url.path_part;
        path_part_decoded = _base_url.path_part_decoded;
        ref_part = _base_url.ref_part;
        dir_part = _base_url.dir_part;
        user_part = _base_url.user_part;
        passwd_part = _base_url.passwd_part;
        bNoPath = _base_url.bNoPath;
        detach();
	if ( same_protocol )
	  cd( _rel_url + (sep_loc + 1), false );
	else
	  cd( _rel_url, false );
    } 
}

KURL::KURL( const char* _url)
{
    parse( _url );
}

void KURL::parse( const char * _url )
{
    QString url(_url);
    // defaults
    malformed = false;
    path_part_decoded = TQString();
    search_part = TQString();
    ref_part = "";
    bNoPath = false;

    // Empty or Null string ?
    if ( url.isEmpty() )
    {
      malformed = true;
      return;
    }
    // Only allow valid URL's that begin with "/". (Dawit A.)
    if ( url[0] == '/' && url.find (QRegExp ("^//[a-zA-Z0-9]+.*")) == -1 )
    {
	// Create a light weight URL with protocol
	path_part_decoded = _url;
	path_part = path_part_decoded.data();
       cleanPath();  // clean path before doing anything else!!
	KURL::encodeURL( path_part );
	protocol_part = "file";
	return;
    }
    
    // We need a : somewhere to determine the protocol
    // ":" Cannot be the first character either! (Dawit A.)
    int pos = url.find( ":" );
    if ( pos <= 0 )
    {
	malformed = true;
	return;
    }
    protocol_part = url.left( pos ).lower();

    if ( protocol_part == "info" || protocol_part == "mailto" || 
	 protocol_part == "man" || protocol_part == "news" )
    {
	path_part = url.mid( pos + 1, url.length() );
	detach();
	return;
    }
    
    // Is there something behind "protocol:" ?
    // The minimal valid URL is "file:/"
    if ( static_cast<int>(url.length()) < pos + 2 )
    {
	malformed = true;
	return;
    }

    // [KDE1 Revival 2026] pos 是 find 返回的 UTF-16 码元下标，strncmp 走的是 UTF-8 字节流；
    // 协议名之前出现非 ASCII 字符（畸形 URL）时二者不等。字节偏移另算。
    const char *urlBytes = url.data();
    const char *urlColon = urlBytes ? strchr( urlBytes, ':' ) : 0;
    if ( strncmp( urlColon ? urlColon : urlBytes + pos, ":/", 2 ) != 0 )
    {
	malformed = true;
	return;
    }

    pos += 2;
    int pos2;
    // Do we have a host part ?
    if ( url.data()[pos] == '/' )
    {
	// Find end of host string
	pos2 = url.find( '/', pos + 1);
	// We dont have a path ?
	if ( pos2 == -1 )
	{
	    host_part = url.mid( pos + 1, url.length() );
	    pos2 = url.length();
	}
	else
	{
	    host_part = url.mid( pos + 1, 
				 (( pos2 == -1) ? url.length() : pos2) 
				 - pos - 1);
	}
				 
    }
    else
    {
	host_part = "";
	// Go back to the '/'
	pos2 = pos - 1;
    }

    if ( host_part.length() > 0 )
    {    
	int j = host_part.find( "@" );
	if ( j != -1 )
	{	
	    int i = host_part.find( ":" );
	    if ( i != -1 && i < j )
	    {
		user_part = host_part.left( i );
		passwd_part = host_part.mid( i + 1, j - i - 1 );
		host_part = host_part.mid( j + 1, host_part.length() );
	    }
	    else
	    {
		user_part = host_part.left( j );
		passwd_part = "";
		host_part = host_part.mid( j + 1, host_part.length() );
	    }
	}
	else
	{
	    passwd_part = "";
	    user_part = "";
	}
    }
    else
    {
	passwd_part = "";
	user_part = "";
    }
  
    // find a possible port number
    int p = host_part.find(":");
    if ( p != -1 )
    {
	port_number = host_part.right( host_part.length() - (p + 1) ).toInt();
	host_part = host_part.left( p );
    }
    else
    {
	port_number = 0;
    }
    
    // Find the path
    if( pos2 < static_cast<int>(url.length()) && pos2 != -1)
    {
	QRegExp exp( "[a-zA-Z]+:" );
	int pos3 = url.findRev( '#' );
	// Is there a) no reference or b) only a subprotocol like file:/tmp/arch.tgz#tar:/usr/
	if ( pos3 == -1 || exp.match( url, pos3 + 1 ) != -1 )
	{
	    path_part = url.mid( pos2, url.length() );
        }
	else if ( pos3 > pos2 ) 
	{
	    path_part = url.mid( pos2, pos3 - pos2 );
	    ref_part = url.mid( pos3 + 1, url.length() );
	    // if (path_part.right(1) == "/")  no filename and a reference
	    // malformed = true;
	}
	else
	{
	    malformed = true;
	    return;
	}
	bNoPath = false;
    }
    else
    {
	path_part = "/";
	// indicate that we did not see a path originally
	bNoPath = true;
	ref_part = "";
    } 

    if ((protocol_part == "http") || (protocol_part == "imap4") || (protocol_part == "pop3") || (protocol_part == "https"))
    {
        p = path_part.find('?');
        if (p != -1)
        {
            search_part = path_part.mid( p + 1, path_part.length() );
            path_part = path_part.left( p);
        }
    }
    else
    {
      cleanPath();
    }
    
    /* ip-schemepart, login, see RFC1738                   */
    /* Syntax [<user>[":"<password>]"@"]<host>[":"<port>]] */
    /* Note that both user and password may be encoded.    */
    // login    -> [userpart@]hostpart 
    // hostpart -> Host[:Port]
    // userpart -> User[:Pass]

    detach();
}

KURL::KURL( const char* _protocol, const char* _host, 
			const char* _path, const char* _ref)
{
    protocol_part = _protocol;
    host_part = _host;
    path_part = _path;
    ref_part  = _ref;
    malformed = false;
}     

bool KURL::hasSubProtocol()
{
    return ( !path_part.isNull() && 
	     strchr( path_part, '#' ) != 0L );
}

const char* KURL::directory( bool _trailing )
{
    // Calculate only on demand
    if ( path_part.right( 1 )[0] == '/' )
	dir_part = path_part.copy();
    else
    {
	QString p = path_part;
	if ( !_trailing )
	    if ( p.right( 1 )[0] == '/' )
		p = p.left( p.length() - 1 );
	int i = p.findRev( "/" );
	if ( i == -1 )
	    // Should never happen
	    dir_part = "/";
	else
	    dir_part = p.left( i + 1 );
    }

    return dir_part.data();
}

const char* KURL::host() const 
{
    if (host_part.isNull()) 
	return "";
    else 
	return host_part.data();
}

KURL::~KURL() {

}

const char* KURL::path() const
{ 
    if (path_part.isNull()) 
	return "";
    else {
        KURL *that = const_cast<KURL*>(this);
        if (that->path_part_decoded.isNull()) {
	    that->path_part_decoded = path_part.copy();
	    KURL::decodeURL(that->path_part_decoded);
	}
	return path_part_decoded.data();
    }
}

const char* KURL::httpPath() const
{ 
    if (path_part.isNull()) 
	return "";
    else {
	return path_part.data();
    }
}

const char* KURL::searchPart() const
{ 
    if (search_part.isNull()) 
	return 0L;
    else {
	return search_part.data();
    }
}

const char* KURL::protocol() const 
{ 
    if (protocol_part.isNull()) 
	return ""; 
    else 
	return protocol_part.data(); 
}

void KURL::setProtocol( const char* newProto) 
{ 
    protocol_part = newProto; 
}

void KURL::setSearchPart( const char* _searchPart) 
{ 
    search_part = _searchPart; 
}

const char* KURL::reference() const 
{ 
    if (ref_part.isNull()) 
	return "";
    else 
	return ref_part.data(); 
}

const char* KURL::user() const
{ 
    if (user_part.isNull()) 
	return "";
    else 
	return user_part.data(); 
}

unsigned int KURL::port() const 
{
    return port_number;
}

const char* KURL::passwd() const
{ 
    if (passwd_part.isNull()) 
	return "";
    else 
	return passwd_part.data(); 
}

void KURL::setPath( const char *newPath )
{
	path_part = newPath;
	/* [KDE1 Revival 2026] path() 会把解码后的路径缓存在 path_part_decoded，原实现改路径却不重置缓存，
	 * 之后调 path()/filename() 仍得旧路径；与 parse()/cd() 一致地置空 */
	path_part_decoded = TQString();
}

void KURL::setHost( const char *newHost )
{
	host_part = newHost;
}

void KURL::setPassword( const char *password )
{
    passwd_part = password;
}

void KURL::setUser( const char *newUser )
{
    user_part = newUser;
}

void KURL::setPort( const unsigned int newPort )
{
    port_number = newPort;
}

bool KURL::cdUp( bool zapRef ) 
{
    if( zapRef) 
	setReference("");
    return cd( "..");
}

bool KURL::operator==( const KURL &_url) const
{
   return _url.url() == url();
}

const char* KURL::directoryURL( bool _trailing )
{
    QString u = url();
    
    // Calculate only on demand
    if ( u.right( 1 )[0] == '/' && ( _trailing || u.right(2) == ":/" ) )
	dir_part = u.data();
    else
    {
	if ( !_trailing && u.right( 1 ) == "/" && u.right(2) != ":/" )
	    u.truncate( u.length() -1 );
	int i = u.findRev( "/" );
	if ( i == -1 )
	    // Should never happen
	    dir_part = "/";
	else
	    dir_part = u.left( i + 1 );
    }

    return dir_part.data();
}

QString KURL::url() const
{

    QString url = protocol_part.copy();

    if( !host_part.isEmpty() ) 
    {
	url += "://";   
	if ( !user_part.isEmpty() )
	{
	    url += user_part.data();
	    if ( !passwd_part.isEmpty() )
	    {
		url += ":";
		url += passwd_part.data();
	    }      
	    url += "@";
	}    
	url += host_part;
	
	if ( port_number != 0 )
	{
	    QString tmp(url.data());
	    url.sprintf("%s:%d",tmp.data(),port_number);
	}
    }
    else
	url += ":";
    
    if( !path_part.isEmpty() && hasPath() )
	url += path_part; 

    if( !search_part.isNull())
    {
	if(path_part.isEmpty() || !hasPath() )
	    url += "/";
    	url += "?" + search_part;
    }

    if( !ref_part.isEmpty() )
    {
	if(path_part.isEmpty() || !hasPath() )
	    url += "/";
	url += "#" + ref_part;
    }
    
    return url;
}

const char* KURL::filename()
{
    if ( path_part.isEmpty() )
	return "";
    
    if ( path_part == "/")
	return "";
    
    if (path_part_decoded.isNull()) {
	path_part_decoded = path_part.copy();
	KURL::decodeURL(path_part_decoded);
    }
    /* [KDE1 Revival 2026] 伪代码：
     *   pos ← 解码路径里最后一个 '/' 的字符下标
     *   文件名缓冲 ← 解码路径.mid(pos + 1)      （按字符切，天然落在字符边界）
     *   返回该缓冲的 C 字符串
     * 原实现 return path_part_decoded.data() + pos + 1 把"字符下标"当"字节偏移"
     * 用：TQt3 的 data() 是 UTF-8 字节流，路径里只要有中文目录（~/桌面、~/下载
     * 等 XDG 中文目录全是），取到的就是半个字符开头的残串——实测
     * "/home/user/桌面/.directory" 被取成 "面/.directory"，于是 kfm 的隐藏文件
     * 判断（left(1) != "."）失效，.directory 被当桌面图标显示；一切依赖文件名
     * 的逻辑（类型识别、打开方式、隐藏文件）在中文路径下连带出错。 */
    int pos = path_part_decoded.findRev( "/" );
    filename_part_decoded = path_part_decoded.mid( pos + 1 );
    return filename_part_decoded;
}
    
bool KURL::cd( const char* _dir, bool zapRef)
{
    if ( !_dir )
	return false;
    
    path_part_decoded = TQString();

    // Now we have a path for shure
    bNoPath = ( _dir[0] == 0);
    if (( _dir[0] == '~' ) && ( protocol_part == "file" ))
    {
	path_part = getenv( "HOME" );
	path_part += "/";
	path_part += _dir + 1;
    }
    else
    {
	if ( path_part.right(1)[0] != '/' && _dir[0] != '/' )
	    path_part += "/";
	if ( _dir[0] == '/' )
           path_part = _dir;
	else
	path_part += _dir;
	// Enable KURL to correctly resolve relative URLs that
	// contain query and/or fragment (aka reference) parts -
	// refer to RFC 2396 section 5. (Dawit A)
	int srh_loc = path_part.find ("?");
	int ref_loc = path_part.find ("#");
	if ( srh_loc >= 0 )
	{
	   if ( ref_loc > srh_loc && !zapRef )
	   {
	      /* [KDE1 Revival 2026] mid() 第二实参是长度，原来把 '#' 的位置当长度传入（它总是 ≥ 查询串长度，
	       * 因而 search_part 总是吞进 "#ref"），应为 ref_loc - srh_loc - 1 */
	      search_part = path_part.mid (srh_loc+1, ref_loc - srh_loc - 1);
	      ref_part =  path_part.mid (ref_loc+1, path_part.length());
	   }
	   else
	      search_part = path_part.mid (srh_loc+1, path_part.length());
	   path_part = path_part.mid (0, srh_loc);
	}
	else if ( ref_loc >= 0 && !zapRef )
	{
	   ref_part = path_part.mid (ref_loc+1, path_part.length());
	   path_part = path_part.mid (0, ref_loc);
	}
    }

    if ( zapRef )
	setReference( "" );

    cleanPath();
    
    return true;
}

bool KURL::setReference( const char* _ref)
{
    // We cant have a referece if we have no path (other than /)
    // if( path_part.isNull() || path_part.data()[0] == 0 )
    // return false;
    ref_part = _ref;
    return true;
}

KURL& KURL::operator=( const KURL &u)
{
  port_number = u.port_number;
  malformed = u.malformed;
  protocol_part = u.protocol_part;
  host_part = u.host_part;
  path_part = u.path_part;
  search_part = u.search_part;
  ref_part = u.ref_part;
  bNoPath = u.bNoPath;
  path_part_decoded = u.path_part_decoded;
  filename_part_decoded = u.filename_part_decoded;
  dir_part = u.dir_part;
  user_part = u.user_part;
  passwd_part = u.passwd_part;
  
  detach();
  return *this;
}

KURL& KURL::operator=( const char *_url )
{
    parse( _url );
    return *this;
}

QString KURL::parentURL()
{
    QRegExp exp( "[a-zA-Z]+:" );
    QString str = url();
    
    int i = str.length();
    while( ( i = str.findRev( "#", i) ) != -1 )
    {
	if ( exp.match( str.data(), i + 1 ) != -1 )
	    return QString( str.left( i ) );
	i--;
    }
        
    return QString( str.data() );
}

QString KURL::childURL()
{
    QRegExp exp( "[a-zA-Z]+:" );
    QString str = url();
    
    int i = str.length();
    while( ( i = str.findRev( "#", i) ) != -1 )
    {
	if ( exp.match( str.data(), i + 1 ) != -1 )
	    /* [KDE1 Revival 2026] 同 filename()：i 是字符下标，不能当字节偏移去切
	     * str.data()；按字符取后缀。 */
	    return str.mid( i + 1 );
	i--;
    }

    return QString();
}
    
QString KURL::nestedURL()
{
    QString s = childURL();
    if ( s.isEmpty() )
	return url();
    return s;
}

void KURL::cleanPath()
{
    if ( path_part.isEmpty() )
	return;

    // Did we have a trailing '/'
    int len = path_part.length();
    bool slash = false;
    if ( len > 0 && path_part.right(1)[0] == '/' )
	slash = true;
    
    path_part = QDir::cleanDirPath( path_part );

    // Restore the trailing '/'
    len = path_part.length();
    if ( len > 0 && path_part.right(1)[0] != '/' && slash )
	path_part += "/";
}

bool KURL::isLocalFile() 
{
    if (protocol_part != "file")
	return false;

    if (hasSubProtocol())
	return false;

    return host_part.isEmpty();
}
