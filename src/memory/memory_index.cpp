// src/memory/memory_index.cpp — YOU IMPLEMENT. Spec §4.3.

#include "memory/memory_index.h"

MemoryIndex::~MemoryIndex() {
    // TODO: free every node (post-order: both children before the node).
    clear();
}

bool MemoryIndex::insert(MemoryRecord rec) {
    // TODO: walk down from root_ (smaller ids left, larger right). Equal id:
    // return false and change nothing. Otherwise attach a new Node where the
    // walk fell off the tree, ++count_, return true.
    // Clue: memory ids arrive as 1, 2, 3, ..., so the tree is one long right
    // spine. A loop handles 5,000 nodes easily; so does recursion.
    if (find(rec.id)) {return false;}
    auto newNode = new Node{rec, nullptr, nullptr};
    if (root_ == nullptr) {
        root_ = newNode;
    } else {
        Node* currNode = root_;
        while (currNode != nullptr) {
            if (newNode->rec.id < currNode->rec.id) { // node less, go left
                if (currNode->left == nullptr) { // empty spot found, place it here
                    currNode->left = newNode;
                    currNode = nullptr;
                } else {
                    currNode = currNode->left; // no empty spot, keep traversing
                }
            } else { // node greater, go right
                if (currNode->right == nullptr) { // empty spot found, place it here
                    currNode->right = newNode;
                    currNode = nullptr;
                } else {
                    currNode = currNode->right; // no empty spot, keep traversing
                }
            }
        }
    }
    ++count_;
    return true;
}

const MemoryRecord* MemoryIndex::find(std::uint64_t id) const {
    // TODO
    Node* currNode = root_;
    while (currNode != nullptr) {
        if (currNode->rec.id == id) { // found it
            return &currNode->rec;
        }
        if (id < currNode->rec.id) { // value less, go down left st
            currNode = currNode->left;
        }
        else { // value greater, go down right st
            currNode = currNode->right;
        }
    }
    return nullptr;
}

bool MemoryIndex::remove(std::uint64_t id) {
    // TODO: leaf, one child, two children (use the in-order successor or
    // predecessor). Spec Appendix C draws all three.
    // Clue: the successor (leftmost node of the right subtree) has no left
    // child but MAY have a right child: that child takes its place.
    // Clue: --count_ exactly once per successful remove. Counting inside
    // the helper AND here double-counts the two-children case.
    // Clue: when the removed node is the root, root_ itself must change.
    Node* tmp = root_;
    Node* parent = nullptr;

    while (tmp != nullptr) {
        if (tmp->rec.id == id) {
            if (!remove_case_1(tmp, parent)) {
                if (!remove_case_2(tmp, parent)) {
                    remove_case_3(tmp, parent);
                }
            }
            delete tmp;
            --count_;
            return true;
        } else if (id < tmp->rec.id) {
            parent = tmp;
            tmp = tmp->left;
        } else {
            parent = tmp;
            tmp = tmp->right;
        }
    }
    return false;
}

std::size_t MemoryIndex::size() const noexcept { return count_; }

std::size_t MemoryIndex::height() const {
    // TODO: empty tree = 0, one node = 1, otherwise 1 + the taller child.
    return height_of(root_);
}

void MemoryIndex::for_each_in_order(const std::function<void(const MemoryRecord&)>& fn) const {
    // TODO: left subtree, then fn(node->rec), then right subtree.
    in_order(root_, fn);
}

void MemoryIndex::clear() {
    // TODO
    // Clue: after freeing the nodes, set root_ = nullptr and count_ = 0, or
    // the destructor frees them a second time.
    destroy(root_);
    root_ = nullptr;
    count_ = 0;

}

void MemoryIndex::destroy(Node *n) {
    if (n != nullptr) {
        destroy(n->left);
        destroy(n->right);
        delete n;
    }
}

std::size_t MemoryIndex::height_of(const Node *n) {
    if (n == nullptr) {
        return 0;
    } else if (n->left == nullptr && n->right == nullptr) {
        return 1;
    } else if (n->left && n->right == nullptr) {
        return height_of(n->left) + 1;
    } else if (n->left == nullptr && n->right) {
        return height_of(n->right) + 1;
    } else {
        return std::max(height_of(n->right), height_of(n->left)) + 1;
    }
    return 0;
}

void MemoryIndex::in_order(const Node *n, const std::function<void(const MemoryRecord &)> &fn) {
    if (n != nullptr) {
        in_order(n->left, fn);
        fn(n->rec);
        in_order(n->right, fn);
    }
}

bool MemoryIndex::remove_case_1(Node *node, Node *parent) {
    if (node->left == nullptr && node->right == nullptr) { // found a leaf
        if (parent == nullptr) { // found root
            root_ = nullptr;
        } else if (parent->left == node) {
            parent->left = nullptr;
        } else {
            parent->right = nullptr;
        }
        return true;
    }
    return false; // not Case 1, try Case 2
}

bool MemoryIndex::remove_case_2(Node *node, Node *parent) {
    if (node->left != nullptr && node->right == nullptr) { // node has left child
        if (parent == nullptr) {root_ = node->left;} // node's child becomes the new root
        else if (parent->left == node) {parent->left = node->left;}
        else {parent->right = node->left;}
        return true;
    } else if (node->left == nullptr && node->right != nullptr) { // node has right child
        if (parent == nullptr) {root_ = node->right;} // node's child becomes the new root
        else if (parent->left == node) {parent->left = node->right;}
        else {parent->right = node->right;}
        return true;
    }
    return false; // not Case 1 or 2, must use Case 3
}

bool MemoryIndex::remove_case_3(Node *node, Node *parent) {
    Node* succ = node->right;
    Node* prev = node;
    while (succ->left != nullptr) {
        prev = succ;
        succ = succ->left;
    }
    if (!remove_case_1(succ, prev)) {
        remove_case_2(succ, prev);
    }
    succ->left = node->left;
    succ->right = node->right;
    if (parent == nullptr) {root_ = succ;}
    else if (parent->left == node) {parent->left = succ;}
    else {parent->right = succ;}
    // Case 3 must succeed!
    return true;
}





