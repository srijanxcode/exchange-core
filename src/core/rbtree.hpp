#pragma once
#include <functional>
#include <cassert>

enum class Color { RED, BLACK };

template<typename Key, typename Value>
struct RBNode {
    Key     key;
    Value   value;
    Color   color;
    RBNode* left;
    RBNode* right;
    RBNode* parent;

    RBNode(Key k, Value v)
        : key(k), value(v), color(Color::RED),
          left(nullptr), right(nullptr), parent(nullptr) {}
};

template<typename Key, typename Value, typename Compare = std::less<Key>>
class RBTree {
public:
    using Node = RBNode<Key, Value>;

    RBTree() : root(nullptr), _size(0) {}

    ~RBTree() { destroy(root); }

    void insert(const Key& key, const Value& value) {
        Node* z = new Node(key, value);
        bstInsert(z);
        fixInsert(z);
        _size++;
    }

    Node* find(const Key& key) {
        Node* curr = root;
        while (curr) {
            if (cmp(key, curr->key))      curr = curr->left;
            else if (cmp(curr->key, key)) curr = curr->right;
            else                          return curr;
        }
        return nullptr;
    }

    void remove(const Key& key) {
        Node* z = find(key);
        if (!z) return;
        deleteNode(z);
        _size--;
    }

    // min key node (best ask)
    Node* minimum() { return minimum(root); }

    // max key node (best bid)
    Node* maximum() { return maximum(root); }

    bool empty() const { return root == nullptr; }
    size_t size() const { return _size; }

    // inorder traversal
    void inorder(std::function<void(Node*)> fn) { inorder(root, fn); }

private:
    Node*    root;
    size_t   _size;
    Compare  cmp;

    Node* minimum(Node* x) {
        if (!x) return nullptr;
        while (x->left) x = x->left;
        return x;
    }

    Node* maximum(Node* x) {
        if (!x) return nullptr;
        while (x->right) x = x->right;
        return x;
    }

    void inorder(Node* x, std::function<void(Node*)>& fn) {
        if (!x) return;
        inorder(x->left, fn);
        fn(x);
        inorder(x->right, fn);
    }

