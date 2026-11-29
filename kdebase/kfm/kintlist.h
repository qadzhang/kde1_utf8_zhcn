//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.3 (Z.ai)
#ifndef _kintlist_h
#define _kintlist_h

#include <qlist.h>

typedef QList<int> BaseIntList; 

class KIntList : public BaseIntList
{
  public:
    KIntList() : BaseIntList(){ }
    virtual ~KIntList() { }

  protected:
    virtual int compareItems( TQPtrCollection::Item item1, TQPtrCollection::Item item2);
};

#endif //_kintlist_h
