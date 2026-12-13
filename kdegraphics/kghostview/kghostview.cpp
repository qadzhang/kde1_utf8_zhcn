/****************************************************************************
**
** Copyright (C) 1997 by Mark Donohoe.
** Based on original work by Tim Theisen.
**
** This code is freely distributable under the GNU Public License.
**
*****************************************************************************/

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#define ID_NEXT 0
#define ID_PREV 1
#define ID_PAGE 2
#define ID_ZOOM 3
#define ID_PRINT 4
#define ID_MARK 5
#define ID_START 6
#define ID_END 7
#define ID_READ 8
#define ID_NEW 9
#define ID_OPEN 10
#define ID_RELOAD 11
#define ID_ZOOM_IN 12
#define ID_ZOOM_OUT 13

#define ID_LOCATION 0
#define ID_MAGSTEP 1
#define ID_ORIENTATION 2
#define ID_FILENAME 3

#define ID_ANTIALIAS 0
#define ID_MESSAGES 1
#define ID_TOOLBAR 2
#define ID_STATUSBAR 3
#define ID_CONFIGURE 4
#define ID_GHOSTSCRIPT 5
#define ID_SAVE 6
#define ID_PAGELIST 7

#define ID_FILE_A 5
#define ID_FILE_B 6
#define ID_FILE_C 7
#define ID_FILE_D 8

#define PAGELIST_WIDTH 75

//Number of recently opened file names/urls to keep
#define MAXRECENT 5

#include <unistd.h>
#include <qmsgbox.h>
/* [KDE1 Revival 2026] X11 headers leak a "index"->strchr compatibility macro
   that breaks TQListBox::index() declarations included later. */
#undef index
#undef rindex

#include <config.h>
#include "kghostview.h"
#include "version.h"


#include <kapp.h>
#include <kiconloader.h>
#include <kfiledialog.h>
#include <kmsgbox.h>

#include <klocale.h>

#ifdef HAVE_PATHS_H
#include <paths.h>
#endif

#ifndef _PATH_TMP
#define _PATH_TMP "/tmp/"
#endif

extern "C" {
	#include "ps.h"
}

#include "kkeydialog.h"

#include "kghostview.moc"

int toolbar1;

QList <KGhostview> KGhostview::windowList;

KGhostview::KGhostview( QWidget *, char *name )
	: KTopLevelWidget( name )
{   
//    printf("KGhostview::KGhostview\n");
  
  windowList.append( this );
    
    // Initialise all the variables declared in this class.
    // I ususally forget to do a few resulting in nasty seg. faults !
    

    kfm = 0L;
	
    isNetFile = false;
    
    oldfilename.sprintf("");
    filename.sprintf("");
    psfile=0;
    doc=0;
    olddoc=0;
    
    current_page=0;
    num_parts=0;
    for(int part_count=0;part_count<10;part_count++) {
    	pages_in_part[part_count]=0;
    }
    
    shrink_magsteps = 10;
	current_magstep = magstep = 10;
	expand_magsteps = 10;
	default_xdpi = 75.0;
	default_ydpi = 75.0;
	default_pagemedia = 1;
	base_papersize=0;
	orientation = 1;
	force_orientation = FALSE;
	force_pagemedia = FALSE;
	current_llx = 0;
	current_lly = 0;
	current_urx = 0;
	current_ury = 0;
	hide_toolbar = FALSE;
	hide_statusbar = FALSE;
	/* [KDE1 Revival 2026-12] 下面几个成员原来没有初值：setup() 拿旧的 toc_entry_length 与新值比较来决定
	   布局有没有变，首次打开时读的是随机值；shrinkWrapID 从未赋值，createMenubar / setup() 却拿它去置灰 */
	toc_text = 0;
	toc_length = 0;
	toc_entry_length = 0;
	hide_pagelist = FALSE;
	shrinkWrapID = 0;
	
	
	//
    // MAIN WINDOW
    //
    
	mainFrame = new QFrame( this );
	CHECK_PTR( mainFrame );
	
	mainFrame->setFrameStyle( QFrame::NoFrame );
	
	marklist = new MarkList( mainFrame );
	CHECK_PTR( marklist );
	
	divider = new QFrame( mainFrame );
	CHECK_PTR( divider );
	
	divider->setFrameStyle( QFrame::Panel | QFrame::Raised );
	divider->setLineWidth( 1 );
	
	//marklist->selectColor = kapp->selectColor;
	//marklist->selectTextColor = kapp->selectTextColor;
	
	marklist->setSelectColors( kapp->selectColor, kapp->selectTextColor);
	
	//connect( marklist, SIGNAL(selected(const char *)), // Duda 16/3/98
	//	SLOT(pageActivated(const char *)) );
	
	connect( marklist, SIGNAL(selected( int )), 
		SLOT(pageActivated( int )) ); // Duda 16/3/98
	
	//QToolTip::add( marklist, "Select page and mark pages for printing" );
	
    //printf("Done toolbar - Create KPSWidget\n");
    
    page = new KPSWidget( mainFrame );
    CHECK_PTR( page );
    
    //printf("Done pswidget - Create statusbar\n");
    
    //
    // MENUBAR
    //
    
    createMenubar();
    
    //
    // TOOLBAR
    //
    
    createToolbar();
	
    //
    // STATUSBAR
    //
    
    createStatusbar();
    
    // Register with KTopLevelWidget geometry manager
    
    setMenu( menubar );
    toolbar1 = addToolBar( toolbar );
    //printf("Registered with ktopwidget\n");
    //toolbar->setBarPos( KToolBar::Top );
    //toolbar->show();
    setStatusBar( statusbar );
    statusbar->show();
    setView( mainFrame, FALSE );
    
    //
  	//	INFO DIALOG
  	//
  
  	//printf("Do info dialog\n");
  
  	infoDialog = new InfoDialog( 0, "info dialog" );
  	infoDialog->setCaption(i18n("Document information"));
  	
  	//
  	//	PRINTING DEFAULTS
  	//
  
	printSelection = 1;
	printerName = "lp0";
	
	//
	//	VIEWCONTROL DIALOG
	//
	
	vc = new ViewControl( 0 , "view control" );
	vc->setCaption(i18n("Page Setup"));
	connect(vc, SIGNAL( applyChanges() ), this, SLOT( applyViewChanges() ));
	
	// Build the combo box menu for magnification steps.
	
	int i;
	for (i = 1; i <= shrink_magsteps; i++) {
		char buf[16];
		
		sprintf(buf, "%d %%", (int)(100*i/(shrink_magsteps)));
		vc->magComboBox->insertItem(buf);
	}
	for (i = 1; i <= expand_magsteps; i++) {
		char buf[16];
		
		sprintf(buf, "%d %%", (int)(100+200*i/(expand_magsteps)));
		vc->magComboBox->insertItem(buf);
	}
	

	//
	//      ZOOM DIALOG
	//

	zoomdlg = new Zoom;
	zoomdlg->updateZoom ( magstep );
      
	connect (zoomdlg, SIGNAL (applyChange()),
		 SLOT (applyZoomDlgChange()) );

	//
	//	READ SETTINGS AND SET OPTIONS MENU, SET LAST OPENED FILES
	//
	
	readSettings();
    	
    if ( hide_toolbar )	
    	m_options->setItemChecked( ID_TOOLBAR, FALSE );
    else
    	m_options->setItemChecked( ID_TOOLBAR, TRUE );
    	
    if ( hide_statusbar )
    	m_options->setItemChecked(  ID_STATUSBAR, FALSE );
    else
    	m_options->setItemChecked( ID_STATUSBAR, TRUE );
		
	if ( hide_pagelist )
    	m_options->setItemChecked(  ID_PAGELIST, FALSE );
    else
    	m_options->setItemChecked( ID_PAGELIST, TRUE );
    	
    changeFileRecord();
	
	
	//
	// Make drop zone.
	//
	
	KDNDDropZone * dropZone = new KDNDDropZone( this , DndURL);
	connect( dropZone, SIGNAL( dropAction( KDNDDropZone *) ), 
		this, SLOT( slotDropEvent( KDNDDropZone *) ) );
	
	//
	//	RESIZE AND DISPLAY
	//

	setMinimumSize( 250, 250 );
	setName();
	bindKeys();
	updateMenuAccel();
	
	resize( options_width, options_height );
	show();
	
	if (psfile)
	  {
	    setup();
	    //show_page( 0 );
	    //marklist->select( 0 );
	    /* [KDE1 Revival 2026-12] setup() 不再经页表信号去显示第 0 页（原因见 new_file），由调用方显示 */
	    show_page( 0 );
	  }
}

void
KGhostview::pageActivated( int pg ) // Duda 16/3/98
{
  show_page(pg);
}

void
KGhostview::updateRects()
{	
  //printf("KTopLevelWidget::updateRects()\n");
  
  KTopLevelWidget::updateRects();
  
  //printf("KTopLevelWidget::updateRects() returned\n");

  marklist->setGeometry( 0, 0,
			 PAGELIST_WIDTH-1,
			 mainFrame->height());
  
  divider->setGeometry( PAGELIST_WIDTH, 0, PAGELIST_WIDTH+3,
			mainFrame->height());
  
  if( marklist->isVisible() )
    {
      page->setGeometry( PAGELIST_WIDTH+3, 0,
			 mainFrame->width()-PAGELIST_WIDTH-3,
			 mainFrame->height() );
      
    }
  else
    {
      page->setGeometry( 0, 0,
			 mainFrame->width(),
			 mainFrame->height() );
    }
}

//KGhostview::~KGhostview()
//{
  //printf("KGhostview::~KGhostview()\n");
  
  //windowList.removeRef(this);
  
  //delete menubar;
  //delete toolbar;
//}

void KGhostview::bindKeys()
{    
    // create the KAccel object
	
	keys = new KAccel( this );

	// create functionName/keyCode association
	
	//keys->insertItem(i18n("Quit"), "CTRL+Q");
	keys->insertStdItem( KAccel::Quit );
	keys->insertStdItem( KAccel::Open );
	keys->insertStdItem( KAccel::New );
	keys->insertStdItem( KAccel::Close );
	keys->insertStdItem( KAccel::Print );
	keys->insertStdItem( KAccel::Help );
	
	//keys->insertItem(i18n("Open"), "CTRL+O");
	//keys->insertItem(i18n("New"), "CTRL+N");
	//keys->insertItem(i18n("Close"), "CTRL+W");
	//keys->insertItem(i18n("Print"), "CTRL+P");
	//keys->insertItem(i18n("Help"), "F1");
	keys->insertItem(i18n("Page Setup"), "Page Setup", "CTRL+L");
	keys->insertItem(i18n("Go To Page"), "Go To Page", "CTRL+G");
	keys->insertItem(i18n("Zoom In"), "Zoom In","Plus");     
	keys->insertItem(i18n("Zoom Out"), "Zoom Out","Minus"); 
	keys->insertItem(i18n("Next Page"),"Next Page" ,"Next");
	keys->insertItem(i18n("Prev Page"),"Prev Page" ,"Prior");
	keys->insertItem(i18n("Scroll Up"),"Scroll Up" ,"Up");
	keys->insertItem(i18n("Scroll Down"),"Scroll Down" ,"Down");
	keys->insertItem(i18n("Scroll Left"),"Scroll Left" ,"Left");
	keys->insertItem(i18n("Scroll Right"), "Scroll Right","Right");
	keys->insertItem(i18n("Redisplay"), "Redisplay","CTRL+R");
	keys->insertItem(i18n("Information"), "Information","CTRL+I");
	
	//keys->readSettings();
	
	keys->connectItem( keys->stdAction( KAccel::Quit ), qApp, SLOT( quit() ) );
	keys->connectItem( keys->stdAction( KAccel::Open ), this, SLOT( openNewFile() ) );
	keys->connectItem( keys->stdAction( KAccel::New ),	this, SLOT( newWindow() ) );
	keys->connectItem( keys->stdAction( KAccel::Close ), this, SLOT( closeWindow() ) );
	keys->connectItem( keys->stdAction( KAccel::Print ), this, SLOT( print() ) );
	//	keys->connectItem( keys->stdAction( KAccel::Help ), this, SLOT( help() ) );
	keys->connectItem( "Page Setup", this, SLOT( viewControl() ) );
	keys->connectItem( "Go To Page", this, SLOT( goToPage() ) );
	keys->connectItem( "Zoom In", this, SLOT( zoomIn() ) );
	keys->connectItem( "Zoom Out", this, SLOT( zoomOut() ) );
	keys->connectItem( "Next Page", this, SLOT( nextPage() ) );
	keys->connectItem( "Prev Page", this, SLOT( prevPage() ) );
	keys->connectItem( "Scroll Up", this, SLOT( scrollUp() ) );
	keys->connectItem( "Scroll Down", this, SLOT( scrollDown() ) );
	keys->connectItem( "Scroll Left", this, SLOT( scrollLeft() ) );
	keys->connectItem( "Scroll Right", this, SLOT( scrollRight() ) );
	keys->connectItem( "Redisplay", this, SLOT( redisplay() ) );
	keys->connectItem( "Information", this, SLOT( info() ) );
	
	keys->readSettings();
}

