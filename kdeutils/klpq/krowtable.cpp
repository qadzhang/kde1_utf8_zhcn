//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "krowtable.moc"
#include "qkeycode.h"

KRowTable::KRowTable( Flags flags, QWidget *parent, const char *name )
	: QTableView( parent, name )
{
	init(flags);
}

KRowTable::KRowTable( int rows, int cols, Flags flags, QWidget *parent, const char *name )
	: QTableView( parent, name )
{
	init(flags);
	setNumRows( rows );
	setNumCols( cols );
}

KRowTable::~KRowTable()
{
  if( autoDelete() )
    {
      for( unsigned int i = 0 ; i < m_rows.size() ; i++)
	{
	  if( m_rows[i] != NULL )
	    delete m_rows[i];
	}
    }
}

void KRowTable::init(Flags flags)
{
	m_flags = flags;
	current_row = -1;
	if( flags == SelectRow )
		current_col = -1;
	else
		current_col = 0;

	setFrameStyle( WinPanel | Sunken );
	setBackgroundColor( colorGroup().base() );

	setCellWidth( 0 );
	setCellHeight( 0 );

	setAutoUpdate( TRUE );
    setFocusPolicy( StrongFocus );
    setTableFlags( Tbl_autoScrollBars |
                   Tbl_clipCellPainting |
                   Tbl_smoothScrolling |
		   Tbl_cutCellsV);

	connect( (QObject*)horizontalScrollBar(), SIGNAL(sliderMoved(int)),
				SLOT(hSliderMovedSlot(int)) );
	connect( (QObject*)horizontalScrollBar(), SIGNAL(valueChanged(int)),
				SLOT(hSliderMovedSlot(int)) );

	connect( (QObject*)verticalScrollBar(), SIGNAL(sliderMoved(int)),
				SLOT(vSliderMovedSlot(int)) );
	connect( (QObject*)verticalScrollBar(), SIGNAL(valueChanged(int)),
				SLOT(vSliderMovedSlot(int)) );

	autoDeleteFlag = FALSE;
}

void KRowTable::setCellWidth( int width )
{
	QTableView::setCellWidth( width );
}

void KRowTable::setCellHeight( int height )
{
	QTableView::setCellHeight( height );
}

void KRowTable::clear()
{
//PAK clear all the cells
	if( autoUpdate() )
		repaint();
}

void KRowTable::setAutoDelete( bool autodelete )
{
	autoDeleteFlag = autodelete;
}

bool KRowTable::autoDelete() const
{
	return autoDeleteFlag;
}

void KRowTable::setNumCols( int cols )
{
	int oldsize = m_colWidths.size();
	m_colWidths.resize( cols );
	for( int i=oldsize ; i<cols ; i++)
		m_colWidths[i] = 0;
	QTableView::setNumCols( cols );
}

void KRowTable::setNumRows( int rows )
{
	/* ┌─ [KDE1 Revival 2026-12] 行数收缩时先释放被挤掉的行对象
	// │  What : 新行数小于当前行数时，把下标 [rows, 旧行数) 里的 KRow 删掉再缩数组
	// │  Why  : QArray::resize 到更小只是丢弃指针、不负责删除——klpq 每次刷新队列都走
	// │        MyRowTable::clear() → setNumRows(0)，上一轮的全部 MyRow（各带 4 个 TQString）
	// │        从此无人回收；开着自动刷新时内存随刷新次数无限增长。lb_list 设了
	// │        setAutoDelete(TRUE)，本意就是交给表来删
	// │  Who  : MyRowTable::clear / insertItem（每次 lpq 刷新）
	// │  When : setNumRows 传入的行数小于现有行数
	// │  How  : 伪代码：开了 autoDelete 且 rows < m_rows.size() → 逐个 delete 非空的 m_rows[i]；
	// │        然后照旧缩数组、补零 */
	if( rows < (int) m_rows.size() && autoDelete() )
	{
		for( int i = rows ; i < (int) m_rows.size() ; i++ )
		{
			if( m_rows[i] != NULL )
				delete m_rows[i];
		}
	}
	int oldsize = m_rowHeights.size();
	m_rowHeights.resize( rows );
	m_rows.resize( rows );
	for( int i=oldsize ; i<rows ; i++)
	  {
	    m_rowHeights[i] = 0;
	    m_rows[i] = NULL;
	  }
	QTableView::setNumRows( rows );
}

int KRowTable::cellWidth( int col )
{
	int width = QTableView::cellWidth();
	if( width != 0 )
		return width;
	return m_colWidths[col];
}

void KRowTable::setHighlightColumn( int col )
{
	current_col = col;
	repaint();
}

void KRowTable::setColumnWidth( int col, int width )
{
	m_colWidths[col] = width;
	resizeEvent(0);
	repaint();
}

int KRowTable::cellHeight( int row )
{
	int height = QTableView::cellHeight();
	if( height != 0 )
		return height;
	return m_rowHeights[row];
}

void KRowTable::setRowHeight( int row, int height )
{
	m_rowHeights[row] = height;
	resizeEvent(0);
	repaint();
}

void KRowTable::vSliderMovedSlot(int value)
{
	emit(vSliderMoved(value));
}

void KRowTable::hSliderMovedSlot(int value)
{
	emit(hSliderMoved(value));
}

void KRowTable::focusInEvent( QFocusEvent * )
{
  if( current_row != -1 && current_col != -1 )
    updateCell( current_row, current_col, FALSE );
  repaint();
}

