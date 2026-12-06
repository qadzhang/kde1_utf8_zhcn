/*
 * Warwick Allison 1/07/95 - Lists with public head/next.
 */

//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "QwPublicList.h"

template <class T>
void QwPublicList<T>::append(QwPublicList<T>* a)
{
    QwPublicList<T>** cursor=&next;
    while ((*cursor)->next) cursor=&(*cursor)->next;
    *cursor=a;
}

template <class T>
void QwPublicList<T>::uniqueify(int compare(const T&, const T&))
{
    QwPublicList<T>* cursor=this;
    while (cursor) {
        while (cursor->next && compare(cursor->next->element,cursor->element)==0) {
            QwPublicList<T>* t=cursor->next;
            cursor->next=cursor->next->next;
            t->next=0;
            delete t;
        }
        cursor=cursor->next;
    }
}

template <class T>
void QwPublicList<T>::uniqueify()
{
    QwPublicList<T>* cursor=this;
    while (cursor) {
        while (cursor->next && cursor->next->element==cursor->element) {
            QwPublicList<T>* t=cursor->next;
            cursor->next=cursor->next->next;
            t->next=0;
            delete t;
        }
        cursor=cursor->next;
    }
}

template <class T>
int QwPublicList<T>::size() const
{
    // 中文说明：下面的 `if (!this)` 是"空 this"惯用法（未定义行为），优化器可将其折叠——
    // 调用方必须保证 this 非空；唯一的调用方 sort() 已在调用前判空（理由见该函数）
    if (!this) return 0;

    int count=1;

    for (QwPublicList<T>* cursor=next; cursor; cursor=cursor->next)
        count++;

    return count;
}

/* ┌─ What : 复制整条链表（逐节点深拷贝，返回新链表的头）
   │  Why  : 原实现在函数体里判 `if (!this) return 0;`，并靠 `next->copy()` 在空指针上调用成员函数来
   │         结束递归——"空 this"惯用法，1990 年代的编译器照做。这是未定义行为：GCC 12 在 -O1/-O2 下
   │         直接把该判定折叠掉（真实二进制里 copy() 一上来就读 this->next 与 next->next），
   │         复制到表尾即段错误。独立测试（不依赖显示，-O2）：原实现复制 5 节点链表崩溃，改后正常
   │  Who  : QwSpriteFieldIterator::newList / protectFromChange（"受保护"的遍历与 all() 要用副本）
   │  When : Pix 遍历被 protectFromChange 之后换块，或 all() 的迭代换块
   │  Where: QwPublicList.cpp；How  : 伪代码——next 非空则递归复制 next，否则以空指针收尾；
   │         不再在空指针上调用成员（调用方须自行判空，见 QwSpriteField.cpp 的两处调用）
  */
template <class T>
QwPublicList<T>* QwPublicList<T>::copy() const
{
    // 中文更正：原为 if (!this) return 0; else return new QwPublicList<T>(element,next->copy());
    //（在空指针上调用成员，判定会被优化器折叠）
    return next ? new QwPublicList<T>(element, next->copy()) : new QwPublicList<T>(element, 0);
}

template<class T>
void PLqsort(QwPublicList<T>* array[], int l, int r, int compare(void*,void*), bool ascending_not_descending)
{
    if (r>l) {
        QwPublicList<T>* v=array[r];
        int i=l-1, j=r;
        for (;;) {
            if (ascending_not_descending) {
                while (compare(&array[++i]->element,&v->element)<0)
                    ;
                while (j>i && compare(&array[--j]->element,&v->element)>0)
                    ;
            } else {
                while (compare(&array[++i]->element,&v->element)>0)
                    ;
                while (j>i && compare(&array[--j]->element,&v->element)<0)
                    ;
            }

            if (i >= j)
                break;
            QwPublicList<T>* t=array[i];
            array[i]=array[j];
            array[j]=t;
        }
        QwPublicList<T>* t=array[i];
        array[i]=array[r];
        array[r]=t;

        PLqsort(array,l,i-1,compare,ascending_not_descending);
        PLqsort(array,i+1,r,compare,ascending_not_descending);
    }
}