void KGhostview::info()
{
	infoDialog->fileLabel->setText(filename);
	infoDialog->fileLabel->setMinimumSize( infoDialog->fileLabel->sizeHint() );
	if( doc ) {
		infoDialog->titleLabel->setText(doc->title);
		infoDialog->titleLabel->setMinimumSize( infoDialog->titleLabel->sizeHint() );
		infoDialog->dateLabel->setText(doc->date);
		infoDialog->dateLabel->setMinimumSize( infoDialog->dateLabel->sizeHint() );
	} else {
		infoDialog->titleLabel->setText( i18n("Not known") );
		infoDialog->titleLabel->setMinimumSize( infoDialog->titleLabel->sizeHint() );
		infoDialog->dateLabel->setText( i18n("Not known") );
		infoDialog->dateLabel->setMinimumSize( infoDialog->dateLabel->sizeHint() );
	}
		
	if( !infoDialog->isVisible() ) {
		infoDialog->show();
	}
}

void KGhostview::configureGhostscript()
{
	page->intConfig->setCaption(i18n("Configure interpreter"));
	page->intConfig->init();
	
	if( page->intConfig->exec() ) {
	}
}

void KGhostview::configureKeybindings()
{
	if( KKeyDialog::configureKeys( keys,false ) ) {
		updateMenuAccel();
	}
}

void KGhostview::updateMenuAccel()
{
	changeMenuAccel( m_file, printID, i18n("Print") );
	changeMenuAccel( m_file, openID, i18n("Open") );
	changeMenuAccel( m_file, newID, i18n("New") );
	changeMenuAccel( m_file, closeID, i18n("Close") );
	changeMenuAccel( m_file, quitID, i18n("Quit") );
	changeMenuAccel( m_view, zoomInID, i18n("Zoom In") );
	changeMenuAccel( m_view, zoomOutID, i18n("Zoom Out") );
	changeMenuAccel( m_view, viewControlID, i18n("Page Setup") );
	changeMenuAccel( m_view, redisplayID, i18n("Redisplay") );
	changeMenuAccel( m_view, infoID, i18n("Information") );
	changeMenuAccel( m_go, nextID, i18n("Next Page") );
	changeMenuAccel( m_go, prevID, i18n("Prev Page") );
	changeMenuAccel( m_go, goToPageID, i18n("Go To Page") );
	//	changeMenuAccel( m_help, helpID, i18n("Help") );
}

void KGhostview::changeMenuAccel ( QPopupMenu *menu, int id,
	const char *functionName )
{
	QString s = menu->text( id );
	if ( !s ) return;
	
	int i = s.find('\t');
	
	QString k = keyToString( keys->currentKey( functionName ) );
	if( !k ) return;
	
	if ( i >= 0 )
		s.replace( i+1, s.length()-i, k );
	else {
		s += '\t';
		s += k;
	}
	
	menu->changeItem( s, id );
}


void KGhostview::createMenubar()
{

  fileidlist = new int [MAXRECENT];
  sepindex = -1;

  m_file = new QPopupMenu;
  CHECK_PTR( m_file );
  
  newID =
    m_file->insertItem( i18n("&New"), this, SLOT( newWindow() ) );
  openID =
    m_file->insertItem( i18n("&Open ..."), this, SLOT( openNewFile() ) );
  //  m_file->insertItem( i18n("Open &recent"),	m_recent );
  closeID =
    m_file->insertItem( i18n("&Close"), this, SLOT( closeWindow() ) );
  m_file->insertSeparator();
  redisplayID =
    m_file->insertItem( i18n("&Reload"), this, SLOT( redisplay() ) );
  m_file->insertSeparator();
  pgsetupID =
    m_file->insertItem( i18n("Page Set&up ..."), this, SLOT( viewControl() ) );
  printID =
    m_file->insertItem( i18n("&Print ..."), this, SLOT( print() ) );
  m_file->insertSeparator();
  quitID =
    m_file->insertItem( i18n("E&xit"), qApp, SLOT( quit() ) );
  
  
  changeFileRecord();

	m_view = new QPopupMenu;
    CHECK_PTR( m_view );
    zoomInID =
	m_view->insertItem( i18n("Zoom &in"), this, SLOT( zoomIn()) );
	zoomOutID =
	m_view->insertItem( i18n("Zoom &out"), this, SLOT( zoomOut() ) );
	viewControlID =
	m_view->insertItem( i18n("&Zoom ..."), this, SLOT( zoom() ) );
	m_view->insertSeparator();
	//shrinkWrapID = 
	//m_view->insertItem( i18n("&Fit to page width"), this, SLOT( shrinkWrap() ) );
	infoID =
	m_view->insertItem( i18n("&Info ..."), this, SLOT( info() ) );

    m_go = new QPopupMenu;
    CHECK_PTR( m_go );
    prevID =
    m_go->insertItem( i18n("&Previous Page"), this, SLOT( prevPage() ) );
	nextID =
	m_go->insertItem( i18n("&Next page"), this, SLOT( nextPage() ) );
    goToPageID =
    m_go->insertItem( i18n("&Go to page ..."), this, SLOT( goToPage() ) );
    m_go->insertSeparator();
    goToStartID =
    m_go->insertItem( i18n("Go to &start"), this, SLOT( goToStart() ) );
    goToEndID =
    m_go->insertItem( i18n("Go to &end"), this, SLOT( goToEnd() ) );
    readDownID =
    m_go->insertItem( i18n("&Read down"), this, SLOT( readDown() ) );
	
	m_pagemarks = new QPopupMenu;
    CHECK_PTR( m_pagemarks );
	markCurrentID =
    m_pagemarks->insertItem( i18n("Mark &current page"), this, 
		SLOT( markPage() ) );
    markAllID =
    m_pagemarks->insertItem( i18n("Mark &all pages"), marklist, SLOT( markAll() ) );
    markEvenID =
    m_pagemarks->insertItem( i18n("Mark &even pages"), marklist, SLOT( markEven() ) );
    markOddID =
    m_pagemarks->insertItem( i18n("Mark &odd pages"), marklist, SLOT( markOdd() ) );
    m_pagemarks->insertSeparator();
    toggleMarksID =
    m_pagemarks->insertItem( i18n("&Toggle page marks"), marklist, SLOT(
	toggleMarks() ) );
    removeMarksID =
    m_pagemarks->insertItem( i18n("&Remove page marks"), marklist, SLOT(
	removeMarks() ) );
    
  
    m_options = new QPopupMenu;
    CHECK_PTR( m_options );
    
    // I make the options menu here but don't set the entries until
    // I've read the config file.
    
	m_options->setCheckable( TRUE );
    m_options->insertItem(i18n("Show &tool bar"), ID_TOOLBAR);
    m_options->insertItem(i18n("Show st&atus bar"), ID_STATUSBAR);
	m_options->insertItem(i18n("Show &page list"), ID_PAGELIST);
	m_options->insertSeparator();
	m_options->insertItem(i18n("Configure &interpreter ..."), ID_GHOSTSCRIPT);
	m_options->insertItem(i18n("Configure &key bindings ..."), ID_CONFIGURE);
    m_options->insertSeparator();
    m_options->insertItem(i18n("&Save options"), ID_SAVE);
    
    connect( m_options, SIGNAL( activated(int) ),
    			SLOT( optionsMenuActivated(int) ) );
    
	
    menubar = new KMenuBar( this );
    CHECK_PTR( menubar );
    
    menubar->insertItem( i18n("&File"), m_file );
    menubar->insertItem( i18n("&View"), m_view );
    menubar->insertItem( i18n("&Go"), m_go );
	menubar->insertItem( i18n("&Pagemarks"), m_pagemarks );
    menubar->insertItem( i18n("&Options"), m_options);
	
	menubar->insertSeparator();
	
	QString abstr;
	abstr=	"\n"\
		"KGhostview "\
 	         KGHOSTVIEW_VERSION;
	abstr+=	i18n(" - the PostScript/PDF document viewer for\n"\
		"the K Desktop Environment.\n"\
		"\n"\
		"Written by Mark Donohoe, based on original\n"\
		"work by Tim Theisen.\n"\
		"\n"\
		"Incorporates code from Johanes Plass' gv. This adds compressed and\n"\
		"PDF file support.\n"\
		"\n"\
		"See http://wwwthep.physik.uni-mainz.de/~plass/gv/n");
	abstr+=	i18n("\n"\
		"This program is free software; you can redistribute it and/or modify\n"\
		"it under the terms of the GNU General Public License as published by\n"\
		"the Free Software Foundation; either version 2 of the License, or\n"\
		"(at your option) any later version.\n"\
		"\n"\
		"This program is distributed in the hope that it will be useful,\n"\
		"but WITHOUT ANY WARRANTY; without even the implied warranty of\n"\
		"MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the\n"\
		"GNU General Public License for more details.\n"\
		"\n"\
		"You should have received a copy of the GNU General Public License\n"\
		"along with this program; if not, write to the Free Software\n"\
		"Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.");

	abstr += i18n("\n\nMaintained by David Sweet <dsweet@chaos.umd.edu>");

	menubar->insertItem( i18n("&Help"), kapp->getHelpMenu( FALSE, abstr));
	
	m_file->setItemEnabled(printID, FALSE);
	m_go->setItemEnabled(nextID, FALSE);
	m_go->setItemEnabled(prevID, FALSE);
	m_go->setItemEnabled(goToPageID, FALSE);
	m_go->setItemEnabled(goToStartID, FALSE);
	m_go->setItemEnabled(goToEndID, FALSE);
	m_go->setItemEnabled(readDownID, FALSE);
	m_pagemarks->setItemEnabled(markCurrentID, FALSE);
	m_pagemarks->setItemEnabled(markAllID, FALSE);
	m_pagemarks->setItemEnabled(markEvenID, FALSE);
	m_pagemarks->setItemEnabled(markOddID, FALSE);
	m_pagemarks->setItemEnabled(toggleMarksID, FALSE);
	m_pagemarks->setItemEnabled(removeMarksID, FALSE);
	m_view->setItemEnabled(viewControlID, FALSE);
	m_view->setItemEnabled(zoomInID, FALSE);
	m_view->setItemEnabled(zoomOutID, FALSE);
	m_view->setItemEnabled(shrinkWrapID, FALSE);
	m_view->setItemEnabled(redisplayID, FALSE);
	m_view->setItemEnabled(infoID, FALSE);	
}

void KGhostview::createToolbar()
{
	//printf("KGhostview::createToolbar\n");

	// Create the toolbar

	QPixmap pixmap;
	toolbar = new KToolBar( this );
	
	pixmap = kapp->getIconLoader()->loadIcon( "filenew.xpm" );
	toolbar->insertButton(pixmap, ID_NEW, TRUE, i18n("New window ..."));
	
	pixmap = kapp->getIconLoader()->loadIcon( "fileopen.xpm" );
	toolbar->insertButton(pixmap, ID_OPEN, TRUE, i18n("Open file ..."));
	
	pixmap = kapp->getIconLoader()->loadIcon( "reload.xpm" );
	toolbar->insertButton(pixmap, ID_RELOAD, FALSE, i18n("Reload"));
	
	toolbar->insertSeparator();
	
	pixmap = kapp->getIconLoader()->loadIcon( "fileprint.xpm" );
	toolbar->insertButton(pixmap, ID_PRINT, FALSE, i18n("Print document ..."));

	toolbar->insertSeparator();
	
	pixmap = kapp->getIconLoader()->loadIcon( "viewmag+.xpm" );
	toolbar->insertButton(pixmap, ID_ZOOM_IN, FALSE, i18n("Zoom in"));
	
	pixmap = kapp->getIconLoader()->loadIcon( "viewmag-.xpm" );
	toolbar->insertButton(pixmap, ID_ZOOM_OUT, FALSE, i18n("Zoom out"));

	toolbar->insertSeparator();
	
	pixmap = kapp->getIconLoader()->loadIcon( "back.xpm" );
	toolbar->insertButton(pixmap, ID_PREV, FALSE, i18n("Go back"));

	pixmap = kapp->getIconLoader()->loadIcon( "forward.xpm" );
	toolbar->insertButton(pixmap, ID_NEXT, FALSE, i18n("Go forward"));

	pixmap = kapp->getIconLoader()->loadIcon( "page.xpm" );
	toolbar->insertButton(pixmap, ID_PAGE, FALSE, i18n("Go to page ..."));

	toolbar->insertSeparator();

	pixmap = kapp->getIconLoader()->loadIcon( "start.xpm" );
	toolbar->insertButton(pixmap, ID_START, FALSE, i18n("Go to start"));

	pixmap = kapp->getIconLoader()->loadIcon( "finish.xpm" );
	toolbar->insertButton(pixmap, ID_END, FALSE, i18n("Go to end"));

	pixmap = kapp->getIconLoader()->loadIcon( "next.xpm" );
	toolbar->insertButton(pixmap, ID_READ, FALSE, i18n("Read down the page"));
	
	toolbar->insertSeparator();

	pixmap = kapp->getIconLoader()->loadIcon( "flag.xpm" );
	toolbar->insertButton(pixmap, ID_MARK, FALSE, i18n("Toggle this page mark"));

	// Register toolbar with KTopLevelWidget layout manager
	
	//printf("Inserted all buttons\n");


	
	//printf("Connect toolbar\n");
	
	connect(toolbar, SIGNAL( clicked( int ) ), this,
						SLOT( toolbarClicked( int ) ) );
						
	//printf("Done\n");
}


