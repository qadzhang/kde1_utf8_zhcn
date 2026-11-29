// Popup menus for kfm icons. Only the 'New' submenu for the moment.
// (c) David Faure, 1998

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include <qdir.h>
#include <qtimer.h>		// [KDE1 Revival 2026] 新建对话框 singleShot 延迟
#include <qmsgbox.h>

#include <kapp.h>
#include <ksimpleconfig.h>

#include "kfmpaths.h"
// --- Sven's check if this is global apps/mime start ---
#include "kfmw.h"
// --- Sven's check if this is global apps/mime end ---
#include "kfmdlg.h"
#include "kiojob.h"
#include "popup.h"
#include "kfmprops.h"

QStrList * KNewMenu::templatesList = 0L;
int KNewMenu::templatesVersion = 0;

KNewMenu::KNewMenu() : QPopupMenu(), menuItemsVersion(0)
{
    fillMenu();
    connect( this /* as a menu */, SIGNAL( activated( int ) ), 
	     this /* as a receiver */, SLOT( slotNewFile( int ) ) );
    connect( this /* as a menu */, SIGNAL(aboutToShow()), 
             this /* as a receiver */, SLOT( slotCheckUpToDate() ));
}

void KNewMenu::slotCheckUpToDate( )
{
    if (menuItemsVersion < templatesVersion)
    {
        fillMenu();
        menuItemsVersion = templatesVersion;
    }
}

void KNewMenu::fillMenu()
{
    if (!templatesList) { // No templates list up to now
        templatesList = new QStrList();
        fillTemplates();
        menuItemsVersion = templatesVersion;
    }

    this->clear();
    //this->insertItem( klocale->translate("Folder") );
    this->insertItem( kapp->getIconLoader()->loadMiniIcon("folder.xpm"), i18n("Folder") );

    char * templ = templatesList->first(); // skip 'Folder'
    for ( templ = templatesList->next(); (templ); templ = templatesList->next())
    {
        QString tmp = templ;
        KSimpleConfig config(KFMPaths::TemplatesPath() + tmp.data(), true);
        config.setGroup( "KDE Desktop Entry" );
        if ( tmp.right(7) == ".kdelnk" )
            tmp.truncate( tmp.length() - 7 );
        // this->insertItem( config.readEntry("Name", tmp ) );
        this->insertItem( kapp->getIconLoader()->loadMiniIcon(config.readEntry("Icon",tmp)),
                          config.readEntry("Name",tmp));
    }
}

void KNewMenu::fillTemplates()
{
    templatesVersion++;

    templatesList->clear();    
    templatesList->append( QString( "Folder") );

    QDir d( KFMPaths::TemplatesPath() );
    const QFileInfoList *list = d.entryInfoList();
    if ( list == 0L )
        tqWarning(klocale->translate("ERROR: Template does not exist '%s'"),
		KFMPaths::TemplatesPath().data());
    else
    {
	QFileInfoListIterator it( *list );      // create list iterator
	QFileInfo *fi;                          // pointer for traversing

	while ( ( fi = it.current() ) != 0L )
	{
	    if ( strcmp( fi->fileName().data(), "." ) != 0 && 
		 strcmp( fi->fileName().data(), ".." ) != 0 &&
                 !fi->isDir() && fi->isReadable())
	    {
		QString tmp = fi->fileName().data();
		templatesList->append( tmp );
	    }
	    ++it;                               // goto next list element
	}
    }
}

void KNewMenu::slotNewFile( int _id )
{
    if ( this->text( _id ) == 0)
	return;

    /* [KDE1 Revival 2026] TQt3 自动菜单 id 为负数（Qt1 为 0 起正数递增），
     * 不能当 templatesList 索引——at(负数)=NULL → strcmp 必崩。indexOf
     * 把菜单 id 映射回项序号，恢复 Qt1 的等价语义。 */
    int idx = this->indexOf( _id );
    if ( idx < 0 )
	return;

    /* [KDE1 Revival 2026] 对话框延迟（输入死锁根治，同 krootwm.C）：
     * TQt3 弹出菜单的指针/键盘 grab 在 activated 信号返回后才释放，
     * 在信号内 exec 模态对话框 = 对话框全程收不到输入。singleShot(0)
     * 把对话框推迟到 grab 释放之后；模板名经成员转交。 */
    k1_pendingTemplate = templatesList->at( idx );
    QTimer::singleShot( 0, this, SLOT(slotNewFileDialog()) );
}

void KNewMenu::slotNewFileDialog()
{
    if ( k1_pendingTemplate.isEmpty() )
	return;
    QString p = k1_pendingTemplate;
    k1_pendingTemplate = QString();

    m_sDest.clear();
    m_sDest.setAutoDelete(true);

    QString tmp = p;

    if ( strcmp( tmp.data(), "Folder" ) != 0 ) {
      QString x = KFMPaths::TemplatesPath() + p.data();
      if (!QFile::exists(x.data())) {
          QMessageBox::critical( 0L, i18n( "KFM Error" ), i18n(
              "Source file doesn't exist anymore ! \n"
              "Use \"Rescan Bindings\" in View menu to update the menu"));
          return;
      }
      KSimpleConfig config(x, true);
      config.setGroup( "KDE Desktop Entry" );
      if ( tmp.right(7) == ".kdelnk" )
	tmp.truncate( tmp.length() - 7 );
      tmp = config.readEntry("Name", tmp);
    }

    QString text = klocale->translate("New ");
    text += tmp.data();
    text += ":";
    const char *value = p.data();

    if ( strcmp( tmp.data(), "Folder" ) == 0 ) {
	value = "";
	text = klocale->translate("New ");
	text += klocale->translate("Folder");
	text += ":";
    }

    DlgLineEntry l( text.data(), value, 0L /*view->getGUI()*/ );
    if ( l.exec() )
    {
	QString name = l.getText();
	if ( name.length() == 0 )
	    return;

        QStrList urls = popupFiles;
        char *s;
        int jobId = 0;
	if ( strcmp( p.data(), "Folder" ) == 0 )
	{
            for ( s = urls.first(); s != 0L; s = urls.next() )
	    {
     	      KIOJob * job = new KIOJob;
              QString u = s;
	      if ( u.right( 1 ) != "/" )
		u += "/";
	      u += name.data();
	      Kfm::setUpDest(&u);
	      job->mkdir( u.data() );
            }
	}
	else
	{
	    QString src = KFMPaths::TemplatesPath() + p.data();
            for ( s = urls.first(); s != 0L; s = urls.next() )
            {
                KIOJob * job = new KIOJob( ++jobId );
                QString dest = s;
                if ( dest.right( 1 ) != "/" )
                    dest += "/";
                dest += name.data();
		Kfm::setUpDest(&dest);
                if ( dest.right(7) ==".kdelnk" )
                {
                  m_sDest.insert( jobId, new QString( dest ) );

                  connect(job, SIGNAL( finished( int ) ), this, SLOT( slotCopyFinished( int ) ) );
                }
                
                job->copy( src.data(), dest.data() );
            }
	}
    }
}

void KNewMenu::slotCopyFinished( int id )
{
  // Now open the properties dialog on the file, as it was a kdelnk
  (void) new Properties( m_sDest.find( id )->data() );
}

#include "popup.moc"
