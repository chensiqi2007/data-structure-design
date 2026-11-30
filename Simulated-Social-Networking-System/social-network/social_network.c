/*
 * social_network.c —— 基于邻接表（无向图）的社交网络好友关系系统
 *
 * 编译（MinGW-w64 / gcc）：
 *   gcc -std=c11 -Wall -Wextra -O2 -finput-charset=UTF-8 -fexec-charset=UTF-8 \
 *       social_network.c -o social_network
 *
 * 设计要点
 *   1. 顶点是用户，边是好友关系；无向图，因此一条边要在两个人的邻接表里各存一次。
 *   2. 邻接表用「头插法」维护：addFriend 均摊 O(1)，查重与 removeFriend 为 O(度)。
 *   3. 数据层函数只返回状态码、不打印任何提示；所有提示由交互层统一输出，
 *      这样核心逻辑可以脱离菜单被测试，也便于以后换成文件 / 网络接口。
 *   4. 用户 ID 取值范围是 1..MAX_USERS-1（索引 0 空置），任何对外接口先做
 *      范围校验 + 存在性校验，避免原示例里 users[1000] 越界这类未定义行为。
 *   5. edgeCount 由 addFriend / removeFriend 维护，统计边数是 O(1)，
 *      不再「把所有度数加起来除以 2」。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>

#ifdef _WIN32
#include <windows.h>
#endif

/* ================================ 常量 ================================ */

#define MAX_USERS     1000                     /* 用户容量上限，合法 ID 为 1..MAX_USERS-1 */
#define MAX_NAME_LEN  64                       /* 用户名最大字节数（含结尾 '\0'） */
#define DATA_FILE     "social_network_data.txt" /* 默认持久化文件（与可执行文件同目录） */

/* findShortestPath 的返回码，与「度数」区分开 */
#define PATH_UNREACHABLE (-1)
#define PATH_INVALID     (-2)

/* =============================== 状态码 =============================== */

typedef enum {
    ST_OK = 0,                  /* 成功 */
    ST_ERR_ARG,                 /* 参数非法：空指针、越界 ID、空名字 */
    ST_ERR_MEMORY,              /* malloc 失败 */
    ST_ERR_USER_NOT_FOUND,      /* 用户不存在 */
    ST_ERR_SELF_FRIEND,         /* 不能把自己加为好友 */
    ST_ERR_DUPLICATE,           /* 已经是好友 / 重复数据 */
    ST_ERR_NOT_FRIEND,          /* 本来就不是好友 */
    ST_ERR_INCONSISTENT,        /* 只存在单向边，数据已损坏但本次已修复 */
    ST_ERR_LIMIT,               /* 用户数量达到上限 */
    ST_ERR_FILE_FORMAT,         /* 数据文件格式错误 */
    ST_ERR_IO                   /* 文件读写失败 */
} Status;

static const char* statusText(Status status)
{
    switch (status) {
    case ST_OK:                 return "操作成功";
    case ST_ERR_ARG:            return "参数非法（ID 越界或名称为空）";
    case ST_ERR_MEMORY:         return "内存分配失败";
    case ST_ERR_USER_NOT_FOUND: return "用户不存在";
    case ST_ERR_SELF_FRIEND:    return "不能添加自己为好友";
    case ST_ERR_DUPLICATE:      return "这两个用户已经是好友了";
    case ST_ERR_NOT_FRIEND:     return "这两个用户本来就不是好友";
    case ST_ERR_INCONSISTENT:   return "好友数据不一致（只有单向边），已自动修复";
    case ST_ERR_LIMIT:          return "用户数量已达上限";
    case ST_ERR_FILE_FORMAT:    return "数据文件格式错误";
    case ST_ERR_IO:             return "文件读写失败";
    default:                    return "未知状态";
    }
}

/* ============================= 数据结构 ============================= */

/* 用户：数组索引即 ID，exists 标记该位置是否已被占用 */
typedef struct User {
    int  id;                        /* 用户 ID，从 1 开始递增 */
    char name[MAX_NAME_LEN];        /* 用户名称 */
    bool exists;                    /* 该索引位置是否有有效用户 */
} User;

/* 邻接表节点：一个好友在链表里占一个节点 */
typedef struct AdjListNode {
    int  userId;                    /* 好友的 ID */
    struct AdjListNode* next;       /* 下一个好友 */
} AdjListNode;

/* 邻接表：每个用户一条链表 */
typedef struct AdjList {
    AdjListNode* head;              /* 链表头，空链表为 NULL */
} AdjList;

/* 图：用户数组 + 邻接表数组 */
typedef struct Graph {
    User     users[MAX_USERS];
    AdjList  adjLists[MAX_USERS];
    int      userCount;             /* 当前用户数 */
    int      nextId;                /* 下一个可用 ID（永不回退，避免 ID 复用） */
    int      edgeCount;             /* 当前好友关系数（每条无向边只记 1） */
} Graph;

/* 统计结果：先算好再统一打印，避免「计算 + 输出」挤在一个函数里 */
typedef struct GraphStats {
    int                 userCount;
    int                 edgeCount;
    int                 isolatedCount;              /* 孤立用户（0 个好友） */
    int                 minDegree;
    int                 maxDegree;
    int                 minUsers[MAX_USERS];       /* 度数等于最小值的所有用户 */
    int                 minUserCount;
    int                 maxUsers[MAX_USERS];       /* 度数等于最大值的所有用户 */
    int                 maxUserCount;
    double              averageDegree;
} GraphStats;

/* ============================ 基础工具函数 ============================ */

static void configureConsoleUtf8(void)
{
#ifdef _WIN32
    /* 源码与执行字符集统一为 UTF-8，控制台切到 65001 才不会把中文变乱码 */
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif
}

static AdjListNode* createAdjListNode(int userId)
{
    AdjListNode* node = (AdjListNode*)malloc(sizeof(AdjListNode));
    if (node == NULL) {
        return NULL;
    }
    node->userId = userId;
    node->next   = NULL;
    return node;
}

/* 判断 ID 是否指向一个真实存在的用户 */
static bool isValidUserId(const Graph* graph, int id)
{
    return graph != NULL && id >= 1 && id < MAX_USERS && graph->users[id].exists;
}

/* ============================== 图的创建 ============================== */

Graph* graphCreate(void)
{
    Graph* graph = (Graph*)malloc(sizeof(Graph));
    if (graph == NULL) {
        return NULL;
    }

    graph->userCount = 0;
    graph->nextId    = 1;
    graph->edgeCount = 0;

    for (int i = 0; i < MAX_USERS; i++) {
        graph->users[i].id     = 0;
        graph->users[i].name[0] = '\0';
        graph->users[i].exists = false;
        graph->adjLists[i].head = NULL;     /* 必须显式置空，否则是野指针 */
    }

    return graph;
}

