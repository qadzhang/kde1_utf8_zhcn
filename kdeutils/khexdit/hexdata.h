/*
 *   khexdit - a little hex editor
 *   Copyright (C) 1996,97,98  Stephan Kulow
 *
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include <qstring.h>
#include <qwindowdefs.h> /* [KDE1 Revival 2026-12] tqWarning（越界告警） */

class HexData : protected QByteArray {

public:    
    HexData(const char *filename);
    HexData();

    int load(const char *filename);
    int save(const char *filename);

    /* [KDE1 Revival 2026-12] 读写都先查下标（原来直接下标访问）
     * What : 取字节：下标超出数据长度返回 0；写字节：下标超出数据长度不写并告警
     * Why  : 空文档、0 字节文件的缓冲区是空指针——在里面敲一个十六进制键就是空指针解引用（SIGSEGV）；
     *        鼠标点到数据区下方的空白、末行 EOF 之后的列、光标在底行连按翻页键，下标都越过数据长度，
     *        原来一律往缓冲区外写堆。写入前不查，等发现时文件已经坏了
     * Who  : hexfile.cpp 的按键、鼠标松键、粘贴等全部改字节的路径；显示用的读取
     * When : 每次读写一个字节；How  : 伪代码：i >= data_size → 读返回 0 / 写告警返回；否则访问缓冲区 */
    uchar operator[] (unsigned long i) const { return i < data_size ? hexdata[i] : 0; }
    uchar byteAt(unsigned long i) const;

    ulong size() const { return data_size; }
    void changeByte(ulong i, uchar value) {
	if (i >= data_size) {
	    tqWarning("HexData::changeByte：下标 %lu 超出数据长度，不写入", i);
	    return;
	}
	hexdata[i] = value;
    }
		    
		    
private:
    uchar *hexdata;
    ulong data_size;
};
