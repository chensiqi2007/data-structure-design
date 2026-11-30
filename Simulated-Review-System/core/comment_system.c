/*
 * ============================================================
 *  模拟抖音评论系统 —— C 语言多叉树核心（CLI + JSON 模式）
 * ============================================================
 *  数据结构：
 *      CommentSystem  —— 森林（主评论数组，动态扩容）
 *      CommentNode    —— 多叉树节点（children 动态数组，按 4/8/16 翻倍扩容）
 *
 *  与原交互式版本的关系：
 *      树结构、深度限制、级联删除、后序释放等算法逻辑完全保留，
 *      只是把 while(1) 菜单换成"一次进程=一次操作"的无状态 CLI：
 *          启动 → 从 comments.json 重建整棵树 → 执行一个命令
 *               → 写回 comments.json → 向 stdout 输出一段 JSON
 *
 *  编码策略（Windows 关键点）：
 *      必须用 -municode 编译，使用 wmain 取 UTF-16 命令行，再转 UTF-8。
 *      否则中文参数会被 CRT 按 GBK(CP936) 转码，进入程序即损坏。
 *      stdout 为 UTF-8，不经过任何代码页转换，便于 Node.js 直接解析。
 * ============================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <ctype.h>

#include "vendor/cJSON.h"

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#define MAKE_DIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MAKE_DIR(p) mkdir(p, 0755)
#endif

/* ---------------- 常量（与原版保持一致） ---------------- */
#define MAX_CONTENT_LEN 512      /* 评论内容最大长度 */
#define MAX_AUTHOR_LEN 64        /* 作者名称最大长度 */
#define MAX_DEPTH 3              /* 最大嵌套深度（0 为一级主评论） */
#define INIT_CHILDREN_CAPACITY 4 /* 初始子节点数组容量 */
#define MAX_DATA_FILE_BYTES (16 * 1024 * 1024)
#define MAX_SEARCH_RESULTS 500

/* 退出码约定：0 成功 / 2 业务错误 / 3 用法错误 / 1 内部错误 */
#define EXIT_OK 0
#define EXIT_BUSINESS 2
#define EXIT_USAGE 3
#define EXIT_INTERNAL 1

/* ---------------- 评论节点（多叉树节点） ---------------- */
typedef struct CommentNode {
    int id;                        /* 评论ID（唯一标识） */
    char content[MAX_CONTENT_LEN]; /* 评论内容 */
    char author[MAX_AUTHOR_LEN];   /* 作者名称 */
    time_t timestamp;              /* 时间戳 */
    int likeCount;                 /* 点赞数 */

    /* 树结构部分 */
    struct CommentNode *parent;    /* 父节点指针（NULL 表示主评论） */
    struct CommentNode **children; /* 子节点数组（动态分配） */

    int childCount;                /* 当前子节点数量 */
    int childCapacity;             /* 子节点数组容量（体现动态扩容） */
    int depth;                     /* 嵌套深度（0 表示主评论） */
} CommentNode;

/* ---------------- 评论系统（森林） ---------------- */
typedef struct {
    CommentNode **rootComments; /* 主评论数组 */
    int rootCount;
    int rootCapacity;
    int nextId;
    int maxObservedId; /* 载入时用于校正 nextId */
} CommentSystem;

/* ---------------- 日志：默认静默，stdout 只留给 JSON ---------------- */
static int gVerbose = 0;
#define LOG_INFO(...)            \
    do {                         \
        if (gVerbose) {          \
            fprintf(stderr, __VA_ARGS__); \
        }                        \
    } while (0)

/* ---------------- 数据文件路径 ---------------- */
static const char *gDataPath = "data/comments.json";

/* ============================================================
 *  一、树的基本操作（保留原算法）
 * ============================================================ */

CommentNode *createCommentNode(int id, const char *content, const char *author) {
    CommentNode *node = (CommentNode *)malloc(sizeof(CommentNode));
    if (node == NULL) {
        LOG_INFO("内存分配失败！\n");
        return NULL;
    }

    node->id = id;
    strncpy(node->content, content, MAX_CONTENT_LEN - 1);
    node->content[MAX_CONTENT_LEN - 1] = '\0';
    strncpy(node->author, author, MAX_AUTHOR_LEN - 1);
    node->author[MAX_AUTHOR_LEN - 1] = '\0';
    node->timestamp = time(NULL);
    node->likeCount = 0;

    node->parent = NULL;
    node->children = NULL;
    node->childCount = 0;
    node->childCapacity = 0;
    node->depth = 0;

    return node;
}