void graphDestroy(Graph* graph)
{
    if (graph == NULL) {
        return;
    }

    for (int i = 0; i < MAX_USERS; i++) {
        AdjListNode* current = graph->adjLists[i].head;
        while (current != NULL) {
            AdjListNode* next = current->next;
            free(current);
            current = next;
        }
        graph->adjLists[i].head = NULL;
    }

    free(graph);
}

/* ============================= 用户管理 ============================= */

/* 添加用户：自动分配 ID，成功时通过 outId 回传 */
Status addUser(Graph* graph, const char* name, int* outId)
{
    if (graph == NULL || name == NULL) {
        return ST_ERR_ARG;
    }
    /* 容量是 MAX_USERS 个槽位，索引 0 空置，所以最多 MAX_USERS-1 个用户 */
    if (graph->userCount >= MAX_USERS - 1) {
        return ST_ERR_LIMIT;
    }

    int id = graph->nextId;
    if (id < 1 || id >= MAX_USERS) {    /* 兜底：ID 不能越界 */
        return ST_ERR_LIMIT;
    }
    graph->nextId = id + 1;

    User* user = &graph->users[id];
    user->id = id;
    strncpy(user->name, name, MAX_NAME_LEN - 1);
    user->name[MAX_NAME_LEN - 1] = '\0';   /* 手册要求：strncpy 后必须补结束符 */
    user->exists = true;
    graph->userCount++;

    if (outId != NULL) {
        *outId = id;
    }
    return ST_OK;
}

/* 按指定 ID 插入用户：供加载文件使用，正常菜单流程不会走到这里 */
static Status insertUserWithId(Graph* graph, int id, const char* name)
{
    if (graph == NULL || name == NULL || id < 1 || id >= MAX_USERS) {
        return ST_ERR_ARG;
    }
    if (graph->users[id].exists) {
        return ST_ERR_DUPLICATE;
    }
    if (graph->userCount >= MAX_USERS - 1) {
        return ST_ERR_LIMIT;
    }

    User* user = &graph->users[id];
    user->id = id;
    strncpy(user->name, name, MAX_NAME_LEN - 1);
    user->name[MAX_NAME_LEN - 1] = '\0';
    user->exists = true;
    graph->userCount++;

    if (graph->nextId <= id) {         /* 保证新用户不会撞上已有 ID */
        graph->nextId = id + 1;
    }
    return ST_OK;
}

/* ============================= 好友关系 ============================= */

static bool areFriends(const Graph* graph, int userId1, int userId2)
{
    for (AdjListNode* current = graph->adjLists[userId1].head;
         current != NULL; current = current->next) {
        if (current->userId == userId2) {
            return true;
        }
    }
    return false;
}

/* 头插法添加好友：两个节点都建好之后才动链表，天然具有事务性，不需要回滚 */
Status addFriend(Graph* graph, int userId1, int userId2)
{
    if (graph == NULL) {
        return ST_ERR_ARG;
    }
    if (!isValidUserId(graph, userId1) || !isValidUserId(graph, userId2)) {
        return ST_ERR_USER_NOT_FOUND;
    }
    if (userId1 == userId2) {
        return ST_ERR_SELF_FRIEND;             /* 防自环 */
    }
    if (areFriends(graph, userId1, userId2)) {
        return ST_ERR_DUPLICATE;               /* 防重边 */
    }

    AdjListNode* node1 = createAdjListNode(userId2);
    if (node1 == NULL) {
        return ST_ERR_MEMORY;
    }
    AdjListNode* node2 = createAdjListNode(userId1);
    if (node2 == NULL) {
        free(node1);                           /* 只释放，不动链表 => 无需回滚 */
        return ST_ERR_MEMORY;
    }

    node1->next = graph->adjLists[userId1].head;
    graph->adjLists[userId1].head = node1;

    node2->next = graph->adjLists[userId2].head;
    graph->adjLists[userId2].head = node2;

    graph->edgeCount++;
    return ST_OK;
}

/* 从 from 的邻接表里摘掉 to 节点，返回是否真的摘到了 */
static bool unlinkEdge(Graph* graph, int from, int to)
{
    AdjListNode* prev    = NULL;
    AdjListNode* current = graph->adjLists[from].head;

    while (current != NULL && current->userId != to) {
        prev    = current;
        current = current->next;
    }
    if (current == NULL) {
        return false;
    }

    if (prev == NULL) {                        /* 删的是头节点 */
        graph->adjLists[from].head = current->next;
    } else {                                   /* 删中间或尾节点 */
        prev->next = current->next;
    }
    free(current);
    return true;
}

Status removeFriend(Graph* graph, int userId1, int userId2)
{
    if (graph == NULL) {
        return ST_ERR_ARG;
    }
    if (!isValidUserId(graph, userId1) || !isValidUserId(graph, userId2)) {
        return ST_ERR_USER_NOT_FOUND;
    }
    if (userId1 == userId2) {
        return ST_ERR_ARG;
    }

    bool removedFromA = unlinkEdge(graph, userId1, userId2);
    bool removedFromB = unlinkEdge(graph, userId2, userId1);

    if (!removedFromA && !removedFromB) {
        return ST_ERR_NOT_FRIEND;              /* 本来没有这条边，不再谎报成功 */
    }
    if (removedFromA != removedFromB) {
        /* 无向图必须成对出现；只删掉一侧说明数据已损坏，这里顺手修复并上报 */
        graph->edgeCount--;
        return ST_ERR_INCONSISTENT;
    }

    graph->edgeCount--;
    return ST_OK;
}

static int degreeOf(const Graph* graph, int userId)
{
    int degree = 0;
    for (AdjListNode* current = graph->adjLists[userId].head;
         current != NULL; current = current->next) {
        degree++;
    }
    return degree;
}

/*
 * 取好友列表，最多写 capacity 个，返回实际个数；用户非法返回 -1。
 * 加 capacity 参数是为了让调用方对缓冲区负责，杜绝越界写入。
 */
static int getFriends(const Graph* graph, int userId, int* buffer, int capacity)
{
    if (buffer == NULL || capacity <= 0 || !isValidUserId(graph, userId)) {
        return -1;
    }

    int count = 0;
    for (AdjListNode* current = graph->adjLists[userId].head;
         current != NULL; current = current->next) {
        if (count >= capacity) {
            break;
        }
        buffer[count++] = current->userId;
    }
    return count;
}

/* ============================== 图算法 ============================== */

/*
 * BFS 求无权图最短路径。
 * 返回：度数（>=0）；PATH_UNREACHABLE 表示不连通；PATH_INVALID 表示用户非法。
 * 输出：path 中按「起点 → … → 终点」顺序写入 pathLength 个 ID。
 *
 * parent[] 用 0 作为「没有父节点」的哨兵（合法 ID 从 1 开始），
 * 因此不需要额外的 distance 数组：度数 = 路径长度 - 1。
 */
