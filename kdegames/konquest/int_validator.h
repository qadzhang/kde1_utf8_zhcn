//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#ifndef _INT_VALIDATOR_H_
#define _INT_VALIDATOR_H_

#include <qvalidator.h>


class IntValidator : public QValidator
{
    Q_OBJECT

public:
    IntValidator( QWidget *parent, const char *name = 0 );
    IntValidator( int bottom, int top, QWidget *parent, const char *name = 0 );

    virtual ~IntValidator();

    TQValidator::State validate( TQString &, int & ) const;  /* TQt3 迁移：validate 为 const 纯虚 */
    
    virtual void setRange( int bottom, int top );

    int bottom() const { return v_bottom; };
    int top() const { return v_top; };

private:
    int v_bottom, v_top;
};



#endif /* _INT_VALIDATOR_H_ */

