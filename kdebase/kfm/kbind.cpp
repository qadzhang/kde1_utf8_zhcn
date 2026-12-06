/*
 * "$Id"
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-08-29] pixmapCache 由 QPixmapCache 改为自有 QDict<QPixmap>：
//   修复 TQt3 全局像素图缓存超限自动回收导致的桌面图标点击 SEGV（详见 kbind.h 成员注释）

#include <qdir.h>

#include <sys/types.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <sys/resource.h>
 
#include <limits.h>
#include <fcntl.h>
#include <dirent.h>
#include <errno.h>
#include <stddef.h>
#include <unistd.h>

#include <qmsgbox.h>
#include <qtstream.h>

#include <kurl.h>
#include <klocale.h>
#include <kstring.h>

#include "kbind.h"
#include <ntqbitmap.h> /* [KDE1 Revival 2026] ICO BMP 掩码 */

/* [KDE1 Revival 2026] kfm_pixmap_load/kfm_load_ico 前置声明
 *（定义在本文件 KMimeBind::getPixmap 之前；line 124 装载点先于定义） */
static bool kfm_load_ico( QPixmap *pm, const char *path );
static bool kfm_pixmap_load( QPixmap *pm, const char *path );
static bool kfm_ico_decode_bmp( QPixmap *pm, const uchar *data,
				unsigned long size );
#include "kfmpaths.h"
#include "kfmprops.h"
#include "kfmgui.h"
#include "config-kfm.h"
#include "kfmexec.h"
#include "utils.h"

#include "config.h"

// 类型与 kbind.h 中 pixmapCache 成员同步改为 QDict（原因详见该成员注释）
QDict<QPixmap>* KMimeType::pixmapCache = 0L;

KMimeMagic* KMimeType::magic = 0L;

QList<KMimeType> *types;
// This types bindings apply to every file or directory which protocol matches
// the protocol of the binding.
KMimeType *defaultType;
KMimeType *kdelnkType;
KMimeType *folderType;
KMimeType *execType;
KMimeType *batchType;
KMimeType *lockedfolderType;
KMimeType *PipeType;
KMimeType *SocketType;
KMimeType *CDevType;
KMimeType *BDevType;   

QList<KMimeBind> *KMimeBind::s_lstBindings;

QPixmap* emptyPixmap = 0L;

void KMimeBind::InitStatic()
{
  s_lstBindings = new QList<KMimeBind>;
  if ( emptyPixmap == 0L )
    emptyPixmap = new QPixmap();
}

void KMimeType::InitStatic()
{
    if ( emptyPixmap == 0L )
	emptyPixmap = new QPixmap();
    if ( pixmapCache == 0L )
    {
	// 自有字典缓存：运行期永不清理以保证 getPixmap 返回的指针全程有效，
	// autoDelete 仅在进程退出、静态对象析构时生效（详见 kbind.h 成员注释）
	pixmapCache = new QDict<QPixmap>;
	pixmapCache->setAutoDelete( TRUE );
    }
}    

/***************************************************************
 *
 * KMimeType
 *
 ***************************************************************/

KMimeType::KMimeType( const char *_mime_type, const char *_pixmap )
{
    bApplicationPattern = false;
    
    mimeType = _mime_type;
    
    pixmapName = _pixmap;

    pixmap = 0L;
}

QString KMimeType::getIconPath( const char *_icon, bool _mini )
{
    QString s;
    if ( _mini )
	s = QString("mini/") + _icon;
    else
        s = _icon;

    return kapp->getIconLoader()->getIconPath(s, true);
}
    
// We dont have a look at the URL ( the 1. parameter )
QPixmap* KMimeType::getPixmap( const char *, bool _mini )
{
    if ( pixmap )
	return pixmap;

    const char * pixFile = getPixmapFile( _mini );
    pixmap = pixmapCache->find( pixFile );
    if ( pixmap == 0L )
    {
	pixmap = new QPixmap;
	kfm_pixmap_load( pixmap, pixFile );
	pixmapCache->insert( pixFile, pixmap );
    }
    
    return pixmap;
}

const char* KMimeType::getPixmapFile( bool _mini )
{
    if ( _mini )
    {
        if ( miniPixmapFile.isEmpty() )
        {
            miniPixmapFile = getIconPath( pixmapName, true );
            HTMLImage::cacheImage( miniPixmapFile.data() );
        }
        return miniPixmapFile;
    }
    else
    {
        if ( pixmapFile.isEmpty() )
        {
            pixmapFile = getIconPath( pixmapName );
            HTMLImage::cacheImage( pixmapFile.data() );
        }
        return pixmapFile;
    }
}

KMimeType* KMimeType::getMagicMimeType( const char *_url )
{
    KMimeType *type = KMimeType::findType( _url );
    if ( type != defaultType )
	return type;

    if ( strncmp( _url, "file:/", 6 ) != 0 && _url[0] != '/' )
	return type;

    KURL u( _url );
    // Not a tar file ?
    if ( u.hasSubProtocol() )
	return type;
    
    QString path( u.path() );
    KMimeMagicResult* result = KMimeType::findFileType( path );

    // Is it a directory or dont we know anything about it ?
    if ( result->getContent() == 0L || strcmp( "inode/directory", result->getContent() ) == 0 ||
	 strcmp( "application/octet-stream", result->getContent() ) == 0 )
	return type;
    
    KMimeType *type2 = KMimeType::findByName( result->getContent() );
    if ( type2 )
	return type2;
    
    return type;
}

const char* KMimeType::getPixmapFileStatic( const char *_url, bool _mini )
{
    return KMimeType::getMagicMimeType( _url )->getPixmapFile( _url, _mini );
}

void KMimeType::initKMimeMagic()
{
    // Magic file detection init
    QString mimefile = kapp->kde_mimedir();
    mimefile += "/magic";
    magic = new KMimeMagic( mimefile );
    magic->setFollowLinks( TRUE );
}

bool KMimeType::isDefault()
{
    return ( this == defaultType );
}

void KMimeType::initMimeTypes( const char* _path )
{   
    DIR *dp;
    struct dirent *ep;
    dp = opendir( _path );
    if ( dp == 0L )
	return;
    
    // Loop thru all directory entries
    while ( (ep = readdir( dp ) ) != 0L )
    {
	if ( strcmp( ep->d_name, "." ) != 0 && strcmp( ep->d_name, ".." ) != 0 )
	{
	    QString tmp = ep->d_name;

	    QString file = _path;
	    file += "/";
	    file += ep->d_name;
	    struct stat buff;
	    stat( file.data(), &buff );
	    if ( S_ISDIR( buff.st_mode ) )
                initMimeTypes( file.data() );

	    else if ( tmp.length() > 7 && tmp.right( 7 ) == ".kdelnk")
	    {
		KSimpleConfig config( file, true );
		config.setGroup( "KDE Desktop Entry" );
		
		QString mime = config.readEntry( "MimeType" );

		// Skip this one ?
		if ( mime.isEmpty() )
		{
		    // If we don't have read access, we'll skip quietly.
		    if ( access( file.data(), R_OK ) )
		       continue;

		    QString tmp;
		    tmp.sprintf( "%s\n%s\n%s", i18n( "The mime type config file " ),
				 file.data(), i18n("does not contain a MimeType=... entry" ) );
		    QMessageBox::warning( 0, i18n( "KFM Error" ), tmp );
		    continue;
		}

		// Get a ';' separated list of all pattern
		QString pats = config.readEntry( "Patterns" );
		QString icon = config.readEntry( "Icon" );
		QString defapp = config.readEntry( "DefaultApp" );
		QString comment = config.readEntry( "Comment" );

		// Is this file type already registered ?
		KMimeType *t = KMimeType::findByName( mime.data() );
		// If not then create a new type
		if ( t == 0L )
		{
		    if ( icon.isEmpty() )
			icon = KMimeType::getDefaultPixmap();
		    
		    if ( mime == "inode/directory" )
			types->append( t = new KFolderType( mime.data(), icon.data() ) );
		    else if ( mime == "application/x-kdelnk" )
			types->append( t = new KDELnkMimeType( mime.data(), icon.data() ) );
		    else if ( mime == "application/x-executable" ||
			      mime == "application/x-shellscript" )
			types->append( t = new ExecutableMimeType( mime.data(), icon.data() ) );
		    else
			types->append( t = new KMimeType( mime.data(), icon.data() ) );

		    // Set the default binding
		    if ( !defapp.isNull() && t != 0L )
			t->setDefaultBinding( defapp.data() );
		    t->setComment( comment.data() );
		
		    int pos2 = 0;
		    int old_pos2 = 0;
		    while ( ( pos2 = pats.find( ";", pos2 ) ) != - 1 )
		    {
			// Read a pattern from the list
			QString name = pats.mid( old_pos2, pos2 - old_pos2 );
			if ( t != 0L )
			    t->addPattern( name.data() );
			pos2++;
			old_pos2 = pos2;
		    }
		}
            }
        }
    }
    closedir(dp);
}

void KMimeType::init()
{
    types = new QList<KMimeType>;
    types->setAutoDelete( true );

    // Read the application bindings in the local directories
    QString path = kapp->localkdedir();
    path += "/share/mimelnk";
    initMimeTypes( path.data() );
    
    // Read the application bindings in the global directories
    path = kapp->kde_mimedir();
    initMimeTypes( path.data() );

    // Otherwise we are not allowed to call 'errorMissingMimeType'
    defaultType = 0L;
    // Try to find the default type
    if ( ( defaultType = KMimeType::findByName( "application/octet-stream" ) ) == 0L )
	errorMissingMimeType( "application/octet-stream", &defaultType );

    // No default type ?
    if ( defaultType == 0L )
	defaultType = new KMimeType( "application/octet-stream", getDefaultPixmap() );

    // No Mime-Types installed ?
    // Lets do some rescue here.
    if ( types->count() == 0 )
    {
	QMessageBox::warning( 0, i18n( "KFM Error" ),
			      i18n( "No mime types installed!" ) );
	
	// Lets have at least the default for all
	// and dont bother the user any longer
	folderType = defaultType;
	lockedfolderType = defaultType;	
	BDevType = defaultType;
	CDevType = defaultType;
	SocketType = defaultType;
	PipeType = defaultType;
	batchType = defaultType;
	execType = defaultType;
	kdelnkType = defaultType;
    }
    else
    {
	if ( ( folderType = KMimeType::findByName( "inode/directory" ) ) == 0L )
	    errorMissingMimeType( "inode/directory", &folderType );
	if ( ( lockedfolderType = KMimeType::findByName( "inode/directory-locked" ) ) == 0L )
	    errorMissingMimeType( "inode/directory-locked", &lockedfolderType );
	if ( ( BDevType = KMimeType::findByName( "inode/blockdevice" ) ) == 0L )
	    errorMissingMimeType( "inode/blockdevice", &BDevType );
	if ( ( CDevType = KMimeType::findByName( "inode/chardevice" ) ) == 0L )
	    errorMissingMimeType( "inode/chardevice", &CDevType );
	if ( ( SocketType = KMimeType::findByName( "inode/socket" ) ) == 0L )
	    errorMissingMimeType( "inode/socket", &SocketType );
	if ( ( PipeType = KMimeType::findByName( "inode/fifo" ) ) == 0L )
	    errorMissingMimeType( "inode/fifo", &PipeType );
	if ( ( batchType = KMimeType::findByName( "application/x-shellscript" ) ) == 0L )
	    errorMissingMimeType( "application/x-shellscript", &batchType );
	if ( ( execType = KMimeType::findByName( "application/x-executable" ) ) == 0L )
	    errorMissingMimeType( "application/x-executable", &execType );
	if ( ( kdelnkType = KMimeType::findByName( "application/x-kdelnk" ) ) == 0L )
	    errorMissingMimeType( "application/x-kdelnk", &kdelnkType );
    }
    
    // Read the application bindings in the global directories
    path = kapp->kde_appsdir();
    KMimeBind::initApplications( path.data() );

    // Read the application bindings in the local directories
    path = kapp->localkdedir();
    path += "/share/applnk";
    KMimeBind::initApplications( path.data() );
}

