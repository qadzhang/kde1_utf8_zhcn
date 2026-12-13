// Written with GLM-5.4 (Z.ai) for the KDE1 Revival Project
//
// ksavefile.h — 安全保存：先写同目录的临时文件，写全了再改名覆盖目标文件
//
// ┌─ What : KSaveFile 把「保存文件」拆成 open()（得到可写的 QFile）与 finalize()（核对写入并改名到位）两步；
// │         保存失败（磁盘满、配额超限、进程中途被杀）时目标文件原封不动
// │  Why  : 1999 年的保存一律 open(IO_Truncate)——文件一打开就被截成 0 字节再往里写，写到一半失败，
// │         用户手里只剩残缺的前半截。改名（rename）在同一个文件系统内是原子的：任何时刻磁盘上
// │         要么是完整的新文件、要么是完整的旧文件，没有中间状态
// │  Who  : kwrite、kedit、kjots、khexdit、knotes 的保存路径
// │  When : 每次保存文件
// │  Where: kdelibs/kdecore；临时文件建在目标文件所在的目录里（跨文件系统不能改名）
// │  How  : 用法（伪代码）：
// │            KSaveFile sf(文件名)
// │            QFile *f = sf.open()       → 返回 0：打不开（调用方报警，目标文件未被改动）
// │            往 f 里写内容
// │            sf.finalize()             → true：保存完成；false：没写全或改名失败，目标文件未被改动
// │            中途不想保存了：sf.abort() 或直接让 sf 析构——临时文件会被删掉
// │          什么情况下退回直接写目标文件（1999 年的做法）见 ksavefile.cpp 的 open()
#ifndef KSAVEFILE_H
#define KSAVEFILE_H

#include <qfile.h>
#include <qstring.h>

class KSaveFile {
public:
  KSaveFile(const QString &filename);
  ~KSaveFile();

  // 打开待写的文件：原子保存可行时是临时文件，否则是目标文件本身。失败返回 0（目标文件未被改动）
  QFile *open();
  // 关闭、核对写入，原子保存时再设权限、改名到位。只能调用一次，失败时目标文件未被改动
  bool finalize();
  // 放弃这次保存：关文件、删临时文件（已 finalize 过的不再做任何事）
  void abort();
  // 文件最终应有的权限位（只取低 12 位）。不设则沿用目标文件原有的；目标不存在时为 0666 去掉 umask；
  // 在 open() 之前或之后调用都可以
  void setMode(unsigned int newMode);
  // 本次是否走的是「先写临时文件再改名」
  bool isAtomic() const { return atomic; }

private:
  void dropTemp();

  QString target;       // 调用方给的目标文件名
  QCString targetBytes; // 目标文件的 UTF-8 路径（目标是符号链接时已解析到它指向的文件）
  QCString tmpName;     // 临时文件路径（空 = 没建）
  QFile file;           // 调用方实际写入的文件
  bool atomic;          // file 是临时文件（finalize 时要改名）
  bool opened;          // open() 调用过
  bool finished;        // finalize() / abort() 调用过
  unsigned int mode;    // finalize 时给最终文件设的权限位
  bool modeGiven;       // 调用方 setMode() 过：open() 不再自己定权限
};

#endif