static int findShortestPath(const Graph* graph, int fromUserId, int toUserId,
                            int* path, int* pathLength, int pathCapacity)
{
    if (graph == NULL || path == NULL || pathLength == NULL || pathCapacity <= 0) {
        return PATH_INVALID;
    }
    if (!isValidUserId(graph, fromUserId) || !isValidUserId(graph, toUserId)) {
        return PATH_INVALID;
    }

    *pathLength = 0;
    if (fromUserId == toUserId) {
        path[0]    = fromUserId;
        *pathLength = 1;
        return 0;
    }

    int  queue[MAX_USERS];
    int  parent[MAX_USERS];
    bool visited[MAX_USERS] = {false};

    for (int i = 0; i < MAX_USERS; i++) {
        parent[i] = 0;
    }

    int head = 0;
    int tail = 0;
    queue[tail++]      = fromUserId;
    visited[fromUserId] = true;

    bool found = false;
    while (head < tail) {
        int current = queue[head++];
        if (current == toUserId) {
            found = true;
            break;
        }
        for (AdjListNode* node = graph->adjLists[current].head;
             node != NULL; node = node->next) {
            if (!visited[node->userId]) {
                visited[node->userId] = true;
                parent[node->userId]  = current;
                queue[tail++]         = node->userId;
            }
        }
    }

    if (!found) {
        return PATH_UNREACHABLE;
    }

    /* 从终点沿 parent 回溯，得到逆序路径，再翻转一次 */
    int reversed[MAX_USERS];
    int length = 0;
    int cursor = toUserId;
    while (cursor != 0 && length < MAX_USERS) {
        reversed[length++] = cursor;
        cursor = parent[cursor];
    }

    if (length > pathCapacity) {
        return PATH_INVALID;                   /* 结果放不进调用方的数组 */
    }
    for (int i = 0; i < length; i++) {
        path[i] = reversed[length - 1 - i];
    }

    *pathLength = length;
    return length - 1;
}

/* 共同好友：沿用文档的 O(度1 × 度2) 嵌套比较，返回个数，用户非法返回 -1 */
static int findCommonFriends(const Graph* graph, int userId1, int userId2,
                             int* commonFriends, int capacity)
{
    if (commonFriends == NULL || capacity <= 0) {
        return -1;
    }
    if (!isValidUserId(graph, userId1) || !isValidUserId(graph, userId2)) {
        return -1;
    }

    int friends1[MAX_USERS];
    int friends2[MAX_USERS];
    int count1 = getFriends(graph, userId1, friends1, MAX_USERS);
    int count2 = getFriends(graph, userId2, friends2, MAX_USERS);

    int count = 0;
    for (int i = 0; i < count1; i++) {
        for (int j = 0; j < count2; j++) {
            if (friends1[i] == friends2[j]) {
                if (count < capacity) {
                    commonFriends[count] = friends1[i];
                }
                count++;
                break;
            }
        }
    }
    return count;
}

/*
 * 推荐好友：好友的好友，排除自己、排除已是好友的人，
 * 并按「共同好友数」降序给出理由感更强的结果。
 * outIds / outMutual 至少要有 capacity 个位置；返回推荐个数，用户非法返回 -1。
 */
static int recommendFriends(const Graph* graph, int userId,
                            int* outIds, int* outMutual, int capacity)
{
    if (outIds == NULL || outMutual == NULL || capacity <= 0) {
        return -1;
    }
    if (!isValidUserId(graph, userId)) {
        return -1;
    }

    int friends[MAX_USERS];
    int friendCount = getFriends(graph, userId, friends, MAX_USERS);

    bool isFriend[MAX_USERS] = {false};
    isFriend[userId] = true;                   /* 把自己也标成「排除对象」 */
    for (int i = 0; i < friendCount; i++) {
        isFriend[friends[i]] = true;
    }

    int mutual[MAX_USERS] = {0};
    for (int i = 0; i < friendCount; i++) {
        int friendId = friends[i];
        for (AdjListNode* node = graph->adjLists[friendId].head;
             node != NULL; node = node->next) {
            int candidate = node->userId;
            if (isFriend[candidate] || !graph->users[candidate].exists) {
                continue;
            }
            mutual[candidate]++;
        }
    }

    /* 按共同好友数降序插入（规模很小，插入排序足够且实现直观） */
    int count = 0;
    for (int candidate = 1; candidate < MAX_USERS; candidate++) {
        if (mutual[candidate] == 0) {
            continue;
        }
        if (count >= capacity) {
            break;
        }

        int pos = count;
        while (pos > 0 && outMutual[pos - 1] < mutual[candidate]) {
            outIds[pos]    = outIds[pos - 1];
            outMutual[pos] = outMutual[pos - 1];
            pos--;
        }
        outIds[pos]    = candidate;
        outMutual[pos] = mutual[candidate];
        count++;
    }
    return count;
}

/* DFS 收集连通分量（递归版，深度最多 = 用户数） */
static void dfsCollect(const Graph* graph, int userId, bool* visited,
                       int* component, int capacity, int* count)
{
    visited[userId] = true;
    if (*count < capacity) {
        component[(*count)++] = userId;
    }

    for (AdjListNode* node = graph->adjLists[userId].head;
         node != NULL; node = node->next) {
        if (!visited[node->userId]) {
            dfsCollect(graph, node->userId, visited, component, capacity, count);
        }
    }
}

/* 朋友圈（连通分量）：返回分量内用户数，用户非法返回 -1 */
static int findConnectedComponent(const Graph* graph, int userId,
                                  int* component, int capacity)
{
    if (component == NULL || capacity <= 0 || !isValidUserId(graph, userId)) {
        return -1;
    }

    bool visited[MAX_USERS] = {false};
    int  count = 0;
    dfsCollect(graph, userId, visited, component, capacity, &count);
    return count;
}

/* ============================== 统计信息 ============================== */

static void computeStatistics(const Graph* graph, GraphStats* stats)
{
    memset(stats, 0, sizeof(*stats));
    stats->userCount = graph->userCount;
    stats->edgeCount = graph->edgeCount;

    if (graph->userCount == 0) {
        return;
    }

    int totalDegree = 0;
    int minDegree   = INT_MAX;
    int maxDegree   = -1;

    for (int id = 1; id < MAX_USERS; id++) {
        if (!graph->users[id].exists) {
            continue;
        }
        int degree = degreeOf(graph, id);
        totalDegree += degree;
        if (degree == 0) {
            stats->isolatedCount++;
        }
        if (degree < minDegree) {
            minDegree = degree;
        }
        if (degree > maxDegree) {
            maxDegree = degree;
        }
    }

    stats->minDegree      = minDegree;
    stats->maxDegree      = maxDegree;
    stats->averageDegree  = (double)totalDegree / graph->userCount;

    /* 第二遍按度数收集并列的最多 / 最少用户，避免并列只显示一个人 */
    for (int id = 1; id < MAX_USERS; id++) {
        if (!graph->users[id].exists) {
            continue;
        }
        int degree = degreeOf(graph, id);
        if (degree == maxDegree && stats->maxUserCount < MAX_USERS) {
            stats->maxUsers[stats->maxUserCount++] = id;
        }
        if (degree == minDegree && stats->minUserCount < MAX_USERS) {
            stats->minUsers[stats->minUserCount++] = id;
        }
    }
}

