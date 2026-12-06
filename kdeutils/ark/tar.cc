/* (c)1997 Robert Palmbos
   See main.cc for license details */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <kurl.h>
// Unsorted in qdir.h is used, but in some of the headers
// below it's defined, too. So I brought kurl.h to the top.
#include <iostream>  /* TQt3 迁移:iostream.h 已废弃,改标准头 */
using std::cout;
using std::cerr;
using std::endl;
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>
#include "tar.h"
#include <qstrlist.h>

/* ┌─ [KDE1 Revival 2026-12] 压缩程序表
// │  What : tar 归档的扩展名 → 压紧 / 解开各用哪个程序、给什么参数
// │  Why  : · tar 的 --use-compress-program=程序 读归档时以「程序 -d」调用它，写归档时不带参数调用，
// │          所以交给 tar 的只有程序名；ark 自己直接调用时才带参数（-c / -dc：结果写到标准输出）。
// │        · lzop 与 gzip 不同：-c 只规定「输出到标准输出」，方向要另外给。原实现 .lzo/.tzo 压回时用
// │          lzop -c（方向对），解开时却写死了 gunzip——解出 0 字节。
// │        · .z/.taz（compress 格式）：现代系统多半没装 compress；gzip 能读这种格式，所以解开交给 gzip，
// │          压紧仍用 compress——没装时如实失败，不再损坏归档。
// │        · .tbz 原先两头都没有对应项；.bz 原先用 bzip / bunzip（bzip 0.21 的旧格式，现代系统没有）：都归到 bzip2。
// │        · .tar 是纯 tar：不走任何压缩程序。原实现对它给出空的 --use-compress-program=，
// │          tar 报「无法 exec」。
// │  Where: kdeutils/ark/tar.cc；How  : compressorFor() 按文件名最后一个点之后的扩展名（转小写）查表 */
static const TarCompressor tar_compressors[] = {
	{ ".tgz", "gzip",     "gzip",     "-c",  "-dc" },
	{ ".gz",  "gzip",     "gzip",     "-c",  "-dc" },
	{ ".tbz", "bzip2",    "bzip2",    "-c",  "-dc" },
	{ ".bz2", "bzip2",    "bzip2",    "-c",  "-dc" },
	{ ".bz",  "bzip2",    "bzip2",    "-c",  "-dc" },
	{ ".lzo", "lzop",     "lzop",     "-c",  "-dc" },
	{ ".tzo", "lzop",     "lzop",     "-c",  "-dc" },
	{ ".taz", "compress", "gzip",     "-c",  "-dc" },
	{ ".z",   "compress", "gzip",     "-c",  "-dc" },
	{ ".tar", 0,          0,          0,     0     },
};

/* 把 from 逐块拷贝到 to（覆盖）。成功返回 0；打开失败或任何读写错误返回 -1 */
static int tar_copy_file( const QString &from, const QString &to )
{
	FILE *in = fopen( from, "rb" );
	FILE *out;
	char buf[4096];
	int n, bad = 0;

	if ( !in )
		return -1;
	out = fopen( to, "wb" );
	if ( !out ) {
		fclose( in );
		return -1;
	}
	while ( (n = fread( buf, 1, sizeof buf, in )) > 0 ) {
		if ( (int)fwrite( buf, 1, n, out ) != n ) {
			bad = 1;
			break;
		}
	}
	if ( ferror( in ) || ferror( out ) )
		bad = 1;
	fclose( in );
	if ( fclose( out ) != 0 )
		bad = 1;
	return bad ? -1 : 0;
}

/* 从 *pp 起取一个以空白分隔的字段，复制进 out（最多 cap-1 字节）。
   返回字段长度；0 = 这一行的字段已经取完了 */
static int tar_field( char **pp, char *out, int cap )
{
	char *p = *pp, *o = out;

	while ( *p == ' ' || *p == '\t' )
		p++;
	while ( *p && *p != ' ' && *p != '\t' ) {
		if ( o - out < cap - 1 )
			*o++ = *p;
		p++;
	}
	*pp = p;
	*o = '\0';
	return o - out;
}

TarArch::TarArch( QString te )
	: Arch()
{
	listing = new QStrList;
	compressed = TRUE;
	tmpready = FALSE;
	onlyupdate = FALSE;
	storefullpath = FALSE;
	tar_exe = te;
}

TarArch::~TarArch()
{
	updateArch();
	if ( !tmpfile.isEmpty() )
		unlink( tmpfile );
	delete listing;
}

