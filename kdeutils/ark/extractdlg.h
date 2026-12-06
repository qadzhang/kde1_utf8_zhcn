//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#ifndef EXTRACTDLG_H
#define EXTRACTDLG_H

#include <stdlib.h>
#include <qdialog.h>
#include <qpushbt.h>
#include <qgrpbox.h>
#include <qchkbox.h>
#include <qlined.h>
#include <qradiobt.h>
#include <qbttngrp.h>
#include <klocale.h>
#include <kapp.h>

class ExtractDlg : public QDialog {
	Q_OBJECT
public:
	ExtractDlg( int eo, QWidget *parent=0, char *name=0 );
	QString getDest();   /* [KDE1 Revival 2026-12] 按值返回，见 extractdlg.cc */
	bool doOverwrite();
	bool doLowerCase();
	bool doPreservePerms();
	void setMask( unsigned char mask );
	int extractOp();
	enum ExtractOp{ All, Selected, Pattern };
	QString getPattern();

private:
	QLineEdit *le, *le2;
	QCheckBox *cb1, *cb2, *cb3;
	QRadioButton *rb1, *rb2, *rb3;

private slots:
	void browse();
};

#endif /* EXTRACTDLG_H */

