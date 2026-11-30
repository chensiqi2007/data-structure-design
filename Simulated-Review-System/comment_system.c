#include <stdio.h>   // 用於輸入輸出（printf, scanf, fgets等）
#include <stdlib.h>  // 用於動態記憶體分配（malloc, free, realloc）
#include <string.h>  // 用於字串操作（strcpy, strcmp, strlen等）
#include <time.h>    // 用於時間戳生成（time）

#define MAX_CONTENT_LEN 512      // 評論內容最大長度
#define MAX_AUTHOR_LEN 64        // 作者名稱最大長度
#define MAX_DEPTH 3              // 最大嵌套深度（限制3層）
#define INIT_CHILDREN_CAPACITY 4 // 初始子節點陣列容量

// 評論節點結構體（多叉樹節點）
typedef struct CommentNode {
    int id;                        // 評論ID（唯一標識）
    char content[MAX_CONTENT_LEN]; // 評論內容
    char author[MAX_AUTHOR_LEN];   // 作者名稱
    time_t timestamp;              // 時間戳
    int likeCount;                 // 按讚數
    
    // 樹結構部分
    struct CommentNode* parent;    // 父節點指標（NULL表示主評論）
    struct CommentNode** children; // 子節點陣列（動態分配）
    
    int childCount;                // 當前子節點數量
    int childCapacity;             // 子節點陣列容量
    int depth;                     // 嵌套深度（0表示主評論）
} CommentNode;

// 評論系統結構體（管理所有評論）
typedef struct {
    CommentNode** rootComments;    // 主評論陣列（森林）
    int rootCount;                 // 主評論數量
    int rootCapacity;              // 主評論陣列容量
    int nextId;                    // 下一個可用的評論ID
} CommentSystem;

// ==================== 樹的基本操作 ====================

// 建立新的評論節點
CommentNode* createCommentNode(int id, char* content, char* author) {
    CommentNode* node = (CommentNode*)malloc(sizeof(CommentNode));
    if (node == NULL) {
        printf("記憶體分配失敗！\n");
        return NULL;
    }
    
    // 初始化基本欄位
    node->id = id;
    strncpy(node->content, content, MAX_CONTENT_LEN - 1);
    node->content[MAX_CONTENT_LEN - 1] = '\0';
    strncpy(node->author, author, MAX_AUTHOR_LEN - 1);
    node->author[MAX_AUTHOR_LEN - 1] = '\0';
    node->timestamp = time(NULL);
    node->likeCount = 0;
    
    // 初始化樹結構欄位
    node->parent = NULL;
    node->children = NULL;
    node->childCount = 0;
    node->childCapacity = 0;
    node->depth = 0;
    
    return node;
}

// 新增回覆（建立父子關係）
int addReply(CommentNode* parent, CommentNode* reply) {
    if (parent == NULL || reply == NULL) return 0;

    // 檢查深度限制
    if (parent->depth >= MAX_DEPTH) {
        printf("超過最大嵌套深度（%d層）！無法新增回覆。\n", MAX_DEPTH);
        return 0;
    }
    
    // 檢查是否需要擴展陣列
    if (parent->childCount >= parent->childCapacity) {
        int newCapacity = (parent->childCapacity == 0) ? 
                          INIT_CHILDREN_CAPACITY : 
                          parent->childCapacity * 2;
        
        CommentNode** newChildren = (CommentNode**)realloc(
            parent->children, 
            newCapacity * sizeof(CommentNode*)
        );
        
        if (newChildren == NULL) {
            printf("記憶體擴展失敗！\n");
            return 0;
        }
        
        parent->children = newChildren;
        parent->childCapacity = newCapacity;
    }
    
    // 建立父子關係
    parent->children[parent->childCount] = reply;
    reply->parent = parent;
    reply->depth = parent->depth + 1;
    parent->childCount++;
    
    printf("回覆新增成功！\n");
    return 1;
}

// 初始化評論系統
void initCommentSystem(CommentSystem* system) {
    system->rootComments = NULL;
    system->rootCount = 0;
    system->rootCapacity = 0;
    system->nextId = 1;
}

// 新增主評論
int addRootComment(CommentSystem* system, CommentNode* comment) {
    if (system == NULL || comment == NULL) return 0;

    // 檢查是否需要擴展陣列
    if (system->rootCount >= system->rootCapacity) {
        int newCapacity = (system->rootCapacity == 0) ? 
                          INIT_CHILDREN_CAPACITY : 
                          system->rootCapacity * 2;
        
        CommentNode** newRoots = (CommentNode**)realloc(
            system->rootComments,
            newCapacity * sizeof(CommentNode*)
        );
        
        if (newRoots == NULL) {
            printf("記憶體擴展失敗！\n");
            return 0;
        }
        
        system->rootComments = newRoots;
        system->rootCapacity = newCapacity;
    }
    
    // 確保為主評論
    comment->parent = NULL;
    comment->depth = 0;
    
    // 加入主評論陣列
    system->rootComments[system->rootCount] = comment;
    system->rootCount++;
    
    printf("主評論新增成功！\n");
    return 1;
}

