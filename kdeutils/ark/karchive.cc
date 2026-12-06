/* (c)1997 Robert Palmbos
   See main.cc for license details */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <stdio.h>
#include <stdlib.h>
#include <kprogress.h>
#include <qdialog.h>
#include <qpushbt.h>
#include <qobject.h>
#include <kfm.h>
#include "karchive.h"

KArchive::KArchive( QString te )
{
	tar_exe = te;  // *sigh*
	arch = 0;
}

KArchive::~KArchive()
{
	delete arch;
}

int KArchive::getArchType( QString archname )
{
	if( archname.contains(".tgz", FALSE) || archname.contains(".tar.gz", FALSE) 
			|| archname.contains( ".tar.Z", FALSE ) || archname.contains(".tar.bz", FALSE)
			|| archname.contains( ".tar.bz2", FALSE ) || archname.contains(".tar.lzo", FALSE)
			|| archname.contains( ".tbz", FALSE ) || archname.contains(".tzo", FALSE)
			|| archname.contains(".taz", FALSE )
				// [2026-12] 纯 .tar 也认：原先清单里没有它，最常见的 tar 归档反而报「未知格式」
			|| archname.contains(".tar", FALSE) )
		return Tar;
	if( archname.contains(".lha", FALSE) || archname.contains(".lzh", FALSE ))
		return Lha;
	if( archname.contains(".zip", FALSE) )
		return Zip;
	if( archname.contains(".a", FALSE ) )
		return AA;
	return -1;
}

unsigned char KArchive::setOptions( bool p, bool l, bool o )
{
	return arch->setOptions( p, l, o );
}

void KArchive::onlyUpdate( bool up )
{
	arch->onlyUpdate( up );
}

void KArchive::addPath( bool p )
{
	/* [KDE1 Revival 2026-12] 「保存完整路径」原来误调了 onlyUpdate：对话框里的勾选从不起作用 */
	arch->addPath( p );
}

/* ┌─ [KDE1 Revival 2026-12] 打开归档
// │  What : 按文件名认出归档类型，建对应的归档类并列出内容；成败如实返回
// │  Why  : 原实现不看列目录的结果，一律返回 TRUE：没装 unzip / lha 时 .zip / .lzh 的列表是空的，
// │        上层却报「打开成功」；再次调用还会把上一个归档对象漏掉不释放
// │  Who  : ArkWidget::showZip / extractFile / fileDrop；Where: kdeutils/ark/karchive.cc
// │  How  : 伪代码：按类型新建归档类（先释放旧的）→ 列目录 → 返回它的结果 */
bool KArchive::openArch( QString name )
{
	delete arch;
	arch = 0;

	switch( getArchType( name ) )
	{
		case Tar:
			arch = new TarArch( tar_exe );
			break;
		case Zip:
			arch = new ZipArch;
			break;
		case Lha:
			arch = new LhaArch;
			break;
		case AA:
			arch = new ArArch;
			break;
		default:
			return FALSE;
	}
	if( arch->openArch( name ) )
		return TRUE;
	delete arch;
	arch = 0;
	return FALSE;
}

bool KArchive::createArch( QString file )
{
	delete arch;
	arch = 0;

	switch( getArchType( file ) )
	{
		case Tar:
			arch = new TarArch( tar_exe );
			break;
		case Lha:
			arch = new LhaArch;
			break;
		case Zip:
			arch = new ZipArch;
			break;
		case AA:
			arch = new ArArch;
			break;
		default:
			return FALSE;
	}
	arch->createArch( file );
	return TRUE;
}

const QStrList *KArchive::getListing()
{
	return arch->getListing();
}

int KArchive::addFile( QStrList *urls )
{
	return arch->addFile( urls );
}

void KArchive::extractTo( QString dir )
{
	arch->extractTo( dir );
}

QString KArchive::unarchFile( int index, QString dest )
{
	return arch->unarchFile( index, dest );
}

void KArchive::deleteFile( int indx )
{
	arch->deleteFile( indx );
}