void KMimeType::errorMissingMimeType( const char *_type, KMimeType **_ptr )
{
    QString tmp = i18n( "Could not find mime type\n" );
    tmp += _type;
    
    QMessageBox::warning( 0, i18n( "KFM Error" ), tmp );
    
    *_ptr = defaultType;
}
    
void KMimeType::clearAll()
{
    KMimeBind::clearBindingList();
    
    delete types;
}

void KMimeType::append( KMimeBind *_bind )
{
    bindings.append( _bind );
}

KMimeType* KMimeType::getFirstMimeType()
{
    return types->first();
}

KMimeType* KMimeType::getNextMimeType()
{
    return types->next();
}

KMimeType* KMimeType::findByPattern( const char *_pattern )
{
    KMimeType *typ;
    
    for ( typ = types->first(); typ != 0L; typ = types->next() )
    {
	QStrList & pattern = typ->getPattern();
	char *s;
	for ( s = pattern.first(); s != 0L; s = pattern.next() )
	    if ( strcmp( s, _pattern ) == 0 )
		return typ;
    }

    return 0L;
}

KMimeType* KMimeType::findByName( const char *_name )
{
    KMimeType *typ;
    
    for ( typ = types->first(); typ != 0L; typ = types->next() )
    {
	if ( strcmp( typ->getMimeType(), _name ) == 0 )
	    return typ;
    }

    return 0L;
}

KMimeType* KMimeType::findType( const char *_url )
{
    KURL u( _url );
    if ( u.isMalformed() )
	return defaultType;

    // Used to store a modified value for _url.
    QString tmp( _url );
    
    // Is it really a directory ?
    if ( KIOServer::isDir( _url ) > 0 )
    {
	// File on the local hard disk ?
	if ( strcmp( u.protocol(), "file" ) == 0 && !u.hasSubProtocol() )
	{   
	    QString path = u.path();
	    if ( access( path, R_OK|X_OK ) < 0 )
		return lockedfolderType;
	}
	else
	{
	    // Is it a directory in a tar file ?
	    KURL u2( u.nestedURL() );
	    if ( strcmp( u2.protocol(), "tar" ) == 0 )
		// Those directories are always accessible
		return folderType;
	    
	    QString user = u.user();
	    if ( user.data() == 0L || user.data()[0] == 0 )
		user = "anonymous";
	    KIODirectoryEntry *e = KIOServer::getKIOServer()->getDirectoryEntry( _url );
	    if ( e != 0L )
	    {
		if ( !e->mayRead( user.data() ) || !e->mayExec( user.data() ) )
		    return lockedfolderType;
	    } 
	}    
	return folderType;
    }              

    // Some of the *.kdelnk files have special hard coded bindings like
    // mouting/unmounting of devices.
    if ( tmp.length() > 7 && tmp.right(7) == ".kdelnk" )
	return kdelnkType;
    
    // Links may appear on the local hard disk only. If this is a link
    // we will use the file/dir the link is pointing to to determine
    // the file type.
    if ( strcmp( u.protocol(), "file" ) == 0 && ( u.reference() == 0L || *(u.reference()) == 0 ) )
    {
	// Is it a link?
	struct stat lbuff;
	char buffer[ 1024 ];
	lstat( u.path(), &lbuff );
	    
	// If we have a link, we want to have the icon matching
	// the filename to which the link is pointing.
	if ( S_ISLNK( lbuff.st_mode ) )
	{
	    QDir d( u.path() );
	    d.cd("..");
	    int n = readlink( u.path(), buffer, 1022 );
	    if ( n > 0 )
	    {
		buffer[ n ] = 0;
		// Is it a directory ?
		if ( !d.cd( buffer ) )
		{
		    QFileInfo fi( d, buffer );
		    tmp = "file:";
		    tmp += fi.absFilePath().data();
		}
		else
		{
		    tmp = "file:";
		    tmp += d.absPath().data();
		}
		// Change the URL 
		_url = tmp.data();
		KURL u2( _url );
		u = u2;
	    }
	}
    }

    QString filename;
    // Do we have a nested URL perhaps ?
    if ( u.reference() != 0L && *(u.reference()) != 0 )
    {
	KURL u3( u.nestedURL() );
	filename = u3.filename();
    }
    else
	filename = u.filename();

    KMimeType *typ=0L;
    for ( typ = types->first(); typ != 0L; typ = types->next() )
    {
	QStrList& pattern = typ->getPattern();
	char *s;
	for ( s = pattern.first(); s != 0L; s = pattern.next() )
	{
	    int pattern_len = strlen( s );
            if (!pattern_len)
               continue;
	    /* [2026-08-31] 字节长度修正：filename 是 TQString——length() 是
	       UTF-16 字符数而 data() 是 UTF-8 字节流。中文名（如 单击测试.png
	       = 9 字符 17 字节）用字符数去索引字节流做 "*.png" 后缀匹配，比对
	       落在字符串中段 → 永不失配成功 → 回落 octet-stream → 双击无反应
	       （用户报障"基本没有文件类型能打开"的中文文件名侧根因） */
	    int len = filename.data() ? strlen( filename.data() ) : 0;	

	    if ( s[ pattern_len - 1 ] == '*' && len + 1 >= pattern_len )
	    {
		if ( strncmp( filename.data(), s, pattern_len - 1 ) == 0 )
		    return typ;
	    }
	    if ( s[ 0 ] == '*' && len + 1 >= pattern_len )
		if ( strncmp( filename.data() + len - pattern_len + 1, s + 1, pattern_len - 1 ) == 0 )
		    return typ;
	    if ( strcmp( filename.data(), s ) == 0 )
		return typ;
	}
    }

    // Since mounted ms file systems often set the executable flag without
    // providing real executables, we first check the extension before looking
    // at the flags.
    // Executable ? Must be on the local drive.
    if ( strcmp( u.protocol(), "file" ) == 0 && !u.hasSubProtocol() )
    {
	QString path( u.path() );
	
	struct stat buff;
	// Can we make a stat ?
	if ( stat( path.data(), &buff ) == 0 )
	{
	    if ( S_ISFIFO( buff.st_mode ) )
		return PipeType;
	    if ( S_ISSOCK( buff.st_mode ) )
		return SocketType;
	    if ( S_ISCHR( buff.st_mode ) )
		return CDevType;
	    if ( S_ISBLK( buff.st_mode ) )
		return BDevType;  

	    if ( ( buff.st_mode & ( S_IXUSR | S_IXGRP | S_IXOTH ) ) != 0 )
	    {
		FILE *f = fopen( path, "rb" );
		if ( f == 0 )
		    return execType;
		char buffer[ 24 ];
		int n = fread( buffer, 1, 23, f );
		fclose( f );
		if ( n < 0 )
		    return execType;
		buffer[ n ] = 0;
		/* [KDE1 Revival 2026] 带执行位的桌面条目文件放行到内容 magic：
		 * 现代 .desktop 常带 +x（用户自建启动器、deepin/玲珑应用安装即
		 * 777），1999 年不存在这种形态——原逻辑直落 execType，双击后把
		 * INI 文本当 shell 脚本逐行执行（真机钉钉报障实锤：sh 报
		 * '%u: not found'）。检测到桌面条目文件头（三种历史形态）即返回
		 * defaultType，让上层 getMagicMimeType 走内容 magic（share/magic
		 * 的 [Desktop Entry]→application/x-kdelnk 规则）——由 types 注册
		 * 表返回带完整图标/执行行为的 KDELnkMimeType 实例。曾直接返回
		 * kdelnkType 指针，实测与 magic 路径实例不同源，图标退化成通用
		 * 小图（34x27 小窗难以命中）。 */
		if ( strncmp( buffer, "[Desktop Entry]", 15 ) == 0
		     || strncmp( buffer, "[KDE Desktop Entry]", 19 ) == 0
		     || strncmp( buffer, "# KDE Config File", 17 ) == 0 )
		    return defaultType;
		// Is it a batchfile
		if ( strncmp( buffer, "#!", 2 ) == 0 )
		    return batchType;
		// It is a binary executable
		return execType;
	    }
	}
    }
    
    return defaultType;
}

/**
 * TODO: Some of this code belonks in KDELnkMimeType and others.
 */