/* ============================== 持久化 ============================== */

/*
 * 文本格式（UTF-8，以 # 开头的是注释）：
 *   USER <id> <名称，可含空格>
 *   EDGE <较小ID> <较大ID>
 */
Status saveToFile(const Graph* graph, const char* path)
{
    if (graph == NULL || path == NULL) {
        return ST_ERR_ARG;
    }

    FILE* file = fopen(path, "wb");            /* 二进制写，避免 CRLF 影响解析 */
    if (file == NULL) {
        return ST_ERR_IO;
    }

    fprintf(file, "# social-network data v1\n");
    fprintf(file, "# USER <id> <name> / EDGE <id> <id>\n");

    for (int id = 1; id < MAX_USERS; id++) {
        if (graph->users[id].exists) {
            fprintf(file, "USER %d %s\n", id, graph->users[id].name);
        }
    }
    for (int id = 1; id < MAX_USERS; id++) {
        for (AdjListNode* node = graph->adjLists[id].head;
             node != NULL; node = node->next) {
            if (id < node->userId) {           /* 无向边只写一次 */
                fprintf(file, "EDGE %d %d\n", id, node->userId);
            }
        }
    }

    bool ok = (fclose(file) == 0);
    return ok ? ST_OK : ST_ERR_IO;
}

static void trimLine(char* text)
{
    size_t length = strlen(text);
    while (length > 0 &&
           (text[length - 1] == '\n' || text[length - 1] == '\r' ||
            text[length - 1] == ' '  || text[length - 1] == '\t')) {
        text[--length] = '\0';
    }
}

/*
 * 先解析到一个临时图，全部成功才替换现有数据：
 * 文件损坏时不会把内存里已有的数据弄坏。
 */
static Graph* loadFromFile(const char* path, Status* status)
{
    *status = ST_OK;

    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        *status = ST_ERR_IO;
        return NULL;
    }

    Graph* graph = graphCreate();
    if (graph == NULL) {
        fclose(file);
        *status = ST_ERR_MEMORY;
        return NULL;
    }

    char   line[256];
    Status result = ST_OK;

    while (fgets(line, (int)sizeof(line), file) != NULL) {
        trimLine(line);
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }

        if (strncmp(line, "USER", 4) == 0 && isspace((unsigned char)line[4])) {
            char* cursor = line + 4;
            while (*cursor == ' ' || *cursor == '\t') {
                cursor++;
            }
            char* end = NULL;
            errno = 0;
            long id = strtol(cursor, &end, 10);
            if (end == cursor || errno == ERANGE || id < 1 || id >= MAX_USERS) {
                result = ST_ERR_FILE_FORMAT;
                break;
            }
            cursor = end;
            while (*cursor == ' ' || *cursor == '\t') {
                cursor++;
            }
            if (*cursor == '\0') {
                result = ST_ERR_FILE_FORMAT;
                break;
            }
            Status st = insertUserWithId(graph, (int)id, cursor);
            if (st != ST_OK) {
                result = ST_ERR_FILE_FORMAT;
                break;
            }
        } else if (strncmp(line, "EDGE", 4) == 0 && isspace((unsigned char)line[4])) {
            int id1 = 0;
            int id2 = 0;
            if (sscanf(line + 4, "%d %d", &id1, &id2) != 2) {
                result = ST_ERR_FILE_FORMAT;
                break;
            }
            /* 文件里出现重复边可以容忍，引用不存在的用户则视为损坏 */
            Status st = addFriend(graph, id1, id2);
            if (st != ST_OK && st != ST_ERR_DUPLICATE) {
                result = ST_ERR_FILE_FORMAT;
                break;
            }
        } else {
            result = ST_ERR_FILE_FORMAT;
            break;
        }
    }

    if (fclose(file) != 0 && result == ST_OK) {
        result = ST_ERR_IO;
    }
    if (result != ST_OK) {
        graphDestroy(graph);
        *status = result;
        return NULL;
    }

    *status = ST_OK;
    return graph;
}

/* 首次运行时的演示数据：罗德岛干员协作网络（含两个连通分量） */
static void seedDemoData(Graph* graph)
{
    static const char* kOperators[] = {
        "阿米娅", "凯尔希", "陈", "煌", "能天使", "德克萨斯", "拉普兰德",
        "银灰", "初雪", "史尔特尔", "迷迭香", "斯卡蒂", "幽灵鲨",
        "夜莺", "闪灵", "华法琳", "玫兰莎", "杰西卡"
    };
    static const int kLinks[][2] = {
        {1, 2}, {1, 3}, {1, 4}, {1, 11}, {1, 17},
        {2, 14}, {2, 16},
        {3, 4}, {3, 6},
        {4, 11},
        {5, 6}, {5, 7}, {5, 18},
        {6, 7},
        {8, 9}, {8, 10}, {9, 10},
        {12, 13},
        {14, 15}, {15, 16},
        {17, 18}
    };

    int total = (int)(sizeof(kOperators) / sizeof(kOperators[0]));
    for (int i = 0; i < total; i++) {
        addUser(graph, kOperators[i], NULL);
    }

    int linkCount = (int)(sizeof(kLinks) / sizeof(kLinks[0]));
    for (int i = 0; i < linkCount; i++) {
        addFriend(graph, kLinks[i][0], kLinks[i][1]);
    }
}


/* ============================== 输入处理 ============================== */

/*
 * 读一整行并去掉行尾换行；返回 false 表示 EOF。
 * fgets 读满缓冲区而没读到换行时，把该行剩余字符丢弃，
 * 避免残留内容污染下一次输入（这是原代码用 scanf + getchar 最容易踩的坑）。
 */
static bool readLine(char* buffer, size_t size)
{
    if (buffer == NULL || size == 0) {
        return false;
    }
    if (fgets(buffer, (int)size, stdin) == NULL) {
        return false;
    }

    size_t length = strlen(buffer);
    bool   complete = (length > 0 && buffer[length - 1] == '\n');

    trimLine(buffer);

    if (!complete) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* 丢弃超长行的剩余部分 */
        }
    }
    return true;
}

/* 严格解析整数：整行必须是一个数字，否则返回 false（不会像 scanf 那样卡死循环） */
static bool readInt(int* value)
{
    char line[128];
    if (!readLine(line, sizeof(line))) {
        return false;
    }

    char* end = NULL;
    errno = 0;
    long parsed = strtol(line, &end, 10);

    if (end == line || errno == ERANGE || parsed < INT_MIN || parsed > INT_MAX) {
        return false;
    }
    while (*end != '\0' && isspace((unsigned char)*end)) {
        end++;
    }
    if (*end != '\0') {
        return false;
    }

    *value = (int)parsed;
    return true;
}

