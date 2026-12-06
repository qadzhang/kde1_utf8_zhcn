
/*

 $Id$

 Copyright (C) Bernd Johannes Wuebben
               wuebben@math.cornell.edu
	       wuebben@kde.org

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.

 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "urldlg.h"
#include <klocale.h>
#include "urldlg.moc"

#define klocale KApplication::getKApplication()->getLocale()



UrlDlg::UrlDlg( QWidget *parent,  const char* caption, const char* urltext)
	: QDialog( parent, "urldialog", TRUE )
{
	frame = new QGroupBox( caption, this );
	lineedit = new QLineEdit( this );
	lineedit->setText(urltext);

	this->setFocusPolicy( QWidget::StrongFocus );
	connect(lineedit, SIGNAL(returnPressed()), this, SLOT(accept()));

	ok = new QPushButton(klocale->translate("OK"), this );
	cancel = new QPushButton(klocale->translate("Cancel"), this ); 

	connect(cancel, SIGNAL(clicked()), this, SLOT(reject()));
	connect(ok, SIGNAL(clicked()), this, SLOT(accept()));
	resize(375, 120); 

}


void UrlDlg::resizeEvent(QResizeEvent *)
{
    frame->setGeometry(5, 5, width() - 10, 80);
    cancel->setGeometry(width() - 80, height() - 30, 70, 25);
    ok->setGeometry(10, height() - 30, 70, 25);
    lineedit->setGeometry(20, 35, width() - 40, 25);
}

void UrlDlg::focusInEvent( QFocusEvent *)
{
    lineedit->setFocus();

}

/* ┌─ [KDE1 Revival 2026-12] getText 改为按值返回 TQString
// │  What : 返回输入框内容的 TQString 副本（声明同步改为 QString getText()）
// │  Why  : 原声明 const char* 而 return lineedit->text()：TQString 临时对象经隐式转换交出
// │        ascii() 指针，临时对象在 return 时析构、缓冲被释放，调用方拿到悬空指针——
// │        openNetFile()/saveNetFile() 用它复制 URL 时读到的是已释放内存（glibc 的 tcache
// │        会在释放块的前 16 字节写入链表指针，URL 开头当场被改写）
// │  Who  : TopLevel::file_open_url() / file_save_url()
// │  When : 对话框被接受之后
// │  How  : 伪代码：直接返回 lineedit->text()（TQString 值语义），调用方在同一个表达式里使用 */
QString UrlDlg::getText()
{
	return lineedit->text();
}