void KMimeType::getBindings( QStrList &_list, QList<QPixmap> &_pixlist, const char *_url, int _isdir )
{
    KURL u( _url );
    if ( u.isMalformed() )
	return;

    // Used to store a new value for _url
    QString tmp;
    
    // Is it a regular file ?
    QString path( u.path() );
    struct stat buff;
    stat( path.data(), &buff );

    KSimpleConfig *config = 0L;

    // Don't try to open a file if not a regular file or a link
    // (No use for directories, bugs for fifos, sockets, ...)
    if ( S_ISREG( buff.st_mode ) || S_ISLNK( buff.st_mode ) )
    {
      // Yes => try to read the file as a [KDE Desktop Entry]
      config = KMimeBind::openKConfig( _url );
    }
    
    if ( config != 0L )
    {
	QString typ = config->readEntry( "Type" );
	if ( typ == "FSDevice" )
	{
	    QString dev = config->readEntry( "Dev" );
	    QString fstype = config->readEntry( "FSType" );
	    if ( !dev.isNull() && !fstype.isNull() )
	    {
		QString mp = KIOServer::findDeviceMountPoint( dev.data() );
		// The device is yet not mounted ...
		if ( mp.isNull() )
		{
		    char buff[ 1024 ];
		    strcpy( buff, fstype.data() );
		    char *p = buff;
		    while ( *p != ';' && *p != 0 )
		    {
			char *start = p;
			while ( *p != ';' && *p != 0 && *p != ',' )
			    p++;
			if ( *p == ';' )
			    *p = 0;
			else if ( *p == ',' )
			{
			    *p = 0;
			    p++;
			}
			
			// This if clause is a hack for backward copatibility
			if ( stricmp( start, "Default" ) != 0 )
			{
			    QString s( i18n( "Mount" ) );
			    s += " ";
			    s += (const char*)start;
			    _list.append( s.data() );   
			    _pixlist.append( emptyPixmap );
			}
		    }			

		    // Add default mount binding
		    QString s( i18n( "Mount" ) );
		    _list.append( s.data() );   
		    _pixlist.append( emptyPixmap );
		}
		else
		{
		    QString s( i18n( "Unmount" ) );
		    _list.append( s.data() );
		    _pixlist.append( emptyPixmap );
		}
	    }
	}
	else if ( typ == "Link" )
	{
	    QString url = config->readEntry( "URL" );
	    if ( !url.isNull() )
	    {
		tmp = url.data();
		_url = tmp.data();
		KURL u2( _url );
		u = u2;
	    }
	}
	delete config;
    }

    // A directory named dir.html for example does not have a binding to
    // netscape or arena => we check for directories first.
    // Are we really shure that it is a directory? In cases like
    // ftp://ftp.kde.org/pub/kde/qt we can not be shure.
    if ( _isdir == 1 )
    {
	KMimeBind *bind;
	for ( bind = folderType->firstBinding(); bind != 0L; bind = folderType->nextBinding() )
	{
	    _list.append( bind->getName() );
	    _pixlist.append( bind->getPixmap( true ) );
	}
    }
    // usual files
    else
    {
	KMimeType *typ = KMimeType::getMagicMimeType( _url );

// this makes it impossible to have a defaut binding (e.g. allfiles)
// without at least one mime binding  rjakob (rjakob@duffy1.franken.de)
//	if ( !typ->hasBindings() )
//	    return;

	KMimeBind *bind;
	for ( bind = typ->firstBinding(); bind != 0L; bind = typ->nextBinding() )
	{
	    _list.append( bind->getName() );
	    _pixlist.append( bind->getPixmap( true ) );
	}
	
	// Add all default bindings if we did not already do it
	if ( typ != defaultType )
	{
	    for ( bind = defaultType->firstBinding(); bind != 0L; bind = defaultType->nextBinding() )
	    {
	      _list.append( bind->getName() );
	      _pixlist.append( bind->getPixmap( true ) );
	    }
	}
    }
}

KMimeBind* KMimeType::findBinding( const char *_kdelnkName )
{
    /* Find a binding by its kdelnk name */
    KMimeBind *b;
    for ( b = bindings.first(); b != 0L; b = bindings.next() )
    {
	if ( strcmp( _kdelnkName, b->getKdelnkName() ) == 0L )
	    return b;
    }
    
    if (defaultType)
        // Also look in default bindings (allfiles, all)
        for ( b = defaultType->firstBinding(); b != 0L; b = defaultType->nextBinding() )
        {
            if ( strcmp( _kdelnkName, b->getKdelnkName() ) == 0L )
                return b;
        }
    
    return 0L;
}

/***************************************************************
 *
 * KFolderType
 *
 ***************************************************************/

const char* KFolderType::getPixmapFile( const char *_url, bool _mini )
{
    DIR *dp=NULL;
    struct dirent *ep=NULL;

    /**
     * This function is very tricky and dirty, but it is
     * designed to be as fast as possible.
     */

  /*
    QString decoded( _url );
    // Add the protocol if its is missing
    if ( decoded[0] == '/' )
	decoded.prepend( "file:" );
    KURL::decodeURL( decoded );
    */

    // Is this a file located in a tar archive ?
    // This is a preliminary and dirty check, but it
    // is fast!
    if ( strstr( _url, "#tar:/" ) != 0L )
    {
	// Now we check wether the preliminary test was right ...
	KURL u( _url );
	if ( !u.isMalformed() )
	{
	    // Get the last subprotocol
	    QString child = u.childURL();
	    // Do we really have some subprotocol ?
	    if ( !child.isEmpty() )
	    {
		KURL u2( child );
		// is "tar" the last subprotocol ?
		if ( strcmp( u2.protocol(), "tar" ) == 0 )
		    // We return an folder icon. Otherwise
		    // we would get a folder icon with access denied!!!
		    return folderType->getPixmapFile( _mini );
	    }
	}
    }
    
    // Not a pure local file ? ( this is a quick hack, KURL is too slow )
    if ( *_url != '/' && ( strncmp( _url, "file:", 5 ) != 0 || strchr( _url, '#' ) != 0L ) )
	return KMimeType::getPixmapFile( _url, _mini );

    // Is trash 
    bool is_trash = false;
    
    if ( *_url != '/' )
    {
      QString path = _url + 5;
      KURL::decodeURL( path );
      if ( path[ path.length() - 1 ] != '/' )
	path += "/";
      if ( path == KFMPaths::TrashPath() )
	is_trash = true;
    }
    else if ( strcmp( _url, KFMPaths::TrashPath() ) == 0 )
      is_trash = true;
    
    if ( is_trash )
    {
	// "+5" to skip "file:", this is fast :-)
        dp = opendir( KFMPaths::TrashPath() );
	// Stephan: Congratulation Torben for this trick :-)
	// Torben: Thanks!
        ep=readdir( dp );
        ep=readdir( dp );      // ignore '.' and '..' dirent
	ep=readdir( dp );      
	bool empty = (ep == 0); // no third file
	// or third file is .directory and no fourth file
	if (!empty && !strcmp(ep->d_name, ".directory")) 
	    empty = (readdir(dp) == 0L);
	if ( empty ) // empty directory
        {
           k1_pixfile_hold = getIconPath( "kfm_trash.xpm", _mini );
	   closedir( dp );
	   return k1_pixfile_hold.data();
         }
         else
         {
	   k1_pixfile_hold = getIconPath( "kfm_fulltrash.xpm", _mini );
	   closedir( dp );
	   return k1_pixfile_hold.data();
         }
    }
    
    // Skip "file:" =>  "+5"
    QString n;
    if ( *_url != '/' )
    {
      n = _url + 5;
      KURL::decodeURL( n );
    }
    else 
      n = _url;
    
    if ( n[ n.length() - 1 ] != '/' )
	n += "/";
    n += ".directory";

    QFile f( n.data() );
    if ( !f.open( IO_ReadOnly ) )
	return KMimeType::getPixmapFile( _url, _mini );
    f.close();

    KSimpleConfig config( n, true );
    config.setGroup( "KDE Desktop Entry" );

    QString icon;
    if ( _mini )
      icon = config.readEntry( "MiniIcon" );
    else
      icon = config.readEntry( "Icon" );
    
    if ( icon.isEmpty() )
	return KMimeType::getPixmapFile( _url, _mini );

    k1_pixfile_hold = getIconPath( icon, _mini );

    return k1_pixfile_hold.data();
}

QPixmap* KFolderType::getPixmap( const char *_url, bool _mini )
{
    const char *_pixmapFile = getPixmapFile( _url, _mini );
    pixmap = pixmapCache->find( _pixmapFile );
    if ( pixmap == 0L )
    {
	pixmap = new QPixmap;
	kfm_pixmap_load( pixmap, _pixmapFile );
	pixmapCache->insert( _pixmapFile, pixmap );
    }
    
    return pixmap;
}

QString KFolderType::getComment( const char *_url )
{
    if ( strncmp( _url, "file:", 5 ) != 0 )
	return QString( i18n("Folder") );
  
    QString decoded( _url );
    KURL::decodeURL( decoded );
    
    QString n = decoded.data() + 5;
    if ( _url[ decoded.length() - 1 ] != '/' )
	n += "/";
    n += ".directory";

    QFile f( n.data() );
    if ( !f.open( IO_ReadOnly ) )
	  return QString( i18n("Folder") );
    
    f.close();

    KSimpleConfig config( n, true );
    config.setGroup( "KDE Desktop Entry" );
    
    QString com = config.readEntry( "Comment" );

    if ( com.isNull() )
	com = i18n("Folder");
    
    return QString( com.data() );
}

/***************************************************************
 *
 * KDELnkMimeType
 *
 ***************************************************************/

const char* KDELnkMimeType::getPixmapFile( const char *_url, bool _mini )
{
    // Try to read the file as a [KDE Desktop Entry]
    KSimpleConfig *config = KMimeBind::openKConfig( _url );
    
    if ( config != 0L )
    {
	QString typ = config->readEntry( "Type" );
	if ( typ == "FSDevice" )
	{
	    QString dev = config->readEntry( "Dev" );
	    QString icon = config->readEntry( "Icon" );	    
	    QString icon2 = config->readEntry( "UnmountIcon" );	    
	    delete config;
	    
	    if ( !dev.isEmpty() && !icon.isEmpty() && !icon2.isEmpty() )
	    {
		QString mp = KIOServer::findDeviceMountPoint( dev.data() );
		if ( mp.isNull() )
		    k1_pixfile_hold = getIconPath( icon2, _mini );
		else
		    k1_pixfile_hold = getIconPath( icon, _mini );
		return k1_pixfile_hold.data();
	    }
	}
	else
	{
	    QString icon = config->readEntry( "Icon" );
	    delete config;
	    if ( !icon.isEmpty() )
	    {
		k1_pixfile_hold = getIconPath( icon, _mini );
		return k1_pixfile_hold.data();
	    }
	}
    }
    
    return KMimeType::getPixmapFile( _url, _mini );
}

QPixmap* KDELnkMimeType::getPixmap( const char *_url, bool _mini )
{
    const char *_pixmapFile = getPixmapFile( _url, _mini );
    pixmap = pixmapCache->find( _pixmapFile );
    if ( pixmap == 0L )
    {
	pixmap = new QPixmap;
	kfm_pixmap_load( pixmap, _pixmapFile );
	pixmapCache->insert( _pixmapFile, pixmap );
    }
    
    return pixmap;
}

