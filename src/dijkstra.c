/* dijkstra.c - Dijkstra와 A*가 같이 쓰는 최선 우선 탐색 + Dijkstra 입구
 *
 * 힙에서 f가 가장 작은 칸을 꺼내 확정(closed)하고, 이웃의 dist를 줄일 수 있으면 줄여서 힙에 넣는다.
 *   Dijkstra : f = g            (출발부터 지금까지 비용)
 *   A*       : f = g + h        (h = 남은 맨해튼 거리 x 칸 최소 비용, 과대평가하지 않음)
 * 힙에서 원소를 지우거나 줄이는 대신, 새 값을 한 번 더 넣고 꺼낼 때 이미 확정된 칸이면 버린다
 * (lazy deletion). 그래서 pushes가 확장 수보다 많을 수 있다. */
#include <limits.h>
#include <stdlib.h>

#include "grid.h"
#include "pathctx.h"

static long heuristic(const Grid *g, int v, int goal, long num) {
    int dx = abs(v % g->w - goal % g->w);
    int dy = abs(v / g->w - goal / g->w);
    return num * (dx + dy);
}

int bestFirstSearch(const Grid *g, int start, int goal, int hUnit, PathStats *stats, int *path,
                    size_t *pathLen) {
    return bestFirstSearchWeighted(g, start, goal, hUnit, 1, stats, path, pathLen);
}

int bestFirstSearchWeighted(const Grid *g, int start, int goal, long num, long den,
                            PathStats *stats, int *path, size_t *pathLen) {
    PathStats local;
    if (stats == NULL) {
        stats = &local;
    }
    pathStatsReset(stats);
    if (pathLen != NULL) {
        *pathLen = 0;
    }
    size_t n = (size_t)g->w * (size_t)g->h;
    if (g->cost[start] == CELL_WALL || g->cost[goal] == CELL_WALL) {
        return 0;
    }

    long *dist = (long *)malloc(n * sizeof(long));
    int *parent = (int *)malloc(n * sizeof(int));
    unsigned char *closed = (unsigned char *)calloc(n, 1);
    Heap open;
    int heapOk = heapInit(&open, 1024);
    if (dist == NULL || parent == NULL || closed == NULL || !heapOk) {
        free(dist);
        free(parent);
        free(closed);
        if (heapOk) {
            heapFree(&open);
        }
        return 0;
    }
    for (size_t i = 0; i < n; i++) {
        dist[i] = LONG_MAX;
        parent[i] = -1;
    }

    dist[start] = 0;
    parent[start] = start;
    if (heapPadding > 0) {
        /* 실험용 덧넣기: 서로 다른 아주 큰 f라 탐색이 끝날 때까지 안 꺼내진다 (v = -1) */
        Minstd pad;
        minstdSeed(&pad, 12345);
        for (size_t i = 0; i < heapPadding; i++) {
            long f = LONG_MAX / 2 + (long)minstdNext(&pad);
            if (!heapPush(&open, (HeapItem){f, 0, -1})) {
                break;
            }
        }
    }
    size_t base = open.size; /* 덧넣은 것은 open 크기 측정에서 뺀다 */
    size_t sift0 = heapSiftSteps;
    heapPush(&open, (HeapItem){heuristic(g, start, goal, num), 0, start});
    stats->pushes = 1;
    stats->peakOpen = 1;

    while (open.size > base) {
        HeapItem it = heapPop(&open);
        stats->pops++;
        int v = it.v;
        if (v < 0) {
            break; /* 덧넣은 값까지 왔다 = 진짜 원소가 다 떨어짐 */
        }
        if (closed[v]) {
            continue; /* 더 싼 값으로 이미 확정된 칸의 옛 기록 */
        }
        closed[v] = 1;
        stats->expanded++;
        if (pathVisitMark != NULL) {
            pathVisitMark[v] = 1;
        }
        if (pathExpandOrder != NULL) {
            pathExpandOrder[stats->expanded - 1] = v;
        }
        if (openSnapshot != NULL && stats->expanded == openSnapshotAt) {
            for (size_t i = 0; i < n; i++) {
                if (closed[i]) {
                    openSnapshot[i] = 2; /* 그 순간까지 확장(확정)한 칸 */
                }
            }
            for (size_t i = 0; i < open.size; i++) {
                if (open.items[i].v >= 0 && !closed[open.items[i].v]) {
                    openSnapshot[open.items[i].v] = 1;
                }
            }
        }
        if (v == goal) {
            pathFinish(g, parent, start, goal, stats, path, pathLen);
            break;
        }
        for (int d = 0; d < 4; d++) {
            int u = gridNeighbor(g, v, d);
            if (u < 0 || closed[u]) {
                continue;
            }
            long nd = dist[v] + g->cost[u];
            if (nd < dist[u]) {
                dist[u] = nd;
                parent[u] = v;
                if (!heapPush(&open, (HeapItem){den * nd + heuristic(g, u, goal, num), nd, u})) {
                    open.size = base; /* 메모리 부족: 못 찾은 것으로 끝낸다 */
                    break;
                }
                stats->pushes++;
            }
        }
        if (open.size - base > stats->peakOpen) {
            stats->peakOpen = open.size - base;
        }
    }
    stats->heapSteps = heapSiftSteps - sift0;
    /* 힙은 줄어들지 않으므로 끝났을 때 cap이 가장 컸을 때의 크기다 */
    stats->extraBytes = n * (sizeof(long) + sizeof(int) + 1) + open.cap * sizeof(HeapItem);
    free(dist);
    free(parent);
    free(closed);
    heapFree(&open);
    return stats->found;
}

int dijkstraSolve(const Grid *g, int start, int goal, PathStats *stats, int *path,
                  size_t *pathLen) {
    return bestFirstSearch(g, start, goal, 0, stats, path, pathLen);
}