void KGhostview::createStatusbar()
{   
    //printf("KGhostview::createStatusbar\n");
    
    statusbar = new KStatusBar( this );
    statusbar->insertItem(i18n("Sc.100 of 100  P.100 of 100"), ID_LOCATION);
    statusbar->insertItem(i18n("100 %"), ID_MAGSTEP);
    statusbar->insertItem(i18n("Upside Down"), ID_ORIENTATION);
    statusbar->insertItem("", ID_FILENAME);
    
    statusbar->changeItem("", ID_LOCATION);
    statusbar->changeItem("", ID_MAGSTEP);
    statusbar->changeItem("", ID_ORIENTATION);
    
    //printf("done\n");
}

void KGhostview::openNetFile( const char *_url )
{

	QString string;
	netFile = _url; /* [KDE1 Revival 2026] TQt3 COW: detach removed */

	// if _url is just a relative filename, make it at least an absolute one
	if( ( netFile.left( 1 ) != '/') &&
		( netFile.find( ':' ) == -1 ) )
	  netFile = QDir().absPath() + '/' + netFile;

	KURL u( netFile.data() );

	if ( u.isMalformed() ) {
		KMsgBox::message (0, i18n("Sorry"), i18n("Malformed URL."));
		return;
	}

	// Just a usual file ?
	if ( strcmp( u.protocol(), "file" ) == 0 && !u.hasSubProtocol() ) {
		openFile( u.path() );
		return;
	}

	if ( kfm != 0L ) {
		KMsgBox::message (0,i18n("Sorry"), 
				  i18n("Already waiting\n"\
				  "for an internet job to finish.\n"\
				  "Please wait until has finished.\n"\
				  "Alternatively stop the running one."));
		return;
	}

	kfm = new KFM;
	if ( !kfm->isOK() ) {
		KMsgBox::message (0,i18n("Sorry"), i18n("Could not start or find KFM."));
		delete kfm;
		kfm = 0L;
		return;
	}

	tmpFile.sprintf( "file:"_PATH_TMP"/kghostview%i", (int)time( 0L ) );
	connect( kfm, SIGNAL( finished() ), this, SLOT( slotKFMFinished() ) );
	kfm->copy( netFile.data(), tmpFile.data() );
	kfmAction = KGhostview::GET;
	openMode = 0;
}

void KGhostview::slotKFMFinished()
{
	if ( kfmAction == KGhostview::GET ) {
		KURL u( tmpFile.data() );
		isNetFile = true;
		openFile( u.path() );
		
		// Clean up
		unlink( tmpFile.data() );
		delete kfm;
		kfm = 0L;
	}
}

void KGhostview::slotDropEvent( KDNDDropZone * _dropZone )
{
    QStrList & list = _dropZone->getURLList();
    
    char *s;

    for ( s = list.first(); s != 0L; s = list.next() )
    {
		// Load the first file in this window
		if ( s == list.getFirst() ) {
	    	QString n = s;

			openNetFile( n.data() );

		} else {

	    	KGhostview *kg = new KGhostview();
	    	kg->show ();
	    	//windowList.append( kg );

	    	QString n = s;

			kg->openNetFile( n.data() );

		}
    }
}


void KGhostview::readSettings()
{
	//printf("KGhostview::readSettings\n");
	
	QString str;

	KConfig *config = KApplication::getKApplication()->getConfig();
	
	config->setGroup( "General" );
	
	str = config->readEntry( "Antialiasing" );
	if ( !str.isNull() && str.find( "on" ) == 0 )
		page->intConfig->antialias = TRUE;
	else
		page->intConfig->antialias = FALSE;
		
	str = config->readEntry( "Palette" );
	if ( !str.isNull() && str.find( "mono" ) == 0 )
		page->intConfig->paletteOpt = MONO_PALETTE;
	else if ( !str.isNull() && str.find( "gray" ) == 0 )
		page->intConfig->paletteOpt = GRAY_PALETTE;
	else
		page->intConfig->paletteOpt = COLOR_PALETTE;
		
	str = config->readEntry( "Backing" );
	if ( !str.isNull() && str.find( "store" ) == 0 )
		page->intConfig->backingOpt = STORE_BACKING;
	else
		page->intConfig->backingOpt = PIX_BACKING;
		
	str = config->readEntry( "Messages" );
	if ( !str.isNull() && str.find( "on" ) == 0 )
		page->intConfig->show_messages = TRUE;
	else
		page->intConfig->show_messages = FALSE;
	
	str = config->readEntry( "Statusbar" );
	if ( !str.isNull() && str.find( "off" ) == 0 ) {
		hide_statusbar = TRUE;
		enableStatusBar( KStatusBar::Hide );
	} else {
		hide_statusbar = FALSE;
		enableStatusBar( KStatusBar::Show );
	}
	
	str = config->readEntry( "Toolbar" );
	if ( !str.isNull() && str.find( "off" ) == 0 ) {
		hide_toolbar = TRUE;
		enableToolBar( KToolBar::Hide, toolbar1 );
	} else {
		hide_toolbar = FALSE;
		enableToolBar( KToolBar::Show, toolbar1 );
	}
		
	str = config->readEntry( "Page list" );
	if ( !str.isNull() && str.find( "off" ) == 0 ) {
		hide_pagelist = TRUE;
		marklist->hide();
	} else {
		hide_pagelist = FALSE;
		marklist->show();
	}
	
	str = config->readEntry( "Width" );
	if ( !str.isNull() )
		options_width = atoi( str );
	else
		options_width = 600;
	
	str = config->readEntry( "Height" );
	if ( !str.isNull() )
		options_height = atoi( str );
	else
		options_height = 400;
		
	str = config->readEntry( "Magstep" );
	if ( !str.isNull() ) {
		int i = atoi( str );
		if( i<20 && i>0 ) { 
			//printf("Set new magstep in read Settings\n");
			magstep = i;
			set_new_magstep( );
		}
	}
	
	str = config->readEntry( "Orientation" );
	if ( !str.isNull() ) {
		int i = atoi( str );
		if( i<4 && i>0 ) { 
			set_new_orientation(i);
		}
	}
	
	str = config->readEntry( "Toolbar position" );
	if ( !str.isNull() ) {
		if( str == "Left" ) {
			toolbar->setBarPos( KToolBar::Left );
		} else if( str == "Right" ) {
			toolbar->setBarPos( KToolBar::Right );
		} else if( str == "Bottom" ) {
			toolbar->setBarPos( KToolBar::Bottom );
		} else
			toolbar->setBarPos( KToolBar::Top );
	}
		
	config->setGroup( "Last Opened" );
	config->readListEntry( "FileList", lastOpened );
}

void KGhostview::shrinkWrap()
{
  
  if ( !psfile ) return;

#define SHRINK_WRAP_MARGIN 10
  

  //If the menubar/toolbars get taller/shorter _after_ the resize,
  //  then the new size becomes incorrect.  To remedy this
  //  we'll loop through this next bit until the size doesn't change
  //  or until we've iterated maxits (to avoid an unforseen
  //  many-/infinite- loop problem).

  const unsigned int maxits = 4;
  unsigned int i;

  int new_width=0, new_height=0;
  int prevwidth=-1, prevheight=-1;

  for (i=0; prevwidth!=new_width && prevheight!=new_height && i<maxits; i++)
    {
      prevwidth = new_width;
      prevheight = new_height;

      new_width=page->fullView->width()+ width() - 
	(view_right - view_left) + SHRINK_WRAP_MARGIN;
      
      new_height=page->fullView->height()+ height() -
	(view_bottom - view_top) + SHRINK_WRAP_MARGIN;
      
      //  if( page->vertScrollBar->isVisible() )    new_width+=page->vertScrollBar->width();
      
      if( marklist->isVisible() )
	new_width+=PAGELIST_WIDTH+3;
      
      QWidget *d = QApplication::desktop();
      
      // (KDE2.0) We should overload resize to move over so we don't spill off the
      //  screen;  height should take kpanel into account (via KWM?)
      
      int w=d->width();
      int h=d->height();
      QPoint ul = mapToGlobal (QPoint (0,0));
      if( new_width > w-ul.x() )
	new_width = w-ul.x();
      if( new_height > h-ul.y() )
	new_height = h-ul.y();

      if (prevwidth!=new_width || prevheight!=new_height)
	resize( new_width, new_height );
    }
}

void KGhostview::paletteChange( const QPalette & )
{
	marklist->selectColor = kapp->selectColor;
	marklist->selectTextColor = kapp->selectTextColor;
	
	if( psfile )
	  redisplay();
}

void KGhostview::setName()
{
	QString s( kapp->getCaption() );
	
	if( psfile ) {	
		s.prepend(" - ");
		if ( isNetFile ) {
			int cutoff = netFile.findRev( "/", netFile.length() );
			if ( cutoff != -1 ) 
				s.prepend(netFile.right( netFile.length() - 1 - cutoff ));
			else
				s.prepend(netFile);
		} else
			s.prepend(QFileInfo( filename ).fileName());
	}
	QWidget::setCaption( s );
}

void KGhostview::newWindow()
{
  //	KGhostview *kg = new KGhostview ();
  //kg->resize(width(), height());
  
  //windowList.append( kg );
  
  //kg->setMinimumSize( 250, 250 );
  //kg->setName();
  //kg->bindKeys();
  //kg->updateMenuAccel();
}

void KGhostview::closeEvent( QCloseEvent * )
{
	//printf("%d windows\n", windowList.count());
	
	if ( windowList.count() > 1 ) {
		windowList.remove( this );
		page->disableInterpreter();
		//debug("Disable interpreter");
		delete toolbar;
		//debug("Delete toolbar");
		delete menubar;
		//debug("Delete menubar");
    	delete this;
		//debug("Delete this");
		for ( KGhostview *kg = windowList.first(); kg!=0;
				kg = windowList.next() )
			kg->page->disableInterpreter();
		//debug("Disable interpreter");
	} else
		qApp->quit();
}

void KGhostview::closeWindow()
{
	close();
}

void KGhostview::redisplay()
{
	page->disableInterpreter();
	show_page( current_page );
}

void KGhostview::writeFileSettings()
{
	//printf("KGhostview::writeFileSettings\n");

	KConfig *config = KApplication::getKApplication()->getConfig();
	config->setGroup( "Last Opened" );
	config->writeEntry( "FileList", lastOpened );
}