QString KDELnkMimeType::getComment( const char *_url )
{
    KSimpleConfig *config = KMimeBind::openKConfig( _url ); // kalle
    
    if ( config == 0L )
	return QString();
    
    QString erg = config->readEntry( "Comment" );
    delete config;
    return QString( erg.data() );
}

/***************************************************************
 *
 * KMimeBind
 *
 ***************************************************************/

KMimeBind::KMimeBind( const char * _kdelnkName, const char *_name, const char *_cmd, const char *_icon, bool _allowdefault, const char *_termOptions ) :
    name(_name), kdelnkName(_kdelnkName), cmd(_cmd), pixmap(0L), allowDefault(_allowdefault), termOptions(_termOptions)
{
    appendBinding( this );
  
    if ( _icon != 0L && *_icon != 0 )
    {
	pixmapFile = KMimeType::getIconPath( _icon );
	miniPixmapFile = KMimeType::getIconPath( _icon, true );
    }
}

QListIterator<KMimeBind> KMimeBind::bindingIterator()
{
  return QListIterator<KMimeBind>( *s_lstBindings );
}

KMimeBind* KMimeBind::findByName( const char *_name )
{
  QListIterator<KMimeBind> it = KMimeBind::bindingIterator();
  for ( ; it.current() != 0L; ++it )
  {
    if ( strcmp( it.current()->getName(), _name ) == 0 )
      return it.current();
  }

  return 0L;
}

/* [KDE1 Revival 2026] Windows .ico 图标加载（钉钉等现代应用桌面图标）
 * ┌─ What : path 为 .ico 时解析容器，取最大子图的内嵌 PNG 数据加载。
 * │  Why  : TQt3 无 ico 格式插件，QPixmap::load 对 .ico 直接失败回落
 * │        通用图标（用户实测钉钉 logo.ico 读不到）。现代 .ico 大尺寸
 * │        子图普遍为 PNG 内嵌（file 实测钉钉 8 子图 256x256 RGBA PNG），
 * │        取字节交 QPixmap::loadFromData("PNG") 即可；BMP 子图暂不
 * │        支持（回落通用图标，行为同修复前）。
 * │  Who  : kfm 全部 pixmap 装载点（桌面图标/绑定图标/菜单）
 * │  When : 每次 pixmap->load 失败前尝试；仅 .ico 后缀触发
 * │  Where: kdebase/kfm/kbind.cpp 文件局部
 * │  How  : 伪代码：
 * │          1. 6 字节头（保留字/类型=1/子图数）
 * │          2. 遍历 16 字节目录项，取 w*h 最大的子图偏移与长度
 * │          3. 读出数据，首字节 0x89 'P' 即 PNG → loadFromData
 * │          4. 任一步失败返回 false，调用方回落原 load/通用图标
 * └────────────────────────────────────────────────────────────── */
static bool kfm_load_ico( QPixmap *pm, const char *path )
{
    QString p( path );
    if ( p.right( 4 ).lower() != ".ico" )
	return false;
    FILE *f = fopen( path, "rb" );
    if ( f == 0 )
	return false;
    /* ┌─ [KDE1 Revival 2026] 以文件实际长度约束目录项的偏移/长度字段
     * │  What : 先量出 .ico 文件长度，目录项里 off+bytes 超出文件范围的直接跳过
     * │  Why  : 原码只排除 bytes==0 与 bytes>=2^28，伪造的目录项 bytes=2^28-1 会令 kfm 一次
     * │        new uchar[256MB] 再 fread 失败——桌面 .desktop 指向一个坏 .ico 即可触发内存骤增
     * │  Who  : 桌面/文件视图的 .ico 图标加载（kfm_load_ico）
     * │  When : 解析目录项时
     * │  Where: kdebase/kfm/kbind.cpp
     * │  How  : fseek/ftell 取长度 → 循环内 off > 文件长 或 bytes > 文件长-off → continue
     * └─────────────────────────────────────────────────────────────────────────── */
    unsigned long fileLen = 0;
    if ( fseek( f, 0, SEEK_END ) == 0 ) {
	long end = ftell( f );
	if ( end > 0 )
	    fileLen = (unsigned long)end;
	if ( fseek( f, 0, SEEK_SET ) != 0 ) { fclose( f ); return false; }
    }
    uchar hdr[6];
    if ( fread( hdr, 1, 6, f ) != 6 ) { fclose( f ); return false; }
    int count = hdr[4] | ( hdr[5] << 8 );
    if ( count <= 0 || count > 64 ) { fclose( f ); return false; }
    /* 选图策略（5W1H 见函数头）：
     * 桌面图标契约尺寸 ~48px。优先取 ≤64px 子图中最大者（多为
     * 48/32/24）；若全部 >64px（如只有 256 大图的现代 ico），取最
     * 小子图并 smoothScale 到 48——曾取最大子图，256px 大图直接
     * 顶穿 KRootIcon 的 88px 网格数学（负坐标出屏，真机实测
     * 264x283 窗口停在 +0-78）。 */
    long fit_wh = 0; unsigned long fit_off = 0, fit_size = 0;
    long small_wh = 0; unsigned long small_off = 0, small_size = 0;
    for ( int i = 0; i < count; i++ ) {
	uchar e[16];
	if ( fread( e, 1, 16, f ) != 16 ) break;
	int w = e[0] ? e[0] : 256;
	int h = e[1] ? e[1] : 256;
	unsigned long bytes = (unsigned long)e[8]
	    | ((unsigned long)e[9] << 8)
	    | ((unsigned long)e[10] << 16)
	    | ((unsigned long)e[11] << 24);
	unsigned long off = (unsigned long)e[12]
	    | ((unsigned long)e[13] << 8)
	    | ((unsigned long)e[14] << 16)
	    | ((unsigned long)e[15] << 24);
	if ( bytes == 0 || bytes >= (1UL<<28) )
	    continue;
	/* [KDE1 Revival 2026] 目录项必须落在文件范围内（说明见函数内块注释） */
	if ( fileLen > 0 && ( off > fileLen || bytes > fileLen - off ) )
	    continue;
	if ( w <= 64 && h <= 64 ) {
	    if ( (long)w * h > fit_wh ) {
		fit_wh = (long)w * h;
		fit_off = off; fit_size = bytes;
	    }
	} else if ( small_wh == 0 || (long)w * h < small_wh ) {
	    small_wh = (long)w * h;
	    small_off = off; small_size = bytes;
	}
    }
    /* 双通道：① ≤64px 子图（PNG 或 BMP 原生尺寸直用）；
     * ② 仅有大图时取 PNG 大图 smoothScale 48（钉钉等现代 ico：
     * 256 为 PNG、中小尺寸为 BMP——两通道互补）。 */
    bool ok = false;
    if ( fit_size > 8 ) {
	uchar *data = new uchar[ fit_size ];
	if ( fseek( f, (long)fit_off, SEEK_SET ) == 0
	     && fread( data, 1, fit_size, f ) == fit_size ) {
	    if ( data[0] == 0x89 && data[1] == 'P' )
		ok = pm->loadFromData( data, fit_size, "PNG" );
	    else
		ok = kfm_ico_decode_bmp( pm, data, fit_size );
	    if ( ok && pm->width() > 32 ) {
		TQImage k1s = pm->convertToImage();
		pm->convertFromImage( k1s.smoothScale( 32, 32 ) );
	    }
	}
	delete [] data;
    }
    if ( !ok && small_size > 8 ) {
	uchar *data = new uchar[ small_size ];
	if ( fseek( f, (long)small_off, SEEK_SET ) == 0
	     && fread( data, 1, small_size, f ) == small_size
	     && data[0] == 0x89 && data[1] == 'P' ) {
	    ok = pm->loadFromData( data, small_size, "PNG" );
	    if ( ok && pm->width() > 64 ) {
		TQImage k1img = pm->convertToImage();
		k1img = k1img.smoothScale( 48, 48 );
		pm->convertFromImage( k1img );
	    }
	}
	delete [] data;
    }
    fclose( f );
    return ok;
}

/* ICO 内嵌 BMP 子图解码（BITMAPINFOHEADER + 调色板 + 自底向上像素行
 * + AND 掩码；ICO 的 BMP 高度字段为 XOR+AND 双倍，取半）。支持
 * 32bpp BGRA / 24bpp BGR / 8bpp 调色板三态（现代 ico 全覆盖）。
 * 32bpp 透明像素以 1bpp 掩码近似（TQt3 32bpp 无独立 alpha 通道）。 */
static bool kfm_ico_decode_bmp( QPixmap *pm, const uchar *data,
				unsigned long size )
{
    if ( size < 40 )
	return false;
    unsigned w = data[4] | (data[5]<<8) | ((unsigned)data[6]<<16) | ((unsigned)data[7]<<24);
    unsigned hf = data[8] | (data[9]<<8) | ((unsigned)data[10]<<16) | ((unsigned)data[11]<<24);
    unsigned bpp = data[14] | (data[15]<<8);
    unsigned h = hf / 2;
    if ( w == 0 || h == 0 || w > 1024 || h > 1024 )
	return false;
    if ( bpp != 32 && bpp != 24 && bpp != 8 )
	return false;
    unsigned pal_entries = (bpp == 8) ? 256 : 0;
    unsigned long pix_off = 40 + (unsigned long)pal_entries * 4;
    unsigned rowbytes = (( w * bpp + 31 ) / 32) * 4;
    if ( pix_off + (unsigned long)rowbytes * h > size )
	return false;
    bool has_alpha = false;
    TQImage img( w, h, 32 );
    if ( img.isNull() )
	return false;
    for ( unsigned y = 0; y < h; y++ ) {
	const uchar *src = data + pix_off + ( h - 1 - y ) * rowbytes;
	for ( unsigned x = 0; x < w; x++ ) {
	    int r, g, b, a;
	    if ( bpp == 32 ) {
		const uchar *q = src + x * 4;
		b = q[0]; g = q[1]; r = q[2]; a = q[3];
		if ( a < 128 )
		    has_alpha = true;
	    } else if ( bpp == 24 ) {
		const uchar *q = src + x * 3;
		b = q[0]; g = q[1]; r = q[2]; a = 255;
	    } else {
		const uchar *pe = data + 40 + (unsigned)src[x] * 4;
		b = pe[0]; g = pe[1]; r = pe[2]; a = 255;
	    }
	    img.setPixel( x, y, tqRgb( r, g, b ) );
	}
    }
    /* [KDE1 Revival 2026] 桌面图标标准尺寸 32px（kfm 自带 xpm 图标
     * 均 32）：ICO 大于 32 的子图（48/64）smoothScale 到 32，与
     * Home/回收站等原生图标视觉一致（用户实测钉钉 64px 显得过大） */
    if ( w > 32 || h > 32 ) {
	img = img.smoothScale( 32, 32 );
    }
    if ( !has_alpha ) {
	pm->convertFromImage( img );
	return !pm->isNull();
    }
    /* 透明像素掩码化：经 8bpp 中转生成 1bpp alpha */
    TQImage mask( w, h, 1, 2, TQImage::LittleEndian );
    for ( unsigned y2 = 0; y2 < h; y2++ ) {
	const uchar *src = data + pix_off + ( h - 1 - y2 ) * rowbytes;
	for ( unsigned x2 = 0; x2 < w; x2++ )
	    mask.setPixel( x2, y2, ( bpp == 32 && src[x2*4+3] < 128 ) ? 0 : 1 );
    }
    /* [KDE1 Revival 2026] 掩码与最终像素同尺寸：img 已被 smoothScale 到
     * 32 时，掩码若仍按原始 w×h（48/64）构建，setMask 因尺寸不等被
     * TQt3 直接拒绝并告警返回——带透明的 ICO 图标透明度全丢
     * （qpixmap.cpp QPixmap::setMask 尺寸校验实证）。掩码同步缩放。 */
    if ( img.width() != mask.width() || img.height() != mask.height() )
	mask = mask.smoothScale( img.width(), img.height() );
    img.setAlphaBuffer( TRUE );
    pm->convertFromImage( img );
    TQBitmap k1bm;
    k1bm.convertFromImage( mask, TQt::MonoOnly | TQt::ThresholdDither );
    pm->setMask( k1bm );
    return !pm->isNull();
}

