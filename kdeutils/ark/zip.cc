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
#include <kurl.h>
#include "zip.h"

ZipArch::ZipArch()
  : Arch()
{
	listing = new QStrList;
	storefullpath = FALSE;
	onlyupdate = FALSE;
}

ZipArch::~ZipArch()
{
	delete listing;
}

unsigned char ZipArch::setOptions( bool p, bool l, bool o )
{
	perms = p;
	tolower = l;
	overwrite = o;
	return 2;
}

void ZipArch::onlyUpdate( bool in )
{
	onlyupdate = in;
}

void ZipArch::addPath( bool in )
{
	storefullpath = in;
}

bool ZipArch::openArch( QString file )
{
	char line[4096];
	char columns[8][80];
	char filename[4096];
	FILE *fd;
	bool ok;

	archProcess.clearArguments();

	archname = file;
	listing->clear();

	archProcess << "unzip" << "-v" << archname;
 	if(archProcess.startPipe(KProcess::Stdout, &fd) == FALSE)
 	{
 		cerr << "ark: " << strerror( errno ) << endl;
		return FALSE;
 	}

	/* [KDE1 Revival 2026-12] 循环以 fgets 的返回值为准：EOF 之后 fgets 返回 NULL 却把上一行留在缓冲里，
	   原来以 !feof 加 strstr 做条件，最后一行会被反复处理。没装 unzip 时子进程跑不起来，
	   原实现照样返回（上层报「打开成功」，列表却是空的）——现在关管道、取回退出状态再定成败 */
	// 跳到表头下面的分隔线
	while( fgets( line, 4096, fd ) && !strstr( line, "----" ) )
		;
	while( fgets( line, 4096, fd ) && !strstr( line, "----" ) )
	{
		filename[0] = '\0';	// 解析不出的行不沿用上一行的内容
		sscanf(line, " %[0-9] %[a-zA-Z:] %[0-9] %[0-9%] %[-0-9] %[0-9:] "
			"%[0-9a-z]%3[ ]%[^\n]",
			columns[0], columns[1], columns[2], columns[3],
			columns[4], columns[5], columns[6], columns[7],
			filename
			);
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
		cerr << "ark: unzip -v " << archname << " 失败" << endl;
	return ok;
}

void ZipArch::createArch( QString file )
{
	archname = file;
}

const QStrList *ZipArch::getListing()
{
	return listing;
}

/* [KDE1 Revival 2026-12] unzip 把命令行上给的成员名当通配符模式匹配（* ? [ ] 是元字符）：
   归档里同时有 a[1].txt 与 a1.txt 时，按 a[1].txt 解包解出来的是 a1.txt。按字面匹配要把
   元字符用反斜杠转义（unzip 不支持 --no-wildcards，也不认 --） */
static QString zip_escape( const QString &name )
{
	QString out;

	for( uint i = 0; i < name.length(); i++ )
	{
		if( name[i] == '*' || name[i] == '?' || name[i] == '[' ||
		    name[i] == ']' || name[i] == '\\' )
			out += '\\';
		out += name[i];
	}
	return out;
}

/* listing 里第 pos 行的成员名（最后一个制表符之后的那一段）；下标越界返回空串 */
QString ZipArch::memberName( int pos )
{
	const char *row = listing->at( pos );
	QString tmp;

	if( !row )
		return tmp;
	tmp = row;
	return tmp.right( tmp.length() - tmp.findRev( '\t' ) - 1 );
}

int ZipArch::addFile( QStrList *urls )
{
	QString url;
	QString file;

	archProcess.clearArguments();
	archProcess << "zip" << "-r";
	if( onlyupdate )
		archProcess << "-u";
	if( !storefullpath )
		archProcess << "-j";	// 只收文件名：让 zip 自己去掉目录部分，不必再 chdir
	archProcess << archname << "--";

	url = urls->first();
	while( !url.isNull() )	// 原来的 do-while 在列表为空时也会往命令行上添一个空参数
	{
		KURL::decodeURL(url); // Because of special characters
		file = url.right( url.length()-5);

	    if( file.length() > 0 && file[(int)file.length()-1]=='/' )
		    file.truncate( file.length() - 1 );
		if( !file.isEmpty() )
			archProcess << file;
		url = urls->next();
	}

	/* [2026-12] 子进程跑不起来或以失败告终 → 报错，不再一律返回 0 */
	if( archProcess.runOk() != TRUE )
		return -1;
	listing->clear();
	openArch( archname );
	return 0;
}

void ZipArch::extractTo( QString dest )
{
	archProcess.clearArguments();
	archProcess << "unzip" << "-o";
	if( tolower )
		archProcess << "-L";
	archProcess << archname << "-d" << dest;

	runWithProgress( archProcess, listing->count() );
}

QString ZipArch::unarchFile( int pos, QString dest )
{
	QString tmp2 = memberName( pos );

	if( tmp2.isNull() )
		return dest;

	archProcess.clearArguments();
	archProcess << "unzip" << "-o" << archname << zip_escape( tmp2 ) << "-d" << dest;
	archProcess.runOk();
	return (dest+tmp2);
}

void ZipArch::deleteFile( int pos )
{
	QString name = memberName( pos );

	if( name.isNull() )
		return;

	/* -nw：命令行上的成员名按字面处理；--：之后的名字不再被当成选项 */
	archProcess.clearArguments();
	archProcess << "zip" << "-d" << archname << "-nw" << "--" << name;
	if( archProcess.runOk() != TRUE )
		return;		// 删除失败：归档不动，列表不刷新
	listing->clear();
	openArch( archname );
}
