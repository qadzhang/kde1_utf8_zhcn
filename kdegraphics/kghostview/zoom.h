//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11] slotZoomText 改为 const QString&

#ifndef ZOOM_H
#define ZOOM_H

#include <qdialog.h>
#include <qcombobox.h>
#include <kbuttonbox.h>

class Zoom : public QDialog {
      Q_OBJECT
      
public:
      Zoom( QWidget *parent = 0, const char *name = 0 );
      QComboBox *sbMag;
      
      unsigned int zoomFactor (void) { return (unsigned int) mag; }
      
      void updateZoom (int mag);
public slots:
	//      void slotOk();

signals:
      void applyChange();

protected:
      const char *withPercent (int n);
      unsigned int reverseArray (int magnification);

protected slots:
	//      void slotValueDecreased ();
	// void slotValueIncreased ();
	void slotZoom (const char *);
	// [KDE1 Revival 2026] TQt3 适配：TQComboBox::activated 不再给 const char*，改收 const TQString&
	void slotZoomText (const TQString &);

private:
      int mag;
      int *mags;
      QButton *apply, *okButton;
      QString wp;
      
};

#endif