/* 统一装载：常规路径失败且为 .ico 时走容器解析 */
static bool kfm_pixmap_load( QPixmap *pm, const char *path )
{
    if ( pm->load( path ) )
	return true;
    return kfm_load_ico( pm, path );
}

QPixmap* KMimeBind::getPixmap( bool _mini )
{
    if ( pixmap )
	return pixmap;

    if ( _mini && miniPixmapFile.isEmpty() )
	return emptyPixmap;
    if ( !_mini && pixmapFile.isEmpty() )
	return emptyPixmap;
    
    if ( _mini )
	pixmap = KMimeType::pixmapCache->find( miniPixmapFile );
    else
	pixmap = KMimeType::pixmapCache->find( pixmapFile );

    if ( pixmap == 0L )
    {
	pixmap = new QPixmap;
	if ( _mini )
	{
	     kfm_pixmap_load( pixmap, miniPixmapFile );
	     KMimeType::pixmapCache->insert( miniPixmapFile, pixmap );
	}
	else
	{
	     kfm_pixmap_load( pixmap, pixmapFile );
	     KMimeType::pixmapCache->insert( pixmapFile, pixmap );
	}
    }
    
    return pixmap;
}

void KMimeBind::initApplications( const char * _path )
{
  DIR *dp;
  struct dirent *ep;
  dp = opendir( _path );
  if ( dp == 0L )
    return;
    
  // Loop thru all directory entries
  while ( ( ep = readdir( dp ) ) != 0L )
    {
      if ( strcmp( ep->d_name, "." ) != 0 && strcmp( ep->d_name, ".." ) != 0 )
	{
	  QString tmp( ep->d_name );	
	  
	  QString file( _path );
	  file += "/";
	  file += ep->d_name;

	  struct stat buff;
	  stat( file.data(), &buff );

	  if (S_ISDIR(buff.st_mode))
	      initApplications( file.data() );
	  else if (tmp.length() > 7 && tmp.right( 7 ) == ".kdelnk")
	  {
	      // The name of the application
	      QString app = tmp.left( tmp.length() - 7 );
	      
	      // Do we have read access ?
	      if ( access( file, R_OK ) == 0 )
    		{
		  KSimpleConfig config( file, true );
		  
		  config.setGroup( "KDE Desktop Entry" );
		  QString exec = config.readEntry( "Exec" );
		  QString name = config.readEntry( "Name" );
		  if ( name.isEmpty() )
		    name = app;
		  // An icon for the binary
		  QString app_icon = config.readEntry( "Icon" );
		  // The pattern to identify the binary
		  QString app_pattern = config.readEntry( "BinaryPattern" );
		  QString comment = config.readEntry( "Comment" );
		  // A ';' separated list of mime types
		  QString mime = config.readEntry( "MimeType" );
		  // Allow this program to be a default application for a mime type?
		  // For example gzip should never be a default for any mime type.
		  QString str_allowdefault = config.readEntry( "AllowDefault" );
		  bool allowdefault = true;
		  if ( str_allowdefault == "0" )
		    allowdefault = false;

		  // Read the terminal settings.
		  // termOptions will store both values (being 0L if Terminal=="0").
		  QString term = config.readEntry( "Terminal", "0" );
		  QString termOptions = config.readEntry( "TerminalOptions" );
		  if (term=="0") termOptions = TQString();
		  
		  // Define an icon for the program file perhaps ?
		  if ( !app_icon.isEmpty() && !app_pattern.isEmpty() )
    		    {
		      KMimeType *t;
		      types->append( t = new KMimeType( name.data(), app_icon.data() ) );
		      t->setComment( comment.data() );
		      t->setApplicationPattern();
		      int pos2 = 0;
		      int old_pos2 = 0;
		      while ( ( pos2 = app_pattern.find( ";", pos2 ) ) != - 1 )
    			{
			  QString pat = app_pattern.mid( old_pos2, pos2 - old_pos2 );
			  t->addPattern( pat.data() );
			  pos2++;
			  old_pos2 = pos2;
    			}
    		    } 
		  
                  if (!name.isEmpty()) 
                  {
                      // Remove existing bindings using this application
                      // (there might be, if we're parsing the local directory
                      // after the global one)
                      KMimeBind * existingBind = findByName(name.data());
                      if (existingBind)
                      {
                          //tqDebug("*** binding %s exists", existingBind->getName());
                          KMimeType *typ;
                          for ( typ = types->first(); typ != 0L; typ = types->next() )
                          {
                              //tqDebug("checking mimetype %s",typ->getMimeType());
                              KMimeBind *_bind;
                              for ( _bind = typ->firstBinding(); _bind != 0L; )
                              {
                                  //tqDebug("  has binding %s",_bind->getName());
                                  if (!strcmp(_bind->getName(), name.data()))
                                  {
                                      //tqDebug("---> Removing %s from %s",_bind->getName(), typ->getMimeType());
                                      typ->remove( _bind );
                                      s_lstBindings->removeRef( _bind );
                                      delete _bind;
                                      _bind = 0L; // exit loop
                                  } else
                                      _bind = typ->nextBinding();
                              }
                          }
                      }
                  }
                  
                  
		  // To which mime types is the application bound ?
		  int pos2 = 0;
		  int old_pos2 = 0;
		  while ( ( pos2 = mime.find( ";", pos2 ) ) != - 1 )
    		    {
		      // 'bind' is the name of a mime type
		      QString bind = mime.mid( old_pos2, pos2 - old_pos2 );
		      // Bind this application to all files/directories
		      if ( strcasecmp( bind.data(), "all" ) == 0 )
    			{
			  defaultType->append( new KMimeBind( app.data(), name.data(), exec.data(), app_icon, allowdefault, termOptions.data() ) );
			  folderType->append( new KMimeBind( app.data(), name.data(), exec.data(), app_icon, allowdefault, termOptions.data() ) );
    			}
		      else if ( strcasecmp( bind.data(), "alldirs" ) == 0 )
    			{
			  folderType->append( new KMimeBind( app.data(), name.data(), exec.data(), app_icon, allowdefault, termOptions.data() ) );
    			}
		      else if ( strcasecmp( bind.data(), "allfiles" ) == 0 )
    			{
			  defaultType->append( new KMimeBind( app.data(), name.data(), exec.data(), app_icon, allowdefault, termOptions.data() ) );
    			}
		      // Bind this application to a mime type
		      else
    			{
			  KMimeType *t = KMimeType::findByName( bind.data() );
			  if ( t == 0 )
			    QMessageBox::warning( 0L, i18n("ERROR"), 
						  i18n("Could not find mime type\n") + bind + "\n" + i18n("in ") + file );
			  else
    			    {
			      t->append( new KMimeBind( app.data(), name.data(), exec.data(), app_icon, allowdefault, termOptions.data() ) );
    			    }
    			}
		      
		      pos2++;
		      old_pos2 = pos2;
    		    }
		}
          }
	}
    }
  (void) closedir( dp );
}


bool KMimeBind::runBinding( const char *_url, const char *_binding )
{
    if ( _binding == 0L )
	_binding = "";

    KURL u( _url );
    if ( u.isMalformed() )
	return FALSE;

    KMimeType *typ = KMimeType::getMagicMimeType( _url );    
    return typ->runBinding( _url, _binding );
}