/* 新增回复：建立父子关系，容量不足时翻倍扩容，并校验深度上限 */
int addReply(CommentNode *parent, CommentNode *reply) {
    if (parent == NULL || reply == NULL) return 0;

    /* 深度限制：父节点已在最大深度则拒绝 */
    if (parent->depth >= MAX_DEPTH) {
        LOG_INFO("超过最大嵌套深度（%d层）！无法新增回复。\n", MAX_DEPTH);
        return 0;
    }

    /* 动态扩容：0 -> 4 -> 8 -> 16 ... */
    if (parent->childCount >= parent->childCapacity) {
        int newCapacity = (parent->childCapacity == 0)
                              ? INIT_CHILDREN_CAPACITY
                              : parent->childCapacity * 2;

        CommentNode **newChildren = (CommentNode **)realloc(
            parent->children, (size_t)newCapacity * sizeof(CommentNode *));

        if (newChildren == NULL) {
            LOG_INFO("内存扩展失败！\n");
            return 0;
        }

        parent->children = newChildren;
        parent->childCapacity = newCapacity;
    }

    /* 挂载，子节点深度 = 父节点深度 + 1 */
    parent->children[parent->childCount] = reply;
    reply->parent = parent;
    reply->depth = parent->depth + 1;
    parent->childCount++;

    LOG_INFO("回复新增成功！\n");
    return 1;
}

void initCommentSystem(CommentSystem *system) {
    system->rootComments = NULL;
    system->rootCount = 0;
    system->rootCapacity = 0;
    system->nextId = 1;
    system->maxObservedId = 0;
}

/* 新增主评论（森林根结点，同样按 4/8/16 翻倍扩容） */
int addRootComment(CommentSystem *system, CommentNode *comment) {
    if (system == NULL || comment == NULL) return 0;

    if (system->rootCount >= system->rootCapacity) {
        int newCapacity = (system->rootCapacity == 0)
                              ? INIT_CHILDREN_CAPACITY
                              : system->rootCapacity * 2;

        CommentNode **newRoots = (CommentNode **)realloc(
            system->rootComments, (size_t)newCapacity * sizeof(CommentNode *));

        if (newRoots == NULL) {
            LOG_INFO("内存扩展失败！\n");
            return 0;
        }

        system->rootComments = newRoots;
        system->rootCapacity = newCapacity;
    }

    comment->parent = NULL;
    comment->depth = 0;

    system->rootComments[system->rootCount] = comment;
    system->rootCount++;

    if (comment->id > system->maxObservedId) system->maxObservedId = comment->id;

    LOG_INFO("主评论新增成功！\n");
    return 1;
}

/* ============================================================
 *  二、遍历（前序显示 / 后序释放）
 * ============================================================ */

void displayComment(CommentNode *node, int indent) {
    if (node == NULL) return;

    for (int i = 0; i < indent; i++) {
        printf("  ");
    }
    if (indent > 0) {
        printf("└─ ");
    }

    printf("[%s] %s (点赞: %d, ID: %d)\n",
           node->author, node->content, node->likeCount, node->id);

    for (int i = 0; i < node->childCount; i++) {
        displayComment(node->children[i], indent + 1);
    }
}

/* 后序遍历：先释放子树，再释放自己 */
void postOrderTraverse(CommentNode *node, void (*visit)(CommentNode *)) {
    if (node == NULL) return;

    for (int i = 0; i < node->childCount; i++) {
        postOrderTraverse(node->children[i], visit);
    }

    visit(node);
}

void displayAllComments(CommentSystem *system) {
    if (system->rootCount == 0) {
        printf("暂无评论！\n");
        return;
    }

    printf("\n========== 评论列表 ==========\n");
    for (int i = 0; i < system->rootCount; i++) {
        printf("\n--- 主评论 %d ---\n", i + 1);
        displayComment(system->rootComments[i], 0);
    }
    printf("\n==============================\n\n");
}

/* ============================================================
 *  三、查找
 * ============================================================ */

CommentNode *findCommentById(CommentNode *root, int id) {
    if (root == NULL) return NULL;
    if (root->id == id) return root;

    for (int i = 0; i < root->childCount; i++) {
        CommentNode *found = findCommentById(root->children[i], id);
        if (found != NULL) return found;
    }
    return NULL;
}

CommentNode *findCommentInSystem(CommentSystem *system, int id) {
    for (int i = 0; i < system->rootCount; i++) {
        CommentNode *found = findCommentById(system->rootComments[i], id);
        if (found != NULL) return found;
    }
    return NULL;
}

void findCommentsByAuthor(CommentNode *root, const char *author,
                          CommentNode **results, int *count, int maxResults) {
    if (root == NULL || *count >= maxResults) return;

    if (strcmp(root->author, author) == 0) {
        results[*count] = root;
        (*count)++;
    }

    for (int i = 0; i < root->childCount; i++) {
        findCommentsByAuthor(root->children[i], author, results, count, maxResults);
    }
}

