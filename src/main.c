/* main.c - 경로 탐색 비교 실행
 *   make run                    비교 표 (n = 257, 지도 5종)
 *   ./src/main.out --csv        지도 모양별 + n 배가 측정을 csv로 (그래프용)
 *   ./src/main.out --visit K N  지도 K(open/random/maze/terrain/city), 크기 N에서
 *                               세 방식이 확장한 칸을 글자 그림으로 (그림용)
 *   ./src/main.out --map K N    지도 K, 크기 N의 칸 비용을 글자로 (# = 벽, 1~9 = 비용)
 *   ./src/main.out --weights    가중 A* (w = 1 ~ 5): 확장 칸 · 시간 · 비용 비 (최종 보고서)
 *   ./src/main.out --seeds      씨앗 10개로 지도별 · 크기별 반복 (평균 · 편차용)
 *   ./src/main.out --heapbench  힙 크기만 바꿔 가며 pop + push 한 쌍의 시간 (힙 크기 효과)
 *   ./src/main.out --padding    Dijkstra 힙에 안 꺼내지는 값을 덧넣어 힙만 키웠을 때의 시간
 *   ./src/main.out --open K N   확장 칸이 절반일 때 힙에 든 칸 (# 벽, o 확장, + open, . 안 봄)
 *   ./src/main.out --one A K N [P]  방식 A를 지도 K, 크기 N에서 한 번만 (P = 힙 덧넣기).
 *                               A = none이면 지도만 만든다. valgrind cachegrind로 캐시를 셀 때 씀
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "bench.h"
#include "grid.h"
#include "pathctx.h"

#define SEED 20261018UL

static MapKind mapKindFromKey(const char *key);

/* --- 사람이 읽는 표 ---------------------------------------------------- */

#define ROW_FORMAT "%-9s %9.3f %10zu %10zu %9zu %11zu B %8ld %6.3f %5s\n"
#define ROW_HEADER "방식        시간(ms)   확장 칸   힙/큐 넣기  open최대     추가메모리    경로비용  비용비   검증\n"
#define ROW_RULE   "-----------------------------------------------------------------------------------------------\n"

static long optimalCost(const Grid *g, int start, int goal) {
    PathStats s;
    dijkstraSolve(g, start, goal, &s, NULL, NULL);
    return s.found ? s.cost : -1;
}

static void reportTable(void) {
    const int n = 257;
    printf("=== 경로 탐색 비교: BFS · Dijkstra · A* ===\n");
    printf("%d x %d 격자, 4방향 이동, 출발 = 왼쪽 위, 도착 = 오른쪽 아래, 5회 평균\n", n, n);
    printf("비용비 = 찾은 경로 비용 / 최소 비용 (1.000이면 최적)\n");
    for (int k = 0; k < MAP_KIND_COUNT; k++) {
        Grid g;
        if (!makeMap(&g, n, (MapKind)k, SEED)) {
            return;
        }
        int start = 0, goal = n * n - 1;
        long best = optimalCost(&g, start, goal);
        printf("\n[%s]  최소 비용 %ld\n%s%s", mapKindName((MapKind)k), best, ROW_HEADER, ROW_RULE);
        for (size_t a = 0; a < PATH_ALGORITHM_COUNT; a++) {
            BenchResult r = benchRun(&PATH_ALGORITHMS[a], &g, start, goal, 5);
            printf(ROW_FORMAT, r.algo->name, r.millis, r.stats.expanded, r.stats.pushes,
                   r.stats.peakOpen, r.stats.extraBytes, r.stats.cost,
                   (double)r.stats.cost / (double)best, r.valid ? "ok" : "FAIL");
        }
        gridFree(&g);
    }
    printf("\n읽는 법\n");
    printf("  확장 칸   : 꺼내서 이웃을 본 칸 수. 시간보다 기계를 덜 탄다.\n");
    printf("  힙/큐 넣기: Dijkstra·A*는 같은 칸을 여러 번 넣을 수 있다 (lazy deletion).\n");
    printf("  추가메모리: 지도 밖에 malloc한 바이트. 힙은 가장 컸을 때 크기.\n");
    printf("  검증      : 경로가 이어지고 벽을 안 지나고 비용 합이 맞는지 (pathValid).\n");
}

/* --- 기계가 읽는 CSV --------------------------------------------------- */