// ==================== 樹的走訪操作 ====================

// 前序走訪：先顯示當前評論，再顯示子評論
void displayComment(CommentNode* node, int indent) {
    if (node == NULL) return;
    
    // 列印縮排（表示層級）
    for (int i = 0; i < indent; i++) {
        printf("  ");  // 每層縮排2個空格
    }
    if (indent > 0) {
        printf("└─ ");
    }
    
    // 顯示評論內容
    printf("[%s] %s (按讚: %d, ID: %d)\n", 
           node->author, 
           node->content, 
           node->likeCount,
           node->id);
    
    // 遞迴顯示所有子評論
    for (int i = 0; i < node->childCount; i++) {
        displayComment(node->children[i], indent + 1);
    }
}

// 後序走訪：先處理子節點，再處理當前節點
void postOrderTraverse(CommentNode* node, void (*visit)(CommentNode*)) {
    if (node == NULL) return;
    
    // 先走訪所有子節點
    for (int i = 0; i < node->childCount; i++) {
        postOrderTraverse(node->children[i], visit);
    }
    
    // 再處理當前節點
    visit(node);
}

// 顯示所有主評論及其回覆
void displayAllComments(CommentSystem* system) {
    if (system->rootCount == 0) {
        printf("暫無評論！\n");
        return;
    }
    
    printf("\n========== 評論列表 ==========\n");
    for (int i = 0; i < system->rootCount; i++) {
        printf("\n--- 主評論 %d ---\n", i + 1);
        displayComment(system->rootComments[i], 0);
    }
    printf("\n==============================\n\n");
}

// ==================== 查找操作 ====================

// 深度優先搜尋：根據ID查找評論
CommentNode* findCommentById(CommentNode* root, int id) {
    if (root == NULL) return NULL;
    
    // 如果當前節點符合，直接返回
    if (root->id == id) {
        return root;
    }
    
    // 在子樹中遞迴查找
    for (int i = 0; i < root->childCount; i++) {
        CommentNode* found = findCommentById(root->children[i], id);
        if (found != NULL) {
            return found;
        }
    }
    
    return NULL;
}

// 在整個系統中查找評論
CommentNode* findCommentInSystem(CommentSystem* system, int id) {
    for (int i = 0; i < system->rootCount; i++) {
        CommentNode* found = findCommentById(system->rootComments[i], id);
        if (found != NULL) {
            return found;
        }
    }
    return NULL;
}

// 查找某個作者的所有評論
void findCommentsByAuthor(CommentNode* root, char* author, 
                          CommentNode** results, int* count, int maxResults) {
    if (root == NULL || *count >= maxResults) return;
    
    // 如果當前節點符合，加入結果陣列
    if (strcmp(root->author, author) == 0) {
        results[*count] = root;
        (*count)++;
    }
    
    // 遞迴查找子樹
    for (int i = 0; i < root->childCount; i++) {
        findCommentsByAuthor(root->children[i], author, results, count, maxResults);
    }
}

// ==================== 刪除操作 ====================

// 從父節點的子節點陣列中移除指定節點
void removeFromParent(CommentNode* parent, CommentNode* child) {
    if (parent == NULL || child == NULL) return;
    
    // 查找子節點在陣列中的位置
    int index = -1;
    for (int i = 0; i < parent->childCount; i++) {
        if (parent->children[i] == child) {
            index = i;
            break;
        }
    }
    
    if (index == -1) {
        printf("未找到子節點！\n");
        return;
    }
    
    // 將後面的元素前移
    for (int i = index; i < parent->childCount - 1; i++) {
        parent->children[i] = parent->children[i + 1];
    }
    
    parent->childCount--;
}

// 刪除評論及其所有子評論（級聯刪除）
void deleteComment(CommentNode* node) {
    if (node == NULL) return;
    
    // 先刪除所有子評論（後序走訪，從後往前避免索引錯亂）
    for (int i = node->childCount - 1; i >= 0; i--) {
        deleteComment(node->children[i]);
    }
    
    // 從父節點中移除
    if (node->parent != NULL) {
        removeFromParent(node->parent, node);
    }
    
    // 釋放子節點陣列記憶體
    if (node->children != NULL) {
        free(node->children);
    }
    
    // 釋放節點本身
    free(node);
}

