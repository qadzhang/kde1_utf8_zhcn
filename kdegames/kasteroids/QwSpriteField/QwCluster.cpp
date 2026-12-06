//   Modified for the KDE1 Revival Project, 2026
//   Maintainer: <维护者姓名> <邮箱>
//   Modifications written with GLM-5.4 (Z.ai)
#include "QwCluster.h"

static
void include(QRect& r, const QRect& rect)
{
    if (rect.left()<r.left()) {
            r.setLeft(rect.left());
    }
    if (rect.right()>r.right()) {
            r.setRight(rect.right());
    }
    if (rect.top()<r.top()) {
            r.setTop(rect.top());
    }
    if (rect.bottom()>r.bottom()) {
            r.setBottom(rect.bottom());
    }
}

/*
A QwClusterizer groups rectangles (QRects) into non-overlapping rectangles
by a merging heuristic.
*/
QwClusterizer::QwClusterizer(int maxclusters) :
    cluster(new QRect[maxclusters]),
    count(0),
    max(maxclusters)
{ }

QwClusterizer::~QwClusterizer()
{
    delete [] cluster;
}

void QwClusterizer::clear()
{
    count=0;
}

void QwClusterizer::add(int x, int y)
{
    add(QRect(x,y,1,1));
}

void QwClusterizer::add(int x, int y, int w, int h)
{
    add(QRect(x,y,w,h));
}