static void csvRows(const char *scope, MapKind kind, int n, int reps) {
    Grid g;
    if (!makeMap(&g, n, kind, SEED)) {
        return;
    }
    int start = 0, goal = n * n - 1;
    long best = optimalCost(&g, start, goal);
    for (size_t a = 0; a < PATH_ALGORITHM_COUNT; a++) {
        BenchResult r = benchRun(&PATH_ALGORITHMS[a], &g, start, goal, reps);
        printf("%s,%s,%d,%s,%.4f,%zu,%zu,%zu,%zu,%ld,%zu,%ld,%d,%zu,%zu\n", scope,
               mapKindKey(kind), n, r.algo->name, r.millis, r.stats.expanded, r.stats.pushes,
               r.stats.peakOpen, r.stats.extraBytes, r.stats.cost, r.stats.steps, best, r.valid,
               r.stats.pops, r.stats.heapSteps);
        fflush(stdout);
    }
    gridFree(&g);
}

static void reportCsv(void) {
    static const int SIZES[] = {65, 129, 257, 513, 1025, 2049}; /* 미로 때문에 홀수 */
    printf("scope,map,n,algo,millis,expanded,pushes,peakOpen,extraBytes,cost,steps,"
           "optimalCost,valid,pops,heapSteps\n");
    for (int k = 0; k < MAP_KIND_COUNT; k++) {
        csvRows("kinds", (MapKind)k, 513, 5);
    }
    for (int k = 0; k < MAP_KIND_COUNT; k++) {
        for (size_t s = 0; s < sizeof(SIZES) / sizeof(SIZES[0]); s++) {
            csvRows("growth", (MapKind)k, SIZES[s], 3);
        }
    }
}

/* --- 최종 보고서용 추가 실험 ------------------------------------------- */

/* 가중 A*: w = num / den. h = w x 맨해튼 거리 x 최소 비용.
 * w = 1이면 A*와 같고, w가 커질수록 목표 쪽으로 더 서두른다 */
static void reportWeights(void) {
    static const long W_NUM[] = {1, 5, 3, 2, 3, 5}; /* w = 1, 1.25, 1.5, 2, 3, 5 */
    static const long W_DEN[] = {1, 4, 2, 1, 1, 1};
    const int n = 513, reps = 5;
    printf("map,n,w,millis,expanded,pushes,peakOpen,heapSteps,cost,optimalCost,valid\n");
    for (int k = 0; k < MAP_KIND_COUNT; k++) {
        Grid g;
        if (!makeMap(&g, n, (MapKind)k, SEED)) {
            return;
        }
        int start = 0, goal = n * n - 1;
        long best = optimalCost(&g, start, goal);
        long minCost = gridMinCost(&g);
        int *path = (int *)malloc((size_t)n * n * sizeof(int));
        for (size_t i = 0; path != NULL && i < sizeof(W_NUM) / sizeof(W_NUM[0]); i++) {
            PathStats st;
            size_t len = 0;
            clock_t spent = 0;
            for (int t = 0; t < reps; t++) {
                clock_t b = clock();
                bestFirstSearchWeighted(&g, start, goal, W_NUM[i] * minCost, W_DEN[i], &st, path,
                                        &len);
                spent += clock() - b;
            }
            int ok = st.found && pathValid(&g, start, goal, path, len, st.cost);
            printf("%s,%d,%.2f,%.4f,%zu,%zu,%zu,%zu,%ld,%ld,%d\n", mapKindKey((MapKind)k), n,
                   (double)W_NUM[i] / (double)W_DEN[i],
                   (double)spent * 1000.0 / CLOCKS_PER_SEC / reps, st.expanded, st.pushes,
                   st.peakOpen, st.heapSteps, st.cost, best, ok);
            fflush(stdout);
        }
        free(path);
        gridFree(&g);
    }
}

/* 씨앗 10개: 지도가 씨앗에 따라 달라지는 random · maze · terrain을 반복.
 * (open · city는 씨앗과 상관없이 같은 지도라 뺀다.)
 * 씨앗 간격 7919: random 지도가 이어지지 않으면 씨앗을 1씩 늘리므로 겹치지 않게 띄움 */