bool KMimeBind::runBinding( const char *_url )
{
    char getwd_buffer[KDEMAXPATHLEN];

    KURL u( _url );
    if ( u.isMalformed() )
	return FALSE;

    QString quote1 = KIOServer::shellQuote( u.path() );
    QString quote2 = KIOServer::shellQuote( _url );
    
    QString f;
    QString ur;
    QString n = "";
    QString d = "";

// preset working directory to current working directory
    getcwd(getwd_buffer,KDEMAXPATHLEN);
    QString workdir(getwd_buffer);

    f << "\"" << quote1 << "\"";
    ur << "\"" << quote2 << "\"";
    QString tmp = quote1.data();
    // Is it a directory ? Then strip the "/"
    if ( tmp.right(1) == "/" )
	tmp = tmp.left( tmp.length() - 1 );
    int i = tmp.findRev( "/" );
    if ( i != -1 )
    {
	n = "\"";
	n += tmp.mid( i + 1, tmp.length() );
	n += "\"";
	d += "\"";
	d += tmp.left( i + 1 );
	d += "\"";
        // set working directory to path of file
        // only for local files
	if (u.isLocalFile())
            workdir = tmp.left( i + 1 );
    }
    
    QString cmd = getCmd();

    bool b_local_app = false;
    if ( cmd.find( "%u" ) == -1 )
      b_local_app = true;
    
    // Did the user forget to append something like '%f' ?
    // If so, then assume that '%f' is the right joice => the application
    // accepts only local files.
    if ( cmd.find( "%f" ) == -1 && cmd.find( "%u" ) == -1 && cmd.find( "%n" ) == -1 &&
	 cmd.find( "%d" ) == -1 )
      cmd.append( " %f" );

    /* ┌─ [KDE1 Revival 2026] 占位符单遍展开（替换文本不回扫）
     * │  What : 把原 while(find("%x"))+replace 链改为一次自左向右扫描
     * │  Why  : 原写法每轮都从串首重找，文件名本身含 "%u"/"%c" 等字样时替换文本里的占位符
     * │        又被命中，字符串指数扩张直至 kfm OOM 卡死（拖一个名为 "%u.txt" 的文件到
     * │        应用图标即触发）；各占位符串行替换还会把前一轮插入文本里的另一占位符二次替换
     * │  Who  : 文件拖到应用图标 / 「打开方式」分派（KMimeBind::runBinding）
     * │  When : 组装命令行时
     * │  Where: kdebase/kfm/kbind.cpp；展开器本体在 utils.cpp expandExecPlaceholders
     * │  How  : %c 的替换文本（Name 或 URL 末段）与 %i/%m 的 "-icon "/"-miniicon " 前缀
     * │        先按 1999 原规则算好，再连同 %f/%u/%n/%d 一起交给单遍展开器；
     * │        b_local_app 时 %f 仍留给 openWithOldApplication（原语义）
     * └─────────────────────────────────────────────────────────────────────── */
    QString cText = name;
    if ( cText.isEmpty() )
    {
	cText = _url;
	if ( cText.length() > 7 && cText.right( 7 ) == ".kdelnk" )
	    cText = cText.left( cText.length() - 7 );
	int a = cText.findRev( "/" );
	if ( a > -1 )
	    cText = cText.right( cText.length() - 1 - a );
    }
    QString icon = pixmapFile;
    if ( !icon.isEmpty() )
	icon.prepend( "-icon " );
    QString miniicon = miniPixmapFile;
    if ( !miniicon.isEmpty() )
	miniicon.prepend( "-miniicon " );

    // Replacing of '%f' is done in openWithOldApplication
    static const char *ph_all[]  = { "%f", "%u", "%n", "%d", "%c", "%i", "%m" };
    static const char *ph_nof[]  = {       "%u", "%n", "%d", "%c", "%i", "%m" };
    const QString rep[]          = { f, ur, n, d, cText, icon, miniicon };
    cmd = expandExecPlaceholders( cmd, b_local_app ? ph_nof : ph_all,
                                  rep + ( b_local_app ? 1 : 0 ), 7 - ( b_local_app ? 1 : 0 ) );

    if ( !termOptions.isNull() )
    {
	KConfig *config = KApplication::getKApplication()->getConfig();
	config->setGroup( "KFM Misc Defaults" );
	QString termCmd = config->readEntry( "Terminal", DEFAULT_TERMINAL);
	if ( termCmd.isNull() )
	{
	    tqWarning("%s", i18n("ERROR: No Terminal Setting"));
	    return TRUE;
	}
	termCmd += " ";
	if ( !termOptions.isEmpty() )
	{
	    termCmd += termOptions.data();
	    termCmd += " ";
	}
	termCmd += "-e ";
	termCmd += cmd.data();
        cmd = termCmd;
    }

    // The application accepts only local files ?
    if ( b_local_app )
    {
      QStrList list;
      list.append( _url );
      // tqDebug("openWithOldApplication(%s,...,%s)\n", cmd.data(),workdir.data());
      openWithOldApplication( cmd, list, workdir.data() );      
      return TRUE;
    }

    // tqDebug("KDELnkMimeType::runAsApplication starts runCmd(%s,%s)\n",
	// cmd.data(),workdir.data());
    runCmd( cmd.data(), workdir.data() );
    return TRUE;
}

// new function with the working directory
void KMimeBind::runCmd( const char *_exec, QStrList &_args, const char *_workdir )
{
    char **argv = new char*[ _args.count() + 3 ];
    char* s;
    int rc;

    argv[0] = (char*)_exec;
    
    int i = 1;
    for ( s = _args.first(); s != 0L; s = _args.next() )
	argv[ i++ ] = (char*)s;
    argv[ i ] = 0L;

    int pid;
    if ( ( pid = fork() ) == 0 )
    {    
        // change to the working directory if set
	if (_workdir) {
            rc=chdir(_workdir);
            // if (rc) printf("chdir(%s) failed : %d\n",_workdir,rc);
        }

	// Close kfm file descriptors
        /* [KDE1 Revival 2026] 原按 rlim_cur 逐个 close（本机 1048576 次、92ms）改为
           close_range 一次调用，说明见 utils.cpp kfmCloseFdsFrom */
        kfmCloseFdsFrom( 3 );

        // --- SECURITY WORKAROUND
        // Make sure that child will never accidently get 0,1,2 as fd
        // when it uses open/fopen, otherwise (debug) output written
        // to stdout/stderr might trash the opened file if child
        // process has enough rights (i.e. suid root).
        // Dirk A. Mueller <dmuell@gmx.net>, 99/02/20

        int fd;	// [KDE1 Revival 2026] 原声明在上方的逐个 close 循环里，循环已改为 kfmCloseFdsFrom
        for(fd = 0; fd < 3; fd++) {
          if(fcntl(fd, F_GETFL) == -1)
            (void)open("/dev/null", fd ? O_WRONLY : O_RDONLY);
        }

	execvp( argv[0], argv );
	QString txt = i18n("Could not execute program\n");
	txt += argv[0];

	// Run this program if something went wrong
	char* a[ 3 ];
	a[ 0 ] = "kfmwarn";
	a[ 1 ] = txt.data();
	a[ 2 ] = 0L;
	execvp( "kfmwarn", a );

	exit( 1 );
    }
    delete [] argv;
}

void KMimeBind::runCmd( const char *_cmd, const char *_workdir )
{
  // printf("CMD='%s'\n",_cmd );

    char *cmd = new char[ strlen( _cmd ) + 1 ];
    strcpy( cmd, _cmd );

    /* ┌─ [KDE1 Revival 2026] Exec 的 $HOME 展开（1999 原生缺陷）
     * │  What : 分词前把命令串里的 "$HOME" 字面量替换为 getenv("HOME")
     * │  Why  : Exec 由 fork+execvp 直发、全程无 shell，KDE 1.1.2 自带
     * │        条目（applnk/Home.kdelnk 的 "file:$HOME"）依赖的变量展开
     * │        从未有人做——execvp 收到字面 "$HOME" 路径，stat 必败：
     * │        双击"主文件夹"无任何反应（folder 子命令 argc==3 时
     * │        openURL 落空）；拖文件到图标时 %u 已替换、argc>3 误入
     * │        moveClient 分支把文件移进不存在的 "$HOME" 目录。
     * │        现代 .desktop 规范的 Exec 不含 shell 语法，仅展开 $HOME
     * │        一种，无兼容冲突。
     * │  Who  : 所有 kdelnk 执行路径（菜单启动/双击/拖放）经此分词器。
     * │  When : runCmd 字符串版入口处、分词循环之前，一次性替换。
     * │  Where: kdebase/kfm/kbind.cpp；Home.kdelnk 双击打开的主根因。
     * │  How  : strstr 探测含 "$HOME" 才重建缓冲，避免热路径无谓分配。
     * └─────────────────────────────────────────────────────────────── */
    {
	const char *hm = getenv( "HOME" );
	if ( hm && *hm && strstr( cmd, "$HOME" ) != 0 ) {
	    QString expanded = QString( cmd );
	    expanded.replace( "$HOME", hm );
	    delete [] cmd;
	    cmd = new char[ strlen( expanded.data() ) + 1 ];
	    strcpy( cmd, expanded.data() );
	}
    }

    QStrList args;
    
    char *p2 = 0L;
    char *p = cmd;
    // Skip leading spaces
    while ( *p == ' ' ) p++;
    // Iterate over all args in the string
    do
    {
	// Found a quoted string ?
	if ( *p == '\"' )
	{
	    // Find the end of the quotes string
	    p++;
	    p2 = p;
	    while ( *p2 != '\"' && *p2 != 0 )
	    {
		if ( *p2 == '\\' && p2[1] == '\"' )
		    p2 += 2;
		else
		    p2++;
	    }
	    /* [KDE1 Revival 2026] 引号未闭合的保护（1999 原生缺陷）：原码照常执行 *p2++ = 0，
	       p2 与 p 随即越过结尾 NUL 指到缓冲区之外，其后的 *p 与 strchr(p,' ') 都是越界读
	       （Exec 以单个 " 结尾的 .kdelnk 即触发）。改为把引号后的剩余部分整体作为一个参数并结束分词 */
	    if ( *p2 == 0 )
	    {
		QString tmp = KIOServer::shellUnquote( p );
		args.append( tmp.data() );
		p = p2;
		break;
	    }
	}
	else // the string is not quoted
	    p2 = strchr( p, ' ' );
	
	// add to the list of parameters
	if ( p2 )
	{
	    *p2++ = 0;
	    QString tmp = KIOServer::shellUnquote( p );
	    args.append( tmp.data() );
	    p = p2;
	    while ( *p == ' ' ) p++;   
	}
    } while ( p2 );
    // Append the rest
    if ( strlen( p ) > 0 )
    {
	QString tmp = KIOServer::shellUnquote( p );
	args.append( tmp );
    }

    /* ┌─ [KDE1 Revival 2026] 分词结果为空的保护（1999 原生缺陷）
     * │  What : 分词后一个参数都没有时不执行，告警并返回
     * │  Why  : 原码直接 strcpy(cmd, args.getFirst())，空表时 getFirst()==0 → strcpy(NULL)
     * │        桌面进程 kfm 当即 SIGSEGV（startkde 守护拉起、桌面闪断、全部 IPC 失效）；
     * │        触发条件：Exec 仅为空白，或 Exec 只含占位符而当前没有参数（如从 K 菜单
     * │        启动 Exec=%u 的条目，占位符替换后成空串）——上层 runAsApplication 只判
     * │        exec.isEmpty()，空白串与替换后空串都能走到这里
     * │  Who  : runCmd 字符串版的全部调用方（菜单/双击/拖放/打开方式/终端包装）
     * │  When : 分词完成、组装 argv 之前
     * │  Where: kdebase/kfm/kbind.cpp
     * │  How  : args.isEmpty() → tqWarning 并释放临时缓冲后返回；runAsApplication 同步改为
     * │        对去空白后的 exec 判空（展开占位符后再判一次），给用户与 Exec 缺失相同的提示
     * └─────────────────────────────────────────────────────────────────────── */
    if ( args.isEmpty() )
    {
	tqWarning("KMimeBind::runCmd: Exec 分词后没有可执行的命令: '%s'", _cmd);
	delete [] cmd;
	return;
    }

    strcpy(cmd, args.getFirst());
    args.removeFirst();
    runCmd(cmd, args, _workdir);
    
    delete [] cmd;
}