void KGhostview::writeSettings()
{
	//printf("KGhostview::writeSettings\n");
	
	keys->writeSettings();

	KConfig *config = KApplication::getKApplication()->getConfig();
	
	config->setGroup( "General" );
	
	QString s;
	s.setNum( width() );
	config->writeEntry( "Width", s );
	s.setNum( height() );
	config->writeEntry( "Height", s );
	config->writeEntry( "Antialiasing", page->intConfig->antialias ? "on" : "off" );
	config->writeEntry( "Platform fonts", page->intConfig->platform_fonts ? "on" : "off" );
	config->writeEntry( "Statusbar", hide_statusbar ? "off" : "on" );
	config->writeEntry( "Toolbar", hide_toolbar ? "off" : "on" );
	config->writeEntry( "Page list", hide_pagelist ? "off" : "on" );
	config->writeEntry( "Messages", page->intConfig->show_messages ? "on" : "off" );
	
	if( page->intConfig->paletteOpt == COLOR_PALETTE )
		s.sprintf("color");
	else if( page->intConfig->paletteOpt == GRAY_PALETTE )
		s.sprintf("grayscale");
	else
		s.sprintf("monochrome");
	config->writeEntry( "Palette", s );
	
	if( page->intConfig->backingOpt == PIX_BACKING )
		s.sprintf("pixmap");
	else
		s.sprintf("store");
	config->writeEntry( "Backing", s );
	
	s.setNum( magstep );
	config->writeEntry( "Magstep", s );
	s.setNum( orientation );
	config->writeEntry( "Orientation", s );
	
	if ( toolbar->barPos() == KToolBar::Left )
		s.sprintf("Left");
	else if ( toolbar->barPos() == KToolBar::Right )
		s.sprintf("Right");
	else if ( toolbar->barPos() == KToolBar::Bottom )
		s.sprintf("Bottom");
	else
		s.sprintf("Top");

	config->writeEntry( "Toolbar position", s );




	changed = FALSE;
}


//
//	SLOTS UP NEXT
//

void KGhostview::toolbarClicked( int item )
{
	
	//printf("toolbar callback\n");
	switch ( item ) {
		case ID_RELOAD:
  			redisplay();
  			break;
  		case ID_PREV:
  			prevPage();
  			break;
  		case ID_NEXT:
  			nextPage();
  			break;
  		case ID_PAGE:
  			goToPage();
  			break;
		case ID_ZOOM_IN:
  			zoomIn();
  			break;
		case ID_ZOOM_OUT:
  			zoomOut();
  			break;
		case ID_NEW:
  			newWindow();
  			break;
		case ID_OPEN:
  			openNewFile();
  			break;
  		case ID_PRINT:
  			print();
  			break;
  		case ID_MARK:
			markPage();
  			break;
  		case ID_START:
  			goToStart();
  			break;
  		case ID_END:
  			goToEnd();
  			break;
  		case ID_READ:
  			readDown();
  			break;
  	}
}

void KGhostview::markPage()
{
	marklist->markSelected();
}

void KGhostview::readDown()
{
	if( !page->readDown() )
		nextPage();
}

void KGhostview::scrollUp()
{
	page->scrollUp();
}

void KGhostview::scrollDown()
{
	page->scrollDown();
}

void KGhostview::scrollLeft()
{
	page->scrollLeft();
}

void KGhostview::scrollRight()
{
	page->scrollRight();
}




void
KGhostview::applyViewChanges()
{
  //printf("KGhostview::applyViewChanges\n");
  /* [KDE1 Revival 2026-12] 没有打开文档时「页面设置→确定」也走到这里：下面直接取 doc->epsf，
     原来不判空即崩溃 */
  if (doc == 0)
    return;
  
  int orient=1;
  int selection;
  Bool layout_changed=False;
  
  selection = vc->orientComboBox->currentItem();
  
  switch(selection)
    {
    case VCPortrait:
      orient=KPSPortrait;
      statusbar->changeItem( i18n("Portrait"), ID_ORIENTATION );
      break;
    case VCLandscape:
      orient=KPSLandscape;
      statusbar->changeItem( i18n("Landscape"), ID_ORIENTATION );
      break;
    case VCUpsideDown:
      orient=KPSUpsideDown;
      statusbar->changeItem( i18n("Upside down"), ID_ORIENTATION );
      break;
    case VCSeascape:
      orient=KPSSeascape;
      statusbar->changeItem( i18n("Seascape"), ID_ORIENTATION );
      break;
    }
  force_orientation = True;
  orientation = orient;
  
  
  selection = vc->mediaComboBox->currentItem()+1;
  if(doc->epsf && selection ==1) {
    force_pagemedia = False;
    force_document_media = False;
  } else if (selection >= base_papersize) {
    default_pagemedia = selection;
    force_pagemedia = True;
  } else {
    document_media = selection;
    force_document_media = True;
  }
  
  if (set_new_magstep())
    layout_changed = True;
  
  if (set_new_orientation(current_page))
    layout_changed = True;
  
  if (set_new_pagemedia(current_page))
    layout_changed = True;
  
  if (layout_changed)
    {
      page->KPSLayout( True );
      show_page(current_page);
      shrinkWrap();
    }
}

void KGhostview::goToPage()
{
    //printf("KGhostview::goToPage\n");

	/* ┌─ [KDE1 Revival 2026-12] 没有分页表的文档不开这个对话框
	// │  What : 扫描失败或文档不分页（页表只有一行）时直接返回——菜单和工具栏的入口在这种状态下本来就是置灰的，
	// │        但快捷键（Ctrl+G）不经菜单，照样能调进来
	// │  Why  : 不分页时 pages_in_part 全是 0，GoTo::init 的分段循环走到底后读 pages_in_part[10]（越界读），
	// │        对话框显示「Section 11 of 1」「Page 1 of 0」，按确定返回 current_page = -1——之后
	// │        打印选「当前页」时拿 -1 去页表取行 */
	if ( !toc_text || doc == 0 )
		return;

	GoTo gt(this, "Go to");
	gt.setCaption(i18n("Go to ..."));
	gt.current_page=current_page;
	gt.num_parts=num_parts;
	for( int j=0; j < 10; j++ ) {

		gt.pages_in_part[j]=pages_in_part[j];
	}
	gt.init();
	if( gt.exec() ) {
		int page = gt.current_page;

		/* [KDE1 Revival 2026-12] 序号越界一律不理（对话框开着时文档可能已被换成别的）；原来先把
		   current_page 改掉再 select，序号无效时页表不动，当前页序号却已经被改坏。有效时经页表
		   信号走 show_page（高亮、画面、当前页三者由它统一改） */
		if ( page < 0 || (unsigned int) page >= doc->numpages )
			return;

		marklist->select(page);
		//show_page(current_page);
	}
}

void KGhostview::print()
{
    //printf("KGhostview::print\n");
	/* [KDE1 Revival 2026-12] 没有打开文档时不能打印：Ctrl+P 经快捷键直接连到这里，扫描失败后同理——
	 * 原来直接取 doc->numpages，空指针解引用即崩溃。提示复用已有的译文串 */
	if (doc == 0 || marklist == 0) {
		KMsgBox::message(0, i18n("Sorry"), i18n("No file name was specified.\nNo document was loaded.\n"));
		return;
	}
	/* [KDE1 Revival 2026-12] markList() 新建一张表，看有没有页标记之后要放掉（原来每次打印漏一张） */
	QStrList *marked = marklist->markList();
	bool hasMarks = ( marked->count() > 0 );
	delete marked;
	pd = new PrintDialog( this, "print dialog", doc->numpages, hasMarks );
	pd->setCaption(i18n("Print"));




	if( pd->exec() ) {
		printStart( pd->pgMode, pd->cbOrder->isChecked(),
					pd->cbFile->isChecked(),
					pd->printerName, pd->spoolerCommand,
					pd->printerVariable,
					QString( pd->leStart->text() ).toInt(),
					QString( pd->leEnd->text() ).toInt() );
	}
	delete pd;	/* [KDE1 Revival 2026-12] 对话框用完即放（原来每次打印漏一个） */
	pd = 0;
}

void KGhostview::viewControl()
{
  //printf("KGhostview::viewControl\n");
  
  
  vc->magComboBox->setCurrentItem(magstep-1);
  
  if( !vc->isVisible() )
    {
      vc->show();
      //vc->orientComboBox->setFocus();
    }
}

void KGhostview::zoomIn()
{
  int i;
  
  i = magstep + 1;
  if (i <= shrink_magsteps+expand_magsteps)
    {
      set_magstep(i);
    }
}

void KGhostview::zoomOut()
{
  int i;
  
  i = magstep - 1;
    if (i >= 1)
      {
	set_magstep(i);
      }
}

void
KGhostview::zoom()
{
  zoomdlg->show();
}

void
KGhostview::applyZoomDlgChange ()
{
  
  magstep = zoomdlg->zoomFactor ();
  set_magstep (magstep);
}

void KGhostview::nextPage()
{
    //printf("KGhostview::nextPage\n");

    int new_page = 0;

    if (toc_text) {
	    new_page = current_page + 1;
		if ((unsigned int) new_page >= doc->numpages)
			return;
    }
	marklist->select(new_page);
    //show_page(new_page);
    page->scrollTop();
}

void KGhostview::goToStart()
{
    //printf("KGhostview::goToStart\n");

    int new_page = 0;
    
	marklist->select(new_page);
    //show_page(new_page);
    page->scrollTop();
}

void KGhostview::goToEnd()
{
    //printf("KGhostview::goToEnd\n");

    int new_page = 0;

    if (toc_text) {
	    new_page = doc->numpages-1;
    }
    
	marklist->select(new_page);
    //show_page(new_page);
    page->scrollTop();
}


void KGhostview::prevPage()
{
    //printf("KGhostview::prevPage\n");

    int new_page = 0;
	
    if (toc_text) {
	    new_page = current_page - 1;
		if (new_page < 0)
			return;
    }
	
	marklist->select(new_page);
    //show_page(new_page);
    page->scrollTop();
}

void KGhostview::openNewFile()
{
    //printf("KGhostview::openNewFile\n");
	
	QString d;
	if ( filename && psfile )
		d = QFileInfo( filename ).dirPath();  // [KDE1 Revival 2026] 原为 x.sprintf(<TQString>)，即赋值
	else
		d = QDir::currentDirPath();  // [KDE1 Revival 2026] 原为 x.sprintf(<TQString>)，即赋值
	
	QString s = KFileDialog::getOpenFileName( d.data(), "*.ps *.eps *.pdf");
	if ( s.isNull() )
		return;
    
	isNetFile = false;
    openFile(s);
}


void KGhostview::optionsMenuActivated( int item )
{
    //printf("KGhostview::optionsMenuActivated\n");
    //printf("item= %d\n", item);

	switch (item){
  		/*case ID_ANTIALIAS:
  			if(page->intConfig->antialias) {
  				page->intConfig->antialias = FALSE;
  				m_options->changeItem(i18n("Turn antialiasing on"), item);
  			} else {
  				m_options->changeItem(i18n("Turn antialiasing off"), item);
  				page->intConfig->antialias = TRUE;
  			}
			page->disableInterpreter();
			if( psfile )
				show_page(current_page);
			break;

		case ID_MESSAGES:
			if(page->intConfig->show_messages) {
  				page->intConfig->show_messages = FALSE;
  				m_options->changeItem(i18n("Show Ghostscript messages"), item);
  			} else {
  				m_options->changeItem(i18n("Hide Ghostscript messages"), item);
  				page->intConfig->show_messages = TRUE;
  			}
			break;*/
			
		case ID_TOOLBAR:
			if(hide_toolbar) {
				hide_toolbar=False;
				enableToolBar( KToolBar::Toggle, toolbar1 );
				//resize( width(), height() );
				m_options->setItemChecked( item, TRUE );
			} else {
				hide_toolbar=True;
				enableToolBar( KToolBar::Toggle, toolbar1 );
				//resize( width(), height() );
				m_options->setItemChecked( item, FALSE );
			}
			break;
			
		case ID_PAGELIST:
			if(hide_pagelist) {
				hide_pagelist=False;
				marklist->show();
				//resize( width(), height() );
				//resizeEvent( 0 );
				shrinkWrap();
				m_options->setItemChecked( item, TRUE );
			} else {
				hide_pagelist=True;
				marklist->hide();
				//resize( width(), height() );
				//resizeEvent( 0 );
				shrinkWrap();
				m_options->setItemChecked( item, FALSE );
			}
			break;
			
		case ID_STATUSBAR:
			if(hide_statusbar) {
				hide_statusbar=False;
				enableStatusBar( KStatusBar::Toggle );
				//resize( width(), height() );
				m_options->setItemChecked( item, TRUE );
			} else {
				hide_statusbar=True;
				enableStatusBar( KStatusBar::Toggle );
				//resize( width(), height() );
				m_options->setItemChecked( item, FALSE );
			}
			break;
			
		case ID_CONFIGURE:
			configureKeybindings();
			break;
			
		case ID_GHOSTSCRIPT:
			configureGhostscript();
			break;
			
		case ID_SAVE:
			writeSettings();
	}
}		


void KGhostview::dummy()
{
	 KMsgBox::message(0, i18n("Version 0.6"), 
                             i18n("Sorry, not ready yet") );


}