static void reportSeeds(void) {
    static const MapKind KINDS[] = {MAP_RANDOM, MAP_MAZE, MAP_TERRAIN};
    static const int SIZES[] = {65, 129, 257, 513, 1025};
    printf("map,n,seed,algo,millis,expanded,pushes,peakOpen,cost,optimalCost,valid\n");
    for (size_t k = 0; k < sizeof(KINDS) / sizeof(KINDS[0]); k++) {
        for (size_t s = 0; s < sizeof(SIZES) / sizeof(SIZES[0]); s++) {
            int n = SIZES[s];
            for (int i = 0; i < 10; i++) {
                unsigned long seed = SEED + 7919UL * (unsigned long)i;
                Grid g;
                if (!makeMap(&g, n, KINDS[k], seed)) {
                    return;
                }
                int start = 0, goal = n * n - 1;
                long best = optimalCost(&g, start, goal);
                for (size_t a = 0; a < PATH_ALGORITHM_COUNT; a++) {
                    BenchResult r = benchRun(&PATH_ALGORITHMS[a], &g, start, goal, 3);
                    printf("%s,%d,%lu,%s,%.4f,%zu,%zu,%zu,%ld,%ld,%d\n", mapKindKey(KINDS[k]), n,
                           seed, r.algo->name, r.millis, r.stats.expanded, r.stats.pushes,
                           r.stats.peakOpen, r.stats.cost, best, r.valid);
                }
                fflush(stdout);
                gridFree(&g);
            }
        }
    }
}

/* 힙 크기 효과: 크기 K인 힙을 만들어 두고 "가장 작은 것 꺼내고, 그보다 조금 큰 값 넣기"를
 * 반복해 크기를 K로 유지한다 (탐색 중 open이 하는 일과 같은 모양: 꺼낸 값 + 0~9를 넣음).
 * 한 쌍(pop + push)에 걸린 시간과 옮긴 횟수를 잰다. 지도 · 탐색과 상관없이 힙만 본다 */
static void reportHeapBench(void) {
    static const size_t SIZES[] = {1000, 4000, 16000, 64000, 256000, 1024000, 4096000};
    const size_t ops = 4000000;
    printf("size,bytes,nsPerPair,stepsPerPair,log2size\n");
    for (size_t s = 0; s < sizeof(SIZES) / sizeof(SIZES[0]); s++) {
        size_t k = SIZES[s];
        Heap h;
        Minstd rng;
        minstdSeed(&rng, SEED);
        if (!heapInit(&h, k + 1)) {
            return;
        }
        for (size_t i = 0; i < k; i++) {
            long f = (long)(minstdNext(&rng) % (unsigned long)(k * 4));
            heapPush(&h, (HeapItem){f, f, (int)i});
        }
        size_t steps0 = heapSiftSteps;
        clock_t b = clock();
        for (size_t i = 0; i < ops; i++) {
            HeapItem it = heapPop(&h);
            long f = it.f + 1 + (long)(minstdNext(&rng) % 9);
            heapPush(&h, (HeapItem){f, f, it.v});
        }
        double ns = (double)(clock() - b) * 1e9 / CLOCKS_PER_SEC / (double)ops;
        double lg = 0;
        for (size_t x = k; x > 1; x >>= 1) {
            lg += 1;
        }
        printf("%zu,%zu,%.2f,%.2f,%.0f\n", k, k * sizeof(HeapItem), ns,
               (double)(heapSiftSteps - steps0) / (double)ops, lg);
        fflush(stdout);
        heapFree(&h);
    }
}

/* 힙 크기만 키우기: 확장 순서 · 확장 칸 · 경로는 그대로이고 힙 원소 수만 늘어난다.
 * Dijkstra에 A*의 open 최대만큼 덧넣었을 때 A* 시간에 가까워지면 "힙이 커서 느리다"가 맞다 */
static void reportPadding(void) {
    static const MapKind KINDS[] = {MAP_CITY, MAP_TERRAIN};
    static const int SIZES[] = {1025, 2049};
    static const size_t PADS[] = {0, 10000, 100000, 300000, 1000000, 3000000};
    printf("map,n,algo,padding,millis,expanded,peakOpen,heapSteps,cost\n");
    for (size_t k = 0; k < sizeof(KINDS) / sizeof(KINDS[0]); k++) {
        for (size_t s = 0; s < sizeof(SIZES) / sizeof(SIZES[0]); s++) {
            int n = SIZES[s];
            Grid g;
            if (!makeMap(&g, n, KINDS[k], SEED)) {
                return;
            }
            int start = 0, goal = n * n - 1;
            for (size_t a = 1; a < PATH_ALGORITHM_COUNT; a++) { /* dijkstra, astar */
                for (size_t p = 0; p < sizeof(PADS) / sizeof(PADS[0]); p++) {
                    if (a == 2 && p > 0) {
                        break; /* A*는 덧넣지 않은 기준값만 */
                    }
                    heapPadding = PADS[p];
                    BenchResult r = benchRun(&PATH_ALGORITHMS[a], &g, start, goal, 3);
                    heapPadding = 0;
                    printf("%s,%d,%s,%zu,%.4f,%zu,%zu,%zu,%ld\n", mapKindKey(KINDS[k]), n,
                           r.algo->name, PADS[p], r.millis, r.stats.expanded, r.stats.peakOpen,
                           r.stats.heapSteps, r.stats.cost);
                    fflush(stdout);
                }
            }
            gridFree(&g);
        }
    }
}

