/**********************************************************************

	--- Dlgedit generated file ---

	File: adddlg.cpp
	Last generated: Fri Jun 20 07:29:11 1997

 *********************************************************************/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include "adddlg.h"
#include "adddata.h"
#include <kapp.h>
#include <klocale.h>

#define Inherited KAddDlgData

KarmAddDlg::KarmAddDlg
(
	QWidget* parent,
	const char* name
)
	: Inherited( parent, name )
{
	// This is just a kind of default (Caption is reset in class Karm)
       setCaption( klocale->translate( "KArm: New Task" ) );
}


KarmAddDlg::~KarmAddDlg()
{
}

void KarmAddDlg::setTask( const char *name, long time )
{
	QString timeStr;

	_taskName->setText( name );

	_taskTime->setText( timeStr.setNum( time ) );
}

#include "adddlg.moc" /* TQt3 迁移:AUTOMOC 时代源码不写 moc 并入,补显式 include(编译单元内提供 vtable) */