/* 提示并读取一个用户 ID；非法输入返回 -1 */
static int promptUserId(const char* prompt)
{
    int value = 0;
    printf("%s", prompt);
    if (!readInt(&value)) {
        printf("  输入无效：需要一个整数。\n");
        return -1;
    }
    return value;
}

/* ============================== 显示功能 ============================== */

static void showMainMenu(void)
{
    printf("\n=============== 社交网络系统 ===============\n");
    printf("  1. 添加用户            2. 添加好友关系\n");
    printf("  3. 删除好友关系        4. 显示所有用户\n");
    printf("  5. 查看好友列表        6. 查找最短路径（几度好友）\n");
    printf("  7. 查找共同好友        8. 推荐好友\n");
    printf("  9. 查找朋友圈          10. 统计信息\n");
    printf(" 11. 保存数据            12. 加载数据\n");
    printf(" 13. 打印图结构（邻接表）\n");
    printf("  0. 退出程序\n");
    printf("============================================\n");
    printf("请选择操作：");
}

static void displayAllUsers(const Graph* graph)
{
    if (graph->userCount == 0) {
        printf("暂无用户。\n");
        return;
    }

    printf("\n---------------- 用户列表 ----------------\n");
    printf("%-6s %-24s %-6s\n", "ID", "用户名", "好友数");
    printf("------------------------------------------\n");
    for (int id = 1; id < MAX_USERS; id++) {
        if (graph->users[id].exists) {
            printf("%-6d %-24s %-6d\n", id, graph->users[id].name, degreeOf(graph, id));
        }
    }
    printf("------------------------------------------\n");
    printf("共 %d 个用户，%d 条好友关系\n", graph->userCount, graph->edgeCount);
}

static void displayFriends(const Graph* graph, int userId)
{
    if (!isValidUserId(graph, userId)) {
        printf("用户 %d 不存在。\n", userId);
        return;
    }

    int friends[MAX_USERS];
    int count = getFriends(graph, userId, friends, MAX_USERS);

    printf("\n用户 %d（%s）的好友（共 %d 人）：\n", userId, graph->users[userId].name, count);
    if (count == 0) {
        printf("  暂无好友\n");
        return;
    }
    for (int i = 0; i < count; i++) {
        printf("  - 用户 %d：%s\n", friends[i], graph->users[friends[i]].name);
    }
}

static void displayPath(const Graph* graph, const int* path, int pathLength, int degree)
{
    if (degree == 0) {
        printf("\n起点和终点是同一个用户（0 度）。\n");
        return;
    }
    printf("\n最短路径（%d 度好友，经过 %d 条边）：\n", degree, degree);
    for (int i = 0; i < pathLength; i++) {
        printf("  %d.%s(%d)", i + 1, graph->users[path[i]].name, path[i]);
        if (i < pathLength - 1) {
            printf("  →  ");
        }
    }
    printf("\n");
}

static void displayStatistics(const Graph* graph)
{
    GraphStats stats;
    computeStatistics(graph, &stats);

    printf("\n---------------- 统计信息 ----------------\n");
    printf("用户总数      ：%d\n", stats.userCount);
    printf("好友关系总数  ：%d\n", stats.edgeCount);
    printf("孤立用户数    ：%d\n", stats.isolatedCount);
    if (stats.userCount == 0) {
        printf("（系统中还没有用户）\n");
        printf("------------------------------------------\n");
        return;
    }

    printf("平均好友数    ：%.2f\n", stats.averageDegree);

    printf("最多好友数    ：%d（", stats.maxDegree);
    for (int i = 0; i < stats.maxUserCount; i++) {
        printf("%d.%s", stats.maxUsers[i], graph->users[stats.maxUsers[i]].name);
        if (i < stats.maxUserCount - 1) {
            printf("、");
        }
    }
    printf("）\n");

    printf("最少好友数    ：%d（", stats.minDegree);
    for (int i = 0; i < stats.minUserCount; i++) {
        printf("%d.%s", stats.minUsers[i], graph->users[stats.minUsers[i]].name);
        if (i < stats.minUserCount - 1) {
            printf("、");
        }
    }
    printf("）\n");
    printf("------------------------------------------\n");
}

/* ASCII 邻接表：把「数组 + 链表」的存储形态直接打印出来 */
static void displayGraphStructure(const Graph* graph)
{
    if (graph->userCount == 0) {
        printf("暂无用户，图是空的。\n");
        return;
    }

    printf("\n邻接表存储结构（head → 好友ID → … → NULL）：\n");
    for (int id = 1; id < MAX_USERS; id++) {
        if (!graph->users[id].exists) {
            continue;
        }
        printf("  [%2d] %-12s head", id, graph->users[id].name);
        for (AdjListNode* node = graph->adjLists[id].head;
             node != NULL; node = node->next) {
            printf(" → %d", node->userId);
        }
        printf(" → NULL\n");
    }
}

/* ============================== 菜单处理 ============================== */

static void handleAddUser(Graph* graph)
{
    char name[MAX_NAME_LEN];
    printf("请输入用户名称（最多 %d 个字符）：", MAX_NAME_LEN - 1);
    if (!readLine(name, sizeof(name))) {
        printf("  读取输入失败。\n");
        return;
    }
    if (name[0] == '\0') {
        printf("  用户名称不能为空。\n");
        return;
    }

    int    id = 0;
    Status status = addUser(graph, name, &id);
    if (status == ST_OK) {
        printf("  添加成功：用户 ID 为 %d，名称「%s」。\n", id, name);
    } else {
        printf("  添加失败：%s\n", statusText(status));
    }
}

static void handleAddFriend(Graph* graph)
{
    int userId1 = promptUserId("请输入用户1 的 ID：");
    if (userId1 < 0) {
        return;
    }
    int userId2 = promptUserId("请输入用户2 的 ID：");
    if (userId2 < 0) {
        return;
    }

    Status status = addFriend(graph, userId1, userId2);
    if (status == ST_OK) {
        printf("  用户 %d（%s）与用户 %d（%s）现在是好友。\n",
               userId1, graph->users[userId1].name,
               userId2, graph->users[userId2].name);
    } else {
        printf("  操作失败：%s\n", statusText(status));
    }
}

static void handleRemoveFriend(Graph* graph)
{
    int userId1 = promptUserId("请输入用户1 的 ID：");
    if (userId1 < 0) {
        return;
    }
    int userId2 = promptUserId("请输入用户2 的 ID：");
    if (userId2 < 0) {
        return;
    }

    Status status = removeFriend(graph, userId1, userId2);
    if (status == ST_OK) {
        printf("  已解除用户 %d 与用户 %d 的好友关系。\n", userId1, userId2);
    } else {
        printf("  操作失败：%s\n", statusText(status));
    }
}

