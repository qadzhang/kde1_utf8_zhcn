/* (c)1997 Robert Palmbos
   See main.cc for license details */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <kurl.h>
#include <iostream>  /* TQt3 迁移:iostream.h 已废弃,改标准头 */
using std::cout;
using std::cerr;
using std::endl;
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "lha.h"
// Just to find out the segfault problem
#include <qstrlist.h>
//#include <string.h>
#include <sys/errno.h>

LhaArch::LhaArch()
  : Arch()
{
	listing = new QStrList;
	storefullpath = FALSE;
	onlyupdate = FALSE;
}

LhaArch::~LhaArch()
{
	delete listing;
}

unsigned char LhaArch::setOptions( bool p, bool l, bool o )
{
	perms = p;
	tolower = l;
	overwrite = o;
	return 0;
}

void LhaArch::onlyUpdate( bool in )
{
	onlyupdate = in;
}

void LhaArch::addPath( bool in )
{
	storefullpath = in;
}

bool LhaArch::openArch( QString file )
{
	char line[4096];
	char columns[8][80];
	char filename[4096];
	FILE *fd;
	bool ok;

	archProcess.clearArguments();
	archProcess.setExecutable( "lha" );

	archname = file;
	listing->clear();

	archProcess << "-v" << archname;
 	if(archProcess.startPipe(KProcess::Stdout, &fd) == FALSE)
 	{
 		cerr << "ark: " << strerror( errno ) << endl;
		return FALSE;
 	}

	/* [KDE1 Revival 2026-12] 循环以 fgets 的返回值为准（EOF 之后 fgets 返回 NULL 却留着上一行的内容，
	   原来以 !feof 做条件）；读完关管道、取回退出状态再定成败——没装 lha 时不再报「打开成功」 */
	while( fgets( line, 4096, fd ) && !strstr( line, "----------" ) )
		;
	while( fgets( line, 4096, fd ) && !strstr( line, "----------" ) )
	{
		filename[0] = '\0';	// 解析不出的行不沿用上一行的内容
// In the scanf's format string, the first and the fifth conversion string
// contains a 'd' and an *, respectively so that scanf can parse directories,
// too.
		if( QString::QString(line).contains("[generic]") ) {
			sscanf( line, " %[]\[generic] %[0-9] %[0-9] %[0-9.%*] %10[-a-z0-9 ] "
				"%12[A-Za-z0-9: ]%1[ ]%[^\n]", 
				columns[0], columns[2], columns[3], columns[4], columns[5], 
				columns[6], columns[7], filename );
			strcpy( columns[1], " " );
		} else {
			sscanf(line, " %[-drwxst] %[0-9/] %[0-9] %[0-9] %[0-9.%*] %10[-a-z0-9 ] "
				"%12[A-Za-z0-9: ]%1[ ]%[^\n]",
				columns[0], columns[1], columns[2], columns[3],
				columns[4], columns[5], columns[6], columns[7],
				filename
				);
		}
		if( !filename[0] )
			continue;
		sprintf(line, "%s\t%s\t%s\t%s\t%s\t%s\t"
			"%s\t%s",
			columns[0],columns[1],columns[2],columns[3],
			columns[4],columns[5],columns[6],filename);
		listing->append( line );
	}
	fclose( fd );
	archProcess.finish();
	ok = ( archProcess.exitCode() == 0 ) || ( listing->count() > 0 );
	if( !ok )
		cerr << "ark: lha -v " << archname << " 失败" << endl;
	return ok;
}

void LhaArch::createArch( QString file )
{
	archname = file;
}

const QStrList *LhaArch::getListing()
{
	return listing;
}


int LhaArch::addFile( QStrList *urls )
{
	archProcess.clearArguments();
	archProcess.setExecutable( "lha" );
	archProcess << "a";
	QString base;
	QString url;
	QString file;
	
	if( onlyupdate )
		archProcess << "-u";
	archProcess << archname;
	
	url = urls->first();
	do
	{
		KURL::decodeURL(url); // Because of special characters
		file = url.right( url.length()-5);


	    if( file[file.length()-1]=='/' )
		    file[file.length()-1]='\0';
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
	if( archProcess.runOk() != TRUE )
		return -1;
	int pos = archname.findRev( ".lha" );
	if( pos != -1 )
		archname.replace( pos, 4, ".lzh" );  // My lha makes it end with lzh :(
	listing->clear();
	openArch( archname );
	return 0;
//	cout << "left addFile" << endl;
}

void LhaArch::extractTo( QString dest )
{
	archProcess.clearArguments();
	archProcess.setExecutable( "lha" );
	archProcess << "xfw="+dest << archname;

	/* [KDE1 Revival 2026-12] 进度循环、关管道、取回退出状态都交给 Arch::runWithProgress
	   （原循环不关管道，以 !feof 做条件） */
	runWithProgress( archProcess, listing->count() );
}

/* listing 里第 pos 行的成员名（最后一个制表符之后的那一段）；下标越界返回空串 */
QString LhaArch::memberName( int pos )
{
	const char *row = listing->at( pos );
	QString tmp;

	if( !row )
		return tmp;
	tmp = row;
	return tmp.right( tmp.length() - tmp.findRev( '\t' ) - 1 );
}

QString LhaArch::unarchFile( int pos, QString dest )
{
	QString tmp2 = memberName( pos );

	if( tmp2.isNull() )
		return dest;

	archProcess.clearArguments();
 	archProcess.setExecutable("lha");
	archProcess << "xfw=" + dest << archname << tmp2;
	archProcess.runOk();
	return (dest+tmp2);
}

void LhaArch::deleteFile( int pos )
{
	QString name = memberName( pos );

	if( name.isNull() )
		return;

	archProcess.clearArguments();
 	archProcess.setExecutable("lha");
 	archProcess << "df" << archname << name;
	if( archProcess.runOk() != TRUE )
		return;		// 删除失败：归档不动，列表不刷新
	listing->clear();
	openArch( archname );
}