// 從系統中刪除指定ID的評論
int deleteCommentFromSystem(CommentSystem* system, int id) {
    // 查找評論
    CommentNode* target = findCommentInSystem(system, id);
    if (target == NULL) {
        printf("未找到ID為 %d 的評論！\n", id);
        return 0;
    }
    
    // 如果是主評論，從系統中移除
    if (target->parent == NULL) {
        for (int i = 0; i < system->rootCount; i++) {
            if (system->rootComments[i] == target) {
                // 將後面的元素前移
                for (int j = i; j < system->rootCount - 1; j++) {
                    system->rootComments[j] = system->rootComments[j + 1];
                }
                system->rootCount--;
                break;
            }
        }
    }
    
    // 刪除評論及其所有子評論
    deleteComment(target);
    
    printf("評論 %d 及其所有回覆已刪除！\n", id);
    return 1;
}

// ==================== 統計與輔助功能 ====================

// 統計某個評論及其所有子評論的總數
int countAllComments(CommentNode* root) {
    if (root == NULL) return 0;
    
    int count = 1;  // 當前節點
    
    // 遞迴統計所有子節點
    for (int i = 0; i < root->childCount; i++) {
        count += countAllComments(root->children[i]);
    }
    
    return count;
}

// 統計系統中的總評論數
int countTotalComments(CommentSystem* system) {
    int total = 0;
    for (int i = 0; i < system->rootCount; i++) {
        total += countAllComments(system->rootComments[i]);
    }
    return total;
}

// 計算樹的最大深度
int getTreeDepth(CommentNode* root) {
    if (root == NULL) return 0;
    if (root->childCount == 0) return 1;
    
    int maxChildDepth = 0;
    for (int i = 0; i < root->childCount; i++) {
        int childDepth = getTreeDepth(root->children[i]);
        if (childDepth > maxChildDepth) {
            maxChildDepth = childDepth;
        }
    }
    
    return 1 + maxChildDepth;
}

// 給評論按讚
void likeComment(CommentNode* comment) {
    if (comment == NULL) {
        printf("評論不存在！\n");
        return;
    }
    
    comment->likeCount++;
    printf("評論 %d 按讚成功！當前按讚數：%d\n", comment->id, comment->likeCount);
}

// 輸入評論資訊
void inputCommentInfo(char* content, char* author) {
    printf("請輸入評論內容：");
    fgets(content, MAX_CONTENT_LEN, stdin);
    content[strcspn(content, "\n")] = 0;  // 移除換行符
    
    printf("請輸入作者名稱：");
    fgets(author, MAX_AUTHOR_LEN, stdin);
    author[strcspn(author, "\n")] = 0;    // 移除換行符
}

// ==================== 選單系統 ====================

// 主選單
void showMainMenu() {
    printf("\n========== 評論系統 ==========\n");
    printf("1. 新增主評論\n");
    printf("2. 新增回覆\n");
    printf("3. 顯示所有評論\n");
    printf("4. 查找評論\n");
    printf("5. 刪除評論\n");
    printf("6. 按讚評論\n");
    printf("7. 統計資訊\n");
    printf("0. 退出程式\n");
    printf("================================\n");
    printf("請選擇操作：");
}

// 查找子選單
void showSearchMenu() {
    printf("\n========== 查找評論 ==========\n");
    printf("1. 根據ID查找\n");
    printf("2. 根據作者查找\n");
    printf("0. 返回主選單\n");
    printf("================================\n");
    printf("請選擇操作：");
}