/* 模糊查找：作者名或内容包含关键词（用于前端搜索） */
void findCommentsByKeyword(CommentNode *root, const char *keyword, int matchAuthor,
                           CommentNode **results, int *count, int maxResults) {
    if (root == NULL || *count >= maxResults) return;

    int hit = 0;
    if (matchAuthor) {
        hit = (strstr(root->author, keyword) != NULL);
    } else {
        hit = (strstr(root->content, keyword) != NULL);
    }

    if (hit) {
        results[*count] = root;
        (*count)++;
    }

    for (int i = 0; i < root->childCount; i++) {
        findCommentsByKeyword(root->children[i], keyword, matchAuthor,
                              results, count, maxResults);
    }
}

/* ============================================================
 *  四、删除（级联：后序释放子树）
 * ============================================================ */

void removeFromParent(CommentNode *parent, CommentNode *child) {
    if (parent == NULL || child == NULL) return;

    int index = -1;
    for (int i = 0; i < parent->childCount; i++) {
        if (parent->children[i] == child) {
            index = i;
            break;
        }
    }

    if (index == -1) {
        LOG_INFO("未找到子节点！\n");
        return;
    }

    for (int i = index; i < parent->childCount - 1; i++) {
        parent->children[i] = parent->children[i + 1];
    }
    parent->childCount--;
}

void deleteComment(CommentNode *node) {
    if (node == NULL) return;

    for (int i = node->childCount - 1; i >= 0; i--) {
        deleteComment(node->children[i]);
    }

    if (node->parent != NULL) {
        removeFromParent(node->parent, node);
    }

    if (node->children != NULL) {
        free(node->children);
    }

    free(node);
}

int deleteCommentFromSystem(CommentSystem *system, int id) {
    CommentNode *target = findCommentInSystem(system, id);
    if (target == NULL) {
        LOG_INFO("未找到ID为 %d 的评论！\n", id);
        return 0;
    }

    if (target->parent == NULL) {
        for (int i = 0; i < system->rootCount; i++) {
            if (system->rootComments[i] == target) {
                for (int j = i; j < system->rootCount - 1; j++) {
                    system->rootComments[j] = system->rootComments[j + 1];
                }
                system->rootCount--;
                break;
            }
        }
    }

    deleteComment(target);

    LOG_INFO("评论 %d 及其所有回复已删除！\n", id);
    return 1;
}

/* 释放整片森林（等价于对每个根做后序释放） */
void destroyCommentSystem(CommentSystem *system) {
    for (int i = 0; i < system->rootCount; i++) {
        deleteComment(system->rootComments[i]);
    }
    if (system->rootComments != NULL) {
        free(system->rootComments);
    }
    system->rootComments = NULL;
    system->rootCount = 0;
    system->rootCapacity = 0;
}

/* ============================================================
 *  五、统计与按赞
 * ============================================================ */

int countAllComments(CommentNode *root) {
    if (root == NULL) return 0;

    int count = 1;
    for (int i = 0; i < root->childCount; i++) {
        count += countAllComments(root->children[i]);
    }
    return count;
}

int countTotalComments(CommentSystem *system) {
    int total = 0;
    for (int i = 0; i < system->rootCount; i++) {
        total += countAllComments(system->rootComments[i]);
    }
    return total;
}

int getTreeDepth(CommentNode *root) {
    if (root == NULL) return 0;
    if (root->childCount == 0) return 1;

    int maxChildDepth = 0;
    for (int i = 0; i < root->childCount; i++) {
        int childDepth = getTreeDepth(root->children[i]);
        if (childDepth > maxChildDepth) maxChildDepth = childDepth;
    }
    return 1 + maxChildDepth;
}

void likeComment(CommentNode *comment) {
    if (comment == NULL) {
        LOG_INFO("评论不存在！\n");
        return;
    }
    comment->likeCount++;
    LOG_INFO("评论 %d 点赞成功！当前点赞数：%d\n", comment->id, comment->likeCount);
}

/* 收集全站点赞总数 */
static void sumLikes(CommentNode *node, long *acc) {
    if (node == NULL) return;
    *acc += node->likeCount;
    for (int i = 0; i < node->childCount; i++) {
        sumLikes(node->children[i], acc);
    }
}

/* ============================================================
 *  六、序列化：数据结构 -> JSON
 * ============================================================ */