/* 확장이 절반쯤 됐을 때 open(힙)에 든 칸. Dijkstra · A*만.
 * 한 방식마다 "# algo expandedTotal snapshotAt openCells open1 open3 open7" 줄 다음 n줄.
 * open1/3/7 = open에 든 칸 중 비용이 1 · 3 · 7인 칸 수 (도로망에서 어느 칸이 쌓이나) */
static void reportOpen(const char *key, int n) {
    MapKind kind = mapKindFromKey(key);
    Grid g;
    if (kind == MAP_KIND_COUNT || n < 3 || !makeMap(&g, n, kind, SEED)) {
        fprintf(stderr, "사용법: --open open|random|maze|terrain|city N\n");
        return;
    }
    size_t cells = (size_t)n * (size_t)n;
    unsigned char *snap = (unsigned char *)calloc(cells, 1);
    if (snap == NULL) {
        gridFree(&g);
        return;
    }
    for (size_t a = 1; a < PATH_ALGORITHM_COUNT; a++) {
        PathStats s;
        PATH_ALGORITHMS[a].solve(&g, 0, (int)cells - 1, &s, NULL, NULL);
        size_t half = s.expanded / 2;
        memset(snap, 0, cells);
        openSnapshotAt = half;
        openSnapshot = snap;
        PATH_ALGORITHMS[a].solve(&g, 0, (int)cells - 1, &s, NULL, NULL);
        openSnapshot = NULL;
        size_t cnt = 0, byCost[CELL_MAX_COST + 1] = {0};
        for (size_t i = 0; i < cells; i++) {
            if (snap[i] == 1) {
                cnt++;
                byCost[g.cost[i]]++;
            }
        }
        printf("# %s %zu %zu %zu %zu %zu %zu\n", PATH_ALGORITHMS[a].name, s.expanded, half, cnt,
               byCost[1], byCost[3], byCost[7]);
        for (int y = 0; y < n; y++) {
            for (int x = 0; x < n; x++) {
                int v = y * n + x;
                putchar(g.cost[v] == CELL_WALL ? '#' : snap[v] == 1 ? '+' : snap[v] == 2 ? 'o' : '.');
            }
            putchar('\n');
        }
    }
    free(snap);
    gridFree(&g);
}

/* 한 번만 돌리고 확장 순서의 "멀리 뛰기"를 잰다.
 * jump = 연달아 확장한 두 칸의 행 차이가 2 이상인 비율. 한 행이 n칸이라 행이 멀면
 * dist · parent · closed 배열에서 서로 먼 곳을 읽게 된다 (캐시에 안 남아 있을 가능성이 큼) */
static void reportOne(const char *algo, const char *key, int n, size_t padding) {
    MapKind kind = mapKindFromKey(key);
    Grid g;
    if (kind == MAP_KIND_COUNT || n < 3 || !makeMap(&g, n, kind, SEED)) {
        fprintf(stderr, "사용법: --one bfs|dijkstra|astar|none open|random|maze|terrain|city N [P]\n");
        return;
    }
    size_t cells = (size_t)n * (size_t)n;
    for (size_t a = 0; a < PATH_ALGORITHM_COUNT; a++) {
        if (strcmp(PATH_ALGORITHMS[a].name, algo) != 0) {
            continue;
        }
        int *order = (int *)malloc(cells * sizeof(int));
        PathStats s;
        heapPadding = padding;
        pathExpandOrder = order;
        PATH_ALGORITHMS[a].solve(&g, 0, (int)cells - 1, &s, NULL, NULL);
        pathExpandOrder = NULL;
        heapPadding = 0;
        size_t far = 0;
        double rowSum = 0;
        for (size_t i = 1; order != NULL && i < s.expanded; i++) {
            int d = abs(order[i] / n - order[i - 1] / n);
            rowSum += d;
            far += d >= 2;
        }
        printf("%s,%s,%d,%zu,%zu,%zu,%zu,%.4f,%.2f\n", algo, key, n, padding, s.expanded,
               s.peakOpen, s.heapSteps, s.expanded > 1 ? (double)far / (double)(s.expanded - 1) : 0,
               s.expanded > 1 ? rowSum / (double)(s.expanded - 1) : 0);
        free(order);
    }
    gridFree(&g);
}