KSimpleConfig* KMimeBind::openKConfig( const char *_url )
{
    KURL u( _url );
    if ( u.isMalformed() )
	return 0L;
    if ( strcmp( u.protocol(), "file" ) != 0 )
	return 0L;
    
    QString decoded( u.path() );
    
    FILE *f;
    // _url must be of type 'file:/'
    f = fopen( decoded, "rb" );
    if ( f == 0L )
	return 0L;
    
    char buff[ 100 ];
    buff[ 0 ] = 0;
    fgets( buff, 100, f );
    fclose( f );

    /* [KDE1 Revival 2026] 现代 .desktop 兼容：
     * ① 首行除 "# KDE Config File" 外也接受以 '[' 开头的 INI 组头
     *   （freedesktop .desktop 文件以 "[Desktop Entry]" 开头，无注释头）；
     * ② 组名先按 1999 的 [KDE Desktop Entry] 读，关键键全空则切换
     *   [Desktop Entry]（KDE1 KConfig 无 hasGroup，以键探组）。
     * 覆盖 kfm 全部桌面条目路径：图标取 pixmap、双击执行 Exec、
     * 属性对话框、弹出菜单（真机钉钉 com.alibabainc.dingtalk.desktop
     * 显示原始文件名且不可执行的报障由此根治）。 */
    if ( strncmp( buff, "# KDE Config File", 17 ) != 0 && buff[ 0 ] != '[' )
	return 0L; 
       
    /* QFile *file = new QFile( decoded );
    if ( !file->open( IO_ReadOnly ) )
    {
	delete file;
	return 0L;
    }
    file->close(); */

    KSimpleConfig *config = new KSimpleConfig( decoded, true );
    config->setGroup( "KDE Desktop Entry" );
    if ( config->readEntry( "Type" ).isNull() &&
	 config->readEntry( "Exec" ).isNull() &&
	 config->readEntry( "URL" ).isNull() &&
	 config->readEntry( "Name" ).isNull() )
	config->setGroup( "Desktop Entry" );
    return config;
}

/*****************************************************************************
 *****************************************************************************
 **
 ** The following methods are used to open the documents, applications
 ** or whatever.
 **
 *****************************************************************************
 *****************************************************************************/

/*****************************************************************************
 *
 * KMimeType
 *
 *****************************************************************************/

bool KMimeType::run( const char *_url )
{
    // Do we have some default binding (set in the applnk file) ?
    if ( !defaultBinding.isEmpty() )
    {
	KMimeBind* bind = findBinding( defaultBinding );
	if ( bind )
	    return bind->runBinding( _url );
    }
    
    // Take first binding which is allowed as default
    KMimeBind *bind;
    for ( bind = bindings.first(); bind != 0L; bind = bindings.next() )
    {
	if ( bind->isAllowedAsDefault() )
	    return bind->runBinding( _url );
    }

    if (defaultType)
        // Also look in all default bindings (allfiles, all)
        for ( bind = defaultType->firstBinding(); bind != 0L; bind = defaultType->nextBinding() )
        {
            if ( bind->isAllowedAsDefault() )
                return bind->runBinding( _url );
        }

    return FALSE;
}

bool KMimeType::runBinding( const char *_url, const char *_binding )
{
    KMimeBind *bind;
    // Iterate over all applications bound to the mime type
    for ( bind = firstBinding(); bind != 0L; bind = nextBinding() )
    {
	// Is it the one we want ?
	if ( strcmp( bind->getName(), _binding ) == 0 )
	    return bind->runBinding( _url );
    }
    // Repeat the loop for default bindings before we say we have none. rjakob
    for ( bind = defaultType->firstBinding(); bind != 0L; bind = defaultType->nextBinding() )
    {
	// Is it the one we want ?
	if ( strcmp( bind->getName(), _binding ) == 0 )
	    return bind->runBinding( _url );
    }

    QString tmp;
    tmp.sprintf( "%s\n%s", i18n( "Could not find binding" ), _binding );
    QMessageBox::warning( 0L, i18n( "KFM Error" ), tmp );
    // Tell, that we have done the job since there is not more to do except showing
    // the above error message.
    return TRUE;
}

bool KMimeType::runAsApplication( const char *, QStrList * )
{
    QMessageBox::warning( 0L, i18n( "KFM Error" ),
			  i18n( "This is a document!\nNot an application" ) );
    // Tell, that we have done the job since there is not more to do except showing
    // the above error message.
    return TRUE;
}

/*****************************************************************************
 *
 * ExecutableMimeType
 *
 *****************************************************************************/

bool ExecutableMimeType::run( const char *_url )
{
    KURL u( _url );
    if ( strcmp( u.protocol(), "file" ) != 0 || u.hasSubProtocol() )
    {
	QMessageBox::warning( 0, i18n( "KFM Error" ), 
			      i18n( "Can only start executables on local disks\n" ) );
	return TRUE;
    }
			     
    QString cmd;
    cmd << "\"" << KIOServer::shellQuote( u.path() ) << "\"";

    // tqDebug("ExecutableMimeType starts runCmd(%s)\n",cmd.data());
    KMimeBind::runCmd( cmd );

    return TRUE;
}

bool ExecutableMimeType::runAsApplication( const char *_url, QStrList *_arguments )
{
    KURL u( _url );
    if ( strcmp( u.protocol(), "file" ) != 0 || u.hasSubProtocol() )
    {
	QMessageBox::warning( 0, i18n( "KFM Error" ), 
			      i18n( "Can only start executables on local disks\n" ) );
	return TRUE;
    }
    
    QString decodedURL( _url );
    KURL::decodeURL( decodedURL );

    QString exec = KIOServer::shellQuote( u.path() );
    QString cmd = "\"";
    cmd += exec;
    cmd += "\" ";
    
    if ( _arguments != 0L )
    {
	char *s;
	for ( s = _arguments->first(); s != 0L; s = _arguments->next() )
	{
	    KURL su( s );
	    cmd += "\"";
	    if ( strcmp( u.protocol(), "file" ) == 0 )
	    {
		QString dec( su.path() );
		dec = KIOServer::shellQuote( dec );
		cmd += dec;
	    }
	    else
	    {
		QString dec( s );
		KURL::decodeURL( dec );
		dec = KIOServer::shellQuote( dec );
		cmd += dec;
	    }
	    cmd += "\" ";
	}
    }
    
    // tqDebug("runAsApplication starts runCmd(%s)\n",cmd.data());
    KMimeBind::runCmd( cmd );
    // system( cmd.data() );
    return TRUE;
}

/*****************************************************************************
 *
 * KDELnkMimeType
 *
 *****************************************************************************/

bool KDELnkMimeType::run( const char *_url )
{
    KURL u( _url );
    KSimpleConfig *config = 0L;
    // Is it a "[KDE Desktop Entry]" file and do we want to open it ?
    // ... but only if it is on the local hard disk!
    if ( strcmp( u.protocol(), "file" ) == 0 && !u.hasSubProtocol() )
	  config = KMimeBind::openKConfig( _url );
    else
    {
	QMessageBox::critical( 0L, i18n( "KFM Error" ),
		     i18n( "Can work with *.kdelnk files only\non local hard disk" ) );
	// Say: Yes we have done the job. That is not quite right, but
	// we want to stop this here, before KFM tries some stupid things :-)
	return TRUE;
    }

    // Could we open the config file ?
    if ( config == 0L )
    {
	QString tmp;
	ksprintf(&tmp, i18n("Could not access\n%s"), _url);
	QMessageBox::critical( 0L, i18n( "KFM Error" ), tmp );
	// Say: Yes we have done the job. That is not quite right, but
	// we want to stop this here, before KFM tries some stupid things :-)
	return TRUE;
    }

    QString typ = config->readEntry( "Type" );
    // Must we start an executable ?
    if ( typ == "Application" )
    {
	delete config;
	return runAsApplication( _url, 0L );
    }
    // Is it a device like CDROM or Floppy ?
    else if ( typ == "FSDevice" )
    {
	delete config;
	// Try to mount&open the device
	return runBinding( _url, klocale->getAlias( ID_STRING_OPEN ) );
    }
    else if ( strcmp( typ, "Link" ) == 0 )
    {
	QString url = config->readEntry( "URL" );

	if ( url.isEmpty() )
	{
	    QMessageBox::warning( 0, i18n( "KFM Error" ),
				  i18n( "The \"Link=....\" entry is empty" ) );
	    delete config;
	    return TRUE;
	}
	
	KFMExec *exec = new KFMExec;
	// Try to open the URl somehow
	exec->openURL( url );
	delete config;
	return TRUE;
    }
    else if ( strcmp( typ, "MimeType" ) == 0 )
    {
	(void)new Properties ( _url );
	delete config;
	return TRUE;
    }
    else
    {
	delete config;
	QMessageBox::warning( 0, i18n( "KFM Error" ),
			      i18n( "The config file has no \"Type=...\" line" ) );
	// Just say: The job is done
	return TRUE;
    }
    
    delete config;
    return FALSE;
}

