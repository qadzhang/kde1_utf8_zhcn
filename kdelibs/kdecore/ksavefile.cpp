// Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
//
// ksavefile.cpp — 安全保存的实现（接口与用法见 ksavefile.h）
#include "ksavefile.h"

#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>

// 目标文件所在的目录（带结尾的斜杠）；没有目录部分就是当前目录
static QCString ksavefile_dirOf(const QCString &path)
{
  int slash = path.findRev('/');
  if (slash >= 0)
    return path.left(slash + 1);
  return QCString("./");
}

KSaveFile::KSaveFile(const QString &filename)
  : target(filename), targetBytes(), tmpName(), file(),
    atomic(false), opened(false), finished(false), mode(0), modeGiven(false)
{
  targetBytes = target.utf8();
}

KSaveFile::~KSaveFile()
{
  if (opened && !finished)
    abort();
}

void KSaveFile::dropTemp()
{
  if (!tmpName.isEmpty()) {
    ::unlink(tmpName.data());
    tmpName = QCString();
  }
}

/* ┌─ [KDE1 Revival 2026-12] 打开待写的文件：能改名就建临时文件，不能就直接写目标文件
// │  What : 认目标文件、定下它最终应有的权限，然后二选一：
// │            原子保存：在目标文件所在目录建一个随机名的临时文件（mkstemp），打开它来写
// │            直接写  ：按 1999 年的做法打开目标文件本身
// │  Why  : 改名会让文件变成一个新的 inode，有三样东西会跟着变——所有者、硬链接、链接本身；
// │        只有不会因为这些变化出问题的文件才走原子保存，其余照旧直接写：
// │          目标不是普通文件（设备、管道、套接字） → 改名会把它换成一个普通文件
// │          目标属于别的用户               → 别人写共享文件之后，文件变成别人的了，原所有者反而写不了
// │          目标有硬链接                   → 其他链接停留在旧内容上，原来的做法是所有链接一起变
// │          目标的组不是自己的组，所在目录也没有 setgid → 新文件的组变成自己的组，原组的成员失去访问权
// │        目标是符号链接时写它指向的文件（open() 的行为），不把链接本身换成普通文件。
// │        建不了临时文件（目录不可写等）也退回直接写——目标可写、目录不可写的文件照样能保存
// │  Who  : 调用方（各编辑器的保存路径）
// │  When : 每次保存；只能成功调用一次
// │  Where: 临时文件与目标文件同目录（改名不能跨文件系统），文件名 "." + 原名 + 6 位随机串
// │  How  : 伪代码：
// │            lstat 目标；是符号链接且 realpath 解析成功 → 目标换成解析出来的文件
// │            stat 目标：调用方没指定权限时——存在 → 最终权限 = 它的权限位；不存在 → 0666 去掉 umask
// │            判断能不能改名（见 Why 的四条）
// │            能 → mkstemp 建临时文件；成功 → 关掉 mkstemp 的描述符，用 QFile 打开它，返回
// │                            打不开 → 删临时文件、返回 0（不退回直接写：免得截断目标）
// │                  失败 → 往下退回直接写
// │            不能 → QFile 打开目标文件，失败返回 0 */
QFile *KSaveFile::open()
{
  if (opened)
    return file.isOpen() ? &file : 0;
  opened = true;

  struct stat lst, st;
  bool exists = ::lstat(targetBytes.data(), &lst) == 0;
  if (exists && S_ISLNK(lst.st_mode)) {
    char resolved[4096];
    if (realpath(targetBytes.data(), resolved))
      targetBytes = resolved;
  }

  bool targetExists = ::stat(targetBytes.data(), &st) == 0;
  if (!modeGiven) {
    if (targetExists)
      mode = st.st_mode & 07777;
    else {
      mode_t current = umask(0);
      umask(current);
      mode = 0666 & ~current;
    }
  }

  bool canRename = true;
  if (targetExists) {
    if (!S_ISREG(st.st_mode) || st.st_uid != getuid() || st.st_nlink > 1)
      canRename = false;
    else {
      struct stat dst;
      if (st.st_gid != getegid()
	  && !(::stat(ksavefile_dirOf(targetBytes).data(), &dst) == 0
	       && (dst.st_mode & S_ISGID) && dst.st_gid == st.st_gid))
	canRename = false;
    }
  }

  if (canRename) {
    QCString base = targetBytes.mid(ksavefile_dirOf(targetBytes).length());
    QCString tmpl = ksavefile_dirOf(targetBytes) + QCString(".") + base + QCString(".XXXXXX");
    int fd = ::mkstemp(tmpl.data());
    if (fd >= 0) {
      ::close(fd);
      tmpName = tmpl;
      file.setName(QString::fromUtf8(tmpName));
      if (!file.open(IO_WriteOnly | IO_Truncate)) {
	dropTemp();
	return 0;
      }
      atomic = true;
      return &file;
    }
  }

  file.setName(target);
  if (!file.open(IO_WriteOnly | IO_Truncate))
    return 0;
  atomic = false;
  return &file;
}

void KSaveFile::setMode(unsigned int newMode)
{
  mode = newMode & 07777;
  modeGiven = true;
}

/* ┌─ [KDE1 Revival 2026-12] 保存收尾：核对写入，原子保存时设权限、改名到位
// │  What : 关文件；写入不完整 → 失败；原子保存 → 给临时文件设最终权限、改名成目标文件
// │  Why  : QFile 把 write / fclose 的失败记进 status()，关了文件才看得到缓冲写推迟报出的错误；
// │        改名之前的任何失败都只删临时文件，目标文件原封不动
// │  When : 内容全部写完之后；只能调用一次
// │  How  : 伪代码：
// │            还没 open 过或已经收尾过 → false
// │            关文件；status ≠ OK → 删临时文件、false
// │            不是原子保存 → true（目标文件就是刚才写的那个）
// │            chmod 临时文件、rename 到目标；任一步失败 → 删临时文件、false */
bool KSaveFile::finalize()
{
  if (!opened || finished)
    return false;
  finished = true;

  if (file.isOpen())
    file.close();
  if (file.status() != IO_Ok) {
    dropTemp();
    return false;
  }
  if (!atomic)
    return true;

  if (::chmod(tmpName.data(), mode) != 0 || ::rename(tmpName.data(), targetBytes.data()) != 0) {
    dropTemp();
    return false;
  }
  tmpName = QCString();
  return true;
}

void KSaveFile::abort()
{
  if (!opened || finished)
    return;
  finished = true;

  if (file.isOpen())
    file.close();
  dropTemp();
}
