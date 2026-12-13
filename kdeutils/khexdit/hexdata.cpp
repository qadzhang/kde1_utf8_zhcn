/*
 *   khexdit - a little hex editor
 *   Copyright (C) 1996,97,98  Stephan Kulow
 *
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "hexdata.h"
#include <qfile.h>
#include <errno.h>
#include <unistd.h>
#include <sys/mman.h>
#include <kapp.h>
#include <ksavefile.h>
#include <qmsgbox.h>

HexData::HexData() {
    hexdata = 0;
    data_size = 0;
}

/* ┌─ [KDE1 Revival 2026-12] 保存核对打开与写入结果
// │  What : 打开失败、没写满或改名不到位就返回 -1 并告警（原来无条件返回 0）
// │  Why  : 目标只读/目录不存在/磁盘满时原来悄无声息，界面照常清掉「已修改」标记，
// │        用户以为存上了。经 KSaveFile 保存（见 kdelibs/kdecore/ksavefile.h）之后，
// │        原来一打开就截成 0 字节的文件在保存成功之前原封不动；
// │        程序读文件用的是 mmap，直接往原文件上写会让已经映射进来的内容跟着变——
// │        改名换的是新的 inode，映射保持为旧内容，重新打开才是新的
// │  When : 每次保存
// │  How  : 伪代码：打开失败 → 告警返回 -1 → 写入字节数 ≠ 数据长度 或 finalize 失败
// │        （关闭后 I/O 状态异常 / 设权限 / 改名失败）→ 删临时文件、告警返回 -1 → 否则 0 */
int HexData::save(const char *filename) {
    KSaveFile savefile(filename);
    QFile *file = savefile.open();
    if (!file) {
	tqWarning("HexData::save：无法打开 %s 进行写入：%s", filename, strerror(errno));
	return -1;
    }
    int written = file->writeBlock(reinterpret_cast<char*>(hexdata), data_size);
    if (written < 0 || (ulong)written != data_size || !savefile.finalize()) {
	savefile.abort();
	tqWarning("HexData::save：写入 %s 不完整（应写 %lu 字节，实写 %d）：%s",
		  filename, data_size, written, strerror(errno));
	return -1;
    }
    return 0;
}

uchar HexData::byteAt(unsigned long i) const {
    if (i < data_size)
	return hexdata[i]; 
    tqWarning("HexData: index out of range");
    return 0;
}

int HexData::load(const char *Filename) {
    QString fileString(Filename);
    QFile file(fileString);
    if (!file.open(IO_ReadOnly | IO_Raw)) {
	QString txt;
	txt = kde_sprintf(i18n("Error opening %s"),fileString.data());
	QMessageBox::message(i18n("Error"),txt,
			     i18n("Close"));
	return -1;
    }
    /* ┌─ [KDE1 Revival 2026-12] 释放旧缓冲 + 稳健的读取循环
    // │  What : 先释放上一次载入的缓冲再分配；按「剩余字节数」读，读到 0 或负值即停
    // │  Why  : ① 同一个编辑器窗口再开一个文件时（菜单「打开」）走的就是这里，原来旧缓冲从不释放，
    // │           每开一个文件漏掉整个文件大小的内存；
    // │        ② 原循环每次都请求「整个文件大小」并从当前位置读，正常靠 EOF 处的短读凑巧结束；
    // │           读到 0 字节（文件在读的过程中被截短）时 alr_read 不再增长，是个死循环，
    // │           读出错时把负数加进无符号计数也只是碰巧退出
    // │  When : 每次载入
    // │  How  : 伪代码：释放旧缓冲 → 按文件大小分配 → 循环：读剩余字节数到缓冲尾部
    // │          → 读失败或读不到字节 → 释放缓冲、数据长度清零、告警返回 -1 → 读满退出 */
    delete [] hexdata;
    hexdata = new uchar[file.size()];
    data_size = file.size();
    uint alr_read = 0;
    while (alr_read < data_size) {
	int ret = file.readBlock(reinterpret_cast<char*>(hexdata + alr_read),
				 data_size - alr_read);
	if (ret <= 0) {
	    tqWarning("HexData::load：读取 %s 失败（已读 %u/%lu 字节）：%s",
		      Filename, alr_read, data_size, ret < 0 ? strerror(errno) : "意外到达文件尾");
	    data_size = 0;
	    delete [] hexdata;
	    hexdata = 0;
	    return -1;
	}
	alr_read += ret;
    }
    return 0;
}