static cJSON *nodeToJson(const CommentNode *node) {
    cJSON *o = cJSON_CreateObject();
    if (o == NULL || node == NULL) return o;

    cJSON_AddItemToObject(o, "id", cJSON_CreateNumber(node->id));
    cJSON_AddItemToObject(o, "author", cJSON_CreateString(node->author));
    cJSON_AddItemToObject(o, "content", cJSON_CreateString(node->content));
    cJSON_AddItemToObject(o, "timestamp", cJSON_CreateNumber((double)node->timestamp));
    cJSON_AddItemToObject(o, "likeCount", cJSON_CreateNumber(node->likeCount));
    cJSON_AddItemToObject(o, "depth", cJSON_CreateNumber(node->depth));
    cJSON_AddItemToObject(o, "childCount", cJSON_CreateNumber(node->childCount));
    cJSON_AddItemToObject(o, "childCapacity", cJSON_CreateNumber(node->childCapacity));

    if (node->parent != NULL) {
        cJSON_AddItemToObject(o, "parentId", cJSON_CreateNumber(node->parent->id));
        cJSON_AddItemToObject(o, "parentAuthor", cJSON_CreateString(node->parent->author));
    } else {
        cJSON_AddItemToObject(o, "parentId", cJSON_CreateNull());
        cJSON_AddItemToObject(o, "parentAuthor", cJSON_CreateNull());
    }

    cJSON *kids = cJSON_AddArrayToObject(o, "children");
    if (kids != NULL) {
        for (int i = 0; i < node->childCount; i++) {
            cJSON_AddItemToArray(kids, nodeToJson(node->children[i]));
        }
    }
    return o;
}

static cJSON *rootsToJson(CommentSystem *system) {
    cJSON *arr = cJSON_CreateArray();
    if (arr == NULL) return NULL;
    for (int i = 0; i < system->rootCount; i++) {
        cJSON_AddItemToArray(arr, nodeToJson(system->rootComments[i]));
    }
    return arr;
}

static cJSON *statsToJson(CommentSystem *system) {
    cJSON *o = cJSON_CreateObject();
    if (o == NULL) return o;

    int total = countTotalComments(system);
    int replyCount = total - system->rootCount;

    int maxLevels = 0; /* 最深的一条链有多少层（根=1 层） */
    for (int i = 0; i < system->rootCount; i++) {
        int d = getTreeDepth(system->rootComments[i]);
        if (d > maxLevels) maxLevels = d;
    }

    long likes = 0;
    for (int i = 0; i < system->rootCount; i++) {
        sumLikes(system->rootComments[i], &likes);
    }

    double avgReplies = (system->rootCount > 0)
                            ? (double)replyCount / (double)system->rootCount
                            : 0.0;

    cJSON_AddItemToObject(o, "rootCount", cJSON_CreateNumber(system->rootCount));
    cJSON_AddItemToObject(o, "totalComments", cJSON_CreateNumber(total));
    cJSON_AddItemToObject(o, "replyCount", cJSON_CreateNumber(replyCount));
    cJSON_AddItemToObject(o, "avgReplies", cJSON_CreateNumber(avgReplies));
    cJSON_AddItemToObject(o, "maxLevels", cJSON_CreateNumber(maxLevels));
    cJSON_AddItemToObject(o, "maxDepth", cJSON_CreateNumber(MAX_DEPTH));
    cJSON_AddItemToObject(o, "totalLikes", cJSON_CreateNumber((double)likes));
    cJSON_AddItemToObject(o, "nextId", cJSON_CreateNumber(system->nextId));
    cJSON_AddItemToObject(o, "rootCapacity", cJSON_CreateNumber(system->rootCapacity));
    return o;
}

/* 输出一段 JSON 到 stdout（唯一的标准输出通道） */
static void emitJson(cJSON *obj) {
    char *text = cJSON_PrintUnformatted(obj);
    if (text != NULL) {
        fputs(text, stdout);
        fputc('\n', stdout);
        fflush(stdout);
        cJSON_free(text);
    }
    cJSON_Delete(obj);
}

static int emitError(const char *code, const char *message) {
    cJSON *o = cJSON_CreateObject();
    cJSON_AddItemToObject(o, "ok", cJSON_CreateFalse());
    cJSON_AddItemToObject(o, "code", cJSON_CreateString(code));
    cJSON_AddItemToObject(o, "message", cJSON_CreateString(message));
    emitJson(o);
    return EXIT_BUSINESS;
}

/* ============================================================
 *  七、持久化：comments.json <-> 森林
 * ============================================================ */

static void ensureParentDirs(const char *filePath) {
    char buf[1024];
    size_t len = strlen(filePath);
    if (len >= sizeof(buf)) return;

    strcpy(buf, filePath);
    for (size_t i = 1; i < len; i++) {
        if (buf[i] == '/' || buf[i] == '\\') {
            char saved = buf[i];
            buf[i] = '\0';
            MAKE_DIR(buf); /* 失败一般是已存在，忽略 */
            buf[i] = saved;
        }
    }
}

static char *readWholeFile(const char *path, long *outLen) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long size = ftell(f);
    if (size < 0 || size > MAX_DATA_FILE_BYTES) {
        fclose(f);
        return NULL;
    }
    rewind(f);

    char *buf = (char *)malloc((size_t)size + 1);
    if (buf == NULL) {
        fclose(f);
        return NULL;
    }

    size_t got = fread(buf, 1, (size_t)size, f);
    buf[got] = '\0';
    fclose(f);
    if (outLen != NULL) *outLen = (long)got;
    return buf;
}