/* ┌─ [KDE1 Revival 2026-12] 打印：按对话框的选择列出要打印的页
// │  What : 把 All / Current / Marked / Range 四种选择统一变成一张「页表行号」表 ml（0 起，按输出顺序）
// │  Why  : 原来表里放的是页表的行文字（页标签），psCopyDoc 再拿它 toInt() 当页下标：标签是罗马数字或
// │         字母（扉页「i」「ii」）时得到 -1 越界读，页序为 Descend 的文档取到别的页；范围 / 当前页越界时
// │         text() 返回空指针或直接崩溃（text 的判断差一个等号，已修）。页标签可以重复，只有行号唯一
// │  Who  : print()（对话框确定之后）
// │  When : 每次打印
// │  How  : 伪代码：
// │            All     → 全部行
// │            Current → 当前页在范围内才列入
// │            Marked  → marklist->markList()（本身即行号）
// │            Range   → 两个端点夹到 [1, 行数]，从小的到大的依次列入（与原来一样只认升序）
// │          勾了逆序 → 整张表倒过来；交给打印到文件 / 打印到打印机；有错误串就弹「打印错误」 */
void KGhostview::printStart( int mode, bool reverseOrder,
			     bool toFile,
			     QString printerName, QString spoolerCommand,
			     QString printerVariable,
			     int pgStart, int pgEnd )
{
  unsigned int i;
  const unsigned int rows = marklist->count();	/* 页表行数：分页文档即页数 */

  // Little memory leak here (fix in 2.0)
  QStrList *ml = new QStrList;

  switch( mode )
    {
    case PrintDialog::All:
      for (i=0;i<rows;i++)
	ml->append( QString::number(i) );
      break;

    case PrintDialog::Current:
      if ( (unsigned int) current_page < rows )
	ml->append( QString::number(current_page) );
      break;

    case PrintDialog::Marked:
      /* [KDE1 Revival 2026-12] 先建的那张表用不上了，放掉（1999 年的注释里写着「这里有个小内存泄漏」） */
      delete ml;
      ml = marklist->markList();
      break;

    case PrintDialog::Range:
      {
	int first = pgStart, last = pgEnd;

	if ( first < 1 ) first = 1;
	if ( last < 1 ) last = 1;
	if ( first > (int) rows ) first = (int) rows;
	if ( last > (int) rows ) last = (int) rows;
	if ( first > last ) {
	  int t = first; first = last; last = t;
	}
	for( int j = first-1; j< last; j++ )
	  ml->append( QString::number(j) );
      }
      break;
    }

  if ( reverseOrder )
    {
      QStrList *sl = new QStrList;
      for( ml->last(); ml->current(); ml->prev() )
	sl->append( ml->current() );
      *ml = *sl;
      delete sl;
    }

  QString error;

  if ( toFile )
    {
      error = printToFile( ( mode == PrintDialog::All ), ml );
    }
  else
    {
      error = printToPrinter( printerName, spoolerCommand, printerVariable,
			      ( mode == PrintDialog::All ), ml );
    }

  if ( error )
    KMsgBox::message (0, i18n( "Error printing" ),
		      error, KMsgBox::STOP | KMsgBox::DB_FIRST);
  //	  QMessDB_FageBox::warning( 0, i18n( "Error printing" ), error );
  
  delete ml;
}

QString
KGhostview::printToFile( bool allMode, QStrList *ml )
{
  FILE *pswrite;


  // Printing all to a file is ok  (especially if we're viewing a .pdf file
  //    or any temporary file)


  QString dir;
  if ( filename )
    dir = QFileInfo( filename ).dirPath();

  QString s = KFileDialog::getSaveFileName( dir, "*.*ps*", this);

  if ( s.isNull() ) {
    QString buf( i18n(	"No file name was given so\n"
			"nothing could be printed to a file.\n") );
    return buf;
  }

  if ( ( pswrite = fopen( s.data(), "w" ) ) == 0L ) {
    /* [KDE1 Revival 2026-12] 这条报错原来没送翻译（硬编码英文）。走 kde_sprintf：TQString::sprintf
       把格式串按 Latin-1 逐字节升位，中文译文会乱码 */
    return kde_sprintf( i18n( "Attempt to open file for writing failed.\n\n"
			      "Error: %s\n" ), strerror( errno ) );
  } else {
    /* ┌─ [KDE1 Revival 2026-12] 往文件里写什么
    // │  What : PDF 一律交给 ghostscript 转成 PostScript；PostScript 文档选页时抄原文的对应段，
    // │        整份或不分页的文档原样抄扫描流
    // │  Why  : 原来不分「选页 / 整份」，也不分 PDF，一律 psCopyDoc：扫描失败（doc 为空）或不分页的
    // │         文档（页表为空）打印到文件就是空指针解引用；PDF 的 doc 指向的是临时 DSC，抄的却该是 PDF。
    // │         psCopyDoc 与解释器读的是同一个流，所以先停解释器，写完重新显示当前页
    // │  When : 用户在打印对话框里勾了「打印到文件」并确定 */
    if ( doc != 0 && doc->pdffile != 0 ) {
	psPdfToStream( pswrite, ml );
    } else if ( toc_text && !allMode ) {
	page->disableInterpreter();
	psCopyDoc( pswrite, ml );
	show_page( current_page );
    } else {
	page->disableInterpreter();
	psRawCopy( pswrite );
	show_page( current_page );
    }
    fclose( pswrite );
    return 0;
  }
}

QString KGhostview::printToPrinter( QString printerName, QString spoolerCommand,
					QString printerVariable, bool allMode, QStrList *ml )
{
//    printf("KGhostview::print_file\n");

    FILE *printer;
    SIGVAL (*oldsig) (int);
    int bytes = 0;
    char buf[ BUFSIZ ];
    Bool failed;
    QString ret_val;

    /* ┌─ [KDE1 Revival 2026-12] 送什么给打印命令
    // │  What : PDF——整份打印时原样送出 PDF（CUPS 自己转换），选页时交给 ghostscript 转成 PostScript；
    // │        PostScript 文档选页时抄原文的对应段，整份或不分页的文档原样抄扫描流
    // │  Why  : 选页抄出来的 DSC 段要回去读原 PDF，CUPS 那边的 ghostscript 在 -dSAFER 下拒绝；整份原样
    // │         输出时 gzip 压缩的 PostScript 不能送压缩字节——抄扫描流（它才是程序实际在读的内容）
    // │  When : 用户在打印对话框里选了打印机并确定
    // │  How  : 伪代码：非 PDF 先停解释器（抄扫描流与它读的是同一个流）→ 设打印机环境变量 → popen 打开
    // │          打印命令（失败给出错误串）→ 按上面三条路之一写 → pclose 取退出状态 → 重新显示当前页 */
    const bool fromPdf = ( doc != 0 && doc->pdffile != 0 );

    if ( !fromPdf )
	page->disableInterpreter();

    // For SYSV, SVR4, USG printer variable="LPDEST", print command=lp
    // Other systems printer variable="PRINTER", print command=lpr

        // Why add double quotes ? It breaks setenv... David Faure.
        // printerVariable.append("\"");
        // printerVariable.prepend("\"");

    if ( !printerName.isEmpty() ) {
        if ( !printerVariable.isEmpty() ) {
                setenv( printerVariable.data(), printerName.data(), True );
        } else return( QString( i18n( "Set Environment variable (to PRINTER or LPDEST for instance)"
                                      "for Printer name to be taken into account." ) ) );
    }
    oldsig = signal( SIGPIPE, SIG_IGN );
    printer = popen( spoolerCommand.data(), "w" );

    /* [KDE1 Revival 2026-12] 打印命令没起来：原来不判空，下面 fileno(空指针) 就崩溃 */
    if ( printer == 0 ) {
	ret_val = kde_sprintf( i18n( "Attempt to start the spooler failed.\n\n"
				     "Error: %s\n" ), strerror( errno ) );
	signal( SIGPIPE, oldsig );
	return( ret_val );
    }

    if ( fromPdf ) {
	if ( allMode ) {
	    FILE *in = ::fopen( filename, "r" );

	    if ( in == 0 ) {
		ret_val = kde_sprintf( i18n( "Attempt to open file for reading failed.\n\n"
					     "Error: %s\n" ), strerror( errno ) );
	    } else {
		while ( ( bytes = ::read( fileno(in), buf, BUFSIZ ) ) > 0 ) {
		    if ( ::write( fileno(printer), buf, bytes) != bytes )
			break;
		}
		::fclose( in );
	    }
	} else {
	    psPdfToStream( printer, ml );
	}
    } else if ( toc_text && !allMode ) {
	psCopyDoc( printer, ml );
    } else {
	psRawCopy( printer );
    }

    failed = ( pclose( printer ) != 0 );

    if ( failed ) {
	/* [KDE1 Revival 2026-12] 翻译格式串走 kde_sprintf（译文交给 sprintf 时中文是乱码，命令长时还冲出 buf） */
	ret_val = kde_sprintf( i18n( "Print failure : %s" ), (const char *)spoolerCommand.data() );
    } else {
	ret_val = TQString();
    }

    signal( SIGPIPE, oldsig );

    if ( !fromPdf )
	show_page( current_page );

    return( ret_val );
}

/* ┌─ [KDE1 Revival 2026-12] 整份原样输出：把扫描流从头抄给 to
// │  What : rewind(psfile) 后分块抄到写不下去或文件尾
// │  Why  : 原来打印整份文档是重新 fopen(filename)：gzip 压缩的 PostScript 抄过去的是压缩字节；
// │         文件在打开之后被改短时 read 返回 -1，while 循环永不结束。扫描流才是程序实际在读的内容
// │  When : 调用方已先停掉解释器（它与这里读的是同一个流）
// │  How  : 伪代码：读一块 → 写一块，写不全就停 */
void KGhostview::psRawCopy( FILE *to )
{
	char buf[ BUFSIZ ];
	size_t n;

	if ( psfile == 0 || to == 0 )
		return;
	rewind( psfile );
	while ( ( n = fread( buf, sizeof (char), sizeof buf, psfile ) ) > 0 ) {
		if ( fwrite( buf, sizeof (char), n, to ) != n )
			break;
	}
}

/* ┌─ [KDE1 Revival 2026-12] PDF 的选页打印
// │  What : 把 ml 里的页（页表行号，0 起，按输出顺序）交给 ps_pdf_to_ps（ghostscript 的 ps2write）转成
// │        PostScript 写到 to
// │  Why  : 见 ps.c 的 ps_pdf_to_ps
// │  When : 文档来自 PDF 且不是原样整份送出时
// │  How  : 伪代码：行号转成 1 起的页号，不是数字或超出页数的不送；一个都不剩 → 弹「打印页列表为空」；
// │        否则调用 ps_pdf_to_ps */
void KGhostview::psPdfToStream( FILE *to, QStrList *ml )
{
	int *pages = new int[ ml->count() + 1 ];
	unsigned int n = 0;

	for ( QStrListIterator it( *ml ); it.current(); ++it ) {
		bool ok;
		long p = QString( it.current() ).toLong( &ok );

		if ( !ok || p < 0 || (unsigned long) p >= doc->numpages )
			continue;
		pages[n++] = (int) p + 1;
	}
	if ( n == 0 ) {
		KMsgBox::message( 0, i18n( "Error printing" ),
			i18n(	"Printing failed because the list of\n"
				"pages to be printed was empty.\n" ) );
	} else {
		ps_pdf_to_ps( doc->pdffile, pages, n, _PATH_TMP"/kghostview", to );
	}
	delete[] pages;
}

// length calculates string length at compile time
// can only be used with character constants

#define length( a ) ( sizeof( a ) - 1 )

// Copy the headers, marked pages, and trailer to fp

