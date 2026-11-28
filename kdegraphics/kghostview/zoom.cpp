/****************************************************************************
 **
 ** A dialog for choosing the size of a document view. 
 **
 ** Copyright (C) 1997 by Mark Donohoe.
 **
 ** This code is freely distributable under the GNU Public License.
 **
 *****************************************************************************/


//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
//   [2026-11] 信号 activated(const QString&)（TQt3 已无 const char* 版本）

#include <stdlib.h>
#include <stdio.h>

#include <qaccel.h>
#include <qlayout.h>
#include <qlabel.h>
#include <klocale.h>
#include <kapp.h>

#include "zoom.moc"


//mag is an index
//rmag is a value ("real magnification")


Zoom::Zoom( QWidget *parent, const char *name )
      : QDialog( parent, name)
{
      setFocusPolicy(QWidget::StrongFocus);
      
      mag = 1;
      
      int border = 10;
      
      QBoxLayout *topLayout = new QVBoxLayout( this, border );
      
      topLayout->addStretch( 10 );

      //sbMag = new KSpinBox( this );
      sbMag = new QComboBox (false, this);

      // (2.0) make this configurable if needed -- at least don't hard code!

      unsigned int i;
      mags = new int [21];
      for (i = 1; i <= 10; i++)
	mags [i] = (int) (100*i/(10));

      for (i = 1; i <= 10; i++)
	mags [i+10] = (int)(100+200*i/(10));

      for (i = 1; i <= 20; i++)
	sbMag->insertItem( withPercent (mags[i]) );

      //      sbMag->adjustSize();
      sbMag->setMinimumSize( sbMag->size() );
      //      connect ( sbMag, SIGNAL (valueIncreased()),		SLOT (slotValueIncreased()) );
      //      connect ( sbMag, SIGNAL (valueDecreased()),		SLOT (slotValueDecreased()) );
      /* [KDE1 Revival 2026] TQt3 的 TQComboBox::activated 只有 (int) 与 (const TQString&) 两种，
         原 activated(const char*) 连接在 TQt3 下静默失效（缩放比例下拉框选了没反应） */
      connect (sbMag, SIGNAL (activated (const TQString &)),
	       SLOT (slotZoomText (const TQString &)) );

      QLabel* tmpQLabel;
      tmpQLabel = new QLabel( sbMag, i18n("&Zoom factor"), this );
      tmpQLabel->setMinimumSize( tmpQLabel->sizeHint() );
      
      topLayout->addWidget( tmpQLabel );
      topLayout->addWidget( sbMag );
      
      QFrame* tmpQFrame;
      tmpQFrame = new QFrame( this );
      tmpQFrame->setFrameStyle( QFrame::HLine | QFrame::Sunken );
      tmpQFrame->setMinimumHeight( tmpQFrame->sizeHint().height() );
      
      topLayout->addWidget( tmpQFrame );
      
      // CREATE BUTTONS
      
      KButtonBox *bbox = new KButtonBox( this );
      bbox->addStretch( 10 );
      
      /*
      okButton = bbox->addButton( i18n("&OK") );
      connect( okButton, SIGNAL(clicked()), SLOT(slotOk ()) );
      okButton->setEnabled (false);

      apply = bbox->addButton( i18n("&Apply") );
      connect( apply, SIGNAL(clicked()), SLOT(applyZoom()) );
      apply->setEnabled (false);
      */
      QButton *close = bbox->addButton( i18n("&Close") );
      connect( close, SIGNAL(clicked()), SLOT(reject()) );
              
      bbox->layout();
      topLayout->addWidget( bbox );

      topLayout->activate();
      
      resize( 200,0 );
}

/*
void
Zoom::slotOk()
{
  hide();
}
*/

unsigned int
Zoom::reverseArray (int magnification)
{
  int i;
  for (i=1;i<21;i++)
    if (mags [i] == magnification)
      return i;


  return 0; //not in array!
  
}

const char *
Zoom::withPercent (int rmag)
{
  wp.setNum (rmag);
  wp+="%";

  return (const char *)wp;
}

void
Zoom::slotZoomText (const TQString &val)
{
      TQCString utf8 = val.utf8();
      slotZoom (utf8.data ());
}

void
Zoom::slotZoom (const char *val)
{
  mag = reverseArray (atoi (val));
  emit applyChange();
  
  //  okButton->setEnabled (false);
}


#define MAGMAX 20

void
Zoom::updateZoom (int newmag)
{
  if ( mag >=1 && mag <= MAGMAX)
    {
      mag=newmag; 
      sbMag->setCurrentItem (mag-1);
      //      apply->setEnabled (false);
      //      okButton->setEnabled (false);
    }
}


/*

void
Zoom::slotValueIncreased ()
{

  if (mag < MAGMAX)
    {
      mag++;
      sbMag->setValue (withPercent (mags[mag]));
      //      apply->setEnabled (true);
      //      okButton->setEnabled (true);
    }
}

void
Zoom::slotValueDecreased ()
{

  if (mag > 1)
    {
      mag--;
      sbMag->setValue (withPercent (mags[mag]));
      //      apply->setEnabled (true);
      //      okButton->setEnabled (true);
   }
}
*/
