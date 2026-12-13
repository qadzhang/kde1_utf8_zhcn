// Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
//
// ksavefileprobe.cpp — KSaveFile（安全保存）的无头探针
//
// ┌─ What : 在一个临时目录里对 KSaveFile 做一组保存实验，每个实验输出一行「[名称] -> [PASS]」或
// │         「[名称] -> [FAIL: 说明]」，由 tests/gui/regression.py 的 t_ksavefile 逐行核对
// │  Why  : 保存路径改成了「先写临时文件、写全了再改名」，必须证明四件事：内容写对（含中文文件名与
// │         中文内容、新内容比旧的短）、写到一半失败时原文件原封不动、权限保持、该退回直接写的场合
// │         （硬链接、目录不可写）确实退回了。写入失败用 RLIMIT_FSIZE 模拟：把可写文件大小的上限
// │         压到 64 字节，再写 200 字节——fwrite 把错误推迟到 fflush / fclose 才报出来，正是
// │         「关文件时才发现没写全」的那条路径（磁盘满是同一个出口）
// │  Who  : t_ksavefile（回归电池）；被测对象 kdelibs/kdecore/ksavefile.cpp
// │  When : 回归电池运行时现场编译并运行，参数是实验用的空目录
// │  Where: tests/gui/ksavefileprobe.cpp；不需要图形环境与 QApplication
// │  How  : 伪代码：对每个实验：准备目录 → 用 KSaveFile 保存 → 核对内容 / 权限 / 目录里没有残留的
// │          临时文件 → 输出一行。写入失败的实验在子进程里做（资源上限只能设、不能放宽）
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <qfile.h>
#include <qstring.h>
#include <qtextcodec.h>
#include <ksavefile.h>

static QCString g_dir;

static void report(const char *name, bool ok, const QString &detail)
{
  printf("[%s] -> [%s%s%s]\n", name, ok ? "PASS" : "FAIL: ",
	 ok ? "" : (const char *)detail.utf8(), ok ? "" : "]");
  fflush(stdout);
}

static QCString readAll(const char *path)
{
  QFile f(path);
  if (!f.open(IO_ReadOnly))
    return QCString("<打不开>");
  QCString data(f.size() + 1);
  int n = f.readBlock(data.data(), f.size());
  data.resize(n < 0 ? 0 : n);
  return data;
}

// 目录里的条目名，逗号分隔、按字典序（「.」与「..」除外）——用来核对没有残留的临时文件
static QString listing(const char *dir)
{
  QStringList names;
  DIR *d = opendir(dir);
  if (d) {
    struct dirent *e;
    while ((e = readdir(d)) != 0)
      if (strcmp(e->d_name, ".") && strcmp(e->d_name, ".."))
	names.append(e->d_name);
    closedir(d);
  }
  names.sort();
  return names.join(",");
}

// 目录清单里有没有以点开头的条目（临时文件都叫 ".原名.随机串"）
static bool noTemp(const QString &names)
{
  QStringList items = QStringList::split(',', names);
  for (QStringList::ConstIterator it = items.begin(); it != items.end(); ++it)
    if ((*it).left(1) == ".")
      return false;
  return true;
}

static mode_t modeOf(const char *path)
{
  struct stat st;
  return ::stat(path, &st) == 0 ? (st.st_mode & 07777) : (mode_t)-1;
}

// 往 KSaveFile 里写 text 并收尾；返回 finalize() 的结果。failAt 为 true 时写到一半就放弃
static bool save(const char *path, const QCString &text, bool abortHalfway, bool *atomic, bool set755)
{
  KSaveFile sf(path);
  if (set755)
    sf.setMode(0755);
  QFile *f = sf.open();
  if (!f) {
    *atomic = sf.isAtomic();
    return false;
  }
  *atomic = sf.isAtomic();
  bool complete = f->writeBlock(text.data(), text.size()) == (int)text.size();
  if (abortHalfway) {
    sf.abort();
    return false;
  }
  return complete && sf.finalize();
}

static QString path(const char *name)
{
  return QString::fromUtf8(g_dir) + "/" + name;
}