void KGhostview::psCopyDoc( FILE *fp, QStrList *ml )
{
//    printf("KGhostview::pscopydoc\n");

    FILE *psstream = psfile;	/* [KDE1 Revival 2026-12] 读扫描流（成员 psfile）。原来重新 fopen(filename)：
				   PDF 的页偏移指向临时 DSC，抄的却是 PDF 本身；打开失败也不查 */
    char text[ PSLINELENGTH ];
    char *comment;
    Bool pages_written = False;
    Bool pages_atend = False;
    int pages = 0;
    int page = 1;
    unsigned int i;
    long here;

    if ( fp == 0 || doc == 0 || doc->pages == 0 )
	return;

	pages = ml->count();
	if ( pages == 0 ) {
		KMsgBox::message( 0, i18n( "Error printing" ),
			i18n(	"Printing failed because the list of\n"
				"pages to be printed was empty.\n" ) );
		return;
	}

    here = doc->beginheader;
    while ( ( comment = pscopyuntil( psstream, fp, here,
					doc->endheader, "%%Pages:" ) ) ) {
	here = ftell( psstream );
	if ( pages_written || pages_atend ) {
	   	free( comment );
		continue;
	}
	/* [KDE1 Revival 2026-12] 先清空：注释后面没有文字时 sscanf 什么都不写，原来拿 text 的旧内容去比较 */
	text[0] = '\0';
	(void) sscanf( comment + length("%%Pages:" ), "%s", text );
	if ( strcmp( text, "(atend)" ) == 0 ) {
    	fputs( comment, fp );
    	pages_atend = True;
	} else {
    	switch ( sscanf( comment + length( "%%Pages:" ), "%*d %d", &i ) ) {
		case 1:
	    	fprintf( fp, "%%%%Pages: %d %d\n", pages, i );
	    	break;
		default:
	    	fprintf( fp, "%%%%Pages: %d\n", pages );
	    	break;
    	}
    	pages_written = True;
	}
	free(comment);
    }
    pscopy( psstream, fp, doc->beginpreview, doc->endpreview );
    pscopy( psstream, fp, doc->begindefaults, doc->enddefaults );
    pscopy( psstream, fp, doc->beginprolog, doc->endprolog );
    pscopy( psstream, fp, doc->beginsetup, doc->endsetup );

	QStrListIterator it( *ml );

	for(; it.current(); ++it ) {
		bool ok;
		long p = QString( it.current() ).toLong( &ok );

		/* [KDE1 Revival 2026-12] ml 里是页表行号（0 起）。原来是页标签 toInt() 减一——标签不是「行号 + 1」
		   时减出 -1（按无符号成了 40 多亿）去读 doc->pages[]，越界读 / 段错误；不是数字或超出页数的行不抄 */
		if ( !ok || p < 0 || (unsigned long) p >= doc->numpages )
			continue;
		i = (unsigned int) p;

	    comment = pscopyuntil( psstream, fp, doc->pages[i].begin,
					  					doc->pages[i].end, "%%Page:" );

	    fprintf( fp, "%%%%Page: %s %d\n",
		    		doc->pages[i].label ? doc->pages[i].label : "", page++ );

	    free( comment );
	    pscopy( psstream, fp, -1, doc->pages[i].end );
	}

    here = doc->begintrailer;
    while ( ( comment = pscopyuntil(psstream, fp, here,
					 			doc->endtrailer, "%%Pages:" ) ) ) {
	here = ftell( psstream );
	if ( pages_written ) {
	   	free( comment );
	   	continue;
	}
	switch ( sscanf( comment + length( "%%Pages:" ), "%*d %d", &i ) ) {
    	case 1:
		fprintf( fp, "%%%%Pages: %d %d\n", pages, i );
		break;
    	default:
		fprintf( fp, "%%%%Pages: %d\n", pages );
		break;
	}
	pages_written = True;
	free( comment );
    }
    /* [KDE1 Revival 2026-12] 读的是成员流，这里不再 fclose（原来中途返回时还把它漏掉） */
}

#undef length

//*********************************************************************************
//
//	Look out below !! This stuff is pretty messy.
//
//*********************************************************************************


Bool KGhostview::same_document_media()
{
    //printf("KGhostview::same_document_media\n");

    unsigned int j;

    if (olddoc == 0 && doc == 0) {
    	//printf("	0 olddoc and doc\n");
    	return True;
    }
    if (olddoc == 0 || doc == 0) return False;
    if (olddoc->nummedia != doc->nummedia) return False;
    /* Exclusive OR old document was EPS and new document is EPS */
    if ((olddoc->epsf || doc->epsf) && !(olddoc->epsf && doc->epsf)) {
    	//fprintf(stderr, "Old document was EPS and this isn't or vice versa\n");
    	return False;
    }
    for (j = 0; j < doc->nummedia; j++)
		if (strcmp(olddoc->media[j].name, doc->media[j].name)) return False;
	
    return False;
}

void
KGhostview::openFile( QString name )
{
  //    printf("KGhostview::openFile\n");
  
  FILE *fp;
  struct stat sbuf;
  
  if ( name.isNull() )
    {
      KMsgBox::message (0, i18n( "Error opening file" ),
			i18n ("No file name was specified.\n"\
			"No document was loaded.\n"),
			KMsgBox::STOP | KMsgBox::DB_FIRST);
      return;
    }
  
  if (strcmp(name, "-"))
    {
      
      if ( ( fp = fopen(name, "r") ) == 0 )
	{
	  
	  /* [KDE1 Revival 2026-12] 这条报错原来没送翻译（硬编码英文），而且走 TQString::sprintf——格式串按
	     Latin-1 逐字节升位，中文文件名在报错框里是乱码。改走 i18n + kde_sprintf */
	  QString s = kde_sprintf( i18n( "The document could not be opened.\n"
				     "No document has been loaded.\n\n"
				     "%s\nError: %s" ), name.data(), strerror( errno ) );
	  KMsgBox::message (0, i18n( "Error opening file" ),
			    s,
			    KMsgBox::STOP | KMsgBox::DB_FIRST);

	  //QMessageBox::warning(0, "Error opening file", s );
	  return ;
	  
	}
      else
	{
	  
	  oldfilename = filename;   /* [2026-08-31] Qt1 sprintf 拷贝惯用法改赋值：sprintf 格式串逐字节 Latin-1 升位，中文文件名变乱码（且文件名含 % 即 UB） */
	  filename = name;         /* [2026-08-31] 同上 */
	  if ( psfile )
	    {
	      fclose( psfile );
	    }
	  psfile = fp;
	  stat( filename, &sbuf );
	  mtime = sbuf.st_mtime;
	  
	  new_file( 0 );
	  setName();
	  
	  //marklist->select(0);
	  //show_page(0);
	  return;
	}
      
    }
  else
    {
      
      oldfilename = filename;   /* [2026-08-31] Qt1 sprintf 拷贝惯用法改赋值：sprintf 格式串逐字节 Latin-1 升位，中文文件名变乱码（且文件名含 % 即 UB） */
      filename = name;         /* [2026-08-31] 同上 */
      if ( psfile ) fclose( psfile );
      psfile = 0;
      
      new_file(0);
      
      setName();
      
      //marklist->select(0);
      
      return;
    }
}


Bool
KGhostview::set_new_orientation(int number)
{
  //printf("KGhostview::set_new_orientation\n");
  
  Bool changed = False;
  Bool from_doc = False;
  int new_orientation;
  
  //printf("******	Set new orientation\n");

  if (doc)
    //    printf ("Current orientation: (%d)\n Default: (%d)\n",	    orientation, doc->default_page_orientation);

  if (force_orientation)
    {
      new_orientation = orientation;
    }
  else
    {
      if (doc)
	{
	  if (toc_text && doc->pages[number].orientation != NONE)
	    {
	      new_orientation = doc->pages[number].orientation;
	      from_doc = True;
	    }
	  else if (doc->default_page_orientation != NONE)
	    {
	      new_orientation = doc->default_page_orientation;
	      from_doc = True;
	    }
	  else if (doc->orientation != NONE)
	    {
	      new_orientation = doc->orientation;
	      from_doc = True;
	    }
	  else
	    {
	      new_orientation = orientation;
	    }
	} 
      else
	{
	  new_orientation = orientation;
	}
    }
  
    /* If orientation changed,
     * stop interpreter and setup for new orientation. */
    if (new_orientation != current_orientation) {
    	//printf("New orientation\n");
		page->disableInterpreter();
		page->orientation =  new_orientation;
		//printf("		NEW ORIENT %d\n", new_orientation);
		/* if(new_orientation == XtPageOrientationPortrait) {
			text=XmStringCreateLtoR("Portrait", XmFONTLIST_DEFAULT_TAG);
		} else if (new_orientation == XtPageOrientationLandscape) {
			text=XmStringCreateLtoR("Landscape", XmFONTLIST_DEFAULT_TAG);
		} else if (new_orientation == XtPageOrientationSeascape) {
			text=XmStringCreateLtoR("Seascape", XmFONTLIST_DEFAULT_TAG);
		} else if (new_orientation == XtPageOrientationUpsideDown) {
			text=XmStringCreateLtoR("Upside down", XmFONTLIST_DEFAULT_TAG);
		} */

		current_orientation = new_orientation;
		changed = True;
    } else {
    	//fprintf(stderr, "No new orientation\n");
    }
    
    
    if (changed)
      switch (orientation)
	{
	case (KPSPortrait):
	  vc->updateOrientation (VCPortrait);
	  break;
	case (KPSLandscape):
	  vc->updateOrientation (VCLandscape);
	  break;
	case (KPSUpsideDown):
	  vc->updateOrientation (VCUpsideDown);
	  break;
	case (KPSSeascape):
	  vc->updateOrientation (VCSeascape);
	  break;
	}
    return changed;
}

/* Set new pagemedia */
Bool KGhostview::set_new_pagemedia( int number )
{
    //printf("KGhostview::set_new_pagemedia\n");

    int new_pagemedia=0;
    int new_llx=0;
    int new_lly=0;
    int new_urx=0;
    int new_ury=0;
    Bool changed = False;
    Bool from_doc = False;

	//printf("******	Set new media\n");

    if (0 /*force_document_media*/) {
		new_pagemedia = document_media;
    } else if (0 /*app_res.force_pagemedia*/) {
		new_pagemedia = default_pagemedia;
    } else {
		if (doc) {
	    	if (toc_text && doc->pages[number].media != 0) {
				new_pagemedia = doc->pages[number].media - doc->media;
				from_doc = True;
	    	} else if (doc->default_page_media != 0) {
				new_pagemedia = doc->default_page_media - doc->media;
				from_doc = True;
	    	} else {
				new_pagemedia = default_pagemedia;
	    	}
		} else {
	    	new_pagemedia = default_pagemedia;
		}
    }

    /* If pagemedia changed, remove the old marker. */
    if (new_pagemedia != current_pagemedia) {
    	//fprintf(stderr, "New media\n");

		current_pagemedia = new_pagemedia;
    } else {
    	//fprintf(stderr, "No new media\n");
    }

    
    /* Compute bounding box */
    if (	1 /*!force_document_media*/ &&
    		1 /*!app_res.force_pagemedia*/ &&
			doc && doc->epsf &&
			/* Ignore malformed bounding boxes */
			(doc->boundingbox[URX] > doc->boundingbox[LLX]) &&
			(doc->boundingbox[URY] > doc->boundingbox[LLY])
	) {
		new_llx = doc->boundingbox[LLX];
		new_lly = doc->boundingbox[LLY];
		new_urx = doc->boundingbox[URX];
		new_ury = doc->boundingbox[URY];
		//text=XmStringCreateLtoR("EPS box", XmFONTLIST_DEFAULT_TAG);
		//printf("EPS box\n");
    } else {
    	//printf("Trying to compute size ! base papersize = %d\n",
    	//base_papersize);
		new_llx = new_lly = 0;
		if (new_pagemedia < base_papersize) {
	    	new_urx = doc->media[new_pagemedia].width;
	    	new_ury = doc->media[new_pagemedia].height;
	    	//printf("%s\n", doc->media[new_pagemedia].name);
		   // text=XmStringCreateLtoR(doc->media[new_pagemedia].name
	    	//	, XmFONTLIST_DEFAULT_TAG);
		} else {
	    	new_urx = papersizes[new_pagemedia-base_papersize].width;
	    	new_ury = papersizes[new_pagemedia-base_papersize].height;
	    	//printf("%s\n", papersizes[new_pagemedia-base_papersize].name);
		   // text=XmStringCreateLtoR(
		   // 	papersizes[new_pagemedia-base_papersize].name
		   // 	, XmFONTLIST_DEFAULT_TAG);
		}
    }
	
	//printf("new width = %d, current width = %d\n", new_urx, current_urx);
	//printf("new h = %d, current h = %d\n", new_ury, current_ury);
	
	//printf("new x offset %d : new y offset %d\n", new_llx, new_lly);
	
    /* If bounding box changed, setup for new size. */
    if ((new_llx != current_llx) || (new_lly != current_lly) ||
	(new_urx != current_urx) || (new_ury != current_ury)) {
		//printf("Change media\n");
		page->disableInterpreter();
		changed = True;
		current_llx = new_llx;
		current_lly = new_lly;
		current_urx = new_urx;
		current_ury = new_ury;
		page->llx = current_llx;
		page->lly = current_lly;
		page->urx = current_urx;
		page->ury = current_ury;
    }
	
	/* XtSetArg(args[0], XmNselectedItem, text);
	//XtSetValues(viewControlMediaCombo, args, ONE); */
    return changed;
}


