//
//  ARKPROCESS -- A subclass of KProcess for providing 'popen'-like
//  capabilities

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "arkprocess.h"
#include <kprocess.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <kapp.h>

/////////////////////////////
// public member functions //
/////////////////////////////

ArkProcess::ArkProcess()
  : KProcess()
{
  exited = FALSE;
  /* 进程控制器回收了子进程之后会发 processExited，状态这时才写进 status：用这个槽记下「状态到了」
     （finish() 据此判断） */
  connect(this, SIGNAL(processExited(KProcess *)), this, SLOT(slotExited()));
}

void ArkProcess::slotExited()
{
  exited = TRUE;
}

/* ┌─ [KDE1 Revival 2026-12] startPipe：自己建管道，不借用 KProcess 的通信机制
// │  What : 启动子进程，把它的标准输出接到一根管道上，父进程经 *stream 读取；程序跑不起来时同步返回 FALSE
// │  Why  : 原实现调 setupCommunication 借用 KProcess 的 out[] 套接字。子进程一退出，KProcess 的进程控制器
// │         就在事件循环里执行 commClose()：把套接字里还没读走的数据全部读出丢弃、再关闭读端——而归档类
// │         还拿着这个读端的 FILE*。进度循环每读一行就转一次事件循环，于是子进程一退出，剩下的输出就丢了、
// │         描述符在背后被关：fgets 从此出错却永远等不到 EOF，循环不结束（解包对话框不关），描述符号还可能
// │         被别的打开操作复用。另外 execvp 失败时子进程 exit(-1)，父进程照样返回成功，调用方只看到
// │         「空输出 + 成功」——没装 unzip 时 .zip 的列表就是空的，还报打开成功。
// │  When : 各归档类要读子进程的输出时
// │  Where: kdeutils/ark/arkprocess.cc；调用方 tar.cc / zip.cc / lha.cc / ar.cc
// │  How  : 伪代码：
// │          已有子进程在跑、没给参数、或要的不是标准输出 → 返回 FALSE
// │          建数据管道 p；再建一根「exec 检查」管道 ec，写端设 close-on-exec
// │          fork：
// │            子进程：标准输出改接 p 的写端，关掉用不着的端，恢复 SIGPIPE 缺省处置，自成进程组，execvp；
// │                    失败 → 把 errno 写进 ec，_exit(255)（不走父进程的 atexit 处理器）
// │            父进程：关掉 p 的写端和 ec 的写端，阻塞读 ec 直到读尽：
// │                    读到 errno → exec 失败：回收子进程，关掉 p 的读端，errno 设为该值，返回 FALSE
// │                    直接读到 EOF → exec 成功（close-on-exec 的写端已自动关闭）：*stream = fdopen(p 的读端)
// │          全程不碰 KProcess 的 communication 字段：进程控制器的 commClose() 因此什么也不做，管道归调用方所有，
// │          读到 EOF 后由调用方 fclose */
bool ArkProcess::startPipe(Communication comm, FILE** stream)
{
  uint i;
  uint n = arguments.count();
  char **arglist;
  int p[2], ec[2];

  if (isRunning() || (0 == n) || (comm != Stdout)) {
    // cannot start a process that is already running
    // or without arguments, and only stdout can be piped
    errno = EBUSY;
    return FALSE;
  }

  arglist = (char **)malloc( (n+1)*sizeof(char *) );
  CHECK_PTR(arglist);
  for (i=0; i < n; i++)
    arglist[i] = arguments.at(i);
  arglist[n]= NULL;

  if ((pipe(p) < 0) || (pipe(ec) < 0)) {
    int e = errno;
    free(arglist);
    errno = e;
    return FALSE;
  }
  fcntl(ec[1], F_SETFD, FD_CLOEXEC);

  status = 0;
  exited = FALSE;

  pid = fork();

  if (0 == pid) {
    // The child process
    close(ec[0]);
    close(p[0]);
    if (p[1] != STDOUT_FILENO) {
      dup2(p[1], STDOUT_FILENO);
      close(p[1]);
    }

    // restore default SIGPIPE handler (Harri)
    struct sigaction act;
    sigemptyset(&(act.sa_mask));
    sigaddset(&(act.sa_mask), SIGPIPE);
    act.sa_handler = SIG_DFL;
    act.sa_flags = 0;
    sigaction(SIGPIPE, &act, 0L);

    setpgid(0,0);

    execvp(arglist[0], arglist);
    int e = errno;
    write(ec[1], &e, sizeof(e));
    _exit(255);

  } else if (-1 == pid) {
    // forking failed
    int e = errno;
    close(p[0]); close(p[1]); close(ec[0]); close(ec[1]);
    free(arglist);
    errno = e;
    return FALSE;
  }

  // the parent continues here
  close(p[1]);
  close(ec[1]);

  /* 阻塞读 exec 检查管道直到读尽：exec 成功时写端随 exec 自动关闭 → EOF；失败时先读到 errno */
  int e = 0, got = 0, len;
  while (got < (int)sizeof(e)) {
    len = read(ec[0], ((char *)&e) + got, sizeof(e) - got);
    if (len < 0 && errno == EINTR)
      continue;
    if (len <= 0)
      break;
    got += len;
  }
  close(ec[0]);

  if (got == (int)sizeof(e)) {
    // execvp failed
    int st;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR)
      ;
    close(p[0]);
    pid = 0;
    runs = FALSE;
    free(arglist);
    errno = e;
    return FALSE;
  }

  runs = TRUE;
  free(arglist);

  if (stream) {
    *stream = fdopen(p[0], "r");
    if (!(*stream)) {
      int st;
      ::kill(pid, SIGKILL);
      while (waitpid(pid, &st, 0) < 0 && errno == EINTR)
	;
      close(p[0]);
      pid = 0;
      runs = FALSE;
      return FALSE;
    }
  }
  return TRUE;
}

