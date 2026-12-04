#pragma once

namespace pacman {

struct SkillTreeNode {
    char name[24];
    bool unlocked;
    SkillTreeNode* left;
    SkillTreeNode* right;
};

class SkillTree {
public:
    static SkillTreeNode* createNode(const char* name, bool unlocked = false);
    static void insertLeft(SkillTreeNode* parent, SkillTreeNode* child);
    static void insertRight(SkillTreeNode* parent, SkillTreeNode* child);
    static void free(SkillTreeNode* root);

    static int depth(const SkillTreeNode* root);
    static int count(const SkillTreeNode* root);
    static int leafCount(const SkillTreeNode* root);

    template <typename Visitor>
    static void preorder(const SkillTreeNode* root, Visitor visit) {
        if (root == nullptr) {
            return;
        }
        visit(root);
        preorder(root->left, visit);
        preorder(root->right, visit);
    }

    // 构造课程示例技能树（RootSkill -> Attack/Defense -> 4 个叶子技能）
    static SkillTreeNode* createSampleTree();
};

}  // namespace pacman