static void handleShortestPath(const Graph* graph)
{
    int fromId = promptUserId("请输入起始用户 ID：");
    if (fromId < 0) {
        return;
    }
    int toId = promptUserId("请输入目标用户 ID：");
    if (toId < 0) {
        return;
    }

    int path[MAX_USERS];
    int pathLength = 0;
    int degree = findShortestPath(graph, fromId, toId, path, &pathLength, MAX_USERS);

    if (degree == PATH_INVALID) {
        printf("  用户不存在，无法查找。\n");
    } else if (degree == PATH_UNREACHABLE) {
        printf("  用户 %d 与用户 %d 之间不连通（属于两个不同的朋友圈）。\n", fromId, toId);
    } else {
        displayPath(graph, path, pathLength, degree);
    }
}

static void handleCommonFriends(const Graph* graph)
{
    int userId1 = promptUserId("请输入用户1 的 ID：");
    if (userId1 < 0) {
        return;
    }
    int userId2 = promptUserId("请输入用户2 的 ID：");
    if (userId2 < 0) {
        return;
    }

    int common[MAX_USERS];
    int count = findCommonFriends(graph, userId1, userId2, common, MAX_USERS);
    if (count < 0) {
        printf("  用户不存在，无法查找。\n");
        return;
    }
    if (count == 0) {
        printf("  用户 %d 与用户 %d 没有共同好友。\n", userId1, userId2);
        return;
    }

    printf("\n用户 %d 与用户 %d 的共同好友（共 %d 人）：\n", userId1, userId2, count);
    for (int i = 0; i < count; i++) {
        printf("  - 用户 %d：%s\n", common[i], graph->users[common[i]].name);
    }
}

static void handleRecommend(Graph* graph)
{
    int userId = promptUserId("请输入用户 ID：");
    if (userId < 0) {
        return;
    }

    int recommendIds[MAX_USERS];
    int mutualCounts[MAX_USERS];
    int count = recommendFriends(graph, userId, recommendIds, mutualCounts, MAX_USERS);
    if (count < 0) {
        printf("  用户不存在。\n");
        return;
    }
    if (count == 0) {
        printf("  暂无推荐好友（好友的好友都已经是好友了）。\n");
        return;
    }

    printf("\n给用户 %d（%s）的推荐（好友的好友，按共同好友数排序）：\n",
           userId, graph->users[userId].name);
    for (int i = 0; i < count; i++) {
        printf("  - 用户 %d：%-10s（%d 个共同好友）\n",
               recommendIds[i], graph->users[recommendIds[i]].name, mutualCounts[i]);
    }
}

static void handleComponent(Graph* graph)
{
    int userId = promptUserId("请输入用户 ID：");
    if (userId < 0) {
        return;
    }

    int component[MAX_USERS];
    int count = findConnectedComponent(graph, userId, component, MAX_USERS);
    if (count < 0) {
        printf("  用户不存在。\n");
        return;
    }

    printf("\n用户 %d（%s）所在的朋友圈（连通分量，共 %d 人）：\n",
           userId, graph->users[userId].name, count);
    for (int i = 0; i < count; i++) {
        printf("  - 用户 %d：%s\n", component[i], graph->users[component[i]].name);
    }
}

static void handleSave(const Graph* graph)
{
    Status status = saveToFile(graph, DATA_FILE);
    if (status == ST_OK) {
        printf("  已保存到 %s（%d 个用户，%d 条好友关系）。\n",
               DATA_FILE, graph->userCount, graph->edgeCount);
    } else {
        printf("  保存失败：%s\n", statusText(status));
    }
}

/* 加载会替换整个图，因此返回新的图指针 */
static Graph* handleLoad(Graph* graph)
{
    Status status = ST_OK;
    Graph* loaded = loadFromFile(DATA_FILE, &status);
    if (loaded == NULL) {
        printf("  加载失败：%s（原有数据保持不变）\n", statusText(status));
        return graph;
    }

    graphDestroy(graph);
    printf("  已从 %s 载入 %d 个用户，%d 条好友关系。\n",
           DATA_FILE, loaded->userCount, loaded->edgeCount);
    return loaded;
}

/* =========================== 引擎模式（供前端调用） ===========================
 *
 * 启动：social_network.exe --serve
 *
 * 协议：stdin 每行一条命令，字段用 TAB 分隔（用户名可能含空格，所以不用空格分列）；
 *       stdout 每行返回一条 JSON，与命令一一对应，前端按发出顺序匹配。
 * 命令：LIST | ADDUSER <name> | ADDFRIEND <a> <b> | DELFRIEND <a> <b>
 *       PATH <a> <b> | COMMON <a> <b> | RECOMMEND <a> | COMPONENT <a>
 *       STATS | RESET | SAVE | QUIT
 *
 * 约定：stdout 只出现 JSON，所有诊断信息走 stderr，避免污染管线；
 *       任何写操作完成后立即落盘，进程被强杀也不会丢数据。
 */

static const char* statusCode(Status status)
{
    switch (status) {
    case ST_OK:                 return "OK";
    case ST_ERR_ARG:            return "BAD_ARGUMENT";
    case ST_ERR_MEMORY:         return "OUT_OF_MEMORY";
    case ST_ERR_USER_NOT_FOUND: return "USER_NOT_FOUND";
    case ST_ERR_SELF_FRIEND:    return "SELF_FRIEND";
    case ST_ERR_DUPLICATE:      return "ALREADY_FRIENDS";
    case ST_ERR_NOT_FRIEND:     return "NOT_FRIENDS";
    case ST_ERR_INCONSISTENT:   return "INCONSISTENT";
    case ST_ERR_LIMIT:          return "USER_LIMIT";
    case ST_ERR_FILE_FORMAT:    return "FILE_FORMAT";
    case ST_ERR_IO:             return "IO_ERROR";
    default:                    return "UNKNOWN";
    }
}

/* 把名字安全地写进 JSON：引号、反斜杠、控制字符都要转义 */
static void jsonEscape(FILE* out, const char* text)
{
    fputc('"', out);
    for (const unsigned char* p = (const unsigned char*)text; *p != '\0'; p++) {
        switch (*p) {
        case '"':  fputs("\\\"", out); break;
        case '\\': fputs("\\\\", out); break;
        case '\n': fputs("\\n", out);  break;
        case '\r': fputs("\\r", out);  break;
        case '\t': fputs("\\t", out);  break;
        default:
            if (*p < 0x20) {
                fprintf(out, "\\u%04x", (unsigned int)*p);
            } else {
                fputc(*p, out);            /* UTF-8 多字节原样透传 */
            }
        }
    }
    fputc('"', out);
}

static void jsonUserObject(const Graph* graph, int userId)
{
    printf("{\"id\":%d,\"name\":", userId);
    jsonEscape(stdout, graph->users[userId].name);
    printf(",\"degree\":%d}", degreeOf(graph, userId));
}

static void engineError(Status status)
{
    printf("{\"ok\":false,\"code\":\"%s\",\"message\":", statusCode(status));
    jsonEscape(stdout, statusText(status));
    printf("}\n");
}