void KGhostview::build_pagemedia_menu()
{
    //printf("KGhostview::build_pagemedia_menu\n");

    unsigned int i;
    int offset;

    if (same_document_media()) {
    	//printf("Same document media\n");
    	return;
    }
    force_document_media = False;

    /* Build the Page Media menu */
    /* the Page media menu has two parts.
     *  - the document defined page medias
     *  - the standard page media defined from Adobe's PPD
     */

    base_papersize = 0;
    if (doc) base_papersize = doc->nummedia;
    for (i = 0; papersizes[i].name; i++) {}	/* Count the standard entries */
    i += base_papersize;


	/*	if you've got an eps file need bounding box in menu too */
	
	if(doc && doc->epsf) {
		vc->mediaComboBox->insertItem(i18n("EPS Box"));	/* [KDE1 Revival 2026-12] 界面串送翻译 */
		 offset=2;
	} else {
		offset=1;
	}
	

    if (doc && doc->nummedia) {
		for (i = 0; i < doc->nummedia; i++) {
			vc->mediaComboBox->insertItem(doc->media[i].name);
			//printf("%s  ", doc->media[i].name);
		}
    }
    for (i = 0; papersizes[i].name; i++) {
		if (i > 0) {
	    	/* Skip over same paper size with small imageable area */
	    	if ((papersizes[i].width == papersizes[i-1].width) &&
			(papersizes[i].height == papersizes[i-1].height)) {
			continue;
	    	}
		}
		vc->mediaComboBox->insertItem(papersizes[i].name);
		//printf("%s  ", papersizes[i].name);
    }
    //printf("\n");
}


Bool useful_page_labels; /// -- ?
Bool
KGhostview::setup()
{
  //    printf("KGhostview::setup\n");
  
  int oldtoc_entry_length;
  int k;
  int this_page, last_page=0;
  
  
  if ( ! filename )
    return False;
  
  //printf("Gone into setup\n");
  // Reset to a known state.
  psfree( olddoc );
  //printf("Freed olddoc\n");
  olddoc = doc;
  doc = 0;
  current_page = -1;
  toc_text = 0;
  oldtoc_entry_length = toc_entry_length;
  //printf("Next - pages in part\n");
  for(k=0;k<10;k++)
    pages_in_part[k]=0;
  num_parts=0;
  
  marklist->setAutoUpdate( FALSE );
  //marklist->select(0);
  marklist->clear();
  
  //printf("Reset state\n");
  
  // Scan document and start setting things up
  if (psfile) {
    //printf ("Scan file -");
    //doc = psscan(psfile); // 18/3/98 Jake Hamby patch
    
    // 18/3/98 Jake Hamby patch
    
    char *filename_dscP = 0;
    char *filename_uncP = 0;
    const char *cmd_scan_pdf = "gs -dNODISPLAY -dQUIET -sPDFname=%s -sDSCname=%s pdf2dsc.ps -c quit";
    const char *cmd_uncompress = "gzip -d -c %s > %s";
    doc = psscan(&psfile, filename, _PATH_TMP"/kghostview", &filename_dscP,
		 cmd_scan_pdf, &filename_uncP, cmd_uncompress);
    
    // UNIX won't delete these files until the last reference is closed,
    // so we can unlink() them now
    
    if(filename_dscP)
      {
	unlink(filename_dscP);
	free(filename_dscP);
      }
    
    if (filename_uncP)
      {
	unlink(filename_uncP);
	free(filename_uncP);
      }
    
    // end of patch
    
    //if (doc == 0) //printf(" 0 FILE - ");
    //printf ("scanned\n");
  }
  
  /* ┌─ [KDE1 Revival 2026-12] PDF：正文运行时要打开原 PDF，给显示用的解释器登记放行路径
  // │  What : doc 来自 pdf2dsc 转换时把原 PDF 的路径交给 page->permitReadFile，否则清空
  // │  Why  : 转出的 DSC 在 setup 段里按路径打开 PDF，ghostscript 9.50 起缺省 -dSAFER，不放行
  // │         一页也画不出来（见 KPSWidget::startInterpreter）。换成非 PDF 文档时要清掉，
  // │         上一份文档的放行不能留到下一个文档
  // │  When : 每次重新扫描之后、显示任何一页之前 */
  page->permitReadFile = ( doc != 0 && doc->pdffile != 0 ) ? QCString( doc->pdffile ) : QCString();
  
  //
  // Build table of contents
  // Well, that's what it used to be called !!
  //
  if (doc && (!doc->epsf && doc->numpages > 0 ||
	      doc->epsf && doc->numpages > 1))
    {
      int maxlen = 0;
      unsigned int i, j;
      useful_page_labels = False;
      
      if (doc->numpages == 1)
	useful_page_labels = True;

      for (i = 1; i < doc->numpages; i++)
	if ( (useful_page_labels =
	      (useful_page_labels || 
	       strcmp(doc->pages[i-1].label, doc->pages[i].label))))
	  break;

      if (useful_page_labels)
	{
	  for (i = 0; i < doc->numpages; i++) 
	    if((unsigned int)maxlen<strlen(doc->pages[i].label))
	      maxlen=strlen(doc->pages[i].label);
	}
      else
	{
	  double x;
	  x = doc->numpages;
	  maxlen = (int)( log10(x) + 1 );
	}
      toc_entry_length = maxlen + 3;
      toc_length = doc->numpages * toc_entry_length - 1;
      toc_text = 1;
      
      for (i = 0; i < doc->numpages;i++)
	{
	  if (useful_page_labels)
	    {
	      if (doc->pageorder == DESCEND)
		{
		  j = (doc->numpages - 1) - i;
		}
	      else
		{
		  j = i;
		}
	      this_page=atoi(doc->pages[j].label);
	      if(last_page>this_page)
		{
		  num_parts++;
		}
	      if (num_parts<10) pages_in_part[num_parts]++;
	      
	      last_page=this_page;
	    }
	}
      page->filename = TQString();
      //printf("Set 0 filename for gs -- use pipe\n");
      
      QString s;
      // finally set maked list
      for ( i = 1; i <= doc->numpages;i++)
	{
	  j = doc->numpages-i;
	  s.sprintf( "%s", doc->pages[j].label );
	  marklist->insertItem( s, 0 );
	}
    }
  else
    {
      toc_length = 0;
      toc_entry_length = 3;
      page->filename = filename;  // [KDE1 Revival 2026] 原为 x.sprintf(<TQString>)，即赋值
      //printf("Set filename -- gs will open this file\n");
      QString s;
      s.sprintf( "1" );
      marklist->insertItem( s, 0 );
    }
  //printf("Parsed document structure\n");
  
  marklist->setAutoUpdate( TRUE );
  //marklist->select(0);
  marklist->update();
  
  
  //printf("number of parts %d\n", num_parts);
  if (doc)
    {
      if (num_parts>10 || (unsigned int)num_parts==doc->numpages) 
	{
	  num_parts=0;
	  pages_in_part[0]=doc->numpages;
	}
      if(num_parts==0)
	{
	  if(doc->numpages==0) 
	    {
	      /* [KDE1 Revival 2026-12] 这两个 20 字节的页码标签缓冲：带译文的格式串改用 snprintf 并写明缓冲大小——译文的长度不受原文约束，定长缓冲会被超长译文冲出 */
	      snprintf(page_total_label, sizeof(page_total_label), "%s", i18n("of 1    "));
	    } 
	  else if(doc->numpages>0 && doc->numpages<10)
	    {
	      snprintf(page_total_label, sizeof(page_total_label), i18n("of %d    "), doc->numpages);
	    } 
	  else if (doc->numpages<100)
	    {
	      snprintf(page_total_label, sizeof(page_total_label), i18n("of %d  "), doc->numpages);
	    }
	  else if (doc) 
	    {
	      snprintf(page_total_label, sizeof(page_total_label), i18n("of %d"), doc->numpages);
	    }
	  else
	    {
	      sprintf(page_total_label, "         ");
	    }
	}
      else
	{
	  if(pages_in_part[0]==0) 
	    {
	      snprintf(page_total_label, sizeof(page_total_label), "%s", i18n("of 1    "));
	    } 
	  else if(pages_in_part[0]>0 && pages_in_part[0]<10) 
	    {
	      snprintf(page_total_label, sizeof(page_total_label), i18n("of %d    "), pages_in_part[0]);
	    } 
	  else if (pages_in_part[0]<100) 
	    {
	      snprintf(page_total_label, sizeof(page_total_label), i18n("of %d  "), pages_in_part[0]);
	    }
	  else if (doc) 
	    {
	      snprintf(page_total_label, sizeof(page_total_label), i18n("of %d"), pages_in_part[0]);
	    }
	  else
	    {
	      sprintf(page_total_label, "         ");
	    }
	  
	  snprintf(part_total_label, sizeof(part_total_label), i18n("of %d"), num_parts+1);
	}
    }
  //printf("Made table of contents\n");
  
  build_pagemedia_menu();
  //printf("Built pagemedia menu\n");
  
  // Reset ghostscript and output messages popup
  if (!doc || !olddoc ||
      strcmp(oldfilename, filename) ||
      olddoc->beginprolog != doc->beginprolog ||
      olddoc->endprolog != doc->endprolog ||
      olddoc->beginsetup != doc->beginsetup ||
      olddoc->endsetup != doc->endsetup )
    {
      //printf("reset messages\n");
      
      page->disableInterpreter();
      //printf("Disabled Interpreter\n");
      
      /**************************************************************
       *	XtUnmanageChild(infopopup);
       *	XmTextReplace(infotext, 0, output_position, 0_string);
       *	info_up = False;
       *	XtSetArg(args[0], XmNcursorPosition, 0);
       *	XtSetValues(infotext, args, ONE);
       *	output_position=0;
       **************************************************************/
    }
  
  if(current_page==-1) current_page=0;
  
  toolbar->setItemEnabled(ID_ZOOM_IN, TRUE);
  toolbar->setItemEnabled(ID_ZOOM_OUT, TRUE);
  toolbar->setItemEnabled(ID_RELOAD, TRUE);
  toolbar->setItemEnabled(ID_PRINT, TRUE);
  toolbar->setItemEnabled(ID_MARK, TRUE);
  m_file->setItemEnabled(printID, TRUE);
  
  if(toc_text)
    {
      if( (unsigned int)current_page+1<doc->numpages )
	{
	  m_go->setItemEnabled(nextID, TRUE);
	  toolbar->setItemEnabled(ID_NEXT, TRUE);
	}
      if( current_page-1>=0 )
	{
	  m_go->setItemEnabled(prevID, TRUE);
	  toolbar->setItemEnabled(ID_PREV, TRUE);
	}
      m_go->setItemEnabled(goToPageID, TRUE);
      m_go->setItemEnabled(goToStartID, TRUE);
      m_go->setItemEnabled(goToEndID, TRUE);
      m_go->setItemEnabled(readDownID, TRUE);
      toolbar->setItemEnabled(ID_PAGE, TRUE);
      toolbar->setItemEnabled(ID_START, TRUE);
      toolbar->setItemEnabled(ID_END, TRUE);
      toolbar->setItemEnabled(ID_READ, TRUE);
    }
  m_view->setItemEnabled(viewControlID, TRUE);
  m_view->setItemEnabled(zoomInID, TRUE);
  m_view->setItemEnabled(zoomOutID, TRUE);
  m_view->setItemEnabled(shrinkWrapID, TRUE);
  m_view->setItemEnabled(redisplayID, TRUE);
  m_view->setItemEnabled(infoID, TRUE);
  m_pagemarks->setItemEnabled(markCurrentID, TRUE);
  m_pagemarks->setItemEnabled(markAllID, TRUE);
  m_pagemarks->setItemEnabled(markEvenID, TRUE);
  m_pagemarks->setItemEnabled(markOddID, TRUE);
  m_pagemarks->setItemEnabled(toggleMarksID, TRUE);
  m_pagemarks->setItemEnabled(removeMarksID, TRUE);
  
  statusbar->changeItem( filename.data(), ID_FILENAME );
  switch(orientation)
    {
    case 1:
      statusbar->changeItem( i18n("Portrait"), ID_ORIENTATION );
      break;
    case 2:
      statusbar->changeItem( i18n("Upside down"), ID_ORIENTATION );
      break;
    case 3:
      statusbar->changeItem( i18n("Seascape"), ID_ORIENTATION );
      break;
    case 4:
      statusbar->changeItem( i18n("Landscape"), ID_ORIENTATION );
      break;
    }

  showSBMagstep();

  marklist->setAutoUpdate( TRUE );
  marklist->update();
  /* [KDE1 Revival 2026-12] 只把高亮放在第 0 行，不发信号。原来是 select(0)：经页表信号走
     show_page(0)——显示某一页这一步藏在「建页表」里，调用方（new_file）并不知道已经画过一页。
     自动重载时 show_page 发现文件变了调 new_file，这里先画第 0 页，回到 show_page 再画目标页：
     解释器起了两次，页表高亮停在第 0 行而画面是目标页，再点第 0 行毫无反应。
     现在统一由 new_file 末尾的 show_page 显示目标页 */
  marklist->setCurrentItem(0);

  //printf("Setup finished\n");
  return oldtoc_entry_length != toc_entry_length;
}