/* 递归还原一个节点及其子树 */
static CommentNode *parseNode(cJSON *obj, CommentNode *parent, CommentSystem *system) {
    if (!cJSON_IsObject(obj)) return NULL;

    cJSON *id = cJSON_GetObjectItemCaseSensitive(obj, "id");
    cJSON *author = cJSON_GetObjectItemCaseSensitive(obj, "author");
    cJSON *content = cJSON_GetObjectItemCaseSensitive(obj, "content");
    if (!cJSON_IsNumber(id) || !cJSON_IsString(author) || !cJSON_IsString(content)) {
        return NULL;
    }

    CommentNode *node = createCommentNode((int)id->valuedouble,
                                          content->valuestring,
                                          author->valuestring);
    if (node == NULL) return NULL;

    cJSON *ts = cJSON_GetObjectItemCaseSensitive(obj, "timestamp");
    if (cJSON_IsNumber(ts)) node->timestamp = (time_t)ts->valuedouble;

    cJSON *likes = cJSON_GetObjectItemCaseSensitive(obj, "likeCount");
    if (cJSON_IsNumber(likes)) node->likeCount = (int)likes->valuedouble;

    if (parent == NULL) {
        if (!addRootComment(system, node)) {
            free(node);
            return NULL;
        }
    } else {
        if (!addReply(parent, node)) { /* 理论上合法数据不会触发 */
            free(node);
            return NULL;
        }
    }

    cJSON *children = cJSON_GetObjectItemCaseSensitive(obj, "children");
    if (cJSON_IsArray(children)) {
        cJSON *child = NULL;
        cJSON_ArrayForEach(child, children) {
            parseNode(child, node, system);
        }
    }
    return node;
}

/* 返回 0 = 无文件（全新）, 1 = 载入成功, -1 = 文件损坏 */
static int loadSystem(CommentSystem *system) {
    long len = 0;
    char *raw = readWholeFile(gDataPath, &len);
    if (raw == NULL) return 0;

    cJSON *root = cJSON_ParseWithLength(raw, (size_t)len);
    free(raw);
    if (root == NULL) return -1;

    cJSON *roots = cJSON_GetObjectItemCaseSensitive(root, "roots");
    if (cJSON_IsArray(roots)) {
        cJSON *item = NULL;
        cJSON_ArrayForEach(item, roots) {
            parseNode(item, NULL, system);
        }
    }

    cJSON *nextId = cJSON_GetObjectItemCaseSensitive(root, "nextId");
    if (cJSON_IsNumber(nextId)) {
        system->nextId = (int)nextId->valuedouble;
    }
    if (system->nextId <= system->maxObservedId) {
        system->nextId = system->maxObservedId + 1;
    }

    cJSON_Delete(root);
    return 1;
}

static int saveSystem(CommentSystem *system) {
    cJSON *root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "version", cJSON_CreateNumber(1));
    cJSON_AddItemToObject(root, "savedAt", cJSON_CreateNumber((double)time(NULL)));
    cJSON_AddItemToObject(root, "nextId", cJSON_CreateNumber(system->nextId));
    cJSON_AddItemToObject(root, "roots", rootsToJson(system));

    char *text = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (text == NULL) return 0;

    ensureParentDirs(gDataPath);

    char tmpPath[1024];
    size_t n = strlen(gDataPath);
    if (n + 5 >= sizeof(tmpPath)) {
        cJSON_free(text);
        return 0;
    }
    snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", gDataPath);

    FILE *f = fopen(tmpPath, "wb");
    if (f == NULL) {
        cJSON_free(text);
        return 0;
    }
    size_t len = strlen(text);
    size_t written = fwrite(text, 1, len, f);
    fflush(f);
    fclose(f);
    cJSON_free(text);

    if (written != len) {
        remove(tmpPath);
        return 0;
    }

#ifdef _WIN32
    /* 原子替换，避免写到一半断电导致数据文件损坏 */
    if (MoveFileExA(tmpPath, gDataPath, MOVEFILE_REPLACE_EXISTING) == 0) {
        remove(tmpPath);
        return 0;
    }
#else
    if (rename(tmpPath, gDataPath) != 0) {
        remove(tmpPath);
        return 0;
    }
#endif
    return 1;
}

/* ============================================================
 *  八、命令行参数工具
 * ============================================================ */

/* 严格整数解析：整串必须是数字，避免 "12abc" 被当成 12 */
static int parseId(const char *s, int *out) {
    if (s == NULL || *s == '\0') return 0;
    char *end = NULL;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0' || v <= 0 || v > 2000000000L) return 0;
    *out = (int)v;
    return 1;
}

/* ============================================================
 *  九、命令实现
 * ============================================================ */