const TarCompressor *TarArch::compressorFor( const QString &archname )
{
	/* 伪代码：取文件名最后一个点之后的扩展名，转小写；逐项与表里的扩展名比较，相同即返回该项；
	   没有点、或表里没有 → 0（按纯 tar 处理） */
	int dot = archname.findRev( '.' );
	QString ext;
	uint i;

	if ( dot < 0 )
		return 0;
	ext = archname.right( archname.length() - dot ).lower();
	for (i = 0; i < sizeof tar_compressors / sizeof tar_compressors[0]; i++)
		if ( ext == tar_compressors[i].ext )
			return &tar_compressors[i];
	return 0;
}

unsigned char TarArch::setOptions( bool p, bool l, bool o )
{
	perms = p;
	tolower = l;
	overwrite = o;
	return 5;
}

void TarArch::onlyUpdate( bool up )
{
	onlyupdate = up;
}

void TarArch::addPath( bool p )
{
	storefullpath = p;
}

/* 给排到一半的 tar 命令追加压缩程序选项（纯 tar 什么都不加） */
void TarArch::addCompressOption()
{
	const TarCompressor *c = compressorFor( archname );

	if ( c && c->unpack )
		archProcess << QString( "--use-compress-program=" ) + c->unpack;
}

/* ┌─ [KDE1 Revival 2026-12] 列出 tar 归档的内容
// │  What : 读「LC_ALL=C tar --quoting-style=literal -tvf 归档」的输出，每个成员一行加进 listing
// │  Why  : · 带 LC_ALL=C：硬链接行里成员名与目标之间的连接词是跟着 locale 翻译的（中文环境是「连接到」），
// │            不固定语言就没法把目标截掉。
// │          · --quoting-style=literal：成员名原样输出。缺省写法会把反斜杠、控制字符转义（\\、\001），
// │            把转义后的名字再交给 tar 去解包，就对不上真正的成员了。
// │          · 原解析用 sscanf 一把抓五个字段，权限位的字符集里没有符号链接、硬链接的 l、h，也没有 ACL 的 +：
// │            这些行匹配失败，上一行的各字段被原样重用，凭空多出一行假成员——对这一行执行「删除」，
// │            删掉的是上一个真实成员。各列的定长缓冲也没有长度上限。
// │          · 原实现不关管道，tar 跑不起来也算成功。现在把成败交给上层。
// │  Who  : KArchive::openArch → ArkWidget；When : 打开归档，加删文件之后重新列目录
// │  Where: kdeutils/ark/tar.cc
// │  How  : 伪代码：
// │            记下归档名，清空 listing；排命令（有压缩程序则加 --use-compress-program=）
// │            启动子进程失败（tar 不在）→ 返回 FALSE
// │            逐行读到 EOF：去掉行尾的换行，依次取 权限 属主/组 大小 日期 时间 五个字段，
// │              不足五个字段的行（空行、杂项提示）跳过；其余部分是成员名，截掉「 -> 目标」「 link to 目标」
// │            关管道、取回退出状态：子进程失败且一个成员都没列出来（文件损坏、没装解压程序）→ FALSE */
bool TarArch::openArch( QString name )
{
	char line[4096];
	char perms[64], owner[512], size[64], date[64], when[64];
	FILE *fd;
	bool ok;

	archname = name;
	listing->clear();

	archProcess.clearArguments();
	archProcess << "env" << "LC_ALL=C" << tar_exe << "--quoting-style=literal";
	addCompressOption();
	archProcess << "-tvf" << archname;

	if ( archProcess.startPipe(KProcess::Stdout, &fd) == FALSE ) {
		cerr << "ark: " << strerror( errno ) << endl;
		return FALSE;
	}

	while ( fgets( line, 4096, fd ) ) {
		char *p = line, *nm, *q;
		int len, need;
		char *row;

		len = strlen( line );
		while ( len > 0 && ( line[len-1] == '\n' || line[len-1] == '\r' ) )
			line[--len] = '\0';

		if ( !tar_field( &p, perms, sizeof perms ) ||
		     !tar_field( &p, owner, sizeof owner ) ||
		     !tar_field( &p, size, sizeof size ) ||
		     !tar_field( &p, date, sizeof date ) ||
		     !tar_field( &p, when, sizeof when ) )
			continue;
		while ( *p == ' ' || *p == '\t' )
			p++;
		nm = p;
		/* 符号链接、硬链接的行是「成员名 -> 目标」「成员名 link to 目标」：只要成员名。
		   取先出现的那个分隔串，从它起截断（成员名本身以分隔串开头的情况极少，那会被截成空行而跳过） */
		q = strstr( nm, " -> " );
		{
			char *q2 = strstr( nm, " link to " );
			if ( q2 && ( !q || q2 < q ) )
				q = q2;
		}
		if ( q && q != nm )
			*q = '\0';
		if ( !*nm )
			continue;

		need = len + strlen( perms ) + strlen( owner ) + strlen( size ) +
		       strlen( date ) + strlen( when ) + 8;
		row = new char[need];
		sprintf( row, "%s\t%s\t%s\t%s %s\t%s", perms, owner, size, date, when, nm );
		listing->append( row );
		delete[] row;
	}
	fclose( fd );
	archProcess.finish();
	ok = ( archProcess.exitCode() == 0 ) || ( listing->count() > 0 );
	if ( !ok )
		cerr << "ark: tar -tvf " << archname << " 失败" << endl;
	return ok;
}

