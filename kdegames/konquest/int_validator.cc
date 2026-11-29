//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#include <limits.h>

#include "int_validator.h"
#include "int_validator.moc"

IntValidator::IntValidator( QWidget *parent, const char *name ) :
    QValidator( parent, name )
{
#ifdef INT_MIN
    v_bottom = INT_MIN;
#else
    v_bottom = ~INT_MAX;
#endif
    v_top = INT_MIN;
}

IntValidator::IntValidator( int bottom, int top, QWidget *parent, const char *name ) :
QValidator( parent, name )
{
    v_bottom = bottom;
    v_top = top;
}

IntValidator::~IntValidator() {}

TQValidator::State
IntValidator::validate( TQString &input, int & ) const
{
    if( input.isEmpty() ) {
        return TQValidator::Intermediate;  /* TQt3 迁移：Valid→Intermediate */
    } else {
        bool ok;

        int value = input.toInt( &ok );

        if( !ok )
            return TQValidator::Invalid;

        if( value < v_bottom || value > v_top )
            return TQValidator::Intermediate;  /* TQt3 迁移：Valid→Intermediate */

        return TQValidator::Acceptable;
    }
}

void
IntValidator::setRange( int b, int t )
{
    v_bottom = b;
    v_top = t;
}