static void engineNotice(const char* code, const char* message)
{
    printf("{\"ok\":false,\"code\":\"%s\",\"message\":", code);
    jsonEscape(stdout, message);
    printf("}\n");
}

static void engineList(const Graph* graph)
{
    printf("{\"ok\":true,\"userCount\":%d,\"edgeCount\":%d,\"users\":[",
           graph->userCount, graph->edgeCount);

    bool first = true;
    for (int id = 1; id < MAX_USERS; id++) {
        if (!graph->users[id].exists) {
            continue;
        }
        if (!first) {
            printf(",");
        }
        first = false;
        jsonUserObject(graph, id);
    }

    printf("],\"edges\":[");
    first = true;
    for (int id = 1; id < MAX_USERS; id++) {
        if (!graph->users[id].exists) {
            continue;
        }
        for (AdjListNode* node = graph->adjLists[id].head;
             node != NULL; node = node->next) {
            if (id < node->userId) {        /* 无向边只输出一次 */
                if (!first) {
                    printf(",");
                }
                first = false;
                printf("[%d,%d]", id, node->userId);
            }
        }
    }
    printf("]}\n");
}

static void engineStats(const Graph* graph)
{
    GraphStats stats;
    computeStatistics(graph, &stats);

    printf("{\"ok\":true,\"userCount\":%d,\"edgeCount\":%d,\"isolated\":%d,"
           "\"avgDegree\":%.2f,\"minDegree\":%d,\"maxDegree\":%d,\"maxUsers\":[",
           stats.userCount, stats.edgeCount, stats.isolatedCount,
           stats.averageDegree, stats.minDegree, stats.maxDegree);

    for (int i = 0; i < stats.maxUserCount; i++) {
        if (i > 0) {
            printf(",");
        }
        jsonUserObject(graph, stats.maxUsers[i]);
    }
    printf("]}\n");
}

static bool parseArgInt(const char* text, int* value)
{
    if (text == NULL || text[0] == '\0') {
        return false;
    }
    char* end = NULL;
    errno = 0;
    long parsed = strtol(text, &end, 10);
    if (end == text || *end != '\0' || errno == ERANGE ||
        parsed < INT_MIN || parsed > INT_MAX) {
        return false;
    }
    *value = (int)parsed;
    return true;
}

static void graphClear(Graph* graph)
{
    for (int i = 0; i < MAX_USERS; i++) {
        AdjListNode* current = graph->adjLists[i].head;
        while (current != NULL) {
            AdjListNode* next = current->next;
            free(current);
            current = next;
        }
        graph->adjLists[i].head = NULL;
        graph->users[i].id = 0;
        graph->users[i].name[0] = '\0';
        graph->users[i].exists = false;
    }
    graph->userCount = 0;
    graph->nextId    = 1;
    graph->edgeCount = 0;
}

/* 返回 false 表示收到 QUIT，主循环结束 */
static bool engineDispatch(Graph* graph, char* fields[], int fieldCount)
{
    const char* command = fields[0];

    if (strcmp(command, "LIST") == 0 || strcmp(command, "GRAPH") == 0) {
        engineList(graph);
        return true;
    }

    if (strcmp(command, "STATS") == 0) {
        engineStats(graph);
        return true;
    }

    if (strcmp(command, "ADDUSER") == 0) {
        if (fieldCount < 2 || fields[1][0] == '\0') {
            engineError(ST_ERR_ARG);
            return true;
        }
        int newId = 0;
        Status status = addUser(graph, fields[1], &newId);
        if (status != ST_OK) {
            engineError(status);
            return true;
        }
        saveToFile(graph, DATA_FILE);
        printf("{\"ok\":true,\"id\":%d,\"name\":", newId);
        jsonEscape(stdout, graph->users[newId].name);
        printf("}\n");
        return true;
    }

    if (strcmp(command, "ADDFRIEND") == 0 || strcmp(command, "DELFRIEND") == 0) {
        int id1 = 0;
        int id2 = 0;
        if (fieldCount < 3 ||
            !parseArgInt(fields[1], &id1) || !parseArgInt(fields[2], &id2)) {
            engineError(ST_ERR_ARG);
            return true;
        }

        Status status = (command[0] == 'A')
                      ? addFriend(graph, id1, id2)
                      : removeFriend(graph, id1, id2);
        if (status != ST_OK && status != ST_ERR_INCONSISTENT) {
            engineError(status);
            return true;
        }
        saveToFile(graph, DATA_FILE);
        if (status == ST_ERR_INCONSISTENT) {
            printf("{\"ok\":true,\"notice\":\"inconsistent_edge_fixed\"}\n");
        } else {
            printf("{\"ok\":true,\"edgeCount\":%d}\n", graph->edgeCount);
        }
        return true;
    }

    if (strcmp(command, "PATH") == 0) {
        int id1 = 0;
        int id2 = 0;
        if (fieldCount < 3 ||
            !parseArgInt(fields[1], &id1) || !parseArgInt(fields[2], &id2)) {
            engineError(ST_ERR_ARG);
            return true;
        }

        int path[MAX_USERS];
        int pathLength = 0;
        int degree = findShortestPath(graph, id1, id2, path, &pathLength, MAX_USERS);
        if (degree == PATH_INVALID) {
            engineError(ST_ERR_USER_NOT_FOUND);
            return true;
        }
        if (degree == PATH_UNREACHABLE) {
            engineNotice("UNREACHABLE", "两名干员之间没有协作链路");
            return true;
        }

        printf("{\"ok\":true,\"degree\":%d,\"path\":[", degree);
        for (int i = 0; i < pathLength; i++) {
            if (i > 0) {
                printf(",");
            }
            jsonUserObject(graph, path[i]);
        }
        printf("]}\n");
        return true;
    }

    if (strcmp(command, "COMMON") == 0) {
        int id1 = 0;
        int id2 = 0;
        if (fieldCount < 3 ||
            !parseArgInt(fields[1], &id1) || !parseArgInt(fields[2], &id2)) {
            engineError(ST_ERR_ARG);
            return true;
        }

        int common[MAX_USERS];
        int count = findCommonFriends(graph, id1, id2, common, MAX_USERS);
        if (count < 0) {
            engineError(ST_ERR_USER_NOT_FOUND);
            return true;
        }
        printf("{\"ok\":true,\"count\":%d,\"common\":[", count);
        for (int i = 0; i < count && i < MAX_USERS; i++) {
            if (i > 0) {
                printf(",");
            }
            jsonUserObject(graph, common[i]);
        }
        printf("]}\n");
        return true;
    }

    if (strcmp(command, "RECOMMEND") == 0) {
        int userId = 0;
        if (fieldCount < 2 || !parseArgInt(fields[1], &userId)) {
            engineError(ST_ERR_ARG);
            return true;
        }

        int ids[MAX_USERS];
        int mutual[MAX_USERS];
        int count = recommendFriends(graph, userId, ids, mutual, MAX_USERS);
        if (count < 0) {
            engineError(ST_ERR_USER_NOT_FOUND);
            return true;
        }
        printf("{\"ok\":true,\"items\":[");
        for (int i = 0; i < count; i++) {
            if (i > 0) {
                printf(",");
            }
            printf("{\"id\":%d,\"name\":", ids[i]);
            jsonEscape(stdout, graph->users[ids[i]].name);
            printf(",\"mutual\":%d}", mutual[i]);
        }
        printf("]}\n");
        return true;
    }

    if (strcmp(command, "COMPONENT") == 0) {
        int userId = 0;
        if (fieldCount < 2 || !parseArgInt(fields[1], &userId)) {
            engineError(ST_ERR_ARG);
            return true;
        }

        int members[MAX_USERS];
        int count = findConnectedComponent(graph, userId, members, MAX_USERS);
        if (count < 0) {
            engineError(ST_ERR_USER_NOT_FOUND);
            return true;
        }
        printf("{\"ok\":true,\"count\":%d,\"members\":[", count);
        for (int i = 0; i < count; i++) {
            if (i > 0) {
                printf(",");
            }
            jsonUserObject(graph, members[i]);
        }
        printf("]}\n");
        return true;
    }

    if (strcmp(command, "SAVE") == 0) {
        Status status = saveToFile(graph, DATA_FILE);
        if (status != ST_OK) {
            engineError(status);
            return true;
        }
        printf("{\"ok\":true,\"userCount\":%d,\"edgeCount\":%d}\n",
               graph->userCount, graph->edgeCount);
        return true;
    }

    if (strcmp(command, "RESET") == 0) {
        graphClear(graph);
        seedDemoData(graph);
        saveToFile(graph, DATA_FILE);
        printf("{\"ok\":true,\"userCount\":%d,\"edgeCount\":%d}\n",
               graph->userCount, graph->edgeCount);
        return true;
    }

    if (strcmp(command, "QUIT") == 0) {
        printf("{\"ok\":true,\"event\":\"bye\"}\n");
        return false;
    }

    engineNotice("UNKNOWN_COMMAND", "未知命令");
    return true;
}