void QwClusterizer::add(const QRect& rect)
{
    QRect biggerrect(rect.x()-1,rect.y()-1,rect.width()+2,rect.height()+2);

    //assert(rect.width()>0 && rect.height()>0);

    int cursor;

    for (cursor=0; cursor<count; cursor++) {
        if (cluster[cursor].contains(rect)) {
            // Wholly contained already.
            return;
        }
    }

    int lowestcost=9999999;
    int cheapest=-1;
    for (cursor=0; cursor<count; cursor++) {
        if (cluster[cursor].intersects(biggerrect)) {
            QRect larger=cluster[cursor];
            include(larger,rect);
            int cost=larger.width()*larger.height()
                    - cluster[cursor].width()*cluster[cursor].height();

            if (cost < lowestcost) {
                bool bad=FALSE;
                for (int c=0; c<count && !bad; c++) {
                    bad=cluster[c].intersects(larger) && c!=cursor;
                }
                if (!bad) {
                    cheapest=cursor;
                    lowestcost=cost;
                }
            }
        }
    }
    if (cheapest>=0) {
        include(cluster[cheapest],rect);
        return;
    }

    if (count < max) {
        cluster[count++]=rect;
        return;
    }

    /* ┌─ What : 簇满员（count == max）后的落位——并入最省面积的簇，或合并两个簇后把新矩形放进腾出的格子
       │  Why  : 原实现这一段有三处缺陷，独立测试（不依赖显示，max=5 时第 9 个矩形即触发）已证实：
       │         ① 合并候选的冲突检查误用循环变量 cursor（第二轮循环退出后恒等于 count），"合并后会压到
       │            第三个簇"的判断因此永远为真——合并分支实际不可达，满员后只会把簇越并越大；
       │         ② 兜底分支 include(cluster[cheapest], rect) 在 cheapest 为 -1（任何簇扩大都会压到别的簇）
       │            时写 cluster[-1]：越过堆块左边界 16 字节，破坏 malloc 的块头——同拍 drawArea 析构
       │            QwClusterizer 时 free() 即中止（free(): invalid size），或更晚才崩溃；
       │         ③ 合并分支 cluster[cheapestmerge2]=cluster[count--] 读的是下标 count（越界一格）的陈旧
       │            矩形，且新矩形没有入簇——该块的 changed 标记已被 drawArea 清掉，改动永远不会被重画（残影）。
       │  Who  : QwSpriteField::drawArea（每拍把脏块聚成矩形，QwClusterizer(maxclusters)）与
       │         QwSpriteField::update（各视图可见区）；kasteroids 的 maxclusters 为缺省 100
       │  When : 仅 count == max 时进入（kasteroids 场面最挤时——高关卡五块大石头全裂开、爆炸碎片、
       │         子弹同时分散在场——脏块组可达 100）；count < max 走上面的分支，行为不变
       │  Where: QwClusterizer::add 末段
       │  How  : 伪代码——
       │         1. 在现有簇里找"扩大后不压到别的簇"的最省面积者 → cheapest；
       │            同时记下不管冲突时最省面积者 → anycheapest（第 5 步兜底）
       │         2. 找"合并后不压到别的簇"的最省面积的两簇 → merge1 / merge2
       │            （冲突检查排除这两个簇自身）
       │         3. 有合并且比 cheapest 更省 → merge1 吞并 merge2，merge2 的格子放新矩形（count 不变）
       │         4. 否则有 cheapest → 并入 cheapest
       │         5. 否则（两样都没有）→ 并入 anycheapest（簇重叠只是多重画一次，不出界）；
       │            连它也没有（max <= 0，一个簇都没有）→ 直接返回
      */
    // Do cheapest of:
    //     add to closest cluster
    //     do cheapest cluster merge, add to new cluster

    lowestcost=9999999;
    cheapest=-1;
    int anycheapest=-1;     // 不管冲突时最省面积的簇（见第 5 步）
    int anycost=9999999;
    for (cursor=0; cursor<count; cursor++) {
        QRect larger=cluster[cursor];
        include(larger,rect);
        int cost=larger.width()*larger.height()
                - cluster[cursor].width()*cluster[cursor].height();
        if (cost < anycost) {
            anycheapest=cursor;
            anycost=cost;
        }
        if (cost < lowestcost) {
            bool bad=FALSE;
            for (int c=0; c<count && !bad; c++) {
                bad=cluster[c].intersects(larger) && c!=cursor;
            }
            if (!bad) {
                cheapest=cursor;
                lowestcost=cost;
            }
        }
    }

    // XXX could make an heuristic guess as to whether we
    // XXX need to bother looking for a cheap merge.

    int cheapestmerge1=-1;
    int cheapestmerge2=-1;

    for (int merge1=0; merge1<count; merge1++) {
        for (int merge2=0; merge2<count; merge2++) {
            if (merge1!=merge2) {
                QRect larger=cluster[merge1];
                include(larger,cluster[merge2]);
                int cost=larger.width()*larger.height()
                    - cluster[merge1].width()*cluster[merge1].height()
                    - cluster[merge2].width()*cluster[merge2].height();
                if (cost < lowestcost) {
                    bool bad=FALSE;
                    // 中文更正：原为 c!=cursor（cursor 出上面临近循环后恒等于 count，判断永远为真，
                    // 合并分支不可达）——应排除参与合并的两个簇自身
                    for (int c=0; c<count && !bad; c++) {
                        bad=cluster[c].intersects(larger) && c!=merge1 && c!=merge2;
                    }
                    if (!bad) {
                        cheapestmerge1=merge1;
                        cheapestmerge2=merge2;
                        lowestcost=cost;
                    }
                }
            }
        }
    }

    if (cheapestmerge1>=0) {
        include(cluster[cheapestmerge1],cluster[cheapestmerge2]);
        // 中文更正：原为 cluster[cheapestmerge2]=cluster[count--]——读下标 count（越界一格）的陈旧矩形，
        // 且新矩形没有入簇（其所在块的改动永不重画）；合并腾出的格子应直接放新矩形
        cluster[cheapestmerge2]=rect;
    } else {
        // if (!cheapest) debugRectangles(rect);
        // 中文更正：原直接 include(cluster[cheapest], rect)，cheapest 为 -1 时写 cluster[-1]（堆越界）；
        // 没有不冲突的扩大方案时退到"不管冲突最省面积"的簇，一个簇都没有（max <= 0）则不入簇
        if ( cheapest < 0 )
            cheapest = anycheapest;
        if ( cheapest < 0 )
            return;
        include(cluster[cheapest],rect);
    }

    // NB: clusters do not intersect (or intersection will
    //     overwrite).  This is a result of the above algorithm,
    //     given the assumption that (x,y) are ordered topleft
    //     to bottomright.
}

const QRect& QwClusterizer::operator[](int i)
{
    return cluster[i];
}