void KRowTable::focusOutEvent( QFocusEvent * )
{
  if( current_row != -1 && current_col != -1 )
    updateCell( current_row, current_col, FALSE );
  repaint();
}

void KRowTable::paletteChange( const QPalette &) //oldPalette )
{
	setBackgroundColor( colorGroup().base() );
}

void KRowTable::paintCell( QPainter *p, int row, int col )
{
  QPen oldPen = p->pen();
  QColor oldBackground = p->backgroundColor();
  
  QColorGroup g = colorGroup();
  p->setBackgroundColor( g.base() );
  p->setPen( g.text() );
  
  if( current_row == row && ( current_col == col || current_col == -1 ) )
    {
      QColor fc;
      if( style().inherits("TQWindowsStyle") )
	fc = darkBlue;
      else
	{
	  if( !hasFocus() )
	    fc = g.dark();
	  else
	    fc = g.text();
	}
      //if( hasFocus() )
      p->fillRect( 0, 0, cellWidth( col ), cellHeight( row ), fc );
      //else
      //p->fillRect( 1, 1, cellWidth( col )-2, cellHeight( row )-2, fc );
      p->setPen( g.base() );
      p->setBackgroundColor( g.text() );
    }
  
  KRow *cell = getRow( row );
  if( cell != NULL )
    cell->paint( p, col, cellWidth(col) );
  
  if( current_row == row && ( current_col == col || current_col == -1 ) && hasFocus() )
    {
      if( style().inherits("TQWindowsStyle") )
	p->drawWinFocusRect( 1, 1, cellWidth( col )-2, cellHeight( row )-2 );
      else
	{
	  /*
	  p->setPen( g.base() );
	  p->setBrush( NoBrush );
	  p->drawRect( 1, 1, cellWidth( col )-2, cellHeight( row )-2 );
	  */
	}
    }
  
  p->setPen( oldPen );
  p->setBackgroundColor( oldBackground );
}

KRow *KRowTable::selectedRow()
{
	if( current_row == -1 )
		return NULL;
	return getRow( current_row );
}

bool KRowTable::insertRow( KRow *cell, int row )
{
	if( row < 0 || row >= (int) m_rowHeights.size() )
		return FALSE;
	if( (int) m_rows.size() <= row )
		m_rows.resize( row+1 );
	if( autoDelete() && m_rows[row] != NULL )
		delete m_rows[row];
	m_rows[row] = cell;
	if( autoUpdate() )
		repaint();
	return TRUE;
}

KRow *KRowTable::getRow( int row )
{
	if( (int) m_rows.size() <= row )
		return NULL;
	return m_rows[row];
}

void KRowTable::mousePressEvent( QMouseEvent *e )
{
  if( m_flags & SelectCell )
    setCurrentRow( findRow( e->pos().y() ), findCol( e->pos().x() ) );
  else if( m_flags & SelectFixed )
    setCurrentRow( findRow( e->pos().y() ), current_col );
  else
    setCurrentRow( findRow( e->pos().y() ), -1 );
  if( e->button() == RightButton )
    emit rightButtonClicked();
}

void KRowTable::mouseDoubleClickEvent( QMouseEvent * ) //e )
{
	if( current_col != -1 && current_row != -1 )
		emit selected( current_row, current_col );
	repaint();
}

void KRowTable::setCurrentRow( int row, int col )
{
	int old_row = current_row;
	current_row = row;
	int old_col = current_col;
	current_col = col;
	updateCell( old_row, old_col );
	updateCell( current_row, current_col, FALSE );
	emit highlighted( current_row, current_col );
	repaint();
}

void KRowTable::keyPressEvent( QKeyEvent *e )
{
  if( m_colWidths.size() == 0 )
    return;
  if( current_row == -1 )
    setCurrentRow( topCell(), current_col );
  
  int pageSize;
  
  switch( e->key() )
    {
    case Key_Up:
      if( current_row > 0 )
	{
	  setCurrentRow( current_row-1, current_col );
	  if( current_row < topCell() )
	    setTopCell( current_row );
	}
      break;
      
    case Key_Down:
      if( current_row < (int) m_rowHeights.size()-1 )
	{
	  setCurrentRow( current_row + 1, current_col );
	  if( current_row > lastRowVisible() )
	    setTopCell( topCell() + current_row - lastRowVisible() );
	}
      break;
      
    case Key_Next:
      pageSize = lastRowVisible() - topCell();
      if( rowIsVisible( current_row ) )
	setTopCell( QMIN( topCell() + pageSize, (int) m_rowHeights.size()-pageSize ) );
      else
	setTopCell( QMIN( current_row + pageSize, (int) m_rowHeights.size()-pageSize ) );
      setCurrentRow( QMIN( current_row + pageSize, (int) m_rowHeights.size()-1 ), current_col );
      break;
      
    case Key_Prior:
      pageSize = lastRowVisible() - topCell();
      if( rowIsVisible( current_row ) )
	setTopCell( QMAX( topCell() - pageSize, 0 ) );
      else
	setTopCell( QMAX( current_row - pageSize, 0 ) );
      setCurrentRow( QMAX( current_row - pageSize, 0 ), current_col );
      break;
      
    case Key_Return:
    case Key_Enter:
      if( current_row != -1 && current_col != -1 )
	emit selected( current_row, current_col );
      break;
      
	default:
	  e->ignore();
	  break;
    }
}

void KRowTable::setSelectColumn( int col )
{
	if( m_flags == SelectRow )
		col = -1;
	current_col = col;
	repaint();
}

int KRowTable::selectColumn()
{
	return current_col;
}
