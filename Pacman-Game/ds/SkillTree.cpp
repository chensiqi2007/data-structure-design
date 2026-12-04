#include "ds/SkillTree.h"

#include <cstring>
#include <new>

namespace pacman {

SkillTreeNode* SkillTree::createNode(const char* name, bool unlocked) {
    SkillTreeNode* node = new (std::nothrow) SkillTreeNode;
    if (node == nullptr) {
        return nullptr;
    }
    if (name != nullptr) {
        std::strncpy(node->name, name, sizeof(node->name) - 1);
        node->name[sizeof(node->name) - 1] = '\0';
    } else {
        node->name[0] = '\0';
    }
    node->unlocked = unlocked;
    node->left = nullptr;
    node->right = nullptr;
    return node;
}

void SkillTree::insertLeft(SkillTreeNode* parent, SkillTreeNode* child) {
    if (parent != nullptr) {
        parent->left = child;
    }
}

void SkillTree::insertRight(SkillTreeNode* parent, SkillTreeNode* child) {
    if (parent != nullptr) {
        parent->right = child;
    }
}

void SkillTree::free(SkillTreeNode* root) {
    if (root == nullptr) {
        return;
    }
    free(root->left);
    free(root->right);
    delete root;
}

int SkillTree::depth(const SkillTreeNode* root) {
    if (root == nullptr) {
        return 0;
    }
    const int leftDepth = depth(root->left);
    const int rightDepth = depth(root->right);
    return 1 + (leftDepth > rightDepth ? leftDepth : rightDepth);
}

int SkillTree::count(const SkillTreeNode* root) {
    if (root == nullptr) {
        return 0;
    }
    return 1 + count(root->left) + count(root->right);
}

int SkillTree::leafCount(const SkillTreeNode* root) {
    if (root == nullptr) {
        return 0;
    }
    if (root->left == nullptr && root->right == nullptr) {
        return 1;
    }
    return leafCount(root->left) + leafCount(root->right);
}

SkillTreeNode* SkillTree::createSampleTree() {
    SkillTreeNode* root = createNode("RootSkill", true);
    SkillTreeNode* left = createNode("Attack", true);
    SkillTreeNode* right = createNode("Defense", true);
    SkillTreeNode* leftLeft = createNode("Accelerate", false);
    SkillTreeNode* leftRight = createNode("More One Life", false);
    SkillTreeNode* rightLeft = createNode("Cross Wall", false);
    SkillTreeNode* rightRight = createNode("Unbeatable", false);

    insertLeft(root, left);
    insertRight(root, right);
    insertLeft(left, leftLeft);
    insertRight(left, leftRight);
    insertLeft(right, rightLeft);
    insertRight(right, rightRight);
    return root;
}

}  // namespace pacman