void TarArch::createArch( QString file )
{
	archname = file;
	compressed = TRUE;
}

const QStrList * TarArch::getListing()
{
	return listing;
}

bool TarArch::ensureTmp()
{
	/* 伪代码：已经有临时文件 → 成功；否则 mkstemp 在 /tmp 下独占创建一个（0600，名字不可预测），
	   记下路径。Why：原先是 /tmp/ark.<进程号>/tmpfile.tar，路径固定可预测，别的用户可以抢先建它 */
	char tmpl[] = "/tmp/arkXXXXXX";
	int fd;

	if ( !tmpfile.isEmpty() )
		return TRUE;
	fd = mkstemp( tmpl );
	if ( fd < 0 )
		return FALSE;
	close( fd );
	tmpfile = tmpl;
	return TRUE;
}

/* ┌─ [KDE1 Revival 2026-12] 把归档解开成 tmpfile 里的普通 tar，供「加文件 / 删成员」原地修改
// │  What : 按归档的压缩格式解开（纯 tar 原样拷贝），写进本对象私有的临时文件；成功才返回 TRUE
// │  Why  : 原实现写死了 gunzip（.tar.lzo / .tzo 用它解出 0 字节），解压失败也只打印一行就返回，
// │        调用方照样往上追加文件——tmpfile 里只剩新加的那几个文件，随后被压回去覆盖原归档，
// │        原有内容全部丢失。现在解不开就不往下走，归档一字不动。
// │  Who  : addFile / deleteFile；When : 要原地修改归档、而临时文件还没准备好的时候
// │  Where: kdeutils/ark/tar.cc
// │  How  : 伪代码：
// │            临时文件已备好 → 成功；建不出临时文件 → 失败
// │            归档文件还不存在或还是空的（「新建」之后的第一次添加）→ 临时文件置空
// │            有压缩程序 →「解压程序 解压参数 归档」的输出写进临时文件（runToFile 查了子进程与写入两头的成败）
// │            纯 tar → 把归档逐块拷贝进临时文件
// │            失败 → 删掉临时文件、忘掉它的名字，FALSE；成功 → 备好标志置位，TRUE */
bool TarArch::createTmp()
{
	const TarCompressor *c = compressorFor( archname );
	struct stat st;
	int rc = 0;

	if ( tmpready )
		return TRUE;
	if ( !ensureTmp() )
		return FALSE;

	if ( stat( archname, &st ) != 0 || st.st_size == 0 ) {
		FILE *f = fopen( tmpfile, "w" );

		if ( !f )
			return FALSE;
		fclose( f );
	} else if ( c && c->unpack ) {
		archProcess.clearArguments();
		archProcess << c->unpack << c->unpackArgs << archname;
		rc = runToFile( archProcess, tmpfile );
	} else {
		rc = tar_copy_file( archname, tmpfile );
	}

	if ( rc != 0 ) {
		unlink( tmpfile );
		tmpfile = QString();
		return FALSE;
	}
	tmpready = TRUE;
	return TRUE;
}

/* ┌─ [KDE1 Revival 2026-12] 把修改过的 tmpfile 写回归档
// │  What : 有待写回的改动时，把 tmpfile（必要时压紧）写进归档所在目录下的临时文件，成功后改名覆盖归档
// │  Why  : 原实现先 fopen(归档, "w") 把原归档截成 0 字节，再去启动压缩程序：压缩程序不存在或启动失败、
// │        归档只读（fopen 失败得到空指针，fwrite 当场段错误）、磁盘满——任何一步出错，原归档都没了。
// │        现在原归档只在「新内容完整写好」之后才被替换；替换用 rename，同一文件系统内是原子的。
// │  Who  : addFile / deleteFile 成功之后，以及析构时；When : compressed 为假（有改动没写回）
// │  Where: kdeutils/ark/tar.cc
// │  How  : 伪代码：
// │            没有待写回的改动 → 0
// │            在归档所在目录 mkstemp 建临时文件 out（同一文件系统，rename 才是原子的）
// │            有压缩程序 →「压缩程序 压缩参数 tmpfile」的输出写进 out；纯 tar → 拷贝 tmpfile 到 out
// │            失败 → 删 out，-1（原归档一字未动；改动仍在 tmpfile 里，析构时还会再试一次）
// │            成功 → out 的权限改成与原归档相同（rename 会带着临时文件自己的权限）→ rename(out, 归档)；
// │                    改名失败 → 删 out，-1
// │            备好标志清除，compressed = TRUE；重新列目录 */
int TarArch::updateArch()
{
	const TarCompressor *c = compressorFor( archname );
	QCString tmpl;
	struct stat st;
	int fd, rc;

	if ( compressed )
		return 0;

	tmpl = archname.utf8() + ".XXXXXX";
	fd = mkstemp( tmpl.data() );
	if ( fd < 0 )
		return -1;
	close( fd );

	if ( c && c->pack ) {
		archProcess.clearArguments();
		archProcess << c->pack << c->packArgs << tmpfile;
		rc = runToFile( archProcess, QString::fromUtf8( tmpl ) );
	} else {
		rc = tar_copy_file( tmpfile, QString::fromUtf8( tmpl ) );
	}
	if ( rc != 0 ) {
		unlink( tmpl );
		return -1;
	}

	if ( stat( archname, &st ) == 0 )
		chmod( tmpl, st.st_mode & 0777 );
	if ( rename( tmpl, archname ) != 0 ) {
		unlink( tmpl );
		return -1;
	}

	tmpready = FALSE;
	compressed = TRUE;
	listing->clear();
	openArch( archname );
	return 0;
}