static int cmdList(CommentSystem *system, int argc, char **argv) {
    (void)argc; (void)argv;
    cJSON *out = cJSON_CreateObject();
    cJSON_AddItemToObject(out, "ok", cJSON_CreateTrue());
    cJSON_AddItemToObject(out, "stats", statsToJson(system));
    cJSON_AddItemToObject(out, "roots", rootsToJson(system));
    emitJson(out);
    return EXIT_OK;
}

static int cmdAddRoot(CommentSystem *system, int argc, char **argv) {
    if (argc < 4) return emitError("BAD_ARGS", "用法：add_root \"作者\" \"内容\"");

    const char *author = argv[2];
    const char *content = argv[3];

    if (strlen(author) == 0 || strlen(content) == 0)
        return emitError("EMPTY_FIELD", "作者和内容都不能为空");
    if (strlen(author) > MAX_AUTHOR_LEN - 1)
        return emitError("AUTHOR_TOO_LONG", "作者名超过长度上限");
    if (strlen(content) > MAX_CONTENT_LEN - 1)
        return emitError("CONTENT_TOO_LONG", "评论内容超过长度上限");

    CommentNode *node = createCommentNode(system->nextId, content, author);
    if (node == NULL) return emitError("INTERNAL", "内存分配失败");

    if (!addRootComment(system, node)) {
        free(node);
        return emitError("INTERNAL", "挂载主评论失败");
    }
    system->nextId++;

    if (!saveSystem(system)) {
        /* 回滚内存中的新增，保持内存与磁盘一致 */
        deleteCommentFromSystem(system, node->id);
        return emitError("SAVE_FAILED", "写入数据文件失败");
    }

    cJSON *out = cJSON_CreateObject();
    cJSON_AddItemToObject(out, "ok", cJSON_CreateTrue());
    cJSON_AddItemToObject(out, "node", nodeToJson(node));
    cJSON_AddItemToObject(out, "stats", statsToJson(system));
    emitJson(out);

    destroyCommentSystem(system);
    return EXIT_OK;
}

static int cmdReply(CommentSystem *system, int argc, char **argv) {
    if (argc < 5) return emitError("BAD_ARGS", "用法：reply <父ID> \"作者\" \"内容\"");

    int parentId = 0;
    if (!parseId(argv[2], &parentId)) return emitError("BAD_ARGS", "父评论ID必须是正整数");

    CommentNode *parent = findCommentInSystem(system, parentId);
    if (parent == NULL) {
        char msg[128];
        snprintf(msg, sizeof(msg), "未找到ID为 %d 的评论", parentId);
        return emitError("NOT_FOUND", msg);
    }

    if (parent->depth >= MAX_DEPTH) {
        cJSON *out = cJSON_CreateObject();
        cJSON_AddItemToObject(out, "ok", cJSON_CreateFalse());
        cJSON_AddItemToObject(out, "code", cJSON_CreateString("DEPTH_LIMIT"));
        cJSON_AddItemToObject(out, "message",
                              cJSON_CreateString("超过最大嵌套深度，无法继续回复"));
        cJSON_AddItemToObject(out, "parentId", cJSON_CreateNumber(parentId));
        cJSON_AddItemToObject(out, "parentDepth", cJSON_CreateNumber(parent->depth));
        cJSON_AddItemToObject(out, "maxDepth", cJSON_CreateNumber(MAX_DEPTH));
        emitJson(out);
        return EXIT_BUSINESS;
    }

    const char *author = argv[3];
    const char *content = argv[4];
    if (strlen(author) == 0 || strlen(content) == 0)
        return emitError("EMPTY_FIELD", "作者和内容都不能为空");
    if (strlen(author) > MAX_AUTHOR_LEN - 1)
        return emitError("AUTHOR_TOO_LONG", "作者名超过长度上限");
    if (strlen(content) > MAX_CONTENT_LEN - 1)
        return emitError("CONTENT_TOO_LONG", "评论内容超过长度上限");

    CommentNode *node = createCommentNode(system->nextId, content, author);
    if (node == NULL) return emitError("INTERNAL", "内存分配失败");

    if (!addReply(parent, node)) {
        free(node);
        return emitError("DEPTH_LIMIT", "超过最大嵌套深度，无法继续回复");
    }
    system->nextId++;

    if (!saveSystem(system)) {
        deleteCommentFromSystem(system, node->id);
        return emitError("SAVE_FAILED", "写入数据文件失败");
    }

    cJSON *out = cJSON_CreateObject();
    cJSON_AddItemToObject(out, "ok", cJSON_CreateTrue());
    cJSON_AddItemToObject(out, "node", nodeToJson(node));
    cJSON_AddItemToObject(out, "stats", statsToJson(system));
    emitJson(out);

    destroyCommentSystem(system);
    return EXIT_OK;
}