/* ┌─ [KDE1 Revival 2026-12] finish：等到子进程结束且退出状态到手
// │  What : 管道读到 EOF 之后调用：回收子进程（或等它被回收），把退出状态取回 status
// │  Why  : 本进程装有 KProcess 的 SIGCHLD 处理器，它用 waitpid(-1) 异步回收一切子进程，退出状态经
// │         进程控制器的套接字通知、在事件循环里才写进 KProcess。所以读完管道后立刻去 waitpid 多半得到
// │         ECHILD，status 还是旧值——不先把状态等到手，就分不清「命令成功」和「命令没跑起来」。
// │         原实现在这里写 while(archProcess.isRunning()); 空转：转事件循环会让进程控制器关闭还在用的管道，
// │         不转又只能满负荷空转。
// │  When : 各归档类读完子进程输出之后；How  : 伪代码：
// │          循环（每 20 毫秒一轮，最多 timeout_ms 毫秒）：
// │            状态已到 → 成功
// │            自己 waitpid(WNOHANG) 回收到子进程 → 记下状态，成功
// │            转一小圈事件循环（进程控制器的槽在其中执行，把状态送来）→ 小睡 */
bool ArkProcess::finish(int timeout_ms)
{
  int waited;
  for (waited = 0; (timeout_ms <= 0) || (waited < timeout_ms); waited += 20) {
    int st = 0;
    pid_t r;
    if (exited || (pid <= 0))
      return TRUE;
    r = waitpid(pid, &st, WNOHANG);
    if (r == pid) {
      status = st;
      runs = FALSE;
      exited = TRUE;
      return TRUE;
    }
    if ((r < 0) && (errno == ECHILD)) {
      // 已被 SIGCHLD 处理器回收：状态要等进程控制器送来
      runs = FALSE;
    }
    if (kapp)
      kapp->processEvents();
    usleep(20000);
  }
  return FALSE;
}

int ArkProcess::exitCode() const
{
  return (exited && WIFEXITED(status)) ? WEXITSTATUS(status) : -1;
}

/* 同步运行并检查结果：读完并丢弃输出 → finish() → 正常结束且退出码为 0 才算成功。
   不用 KProcess::start(Block)：它靠 waitpid 与异步的 SIGCHLD 处理器抢着回收子进程，
   处理器先回收到时 status 停留在 0，命令失败也像成功 */
bool ArkProcess::runOk()
{
  FILE *out;
  char buf[4096];

  if (!startPipe(Stdout, &out))
    return FALSE;
  while (fgets(buf, sizeof buf, out))
    ;
  fclose(out);
  if (!finish())
    return FALSE;
  return exitCode() == 0;
}

QStrList &ArkProcess::getArguments()
 {
   return arguments;
 }


bool ArkProcess::isRunning()
{
  int local_status;
  pid_t retval;
  if (pid <= 0)
    return false;
  retval = waitpid(pid, &local_status, WNOHANG);
  if (retval == pid) {
    status = local_status;
    runs = false;
    exited = TRUE;
    return false;
  }
  if ((retval < 0) && (errno == ECHILD)) {
    // 已被 SIGCHLD 处理器回收：进程已结束（状态稍后由进程控制器送来）
    runs = false;
    return false;
  }
  return (retval == 0);	// 0 = 子进程还在跑；pid = 刚被我们回收（上面已处理）
}
#include "arkprocess.moc"