int TarArch::addFile( QStrList* urls )
{
	QString file, url, base, name;
	int pos;

	if ( !createTmp() )
		return -1;

	archProcess.clearArguments();
	archProcess << tar_exe << ( onlyupdate ? "uvf" : "rvf" ) << tmpfile;

	url = urls->first();
	while ( !url.isNull() ) {
		KURL::decodeURL(url); // Because of special characters
		if ( url.left( 5 ) != "file:" ) {
			// 只认本地文件；别的地址交给 tar 也没有意义
			url = urls->next();
			continue;
		}
		file = url.right( url.length()-5 );
		if ( file.length() > 0 && file[(int)file.length()-1] == '/' )
			file.truncate( file.length() - 1 );

		if ( !storefullpath ) {
			/* 只收文件名部分：用 tar 的 -C 切到它所在目录，再给文件名。
			   原实现 chdir 一次之后把后面各个文件的目录名都剥掉——同一次拖进来的文件来自不同目录时，
			   第二个起就找不到了；而且 chdir 改的是 ark 自己的当前目录 */
			pos = file.findRev( '/' );
			if ( pos < 0 ) {
				base = ".";
				name = file;
			} else {
				base = file.left( pos );
				name = file.right( file.length() - pos - 1 );
			}
			archProcess << "-C" << base << "--" << name;
		} else {
			archProcess << "--" << file;
		}
		url = urls->next();
	}

	/* 失败或被取消：tmpfile 的改动不写回，原归档不动 */
	if ( runWithProgress( archProcess, urls->count() ) != 0 )
		return -1;

	compressed = FALSE;
	return updateArch();
}

void TarArch::extractTo( QString dir )
{
	archProcess.clearArguments();
	archProcess << tar_exe;
	addCompressOption();
	archProcess << "-xvf" << archname << "-C" << dir;

	runWithProgress( archProcess, listing->count() );
}

/* listing 里第 index 行的成员名（最后一个制表符之后的那一段）；下标越界返回空串 */
QString TarArch::memberName( int index )
{
	const char *row = listing->at( index );
	QString tmp;

	if ( !row )
		return tmp;
	tmp = row;
	return tmp.right( tmp.length() - tmp.findRev( '\t' ) - 1 );
}

QString TarArch::unarchFile( int index, QString dest )
{
	QString name = memberName( index );

	if ( name.isNull() )
		return dest;

	updateArch();		// 先把待写回的改动落盘，磁盘上的归档才是最新的

	/* [KDE1 Revival 2026-12] 成员名之后才是参数区："--" 之后的名字不再被当成选项，--no-wildcards 让
	   tar 按字面匹配。原实现把成员名直接接在命令末尾：归档里一个名叫 --to-command=sh 的成员，
	   在列表里单击它（高亮即解包）tar 就把它认成了选项——把整个归档的内容灌给 sh 执行。
	   "--" 对删除同理 */
	archProcess.clearArguments();
	archProcess << tar_exe;
	addCompressOption();
	archProcess << ( perms ? "-xvpf" : "-xvf" ) << archname << "-C" << dest
	            << "--no-wildcards" << "--" << name;
	archProcess.runOk();
	return dest + name;
}

void TarArch::deleteFile( int indx )
{
	QString name = memberName( indx );

	if ( name.isNull() || !createTmp() )
		return;

	archProcess.clearArguments();
	archProcess << tar_exe << "--delete" << "-f" << tmpfile
	            << "--no-wildcards" << "--" << name;
	/* 删除失败：归档不动 */
	if ( archProcess.runOk() != TRUE )
		return;

	compressed = FALSE;
	updateArch();
}