static int cmdLike(CommentSystem *system, int argc, char **argv) {
    if (argc < 3) return emitError("BAD_ARGS", "用法：like <ID> [次数]");

    int id = 0;
    if (!parseId(argv[2], &id)) return emitError("BAD_ARGS", "评论ID必须是正整数");

    int times = 1;
    if (argc >= 4) {
        int n = 0;
        if (!parseId(argv[3], &n)) return emitError("BAD_ARGS", "次数必须是正整数");
        if (n > 100000) return emitError("BAD_ARGS", "单次点赞次数不能超过 100000");
        times = n;
    }

    CommentNode *node = findCommentInSystem(system, id);
    if (node == NULL) {
        char msg[128];
        snprintf(msg, sizeof(msg), "未找到ID为 %d 的评论", id);
        return emitError("NOT_FOUND", msg);
    }

    for (int i = 0; i < times; i++) likeComment(node);

    if (!saveSystem(system)) return emitError("SAVE_FAILED", "写入数据文件失败");

    cJSON *out = cJSON_CreateObject();
    cJSON_AddItemToObject(out, "ok", cJSON_CreateTrue());
    cJSON_AddItemToObject(out, "id", cJSON_CreateNumber(id));
    cJSON_AddItemToObject(out, "likeCount", cJSON_CreateNumber(node->likeCount));
    cJSON_AddItemToObject(out, "stats", statsToJson(system));
    emitJson(out);

    destroyCommentSystem(system);
    return EXIT_OK;
}

static int cmdDelete(CommentSystem *system, int argc, char **argv) {
    if (argc < 3) return emitError("BAD_ARGS", "用法：delete <ID>");

    int id = 0;
    if (!parseId(argv[2], &id)) return emitError("BAD_ARGS", "评论ID必须是正整数");

    CommentNode *node = findCommentInSystem(system, id);
    if (node == NULL) {
        char msg[128];
        snprintf(msg, sizeof(msg), "未找到ID为 %d 的评论", id);
        return emitError("NOT_FOUND", msg);
    }

    int removed = countAllComments(node); /* 级联删除前先统计影响面 */

    if (!deleteCommentFromSystem(system, id)) return emitError("INTERNAL", "删除失败");

    if (!saveSystem(system)) return emitError("SAVE_FAILED", "写入数据文件失败");

    cJSON *out = cJSON_CreateObject();
    cJSON_AddItemToObject(out, "ok", cJSON_CreateTrue());
    cJSON_AddItemToObject(out, "id", cJSON_CreateNumber(id));
    cJSON_AddItemToObject(out, "removedCount", cJSON_CreateNumber(removed));
    cJSON_AddItemToObject(out, "stats", statsToJson(system));
    emitJson(out);
    return EXIT_OK;
}

static int cmdSearch(CommentSystem *system, int argc, char **argv) {
    if (argc < 4) return emitError("BAD_ARGS", "用法：search <author|content|id> <关键词>");

    const char *mode = argv[2];
    const char *keyword = argv[3];

    cJSON *out = cJSON_CreateObject();
    cJSON *results = cJSON_CreateArray();

    if (strcmp(mode, "id") == 0) {
        int id = 0;
        if (!parseId(keyword, &id)) {
            cJSON_Delete(out); cJSON_Delete(results);
            return emitError("BAD_ARGS", "id 检索需要正整数");
        }
        CommentNode *node = findCommentInSystem(system, id);
        if (node != NULL) cJSON_AddItemToArray(results, nodeToJson(node));
    } else if (strcmp(mode, "author") == 0 || strcmp(mode, "content") == 0) {
        CommentNode *hits[MAX_SEARCH_RESULTS];
        int count = 0;
        int matchAuthor = (strcmp(mode, "author") == 0);
        for (int i = 0; i < system->rootCount && count < MAX_SEARCH_RESULTS; i++) {
            findCommentsByKeyword(system->rootComments[i], keyword, matchAuthor,
                                  hits, &count, MAX_SEARCH_RESULTS);
        }
        for (int i = 0; i < count; i++) {
            cJSON_AddItemToArray(results, nodeToJson(hits[i]));
        }
    } else {
        cJSON_Delete(out); cJSON_Delete(results);
        return emitError("BAD_ARGS", "检索模式只能是 author / content / id");
    }

    cJSON_AddItemToObject(out, "ok", cJSON_CreateTrue());
    cJSON_AddItemToObject(out, "mode", cJSON_CreateString(mode));
    cJSON_AddItemToObject(out, "keyword", cJSON_CreateString(keyword));
    cJSON_AddItemToObject(out, "count", cJSON_CreateNumber(cJSON_GetArraySize(results)));
    cJSON_AddItemToObject(out, "results", results);
    emitJson(out);
    return EXIT_OK;
}

static int cmdStats(CommentSystem *system, int argc, char **argv) {
    (void)argc; (void)argv;
    cJSON *out = cJSON_CreateObject();
    cJSON_AddItemToObject(out, "ok", cJSON_CreateTrue());
    cJSON_AddItemToObject(out, "stats", statsToJson(system));
    emitJson(out);
    return EXIT_OK;
}

