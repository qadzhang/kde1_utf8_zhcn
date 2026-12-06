/**********************************************************************

	--- Dlgedit generated file ---

	File: adddlg.h
	Last generated: Fri Jun 20 07:29:11 1997

 *********************************************************************/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef KarmAddDlg_included
#define KarmAddDlg_included

#include<stdlib.h>

#include "adddata.h"

///
class KarmAddDlg : public KAddDlgData
{
    Q_OBJECT

public:

    KarmAddDlg
    (
        QWidget* parent = NULL,
        const char* name = NULL
    );

    virtual ~KarmAddDlg();

	///
	void setTask(const char *name, long time);

	///
	/* [KDE1 Revival 2026-12] 改为按值返回 TQString（原声明 const char*、return _taskName->text()：
	 *   TQString 临时对象交出 ascii() 指针后随即析构，调用方 strlen/复制的是已释放内存，
	 *   新建/编辑的任务名因此会变成乱码或空串） */
	QString taskName() const
		{ return _taskName->text(); };
	///
	long taskTime() const
		{ return atol( _taskTime->text() ); };

signals:
	/** raised on click of Ok or Cancel.
	* TRUE if Ok clicked, FALSE if Cancel clicked.
	*/
	void finished( bool );

protected slots:
	///
	void cancelClicked()
		{ emit finished( FALSE ); };
	///
	void okClicked()
		{ emit finished( TRUE ); };

};

#endif // KarmAddDlg_included
