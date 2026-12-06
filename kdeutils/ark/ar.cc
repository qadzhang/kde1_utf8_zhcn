/* (c)1997 Robert Palmbos
See main.cc for license details */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <iostream>  /* TQt3 迁移:iostream.h 已废弃,改标准头 */
using std::cout;
using std::cerr;
using std::endl;
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include "ar.h"
#include "text.h"
#include "errors.h"

ArArch::ArArch()
  : Arch()
{
	listing = new QStrList;
	storefullpath = FALSE;
	onlyupdate = FALSE;
}

ArArch::~ArArch()
{
	delete listing;
}

unsigned char ArArch::setOptions( bool p, bool l, bool o )
{
	perms = p;
	tolower = l;
	overwrite = o;
	return 0;
}

void ArArch::onlyUpdate( bool in )
{
	onlyupdate = in;
}

void ArArch::addPath( bool in )
{
	storefullpath = in;
}

bool ArArch::openArch( QString file )
{
	QString ex;
	char line[4096];
	FILE *fd;
	char *tmp;
	bool ok;
	
	archProcess.clearArguments();
	archProcess.setExecutable( "ar" );
	archname = file;
	listing->clear();
	archProcess << "vt" << file;
	if( archProcess.startPipe(KProcess::Stdout, &fd) == FALSE )
	{
		cerr << "ark: " << strerror( errno ) << endl;
		return FALSE;
	}
	/* [KDE1 Revival 2026-12] 循环以 fgets 的返回值为准（原来先 fgets 再判 feof：读出错而没到 EOF 时永不结束） */
	while( fgets( line, 4096, fd ) )
	{
		char *nl;
		int i;

		nl = strstr( line, "\n" );
		if( !nl )
			continue;	// 没有换行的残行
		*nl = '\0';
		/* 把前 4 个空格换成制表符、第 5 个字段（日期）里的空格保住。找不到空格就停：
		   原实现对 strstr 的结果不判空，行里的空格不够时（空行、长文件名续行）往空指针上写 */
		for( i=0; i<5; i++ )
		{
			if( i==3 )
			{
				for( int ii=0; ii<3;ii++ )
				{
					tmp = strstr( line, " " );
					if( !tmp )
						break;
					tmp[0] = '\a'; // :) Kludge Alert :)
					if( tmp[1]==' ' )
						tmp[1]='\a';
				}
			}
			else{
				tmp = strstr( line, " " );
				if( !tmp )
					break;
				tmp[0]='\t';
			}
			if( !tmp )
				break;
			while( tmp[1]==' ' )
				strshort( tmp+1, 1 );
		}
		if( !tmp || !tmp[1] )
			continue;
		while( (tmp = strstr( line, "\a" ))!=0 )
			tmp[0] = ' ';
		listing->append( line );
	}
	fclose( fd );
	archProcess.finish();
	ok = ( archProcess.exitCode() == 0 ) || ( listing->count() > 0 );
	if( !ok )
		cerr << "ark: ar vt " << archname << " 失败" << endl;
	return ok;
}

void ArArch::createArch( QString file )
{
	archname = file;
}

const QStrList *ArArch::getListing()
{
	return listing;
}


int ArArch::addFile( QStrList *urls )
{
	QString base;
	QString url;
	QString file;

	archProcess.clearArguments();
	archProcess.setExecutable( "ar" );
	archProcess << "q";	
	if( onlyupdate )
		archProcess << "u";
	archProcess << archname;
	
	url = urls->first();
	do
	{
		file = url.right( url.length()-5);
		if( file[file.length()-1]=='/' ) {
			return UNSUPDIR;
		}
		if( !storefullpath )
		{
			int pos;
			pos = file.findRev( '/' );
			base = file.left( pos );
			pos++;
			chdir( base );
			base = file.right( file.length()-pos );
			file = base;
		}
		archProcess << file;
		url = urls->next();
	}while( !url.isNull() );
	/* [2026-12] 子进程跑不起来或以失败告终 → 报错，不再一律返回 0 */
	if( archProcess.runOk() != TRUE )
		return -1;
	listing->clear();
	openArch( archname );
	return 0;
}

void ArArch::extractTo( QString dest )
{
	archProcess.clearArguments();
	archProcess.setExecutable( "cp" );
	archProcess << archname << dest; // Ar doesn't extract to a dir, so fake it
	if( archProcess.runOk() != TRUE )
		return;

	char pwd[4096];
	if( !getcwd( pwd, 4096 ) )
		return;
	if( chdir( dest ) != 0 )
		return;
	archProcess.clearArguments();
	archProcess.setExecutable( "ar" );
	archProcess << "vx" << archname;

	/* [KDE1 Revival 2026-12] 进度循环、关管道、取回退出状态都交给 Arch::runWithProgress
	   （原循环不关管道，以 !feof 做条件；取消后也不等子进程结束） */
	runWithProgress( archProcess, listing->count() );

	QString curarch = archname.right( archname.length()-(archname.findRev( '/' )+1) );
	unlink( curarch );
	chdir( pwd );
}

/* listing 里第 pos 行的成员名（最后一个制表符之后的那一段）；下标越界返回空串 */
QString ArArch::memberName( int pos )
{
	const char *row = listing->at( pos );
	QString tmp;

	if( !row )
		return tmp;
	tmp = row;
	return tmp.right( tmp.length()-(tmp.findRev('\t')+1) );
}

QString ArArch::unarchFile( int pos, QString dest )
{
	QString ex, tmp2 = memberName( pos );

	if( tmp2.isNull() )
		return dest;

	archProcess.clearArguments();
	archProcess.setExecutable( "cp" );
	archProcess << archname << dest; // Ar doesn't extract to a dir, so fake it
	archProcess.runOk();		

	char pwd[4096]; 
	if( !getcwd( pwd, 4096 ) )
		return dest;
	if( chdir( dest ) != 0 )
		return dest;

	archProcess.clearArguments();
	archProcess.setExecutable( "ar" );
	archProcess << "x" << archname << tmp2;

	archProcess.runOk();

	QString curarch = archname.right( archname.length()-(archname.findRev( '/' )+1) );
	int i = unlink( curarch );
	if( i==-1 )
		perror( "ark" );
	chdir( pwd );
	return (dest+tmp2);
}

void ArArch::deleteFile( int pos )
{
	QString name = memberName( pos );

	if( name.isNull() )
		return;

	archProcess.clearArguments();
	archProcess.setExecutable( "ar" );
	archProcess << "d" << archname << name ;
	if( archProcess.runOk() != TRUE )
		return;		// 删除失败：归档不动，列表不刷新
	listing->clear();
	openArch( archname );
}