int main(int argc, char **argv)
{
  if (argc != 2)
    return 2;
  // 与 KApplication 一致：C 字符串与本地编码都是 UTF-8（KDE1 程序运行时就是这个前提）
  TQTextCodec *utf8 = TQTextCodec::codecForName("UTF-8");
  TQTextCodec::setCodecForCStrings(utf8);
  TQTextCodec::setCodecForLocale(utf8);
  g_dir = argv[1];

  // ── 1. 新文件：中文目录名、中文文件名、中文内容；权限 = 0666 去掉 umask
  bool atomic = false;
  {
    QCString sub = g_dir + "/中文 目录";
    mkdir(sub.data(), 0755);
    QString p = QString::fromUtf8(sub) + "/新建 文本.txt";
    QCString body;
    body.append("第一行：中文内容\n第二行 half-width 123\n");
    bool ok = save((const char *)p.utf8(), body, false, &atomic, false);
    QCString got = readAll((const char *)p.utf8());
    mode_t cur = umask(0);
    umask(cur);
    mode_t want = 0666 & ~cur;
    mode_t have = modeOf((const char *)p.utf8());
    report("new_file", ok && got == body && atomic && have == want,
	   QString("ok=%1 atomic=%2 mode=%3 内容%4")
	   .arg((int)ok).arg((int)atomic).arg((unsigned)have, 0, 8)
	   .arg(got == body ? (have == want ? "一致" : QString("不一致（权限应为 %1）").arg((unsigned)want, 0, 8))
			    : "不一致"));
    report("new_file_no_leftover", noTemp(listing(sub.data())) && listing(sub.data()).contains("新建 文本.txt"),
	   listing(sub.data()));
  }

  // ── 2. 覆盖已有文件：新内容比旧的短、权限保持 0600、没有残留
  {
    QString p = path("existing.txt");
    QCString old;
    for (int i = 0; i < 50; i++)
      old.append("旧的内容比新的长得多得多，写满了好几行。\n");
    int fd = ::open((const char *)p.utf8(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    ::write(fd, old.data(), old.size());
    ::close(fd);
    ::chmod((const char *)p.utf8(), 0600);
    QCString body = "短\n";
    bool ok = save((const char *)p.utf8(), body, false, &atomic, false);
    QCString got = readAll((const char *)p.utf8());
    report("replace_shorter_keep_mode", ok && got == body && atomic && modeOf((const char *)p.utf8()) == 0600,
	   QString("ok=%1 atomic=%2 mode=%3 内容长度=%4（应 2）")
	   .arg((int)ok).arg((int)atomic).arg((unsigned)modeOf((const char *)p.utf8()), 0, 8).arg(got.size()));
  }

  // ── 3. 写到一半放弃：原文件原封不动、没有残留
  {
    QString p = path("abort.txt");
    QCString old = "原来的内容\n";
    int fd = ::open((const char *)p.utf8(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    ::write(fd, old.data(), old.size());
    ::close(fd);
    bool r = save((const char *)p.utf8(), QCString("写了一半"), true, &atomic, false);
    QCString got = readAll((const char *)p.utf8());
    report("abort_keeps_original", !r && got == old && noTemp(listing(g_dir.data())),
	   QString("内容%2 目录=%1").arg(listing(g_dir.data())).arg(got == old ? "一致" : "被改动"));
  }

  // ── 4. 写入失败（文件大小上限 64 字节，要写 200 字节）：在子进程里做
  {
    QString p = path("toolong.txt");
    QCString old = "原来的内容\n";
    int fd = ::open((const char *)p.utf8(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    ::write(fd, old.data(), old.size());
    ::close(fd);
    QString before = listing(g_dir.data());
    pid_t pid = fork();
    if (pid == 0) {
      signal(SIGXFSZ, SIG_IGN);
      struct rlimit rl;
      rl.rlim_cur = 64;
      rl.rlim_max = RLIM_INFINITY;
      setrlimit(RLIMIT_FSIZE, &rl);
      QCString body;
      for (int i = 0; i < 200; i++)
	body.append("x");
      body.append("\n");
      bool a = false;
      bool ok = save((const char *)p.utf8(), body, false, &a, false);
      QCString got = readAll((const char *)p.utf8());
      _exit((!ok && got == old) ? 0 : 1);
    }
    int status = 0;
    waitpid(pid, &status, 0);
    bool ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
    report("write_failure_keeps_original", ok,
	   QString("子进程状态=%1").arg(status, 0, 16));
    report("write_failure_no_leftover", listing(g_dir.data()) == before,
	   QString("之前=%1 之后=%2").arg(before).arg(listing(g_dir.data())));
  }

  // ── 5. 目标是符号链接：写它指向的文件，链接本身还是链接
  {
    QString target = path("real.txt");
    QString link = path("link.txt");
    int fd = ::open((const char *)target.utf8(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    ::write(fd, "旧", 3);
    ::close(fd);
    symlink("real.txt", (const char *)link.utf8());
    bool ok = save((const char *)link.utf8(), QCString("经链接写入\n"), false, &atomic, false);
    struct stat lst;
    lstat((const char *)link.utf8(), &lst);
    bool isLink = S_ISLNK(lst.st_mode);
    QCString got = readAll((const char *)target.utf8());
    report("symlink_writes_target", ok && isLink && got == "经链接写入\n",
	   QString("ok=%1 还是链接=%2 内容%3").arg((int)ok).arg((int)isLink)
	   .arg(got == QCString("经链接写入\n") ? "一致" : "不一致"));
  }

  // ── 6. 有硬链接的文件：退回直接写，两个链接都看到新内容
  {
    QString a = path("hard_a.txt");
    QString b = path("hard_b.txt");
    int fd = ::open((const char *)a.utf8(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    ::write(fd, "旧内容比较长\n", strlen("旧内容比较长\n"));
    ::close(fd);
    link((const char *)a.utf8(), (const char *)b.utf8());
    bool ok = save((const char *)a.utf8(), QCString("新\n"), false, &atomic, false);
    report("hardlink_falls_back", ok && !atomic && readAll((const char *)b.utf8()) == "新\n"
	   && listing(g_dir.data()).contains("hard_b.txt"),
	   QString("ok=%1 atomic=%2").arg((int)ok).arg((int)atomic));
  }

  // ── 7. 目录不可写、文件可写：退回直接写，照样存得上
  {
    QCString sub = g_dir + "/locked";
    mkdir(sub.data(), 0755);
    QCString p = sub + "/inside.txt";
    int fd = ::open(p.data(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    ::write(fd, "旧\n", 4);
    ::close(fd);
    chmod(sub.data(), 0555);
    bool ok = save(p.data(), QCString("目录不可写也能存\n"), false, &atomic, false);
    QCString got = readAll(p.data());
    chmod(sub.data(), 0755);
    report("readonly_dir_falls_back", ok && !atomic && got == "目录不可写也能存\n",
	   QString("ok=%1 atomic=%2").arg((int)ok).arg((int)atomic));
  }

  // ── 8. setMode 指定权限（kedit 保留原文件权限用）；收尾只能做一次
  {
    QString p = path("mode755.sh");
    KSaveFile sf(p);
    sf.setMode(0755);
    QFile *f = sf.open();
    bool first = false;
    if (f) {
      QCString body = "#!/bin/sh\necho 中文\n";
      f->writeBlock(body.data(), body.size());
      first = sf.finalize();
    }
    bool again = sf.finalize();
    report("set_mode", first && modeOf((const char *)p.utf8()) == 0755,
	   QString("first=%1 mode=%2").arg((int)first).arg((unsigned)modeOf((const char *)p.utf8()), 0, 8));
    report("finalize_once", !again, "第二次 finalize 应返回 false");
  }

  // ── 9. 大一点的文件：1 MB，内容逐字节一致
  {
    QString p = path("big.bin");
    QCString body;
    body.resize(1024 * 1024);
    for (int i = 0; i < 1024 * 1024; i++)
      body[i] = (char)(i * 7 + (i >> 8));
    bool ok = save((const char *)p.utf8(), body, false, &atomic, false);
    QCString got = readAll((const char *)p.utf8());
    report("one_megabyte", ok && got == body, QString("ok=%1 长度=%2").arg((int)ok).arg(got.size()));
  }

  // ── 10. 目标所在目录不存在：open() 返回 0（调用方报警），不在别处留下任何东西
  {
    KSaveFile sf(path("no_such_dir/x.txt"));
    QFile *f = sf.open();
    report("missing_dir_fails", f == 0, "应当打不开");
  }
  return 0;
}
