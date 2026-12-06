/* (c)1997 Robert Palmbos
   See main.cc for license details */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "arch.h"
#include "arch.moc"
#include "arkprocess.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

Arch::Arch()
	: QObject()
{
	pd = 0;
}

Arch::~Arch()
{
}

/*unsigned char Arch::setOptions( bool, bool, bool )
{
	return 0;
}
*/
void Arch::newProgressDialog( long int initial, long int max )
{
	/* 进度框 pd 与进度条 kp（pd 的子对象）一起作废：只 delete pd 而不清 kp 的话，
	   kp 成了悬挂指针——下面的 setProgress 还会去用它 */
	delete pd;
	pd = 0;
	kp = 0;

	total = max;
	canceled = FALSE;
	if( (max-initial) < 2 )
	{
		return;
	}
	pd = new QDialog;
	kp = new KProgress( initial, max, 1, KProgress::Horizontal, pd );
	kp->setGeometry( 10, 10, 200, 20 );
	QPushButton *can = new QPushButton( klocale->translate("Cancel"), pd );
	can->setGeometry( 75, 35, 60, 30 );
	connect( can, SIGNAL( clicked() ), this, SLOT( cancel() ) );
	pd->show();
	kapp->processEvents();
}

void Arch::setProgress( long int num_done )
{
	/* [KDE1 Revival 2026-12] 进度走到总数时框就关了；之后的调用（读循环还没读到 EOF）不能再碰已删除的进度条。
	   原实现 delete pd 之后没把 kp 置零，下一次 setValue 就作用在已释放的对象上 */
	if( kp!=0 )
		kp->setValue( num_done );
	kapp->processEvents();
	if( kp!=0 && num_done == total )
	{
		delete pd;
		pd = 0;
		kp = 0;
	}
}

void Arch::cancel()
{
	delete pd;
	pd = 0;
	kp = 0;
	canceled = TRUE;
}

/* ┌─ [KDE1 Revival 2026-12] runWithProgress：边读子进程的输出边更新进度，可随时取消
// │  What : 启动 proc 里排好的命令，逐行读它的标准输出直到 EOF，每读到一行把进度推进一步；
// │        用户按「取消」→ 终止子进程。返回 0 = 子进程正常结束、退出码为 0 且没被取消；-1 = 没启动起来、
// │        失败或被取消
// │  Why  : 原先各归档类各写一遍 fgets + !feof 的循环，有三个毛病：
// │          · fgets 阻塞期间 GUI 线程不转事件：正在解一个很大的成员时 tar 不输出，界面冻结、「取消」点不动；
// │          · 以 !feof 为循环条件会多跑一轮，EOF 之后 fgets 返回 NULL 却留着上一行的内容；进度条对象
// │            已随对话框删除后还被继续使用（释放后使用）；
// │          · 管道曾被 KProcess 的进程控制器在背后关掉，fgets 从此只出错、永远到不了 EOF，循环停不下来。
// │  When : 解包、加文件这类要看进度的操作；Where: kdeutils/ark/arch.cc；各归档类调用
// │  How  : 伪代码：
// │          启动子进程（失败 → -1）→ 弹进度框（最大 max）
// │          读端设非阻塞；循环：
// │            read() 读到数据 → 按换行切成行；每满一行：转一圈事件循环（重绘、处理按钮），
// │                                   已取消 → 终止子进程、跳出；否则进度 +1（不超过 max）
// │            read() 返回 0（EOF）→ 跳出；EAGAIN（暂时没数据）→ 转一圈事件循环，已取消同上，小睡 20 毫秒再读；
// │            EINTR → 重读；其它错误 → 跳出
// │          关闭管道；finish() 等子进程结束并取回退出状态 */
int Arch::runWithProgress( ArkProcess &proc, long int max )
{
	FILE *fd;
	char buf[4096];
	char line[4096];
	int fno, n, len = 0;
	long int done = 0;

	if (proc.startPipe(KProcess::Stdout, &fd) == FALSE)
		return -1;
	newProgressDialog( 1, max );

	fno = fileno( fd );
	fcntl( fno, F_SETFL, fcntl( fno, F_GETFL ) | O_NONBLOCK );

	while (1) {
		int i;

		if (Arch::isCanceled()) {
			proc.kill();
			break;
		}
		n = read( fno, buf, sizeof buf );
		if (n == 0)
			break;			// EOF：子进程写完了
		if (n < 0) {
			if (errno == EINTR)
				continue;
			if (errno == EAGAIN || errno == EWOULDBLOCK) {
				/* 暂时没数据：让界面重绘、响应按钮，稍后再读 */
				kapp->processEvents();
				usleep( 20000 );
				continue;
			}
			break;			// 读出错
		}
		for (i = 0; i < n; i++) {
			if (buf[i] != '\n') {
				if (len < (int)sizeof line - 1)
					line[len++] = buf[i];
				continue;
			}
			/* 一行读完了：先处理事件（「取消」就在这里生效），再推进一步进度 */
			line[len] = '\0';
			len = 0;
			kapp->processEvents();
			if (Arch::isCanceled())
				break;
			if (done < max)
				done++;
			setProgress( done );
		}
	}

	len = 0;
	fclose( fd );
	proc.finish();
	if (Arch::isCanceled() || (proc.exitCode() != 0))
		return -1;
	return 0;
}

