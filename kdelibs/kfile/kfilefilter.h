//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#ifndef _KFILEFILTER_H
#define _KFILEFILTER_H

#include <qcombobox.h>

class QStrList;

class KFileFilter : public QComboBox 
{
    Q_OBJECT

 public:
    KFileFilter(QWidget *parent= 0, const char *name= 0);
    ~KFileFilter();

    void setFilter(const char *filter);
    QString currentFilter();

 protected:
    QStrList *filters;

 protected slots:
    void changed(int index);

 signals:
    void filterChanged();
};

#endif