    void rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        if (y->left) y->left->parent = x;
        y->parent = x->parent;
        if (!x->parent)           root = y;
        else if (x == x->parent->left) x->parent->left  = y;
        else                           x->parent->right = y;
        y->left   = x;
        x->parent = y;
    }

    void rotateRight(Node* x) {
        Node* y = x->left;
        x->left = y->right;
        if (y->right) y->right->parent = x;
        y->parent = x->parent;
        if (!x->parent)           root = y;
        else if (x == x->parent->right) x->parent->right = y;
        else                            x->parent->left  = y;
        y->right  = x;
        x->parent = y;
    }

    void bstInsert(Node* z) {
        Node* y = nullptr;
        Node* x = root;
        while (x) {
            y = x;
            if (cmp(z->key, x->key))      x = x->left;
            else if (cmp(x->key, z->key)) x = x->right;
            else { // duplicate key: update value, free z
                x->value = z->value;
                delete z;
                _size--; // will be re-incremented
                return;
            }
        }
        z->parent = y;
        if (!y)                     root = z;
        else if (cmp(z->key, y->key)) y->left  = z;
        else                          y->right = z;
    }

    void fixInsert(Node* z) {
        if (!z || z == root) { if (root) root->color = Color::BLACK; return; }
        while (z->parent && z->parent->color == Color::RED) {
            Node* gp = z->parent->parent;
            if (!gp) break;
            if (z->parent == gp->left) {
                Node* uncle = gp->right;
                if (uncle && uncle->color == Color::RED) {
                    z->parent->color = Color::BLACK;
                    uncle->color     = Color::BLACK;
                    gp->color        = Color::RED;
                    z = gp;
                } else {
                    if (z == z->parent->right) { z = z->parent; rotateLeft(z); }
                    z->parent->color = Color::BLACK;
                    gp->color        = Color::RED;
                    rotateRight(gp);
                }
            } else {
                Node* uncle = gp->left;
                if (uncle && uncle->color == Color::RED) {
                    z->parent->color = Color::BLACK;
                    uncle->color     = Color::BLACK;
                    gp->color        = Color::RED;
                    z = gp;
                } else {
                    if (z == z->parent->left) { z = z->parent; rotateRight(z); }
                    z->parent->color = Color::BLACK;
                    gp->color        = Color::RED;
                    rotateLeft(gp);
                }
            }
        }
        root->color = Color::BLACK;
    }

    void transplant(Node* u, Node* v) {
        if (!u->parent)            root = v;
        else if (u == u->parent->left) u->parent->left  = v;
        else                           u->parent->right = v;
        if (v) v->parent = u->parent;
    }

    void deleteNode(Node* z) {
        Node* y = z;
        Node* x = nullptr;
        Node* xParent = nullptr;
        Color yOrigColor = y->color;

        if (!z->left) {
            x = z->right;
            xParent = z->parent;
            transplant(z, z->right);
        } else if (!z->right) {
            x = z->left;
            xParent = z->parent;
            transplant(z, z->left);
        } else {
            y = minimum(z->right);
            yOrigColor = y->color;
            x = y->right;
            if (y->parent == z) {
                xParent = y;
            } else {
                xParent = y->parent;
                transplant(y, y->right);
                y->right = z->right;
                y->right->parent = y;
            }
            transplant(z, y);
            y->left = z->left;
            y->left->parent = y;
            y->color = z->color;
        }
        delete z;
        if (yOrigColor == Color::BLACK)
            fixDelete(x, xParent);
    }

    void fixDelete(Node* x, Node* xParent) {
        while (x != root && (!x || x->color == Color::BLACK)) {
            if (x == xParent->left) {
                Node* w = xParent->right;
                if (w && w->color == Color::RED) {
                    w->color       = Color::BLACK;
                    xParent->color = Color::RED;
                    rotateLeft(xParent);
                    w = xParent->right;
                }
                if ((!w->left  || w->left->color  == Color::BLACK) &&
                    (!w->right || w->right->color == Color::BLACK)) {
                    if (w) w->color = Color::RED;
                    x = xParent;
                    xParent = x->parent;
                } else {
                    if (!w->right || w->right->color == Color::BLACK) {
                        if (w->left) w->left->color = Color::BLACK;
                        if (w) w->color = Color::RED;
                        rotateRight(w);
                        w = xParent->right;
                    }
                    if (w) w->color = xParent->color;
                    xParent->color = Color::BLACK;
                    if (w->right) w->right->color = Color::BLACK;
                    rotateLeft(xParent);
                    x = root;
                }
            } else {
                Node* w = xParent->left;
                if (w && w->color == Color::RED) {
                    w->color       = Color::BLACK;
                    xParent->color = Color::RED;
                    rotateRight(xParent);
                    w = xParent->left;
                }
                if ((!w->right || w->right->color == Color::BLACK) &&
                    (!w->left  || w->left->color  == Color::BLACK)) {
                    if (w) w->color = Color::RED;
                    x = xParent;
                    xParent = x->parent;
                } else {
                    if (!w->left || w->left->color == Color::BLACK) {
                        if (w->right) w->right->color = Color::BLACK;
                        if (w) w->color = Color::RED;
                        rotateLeft(w);
                        w = xParent->left;
                    }
                    if (w) w->color = xParent->color;
                    xParent->color = Color::BLACK;
                    if (w->left) w->left->color = Color::BLACK;
                    rotateRight(xParent);
                    x = root;
                }
            }
        }
        if (x) x->color = Color::BLACK;
    }

    void destroy(Node* x) {
        if (!x) return;
        destroy(x->left);
        destroy(x->right);
        delete x;
    }
};