/* --- 확장한 칸 그림 ------------------------------------------------------ */

/* 한 방식마다 "# algo cost expanded" 줄 다음 n줄:
 *   # 벽, . 안 본 칸, o 확장한 칸, * 찾은 경로 */
static void reportVisit(const char *key, int n) {
    MapKind kind = mapKindFromKey(key);
    Grid g;
    if (kind == MAP_KIND_COUNT || n < 3 || !makeMap(&g, n, kind, SEED)) {
        fprintf(stderr, "사용법: --visit open|random|maze|terrain|city N\n");
        return;
    }
    size_t cells = (size_t)n * (size_t)n;
    unsigned char *mark = (unsigned char *)calloc(cells, 1);
    int *path = (int *)malloc(cells * sizeof(int));
    if (mark == NULL || path == NULL) {
        free(mark);
        free(path);
        gridFree(&g);
        return;
    }
    for (size_t a = 0; a < PATH_ALGORITHM_COUNT; a++) {
        PathStats s;
        size_t len = 0;
        memset(mark, 0, cells);
        pathVisitMark = mark;
        PATH_ALGORITHMS[a].solve(&g, 0, (int)cells - 1, &s, path, &len);
        pathVisitMark = NULL;
        for (size_t i = 0; i < len; i++) {
            mark[path[i]] = 2;
        }
        printf("# %s %ld %zu\n", PATH_ALGORITHMS[a].name, s.cost, s.expanded);
        for (int y = 0; y < n; y++) {
            for (int x = 0; x < n; x++) {
                int v = y * n + x;
                putchar(g.cost[v] == CELL_WALL ? '#' : mark[v] == 2 ? '*' : mark[v] ? 'o' : '.');
            }
            putchar('\n');
        }
    }
    free(mark);
    free(path);
    gridFree(&g);
}

static MapKind mapKindFromKey(const char *key) {
    for (int k = 0; k < MAP_KIND_COUNT; k++) {
        if (strcmp(mapKindKey((MapKind)k), key) == 0) {
            return (MapKind)k;
        }
    }
    return MAP_KIND_COUNT;
}

static void reportMap(const char *key, int n) {
    MapKind kind = mapKindFromKey(key);
    Grid g;
    if (kind == MAP_KIND_COUNT || n < 3 || !makeMap(&g, n, kind, SEED)) {
        fprintf(stderr, "사용법: --map open|random|maze|terrain|city N\n");
        return;
    }
    for (int y = 0; y < n; y++) {
        for (int x = 0; x < n; x++) {
            int c = g.cost[y * n + x];
            putchar(c == CELL_WALL ? '#' : '0' + c);
        }
        putchar('\n');
    }
    gridFree(&g);
}

int main(int argc, char **argv) {
    if (argc > 3 && strcmp(argv[1], "--map") == 0) {
        reportMap(argv[2], atoi(argv[3]));
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--csv") == 0) {
        reportCsv();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--weights") == 0) {
        reportWeights();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--seeds") == 0) {
        reportSeeds();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--heapbench") == 0) {
        reportHeapBench();
        return 0;
    }
    if (argc > 4 && strcmp(argv[1], "--one") == 0) {
        reportOne(argv[2], argv[3], atoi(argv[4]),
                  argc > 5 ? (size_t)strtoul(argv[5], NULL, 10) : 0);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--padding") == 0) {
        reportPadding();
        return 0;
    }
    if (argc > 3 && strcmp(argv[1], "--open") == 0) {
        reportOpen(argv[2], atoi(argv[3]));
        return 0;
    }
    if (argc > 3 && strcmp(argv[1], "--visit") == 0) {
        reportVisit(argv[2], atoi(argv[3]));
        return 0;
    }
    reportTable();
    return 0;
}