static void engineRun(Graph* graph)
{
    /* 关掉 stdout 缓冲：Node 侧读到换行就能立刻拿到完整 JSON */
    setvbuf(stdout, NULL, _IONBF, 0);

    printf("{\"ok\":true,\"event\":\"ready\",\"userCount\":%d,\"edgeCount\":%d}\n",
           graph->userCount, graph->edgeCount);

    char line[512];
    bool running = true;
    while (running && fgets(line, (int)sizeof(line), stdin) != NULL) {
        trimLine(line);
        if (line[0] == '\0') {
            continue;
        }

        char* fields[4] = { NULL, NULL, NULL, NULL };
        int   fieldCount = 0;
        fields[fieldCount++] = line;

        char* cursor = line;
        while (*cursor != '\0' && fieldCount < 4) {
            if (*cursor == '\t') {
                *cursor = '\0';
                fields[fieldCount++] = cursor + 1;
            }
            cursor++;
        }

        running = engineDispatch(graph, fields, fieldCount);
    }
}

/* ================================ 主程序 ================================ */


int main(int argc, char** argv)
{
    bool serveMode = (argc > 1 && strcmp(argv[1], "--serve") == 0);

    if (!serveMode) {
        configureConsoleUtf8();
    }

    Status status = ST_OK;
    Graph* graph  = NULL;
    /* 引擎模式下 stdout 是 JSON 管线，诊断信息只能写 stderr */
    FILE*  log    = serveMode ? stderr : stdout;

    graph = loadFromFile(DATA_FILE, &status);

    if (graph == NULL && status == ST_ERR_FILE_FORMAT) {
        fprintf(log, "数据文件 %s 格式错误，为避免覆盖真实数据，程序不再自动保存。\n", DATA_FILE);
        if (serveMode) {
            printf("{\"ok\":false,\"code\":\"FILE_FORMAT\",\"message\":\"data file corrupted\"}\n");
        }
        return 1;
    }
    if (graph == NULL) {
        if (status != ST_ERR_IO) {
            fprintf(log, "初始化失败：%s\n", statusText(status));
            if (serveMode) {
                printf("{\"ok\":false,\"code\":\"%s\"}\n", statusCode(status));
            }
            return 1;
        }
        graph = graphCreate();
        if (graph == NULL) {
            fprintf(log, "初始化失败：内存不足\n");
            if (serveMode) {
                printf("{\"ok\":false,\"code\":\"OUT_OF_MEMORY\"}\n");
            }
            return 1;
        }
        seedDemoData(graph);
        fprintf(log, "未找到数据文件，已装载演示网络（罗德岛干员 %d 人 / %d 条协作链路）。\n",
                graph->userCount, graph->edgeCount);
    } else {
        fprintf(log, "已从 %s 载入 %d 个用户，%d 条好友关系。\n",
                DATA_FILE, graph->userCount, graph->edgeCount);
    }

    if (serveMode) {
        engineRun(graph);              /* 阻塞到 QUIT 或 stdin 关闭 */
        saveToFile(graph, DATA_FILE);
        graphDestroy(graph);
        return 0;
    }

    printf("欢迎使用社交网络好友关系系统！\n");

    bool running = true;
    while (running) {
        showMainMenu();

        int choice = 0;
        if (!readInt(&choice)) {
            if (feof(stdin)) {
                printf("\n检测到输入结束，自动保存后退出。\n");
                break;
            }
            printf("  无效输入：请输入 0-13 之间的数字。\n");
            continue;
        }

        switch (choice) {
        case 1:  handleAddUser(graph);                 break;
        case 2:  handleAddFriend(graph);               break;
        case 3:  handleRemoveFriend(graph);            break;
        case 4:  displayAllUsers(graph);               break;
        case 5: {
            int userId = promptUserId("请输入用户 ID：");
            if (userId >= 0) {
                displayFriends(graph, userId);
            }
            break;
        }
        case 6:  handleShortestPath(graph);            break;
        case 7:  handleCommonFriends(graph);           break;
        case 8:  handleRecommend(graph);               break;
        case 9:  handleComponent(graph);               break;
        case 10: displayStatistics(graph);             break;
        case 11: handleSave(graph);                    break;
        case 12: graph = handleLoad(graph);            break;
        case 13: displayGraphStructure(graph);         break;
        case 0:
            printf("感谢使用，再见！\n");
            running = false;
            break;
        default:
            printf("  无效的选择，请输入 0-13。\n");
            break;
        }
    }

    /* 退出前统一保存并释放全部动态内存 */
    if (saveToFile(graph, DATA_FILE) == ST_OK) {
        printf("数据已保存到 %s。\n", DATA_FILE);
    }
    graphDestroy(graph);
    return 0;
}
