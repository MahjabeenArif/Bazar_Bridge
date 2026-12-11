#ifndef BAZAARBRIDGE_CATEGORY_TREE_H
#define BAZAARBRIDGE_CATEGORY_TREE_H

#include "DynamicArray.h"
#include <string>

namespace bb {
namespace dsa {

struct CategoryInfo {
    std::string id;
    std::string name;
    std::string parentId;
    int depth;
    int directProductCount;
    int recursiveProductCount;
};

struct CategoryNode {
    std::string id;
    std::string name;
    std::string parentId;
    int directProductCount;
    DynamicArray<CategoryNode*> children;

    CategoryNode(const std::string& cid, const std::string& cname, const std::string& pid)
        : id(cid), name(cname), parentId(pid), directProductCount(0) {}
};

/**
 * General N-ary Tree representing hierarchical marketplace product categories.
 * Recursive pre-order traversal, recursive search, and recursive subtree counting: O(n).
 */
class CategoryTree {
private:
    CategoryNode* root_;

    void destroyRec(CategoryNode* node) {
        if (!node) return;
        for (int i = 0; i < node->children.size(); ++i) {
            destroyRec(node->children[i]);
        }
        delete node;
    }

    CategoryNode* findRec(CategoryNode* node, const std::string& id, int& steps) const {
        if (!node) return nullptr;
        ++steps;
        if (node->id == id) return node;
        for (int i = 0; i < node->children.size(); ++i) {
            CategoryNode* found = findRec(node->children[i], id, steps);
            if (found) return found;
        }
        return nullptr;
    }

    int countProductsRec(CategoryNode* node, int& steps) const {
        if (!node) return 0;
        ++steps;
        int total = node->directProductCount;
        for (int i = 0; i < node->children.size(); ++i) {
            total += countProductsRec(node->children[i], steps);
        }
        return total;
    }

    void collectSubtreeIdsRec(CategoryNode* node, DynamicArray<std::string>& ids, int& steps) const {
        if (!node) return;
        ++steps;
        ids.pushBack(node->id);
        for (int i = 0; i < node->children.size(); ++i) {
            collectSubtreeIdsRec(node->children[i], ids, steps);
        }
    }

    void traverseRec(CategoryNode* node, int depth, DynamicArray<CategoryInfo>& out, int& steps) const {
        if (!node) return;
        ++steps;
        int dummySteps = 0;
        CategoryInfo info;
        info.id = node->id;
        info.name = node->name;
        info.parentId = node->parentId;
        info.depth = depth;
        info.directProductCount = node->directProductCount;
        info.recursiveProductCount = countProductsRec(node, dummySteps);
        out.pushBack(info);

        for (int i = 0; i < node->children.size(); ++i) {
            traverseRec(node->children[i], depth + 1, out, steps);
        }
    }

    void resetCountsRec(CategoryNode* node) {
        if (!node) return;
        node->directProductCount = 0;
        for (int i = 0; i < node->children.size(); ++i) {
            resetCountsRec(node->children[i]);
        }
    }

public:
    CategoryTree() {
        root_ = new CategoryNode("CAT-ROOT", "All Categories", "");
    }

    ~CategoryTree() {
        destroyRec(root_);
    }

    CategoryTree(const CategoryTree&) = delete;
    CategoryTree& operator=(const CategoryTree&) = delete;

    void clear() {
        destroyRec(root_);
        root_ = new CategoryNode("CAT-ROOT", "All Categories", "");
    }

    bool addCategory(const std::string& id, const std::string& name, const std::string& parentId) {
        int steps = 0;
        if (findRec(root_, id, steps) != nullptr) return false;
        CategoryNode* parent = parentId.empty() ? root_ : findRec(root_, parentId, steps);
        if (!parent) parent = root_;
        parent->children.pushBack(new CategoryNode(id, name, parent->id));
        return true;
    }

    CategoryNode* find(const std::string& id, int* stepsOut = nullptr) const {
        int steps = 0;
        CategoryNode* res = findRec(root_, id, steps);
        if (stepsOut) *stepsOut = steps;
        return res;
    }

    void resetCounts() {
        resetCountsRec(root_);
    }

    void incrementDirectCount(const std::string& id) {
        int steps = 0;
        CategoryNode* node = findRec(root_, id, steps);
        if (node) ++node->directProductCount;
    }

    DynamicArray<CategoryInfo> traversePreOrder(int* stepsOut = nullptr) const {
        DynamicArray<CategoryInfo> out;
        int steps = 0;
        traverseRec(root_, 0, out, steps);
        if (stepsOut) *stepsOut = steps;
        return out;
    }

    DynamicArray<std::string> getSubtreeCategoryIds(const std::string& id, int* stepsOut = nullptr) const {
        DynamicArray<std::string> ids;
        int steps = 0;
        CategoryNode* node = findRec(root_, id, steps);
        if (node) {
            collectSubtreeIdsRec(node, ids, steps);
        }
        if (stepsOut) *stepsOut = steps;
        return ids;
    }

    int countProductsInSubtree(const std::string& id, int* stepsOut = nullptr) const {
        int steps = 0;
        CategoryNode* node = findRec(root_, id, steps);
        if (!node) {
            if (stepsOut) *stepsOut = steps;
            return 0;
        }
        int total = countProductsRec(node, steps);
        if (stepsOut) *stepsOut = steps;
        return total;
    }

    CategoryNode* root() const { return root_; }
};

} // namespace dsa
} // namespace bb

#endif // BAZAARBRIDGE_CATEGORY_TREE_H
