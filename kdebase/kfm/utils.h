/**
 * This file contains varoius C functions for
 * almost every purpose.
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef _utils_h
#define _utils_h

#include <qstring.h>
#include <qstrlist.h>

#include <kurl.h>

#include "kbind.h"

/**
 * Opens the documents in '_urlList' using '_cmd' as command.
 * The files in '_urlList' are URLs or filenames. The filenames
 * are NOT shell quoted, but '_cmd' has to be shell quoted.
 *
 * This command is only useful for old applications which dont
 * understand URLs themselves. If there are URLs, then kfmexec
 * is used to handle the network stuff for this old application.
 * If all files are local, then everything is as usual.
 *
 * The filenames are just appended to '_cmd' if '_cmd' does not
 * contain "%f" somewhere.
 */
void openWithOldApplication( const char *_cmd, QStrList& _urlList, const char *_workdir=0L );

/**
 * [KDE1 Revival 2026] fork 子进程里关闭所有 >= lowfd 的描述符（close_range 一次系统调用，
 * 老内核回落到逐个 close）。供 KMimeBind::runCmd 与 KfmGui::slotWebEngine 的子进程使用。
 */
void kfmCloseFdsFrom( int lowfd );

/**
 * [KDE1 Revival 2026] Exec 占位符单遍展开：ph[i] 为两字符占位符（如 "%u"），rep[i] 为其替换文本；
 * 只处理 cmd 原始串里的占位符，替换进去的文本不再回扫（原 while(find)+replace 在文件名含
 * "%u" 等字样时无限扩张）。表外的 '%' 序列原样保留。
 */
QString expandExecPlaceholders( const QString &cmd, const char **ph, const QString *rep, int n );

QString displayName();

/**
 * @return -1 on error, 0 if the URLs are nor nested neither equal
 *         1 if '_src' is a child of '_dest' and 2 if '_src' and '_dest'
 *         are equal.
 */
int testNestedURLs( const char *_src, const char *_dest );

/**
 * @param str A string to squeeze if necessary
 * @param maxlen The maximum length of the string returned
 * @return A string containing str if its length is < maxlen, and
 * containing '...' in the middle of it if its length was > maxlen.
 */
QString stringSqueeze( const char *str, unsigned int maxlen );

void encodeFileName( QString& fn );
void decodeFileName( QString& fn );

#endif