void
KGhostview::showSBMagstep(void)
{
  char temp_text[20];
  
  sprintf(temp_text, "%d%%", 10 * 
	  (int) floor ( (10*page->xdpi/default_xdpi) +.5) );
	
  statusbar->changeItem( temp_text, ID_MAGSTEP );
}

void
KGhostview::changeFileRecord (void)
{
  int id, i=1;
  QString s;
  
  if (lastOpened.count()!=0)
    {
      if (sepindex!=-1)
	{
	  //remove old list
	  
	  printf ("si = (%d)  c = (%d)\n",
		  sepindex, m_file->count());

	  while ((unsigned int) sepindex<m_file->count())
	    m_file->removeItemAt (sepindex);  //yes, sepindex

	  sepindex = m_file->count();
	  m_file->insertSeparator();
	}
      else // stuff to do the first time
	{
	  sepindex = m_file->count();
	  m_file->insertSeparator();
	  
	  connect ( m_file, SIGNAL (activated (int)),
		    SLOT (openRecent (int)) );
	}
      
      
	  QStrListIterator it( lastOpened );
	  for(i=1 ; it.current(); ++it )
	    {
	      s.sprintf("&%d. ", i);
	      s += it.current();
	      id = m_file->insertItem( s );
	      
	      fileidlist [i-1] = id;
	      
	      i++;
	    }
	  nrecent = i-1;
    }
  else
    nrecent = 0;
}

void
KGhostview::openRecent( int id )
{
  int i;

  for (i=0; i<nrecent; i++)
    if (fileidlist [i] == id)
      {
	KURL u( lastOpened.at( i ) );
	
	if ( strcmp( u.protocol(), "file" ) != 0 ||
	     u.hasSubProtocol() )
	  openNetFile( lastOpened.at( i ) );
	else {
	  isNetFile = false;
	  openFile( u.path() );
	}
	break;
      }

}

void
KGhostview::new_file( int number )
{
  //printf("KGhostview::new_file\n");
  
  Bool addthis = TRUE;	
  QStrListIterator it( lastOpened );
  
  QString s;
  
  if ( isNetFile )
    {
      KURL u( netFile );
      if ( strcmp( u.protocol(), "file" ) == 0 )
	s = u.path();
      else
	s = netFile;
    } else
      s = filename;
		
  for( ; it.current(); ++it )
    {
      if( s == it.current() )
	addthis = FALSE;
    }
	
  if( addthis )
    {
      if (nrecent >= MAXRECENT)
	lastOpened.removeLast();

      lastOpened.insert( 0, s );
      changeFileRecord();
      writeFileSettings();
    }
  




  Bool layout_changed = False;
  
  //page->disableInterpreter();
  if (setup())
    layout_changed = True;
  
  /* Coerce page number to fall in range */
  if (toc_text) {
	if ((unsigned int)number >= doc->numpages) number = doc->numpages - 1;
	if (number < 0) number = 0;
    }

    if (set_new_orientation(number)) layout_changed = True;
    if (set_new_pagemedia(number)) layout_changed = True;
    if (layout_changed)
      {
	//printf("Layout should change -- call KPS method\n");
	page->KPSLayout( False );
	shrinkWrap();
      }

  /* ┌─ [KDE1 Revival 2026-12] 显示目标页
  // │  What : 重新扫描、布局处理完之后显示第 number 页（页表高亮由 show_page 跟着改）
  // │  Why  : 这一步原来藏在 setup() 末尾的 marklist->select(0) 里（经页表信号走 show_page(0)）：
  // │         自动重载时 show_page 发现文件变了调到这里，先画第 0 页，回到 show_page 再画目标页，
  // │         解释器起了两次，页表高亮停在 0 而画面是目标页。打开新文件（number 为 0）效果不变
  // │  Who  : openFile（首次打开）、show_page（文件变了之后的重载）
  // │  How  : number 已由上面「Coerce page number to fall in range」夹到页数之内；不分页的文档 show_page 不用这个数 */
  show_page(number);
}

void KGhostview::show_page(int number)
{
//    printf("KGhostview::show_page\n");

    struct stat sbuf;
    Bool new_orient = FALSE, new_media = FALSE;

    if ( ! filename ) {
    	//printf("No file !\n");
    	return;
    }

    if (psfile) {
    	//printf("Oh does it go into psfile ?\n");
    	if (!stat(filename, &sbuf) && mtime != sbuf.st_mtime) {
			fclose(psfile);
			psfile = fopen(filename, "r");
			const int open_errno = errno;
			mtime = sbuf.st_mtime;
			oldfilename = filename;   /* [2026-08-31] Qt1 sprintf 拷贝惯用法改赋值：sprintf 格式串逐字节 Latin-1 升位，中文文件名变乱码（且文件名含 % 即 UB） */
			/* ┌─ [KDE1 Revival 2026-12] 文件变了、但重新打开失败（正被改写、瞬间读不了）
			// │  What : 给出提示，按「没能加载」处理
			// │  Why  : 原来把空指针当作扫描流往下传；mtime 又已更新，下一次换页不会再试。提示复用已有的两条译文 */
			if ( psfile == 0 ) {
				KMsgBox::message( 0, i18n( "Error opening file" ),
					kde_sprintf( i18n( "The document could not be opened.\nNo document has been loaded.\n\n%s\nError: %s" ),
						filename.data(), strerror( open_errno ) ),
					KMsgBox::STOP | KMsgBox::DB_FIRST );
			}
			/* [KDE1 Revival 2026-12] 新文件已重新扫描并显示了第 number 页（见 new_file 末尾），这里直接返回：
			   原来回到这里把前言和这一页再发给解释器一遍 */
			new_file(number);
			return;
		}
    }
    
    // Coerce page number to fall in range - Duh, what does that mean ?
    if (toc_text) {
		if ((unsigned int)number >= doc->numpages) number = doc->numpages - 1;
		if (number < 0) number = 0;
    }
    
    //printf("Hmm shouldn't this whole thing be inside the if(psfile) ?\n");
    
    new_orient=set_new_orientation(number);
    new_media=set_new_pagemedia(number);
    
    //printf("new_orient %d, new_media %d\n", new_orient, new_media);
    
    if (new_orient || new_media)
	{
		page->KPSLayout( False );
	};
    
    if (toc_text) {
		current_page = number;
		/* [KDE1 Revival 2026-12] 页表的高亮跟着显示的页走（只动高亮、不发信号）。自动重载之后高亮原来停在
		   第 0 行而画面是另一页，再点第 0 行因为「已是选中行」没有反应 */
		marklist->setCurrentItem( number );
		if ( page->isInterpreterReady() ) {
			//printf("Interpreter ready - Fire off next page\n");
			page->nextPage();
			
		} else {
			//printf("Start interpreter and send preamble\n");
			page->enableInterpreter();
			page->sendPS(psfile, doc->beginprolog,
				doc->lenprolog, False);
			page->sendPS(psfile, doc->beginsetup,
				doc->lensetup, False);
				
		}
		//printf("Send page %d\n", current_page);
		page->sendPS(psfile, doc->pages[current_page].begin,
			doc->pages[current_page].len, False);

  } else {
	if ( !page->isInterpreterRunning() ) {
		//printf("This is not a structured document -- start int.\n");
	    page->enableInterpreter();
	    
	} else if ( page->isInterpreterReady() ) {
	    page->nextPage();
	    
	} else XBell(page->x11Display(), 0);
	    
  }
  
  //
  // Well that takes care of sending the postscript.
  // Now update the page label on the status line
  //
  
  if(toc_text) {
		if(num_parts==0) {
			/* [2026-08-31] 翻译串禁止当 TQString::sprintf 格式串（逐字节
			   Latin-1 升位，中文乱码）：无参的直接赋值，带 %d 的走
			   kde_sprintf；char[20] 缓冲用 C sprintf 拷 UTF-8 字节无害
			   （后续 QString+char* 经 codecForCStrings 按 UTF-8 解码） */
			part_string = i18n("Sc.1 ");
			snprintf(part_total_label, sizeof(part_total_label), "%s", i18n("of 1    "));
			if(number==-1)
				page_string = i18n("P.1 ");
			else
				page_string = kde_sprintf(i18n("P.%d "), number+1);
		} else {
			int cumulative_pages=0;
			int k, part;


			for(k=0;k<10;k++) {
  				cumulative_pages+=pages_in_part[k];
  				if(cumulative_pages>number) break;
			}
			cumulative_pages-=pages_in_part[k];
			part=k-1;

			page_string = kde_sprintf( i18n("P.%d "), number+1-cumulative_pages); /* [2026-08-31] 翻译格式串走 kde_sprintf */

			part_string = kde_sprintf( i18n("Sc.%d "), part+2); /* [2026-08-31] 同上 */

			part=k;
			if(pages_in_part[part]==0) {
				snprintf(page_total_label, sizeof(page_total_label), "%s", i18n("of 1    "));
			} else if(pages_in_part[part]>0 && pages_in_part[part]<10) {
				snprintf(page_total_label, sizeof(page_total_label), i18n("of %d    "), pages_in_part[part]);
			} else if (pages_in_part[part]<100) {
				snprintf(page_total_label, sizeof(page_total_label), i18n("of %d  "), pages_in_part[part]);
			} else if (doc) {
				snprintf(page_total_label, sizeof(page_total_label), i18n("of %d"), pages_in_part[part]);
			} else {
				sprintf(page_total_label, "         ");
			}

			snprintf(part_total_label, sizeof(part_total_label), i18n("of %d  "), num_parts+1);
		}

		part_label_text=operator+(part_string, part_total_label);
		page_label_text=operator+(page_string, page_total_label);
		position_label=operator+(part_label_text, page_label_text);
		statusbar->changeItem( position_label.data(), ID_LOCATION );

		if (current_page-1< 0) {
			toolbar->setItemEnabled(ID_PREV, FALSE);
			m_go->setItemEnabled(prevID, FALSE);
		} else {
			toolbar->setItemEnabled(ID_PREV, TRUE);
			m_go->setItemEnabled(prevID, TRUE);
		}
		if ((unsigned int)current_page+1 >= doc->numpages) {
			toolbar->setItemEnabled(ID_NEXT, FALSE);
			m_go->setItemEnabled(nextID, FALSE);
		} else {
			toolbar->setItemEnabled(ID_NEXT, TRUE);
			m_go->setItemEnabled(nextID, TRUE);
		}
	}
	else {
		statusbar->changeItem( "", ID_LOCATION );
	}
}

void KGhostview::set_magstep(int i)
{
    //printf("KGhostview::set_magstep\n");

  magstep = i;
  if (set_new_magstep())
    {
      page->KPSLayout( False );
      //page->resize(page->width(), page->height());
      //page->repaint();
      showSBMagstep();
      show_page(current_page);
      shrinkWrap();
      page->repaint();
    }
}

Bool KGhostview::set_new_magstep()
{
  //printf("KGhostview::set_new_magstep\n");
  
  int new_magstep;
  Bool changed = False;
  float xdpi, ydpi;
  
  new_magstep = magstep;
  
  if (new_magstep != current_magstep)
    {
      //printf("	new_magstep != current_magstep\n");
      page->disableInterpreter();
      changed = True;
      xdpi = default_xdpi;
      ydpi = default_ydpi;
      magnify(&xdpi, new_magstep);
      magnify(&ydpi, new_magstep);
      page->xdpi=xdpi;
      page->ydpi=ydpi;
      current_magstep = new_magstep;
      
      zoomdlg->updateZoom ( magstep );
    }
  return changed;
}

void KGhostview::magnify(float *dpi, int magstep)
{
    //printf("KGhostview::magnify\n");

    if (magstep < shrink_magsteps)
      {
	*dpi = ceil ( (int)((* dpi) *
		     ((double)magstep/shrink_magsteps)) );
      }
    else
      {
	*dpi = ceil( (int)((*dpi) + 
		     2*(*dpi)*
		     ( (double) (magstep-shrink_magsteps)/expand_magsteps)) );
      }
}