template<class T>
void sort(QwPublicList<T>*& list, int compare(void*, void*), bool ascending_not_descending)
{
    // XXX YUCK!  Convert to array to sort with quicksort...
    // XXX    Better to use a list-based sort (merge?).

    /* ┌─ What : 排序前先取链表长度；链表头为空（空块）时直接返回
       │  Why  : 原写作 list->size()，而 size() 靠函数体里的 `if (!this) return 0;` 容忍空指针——
       │         "空 this"惯用法属未定义行为，GCC 12 在 -O1/-O2 下把该判定折叠掉（真实二进制里
       │         sort() 第一条指令就解引用链表头）。QwSpriteField::listAtChunkTopFirst 对每个被遍历到的
       │         块无条件调用本函数，块里没有图形时链表头为空 → 段错误。
       │         独立测试（不依赖显示，-O2）：原实现 ::sort(0, …) 立即崩溃，改后正常
       │  Who  : QwSpriteField::listAtChunkTopFirst（Pix 遍历每进入一个新块调用一次）
       │  When : 遍历范围内出现空块时——QwSpriteField::topAt / lookIn 查没有图形的区域、已 hide() 的
       │         精灵再做查询、或按别的位置查询 neighbourhood(x,y)。kasteroids 原有一处可达：被另一发
       │         子弹打中而 hide() 却仍留在弹链表里的子弹，下一拍再做 neighbourhood()，所在块多半是空的
       │         （该源头已在 view.cpp 一并修掉；本处是库的根治）
       │  Where: 本函数开头；How  : 伪代码——链表头非空才调 size()，否则长度按 0
      */
    int s = list ? list->size() : 0;    // 中文更正：原为 list->size()（空块的头为空指针）

    if (!s) return;

    QwPublicList<T>** array = new QwPublicList<T>*[s];
    QwPublicList<T>* cursor=list;
    int i;
    for (i=0; i<s; i++) {
        array[i]=cursor;
        cursor=cursor->next;
    }
    PLqsort(array,0,s-1,compare,ascending_not_descending);
    cursor=list=array[0];
    for (i=0; i<s-1; i++) {
        cursor=array[i];
        cursor->next=array[i+1];
    }
    cursor=array[s-1];
    cursor->next=0;
    delete [] array;
}

template<class T>
QwPublicList<T>* remove(T g, QwPublicList<T>*& list)
{
    QwPublicList<T>** cursor=&list;

    while ((*cursor) && (*cursor)->element != g) {
        cursor=&(*cursor)->next;
    }

    QwPublicList<T>* result=*cursor;

    if (result) {
        *cursor=result->next;
        result->next=0;
    }

    return result;
}

template<class T>
QwPublicList<T>* remove(QwPublicList<T>* e, QwPublicList<T>*& list)
{
    QwPublicList<T>** cursor=&list;

    while ((*cursor) && (*cursor) != e) {
        cursor=&(*cursor)->next;
    }

    QwPublicList<T>* result=*cursor;

    if (result) {
        *cursor=result->next;
        result->next=0;
    }

    return result;
}

template <class T>
bool QwPublicList<T>::isOrdered(int compare(const T&, const T&)) const
{
    const QwPublicList<T>* cursor=this;
    while (cursor) {
        if (cursor->next) {
            if (compare(cursor->element, cursor->next->element)>0) {
                return FALSE;
            }
        }
        cursor=cursor->next;
    }
    return TRUE;
}

template <class T>
bool QwPublicList<T>::allDistinct() const
{
    const QwPublicList<T>* cursor=this;
    while (cursor) {
        if (cursor->next) {
            if (cursor->element==cursor->next->element) {
                return FALSE;
            }
        }
        cursor=cursor->next;
    }
    return TRUE;
}