// 清除殘留輸入緩衝區
void clearInputBuffer() {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

// ==================== 主程式 ====================

int main() {
    CommentSystem system;
    initCommentSystem(&system);
    
    int choice, subChoice;
    int commentId, parentId;
    char content[MAX_CONTENT_LEN];
    char author[MAX_AUTHOR_LEN];
    
    printf("歡迎使用模擬抖音評論系統！\n");
    
    while (1) {
        showMainMenu();
        if (scanf("%d", &choice) != 1) {
            clearInputBuffer();
            printf("輸入無效，請輸入數字選項！\n");
            continue;
        }
        clearInputBuffer(); // 清除輸入緩衝區
        
        switch (choice) {
            case 1: { // 新增主評論
                inputCommentInfo(content, author);
                CommentNode* newComment = createCommentNode(
                    system.nextId++, content, author
                );
                if (newComment != NULL) {
                    if (!addRootComment(&system, newComment)) {
                        free(newComment);
                    }
                }
                break;
            }
                
            case 2: { // 新增回覆
                printf("請輸入父評論ID：");
                if (scanf("%d", &parentId) != 1) {
                    clearInputBuffer();
                    printf("無效的ID格式！\n");
                    break;
                }
                clearInputBuffer();
                
                CommentNode* parent = findCommentInSystem(&system, parentId);
                if (parent == NULL) {
                    printf("未找到ID為 %d 的評論！\n", parentId);
                    break;
                }
                
                if (parent->depth >= MAX_DEPTH) {
                    printf("超過最大嵌套深度（%d層）！無法新增回覆。\n", MAX_DEPTH);
                    break;
                }
                
                inputCommentInfo(content, author);
                CommentNode* newReply = createCommentNode(
                    system.nextId++, content, author
                );
                if (newReply != NULL) {
                    if (!addReply(parent, newReply)) {
                        free(newReply);
                    }
                }
                break;
            }
                
            case 3: // 顯示所有評論
                displayAllComments(&system);
                break;
                
            case 4: { // 查找評論
                int inSearchMenu = 1;
                while (inSearchMenu) {
                    showSearchMenu();
                    if (scanf("%d", &subChoice) != 1) {
                        clearInputBuffer();
                        printf("輸入無效，請輸入數字選項！\n");
                        continue;
                    }
                    clearInputBuffer();
                    
                    switch (subChoice) {
                        case 1: { // 根據ID查找
                            printf("請輸入評論ID：");
                            if (scanf("%d", &commentId) != 1) {
                                clearInputBuffer();
                                printf("無效的ID格式！\n");
                                break;
                            }
                            clearInputBuffer();
                            
                            CommentNode* found = findCommentInSystem(&system, commentId);
                            if (found != NULL) {
                                printf("\n找到評論：\n");
                                displayComment(found, 0);
                            } else {
                                printf("未找到ID為 %d 的評論！\n", commentId);
                            }
                            break;
                        }
                            
                        case 2: { // 根據作者查找
                            printf("請輸入作者名稱：");
                            fgets(author, MAX_AUTHOR_LEN, stdin);
                            author[strcspn(author, "\n")] = 0;
                            
                            printf("\n%s 的所有評論：\n", author);
                            int totalFound = 0;
                            for (int i = 0; i < system.rootCount; i++) {
                                CommentNode* results[100];
                                int count = 0;
                                findCommentsByAuthor(
                                    system.rootComments[i], 
                                    author, 
                                    results, 
                                    &count, 
                                    100
                                );
                                
                                for (int j = 0; j < count; j++) {
                                    displayComment(results[j], 0);
                                    printf("\n");
                                    totalFound++;
                                }
                            }
                            if (totalFound == 0) {
                                printf("未找到該作者的任何評論。\n");
                            }
                            break;
                        }
                            
                        case 0:
                            inSearchMenu = 0;
                            break;
                            
                        default:
                            printf("無效的選擇，請重新輸入！\n");
                    }
                }
                break;
            }
                
            case 5: { // 刪除評論
                printf("請輸入要刪除的評論ID：");
                if (scanf("%d", &commentId) != 1) {
                    clearInputBuffer();
                    printf("無效的ID格式！\n");
                    break;
                }
                clearInputBuffer();
                deleteCommentFromSystem(&system, commentId);
                break;
            }
                
            case 6: { // 按讚評論
                printf("請輸入要按讚的評論ID：");
                if (scanf("%d", &commentId) != 1) {
                    clearInputBuffer();
                    printf("無效的ID格式！\n");
                    break;
                }
                clearInputBuffer();
                
                CommentNode* target = findCommentInSystem(&system, commentId);
                if (target != NULL) {
                    likeComment(target);
                } else {
                    printf("未找到ID為 %d 的評論！\n", commentId);
                }
                break;
            }
                
            case 7: { // 統計資訊
                int totalComments = countTotalComments(&system);
                printf("\n========== 統計資訊 ==========\n");
                printf("主評論數量：%d\n", system.rootCount);
                printf("總評論數量：%d\n", totalComments);
                if (system.rootCount > 0) {
                    printf("平均每主評論回覆數：%.2f\n", 
                           (float)(totalComments - system.rootCount) / 
                           system.rootCount);
                }
                printf("==============================\n\n");
                break;
            }
                
            case 0: { // 退出程式
                printf("感謝使用，再見！\n");
                // 釋放所有記憶體
                for (int i = 0; i < system.rootCount; i++) {
                    deleteComment(system.rootComments[i]);
                }
                if (system.rootComments != NULL) {
                    free(system.rootComments);
                }
                return 0;
            }
                
            default:
                printf("無效的大小選擇，請重新輸入！\n");
        }
    }
    
    return 0;
}