bool KDELnkMimeType::runAsApplication( const char *_url, QStrList *_arguments )
{
    KURL u2( _url );
    KSimpleConfig *config = 0L;
    // Is it a "[KDE Desktop Entry]" file and do we want to open it ?
    // ... but only if it is on the local hard disk!
    if ( strcmp( u2.protocol(), "file" ) == 0 && !u2.hasSubProtocol() )
	  config = KMimeBind::openKConfig( _url );
    else
    {
	QMessageBox::critical( 0L, i18n( "KFM Error" ),
		     i18n( "Can work with *.kdelnk files only\non local hard disk" ) );
	// Say: Yes we have done the job. That is not quite right, but
	// we want to stop this here, before KFM tries some stupid things :-)
	return TRUE;
    }
    
    // Could we open the config file ?
    if ( config == 0L )
    {
	QString tmp;
	tmp.sprintf( "%s\n%s", i18n( "Could not access" ), _url );
	QMessageBox::critical( 0L, i18n( "KFM Error" ), tmp );
	// Say: Yes we have done the job. That is not quite right, but
	// we want to stop this here, before KFM tries some stupid things :-)
	return TRUE;
    }
    
    QString exec = config->readEntry( "Exec" );
    QString name = config->readEntry( "Name" );
    QString term = config->readEntry( "Terminal" );
    QString termOptions = config->readEntry( "TerminalOptions" );
    QString icon = config->readEntry( "Icon", "" );
    QString miniicon = config->readEntry( "MiniIcon", "" );
    
    // At least the executable is needed!
    if ( exec.isEmpty() )
    {
	QMessageBox::critical( 0L, i18n( "KFM Error" ),
		     i18n( "This file does not contain an\nExec=....\nentry. Edit the Properties\nto solve the problem" ) );

	// Say: Yes we have done the job. That is not quite right, but
	// we want to stop this here, before KFM tries some stupid things :-)
	return TRUE;
    }
    
    QString f = "";
    QString u = "";
    QString n = "";
    QString d = "";
    if ( _arguments != 0L )
    {
	char *s;
	for ( s = _arguments->first(); s != 0L; s = _arguments->next() )
	{
	    KURL su( s );
	    QString decoded( su.path() );
	    decoded = KIOServer::shellQuote( decoded ).data();
	    f += "\"";
	    f += decoded;
	    f += "\" ";
	    u += "\"";
	    u += s;
	    u += "\" ";
	    QString tmp = decoded.data();
	    // Is it a directory ? Then strip the "/"
	    if ( tmp.right(1) == "/" )
		tmp = tmp.left( tmp.length() - 1 );
	    int i = tmp.findRev( "/" );
	    if ( i != -1 )
	    {
		n += "\"";
		n += tmp.mid( i + 1, tmp.length() );
		n += "\" ";
		d += "\"";
		d += tmp.left( i + 1 );
		d += "\" ";
	    }
	}
    }
    
    // ┌─ [KDE1 Revival 2026] 补 %F/%U（多文件/多 URL 形态）占位符替换
    // │  What : 把 Exec 串里的 %F 按单文件、%U 按单 URL 替换（与 %f/%u 同值）
    // │  Why  : 现代 XDG desktop 条目普遍携带 %F/%U（gen-xdg-apps.py 保留），
    // │        而 1999 年的替换表只认 %f/%u——%F/%U 会作为字面参数传给程序
    // │        （如 mousepad 收到参数 "%U"）。KDE1 无多文件语义，退化为单值
    // │        是最贴近原意的等价行为
    // │  When : runAsApplication 组装命令行时（菜单启动/双击打开全走此路）
    // ├─ [KDE1 Revival 2026] 占位符单遍展开（替换文本不回扫）
    // │  What : 把原 while(find("%x"))+replace 链改为一次自左向右扫描
    // │  Why  : 原写法每轮都从串首重找，文件名/条目名本身含 "%u"/"%c" 等字样时替换文本里的
    // │        占位符又被命中，字符串指数扩张直至 kfm OOM 卡死；各占位符串行替换还会把
    // │        前一轮插入文本里的另一占位符二次替换。对不含占位符字样的输入结果逐字相同
    // │  Where: kdebase/kfm/kbind.cpp；展开器本体在 utils.cpp expandExecPlaceholders
    // │  How  : %c 文本（Name 或 URL 末段）与 %i/%m 的 "-icon "/"-miniicon " 前缀先按
    // │        1999 原规则算好，再与其余占位符一起交给单遍展开器
    // └───────────────────────────────────────────────────────────────────────
    QString cText = name;
    if ( cText.isEmpty() )
    {
	cText = _url;
	if ( cText.length() > 7 && cText.right( 7 ) == ".kdelnk" )
	    cText = cText.left( cText.length() - 7 );
	int a = cText.findRev( "/" );
	if ( a > -1 )
	    cText = cText.right( cText.length() - 1 - a );
    }
    static const char *ph[]  = { "%F", "%U", "%f", "%u", "%n", "%d", "%k", "%c", "%i", "%m" };
    const QString rep[]      = { f, u, f, u, n, d, QString( _url ), cText,
                                 icon.isEmpty() ? QString() : "-icon " + icon,
                                 miniicon.isEmpty() ? QString() : "-miniicon " + miniicon };
    exec = expandExecPlaceholders( exec, ph, rep, 10 );

    /* [KDE1 Revival 2026] 展开后可能为空：Exec 仅为空白，或只含占位符而当前无参数
       （如 Exec=%u 从 K 菜单启动）——与 Exec 缺失同等对待，避免 runCmd 分词为空 */
    if ( exec.stripWhiteSpace().isEmpty() )
    {
	QMessageBox::critical( 0L, i18n( "KFM Error" ),
		     i18n( "This file does not contain an\nExec=....\nentry. Edit the Properties\nto solve the problem" ) );

	// Say: Yes we have done the job. That is not quite right, but
	// we want to stop this here, before KFM tries some stupid things :-)
	return TRUE;
    }

    if ( term == "1" )
    {
	KConfig *config = KApplication::getKApplication()->getConfig();
	config->setGroup( "KFM Misc Defaults" );
	QString cmd = config->readEntry( "Terminal", DEFAULT_TERMINAL);
	if ( cmd.isNull() )
	{
	    tqWarning("%s", i18n("ERROR: No Terminal Setting"));
	    delete config;
	    return TRUE;
	}
	cmd += " ";
	if ( !termOptions.isNull() )
	{
	    cmd += termOptions.data();
	    cmd += " ";
	}
	cmd += "-e ";
	cmd += exec.data();
	// tqDebug("KDELnkMimeType::runAsApplication starts runCmd(%s)\n",
	// 	cmd.data());
	KMimeBind::runCmd( cmd );
    }
    else
    {
	QString cmd = exec.data();
	// tqDebug("KDELnkMimeType::runAsApplication starts runCmd(%s)\n",
	// 	cmd.data());
	KMimeBind::runCmd( cmd );
    }

    return TRUE;
}

bool KDELnkMimeType::runBinding( const char *_url, const char *_binding )
{
    KURL u( _url );
    KSimpleConfig *config = 0L;
    // Is it a "[KDE Desktop Entry]" file and do we want to open it ?
    // ... but only if it is on the local hard disk!
    if ( strcmp( u.protocol(), "file" ) == 0 && !u.hasSubProtocol() )
	  config = KMimeBind::openKConfig( _url );
    else
    {
	QMessageBox::critical( 0L, i18n( "KFM Error" ),
		     i18n( "Can work with *.kdelnk files only\non local hard disk" ) );
	// Say: Yes we have done the job. That is not quite right, but
	// we want to stop this here, before KFM tries some stupid things :-)
	return TRUE;
    }

    // Could we open the config file ?
    if ( config == 0L )
    {
	QString tmp;
	tmp.sprintf( "%s\n%s", i18n( "Could not access" ), _url );
	QMessageBox::critical( 0L, i18n( "KFM Error" ), tmp );
	// Say: Yes we have done the job. That is not quite right, but
	// we want to stop this here, before KFM tries some stupid things :-)
	return TRUE;
    }

    QString typ = config->readEntry( "Type" );
    
    if ( typ == "FSDevice" )
    {
	QString point = config->readEntry( "MountPoint" );
	QString dev = config->readEntry( "Dev" );
	if ( !dev.isNull() )
	{
	    if ( strcmp( _binding, i18n( "Unmount" ) ) == 0 )
	    {
		KIOJob * job = new KIOJob();
		// job->unmount( point.data() );
		// Patch ( unmount the device )
		job->unmount( dev.data() );
		delete config;
		return TRUE;
	    }
	    else if ( strncmp( _binding, i18n( "Mount" ),
			       strlen( i18n( "Mount" ) ) ) == 0 )
	    {
		QString readonly = config->readEntry( "ReadOnly" );
		bool ro = FALSE;
		if ( !readonly.isNull() )
		    if ( readonly == '1' )
			ro = true;
		
		KIOJob *job = new KIOJob;
		
		// The binding is named 'Mount FSType' => length >=5
		QString tmp;
		tmp.sprintf( "%s Default", i18n( "Mount" ) );
		if ( stricmp( _binding, tmp.data() ) == 0 ||
		     strcmp( _binding, i18n( "Mount" ) ) == 0 )
		    job->mount( false, 0L, dev, 0L );
		else
		{
		    if ( point.isEmpty() )
		    {
			delete config;
			QMessageBox::critical( 0L, i18n( "KFM Error" ),
					       i18n( "No mount point in *.kdelnk file" ) );
			return true;
		    }
			    
		    job->mount( ro, _binding + 6, dev, point );
		}
		delete config;
		return TRUE;
	    }
	    else if ( strcmp( _binding, klocale->getAlias(ID_STRING_OPEN) ) == 0 )
	    {
		QString mp = KIOServer::findDeviceMountPoint( dev.data() );
		// Is the device already mounted ?
		if ( !mp.isNull() )
		{
		    QString mp2 = "file:";
		    mp2 += mp;
		    // Open a new window
		    KfmGui *m = new KfmGui( 0L, 0L, mp2.data() );
		    m->show();
		    delete config;
		    return TRUE;
		}
		else
		{
		    QString readonly = config->readEntry( "ReadOnly" );
		    bool ro = FALSE;
		    if ( !readonly.isNull() )
			if ( readonly == '1' )
			    ro = true;
		    
		    (void) new KFMAutoMount( ro, 0L, dev, 0L );

		    delete config;
		    return TRUE;
		}
	    }
	}    
    }
    
    if ( config )
	delete config;

    return KMimeType::runBinding( _url, _binding );
}

/***********************************************************************
 ***********************************************************************
 **
 ** Utility classes
 **
 ***********************************************************************
 ***********************************************************************/


/***********************************************************************
 *
 * Utility classes
 *
 ***********************************************************************/

KFMAutoMount::KFMAutoMount( bool _readonly, const char *_format, const char *_device, const char *_mountpoint )
{
    device = _device;
    
    job = new KIOJob();
    connect( job, SIGNAL( finished( int ) ), this, SLOT( slotFinished( int ) ) );
    connect( job, SIGNAL( errorFilter( int, const char*, int ) ), this, SLOT( slotError( int, const char*, int ) ) );
    
    if ( !_format )
	job->mount( false, 0L, _device, 0L );
    else
	job->mount( _readonly, _format, _device, _mountpoint );
}

void KFMAutoMount::slotFinished( int )
{
    job->setAutoDelete( TRUE );

    QString mp = KIOServer::findDeviceMountPoint( device );
    KfmGui *m = new KfmGui( 0L, 0L, mp );
    m->show();

    delete this;
}

void KFMAutoMount::slotError( int _kioerror, const char *_text, int _errno )
{
    job->setAutoDelete( TRUE );
    disconnect(job,0,this,0); // we don't want slotFinished to be called
    delete this;
}

#include "kbind.moc"