/* ┌─ [KDE1 Revival 2026-12] runToFile：运行子进程，把它的标准输出原样写进文件 dest
// │  What : proc 里排好的命令的输出写满 dest 之后才返回。返回 0 = 子进程正常结束、退出码为 0、文件写入无误；
// │        -1 = 没启动起来、子进程失败、或写文件出错（dest 可能只写了一部分，由调用方删除）
// │  Why  : 写压缩归档要经过子进程；1999 年的写法不查 fopen 的返回值（归档只读时对空指针 fwrite 当场崩溃）、
// │        不查子进程成不成功，就把半个文件当成了归档。这里把「成功」的口径定死：三件事都成
// │  When : TarArch 解开 / 压回归档；Where: kdeutils/ark/arch.cc
// │  How  : 伪代码：
// │          启动子进程（失败 → -1）；打开 dest（失败 → 终止子进程，-1）
// │          循环 fread/fwrite 直到 EOF；记录两边的出错标志；fclose（失败也算错）
// │          finish() 取回退出状态；三者都对才返回 0 */
int Arch::runToFile( ArkProcess &proc, const QString &dest )
{
	FILE *in, *out;
	char buf[4096];
	int n, bad = 0;

	if (proc.startPipe(KProcess::Stdout, &in) == FALSE)
		return -1;
	out = fopen( dest, "w" );
	if (!out) {
		proc.kill();
		fclose( in );
		proc.finish();
		return -1;
	}
	while ((n = fread( buf, 1, sizeof buf, in )) > 0) {
		if ((int)fwrite( buf, 1, n, out ) != n) {
			bad = 1;
			break;
		}
	}
	if (ferror( in ) || ferror( out ))
		bad = 1;
	fclose( in );
	if (fclose( out ) != 0)
		bad = 1;
	proc.finish();
	if (bad || (proc.exitCode() != 0))
		return -1;
	return 0;
}

int Arch::isCanceled()
{
	return canceled;
}

/*void Arch::onlyUpdate( bool )
{
}

void Arch::addPath( bool )
{
}

// bool Arch::openArch( QString )
// {
//    return FALSE;
// }

void Arch::createArch( QString )
{
}

const QStrList *Arch::getListing()
{
	return 0;
}


int Arch::addFile( QStrList *)
{
	return FALSE;
}

void Arch::extractTo( QString )
{
}

QString Arch::unarchFile( int, QString )
{
}

void Arch::deleteFile( int )
{
}

const char * Arch::getHeaders()
{
	return 0;
}
*/