/* 清空数据（演示/重置用） */
static int cmdReset(CommentSystem *system, int argc, char **argv) {
    (void)argc; (void)argv;
    destroyCommentSystem(system);
    initCommentSystem(system);
    if (!saveSystem(system)) return emitError("SAVE_FAILED", "写入数据文件失败");

    cJSON *out = cJSON_CreateObject();
    cJSON_AddItemToObject(out, "ok", cJSON_CreateTrue());
    cJSON_AddItemToObject(out, "stats", statsToJson(system));
    cJSON_AddItemToObject(out, "roots", cJSON_CreateArray());
    emitJson(out);
    return EXIT_OK;
}

/* ============================================================
 *  十、入口
 * ============================================================ */

static void printUsage(void) {
    fprintf(stderr,
            "\n模拟抖音评论系统 —— C 多叉树引擎（CLI + JSON）\n"
            "用法：\n"
            "  comment_system list                          列出整片评论森林（JSON）\n"
            "  comment_system add_root <作者> <内容>          新增主评论（一级）\n"
            "  comment_system reply <父ID> <作者> <内容>      回复某条评论（深度上限 %d）\n"
            "  comment_system like <ID>                     点赞\n"
            "  comment_system delete <ID>                   删除该评论及其全部子回复\n"
            "  comment_system search <author|content|id> <词> 检索\n"
            "  comment_system stats                         统计信息\n"
            "  comment_system reset                         清空全部数据\n"
            "\n"
            "数据文件：环境变量 COMMENT_DATA，默认 data/comments.json\n"
            "输出：stdout 为单行 UTF-8 JSON；诊断信息仅在 COMMENT_DEBUG=1 时输出到 stderr\n\n",
            MAX_DEPTH);
}

static int runCommand(int argc, char **argv) {
    const char *env = getenv("COMMENT_DATA");
    if (env != NULL && *env != '\0') gDataPath = env;

    env = getenv("COMMENT_DEBUG");
    if (env != NULL && strcmp(env, "1") == 0) gVerbose = 1;

    if (argc < 2) {
        printUsage();
        return EXIT_USAGE;
    }

    CommentSystem system;
    initCommentSystem(&system);

    int loaded = loadSystem(&system);
    if (loaded < 0) {
        destroyCommentSystem(&system);
        return emitError("DATA_CORRUPTED",
                         "data/comments.json 解析失败，请修复或执行 reset 重建");
    }

    int exitCode;
    const char *cmd = argv[1];

    if (strcmp(cmd, "list") == 0) {
        exitCode = cmdList(&system, argc, argv);
    } else if (strcmp(cmd, "add_root") == 0) {
        exitCode = cmdAddRoot(&system, argc, argv);
    } else if (strcmp(cmd, "reply") == 0) {
        exitCode = cmdReply(&system, argc, argv);
    } else if (strcmp(cmd, "like") == 0) {
        exitCode = cmdLike(&system, argc, argv);
    } else if (strcmp(cmd, "delete") == 0) {
        exitCode = cmdDelete(&system, argc, argv);
    } else if (strcmp(cmd, "search") == 0) {
        exitCode = cmdSearch(&system, argc, argv);
    } else if (strcmp(cmd, "stats") == 0) {
        exitCode = cmdStats(&system, argc, argv);
    } else if (strcmp(cmd, "reset") == 0) {
        exitCode = cmdReset(&system, argc, argv);
    } else {
        printUsage();
        exitCode = EXIT_USAGE;
    }

    destroyCommentSystem(&system);
    return exitCode;
}

#ifdef _WIN32

/* 宽字符 -> UTF-8，规避 CRT 用 GBK 转换命令行参数导致的乱码 */
static char *wideToUtf8(const wchar_t *w) {
    int need = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (need <= 0) return NULL;

    char *s = (char *)malloc((size_t)need);
    if (s == NULL) return NULL;

    if (WideCharToMultiByte(CP_UTF8, 0, w, -1, s, need, NULL, NULL) <= 0) {
        free(s);
        return NULL;
    }
    return s;
}

int wmain(int argc, wchar_t *wargv[]) {
    /* 控制台与标准流统一走 UTF-8，直接双击运行时中文也不乱码 */
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    char **argv = (char **)calloc((size_t)argc + 1, sizeof(char *));
    if (argv == NULL) return EXIT_INTERNAL;

    for (int i = 0; i < argc; i++) {
        argv[i] = wideToUtf8(wargv[i]);
        if (argv[i] == NULL) argv[i] = (char *)"";
    }

    int code = runCommand(argc, argv);

    for (int i = 0; i < argc; i++) {
        if (argv[i] != (char *)"") free(argv[i]);
    }
    free(argv);
    return code;
}

#else

int main(int argc, char **argv) {
    return runCommand(argc, argv);
}

#endif
