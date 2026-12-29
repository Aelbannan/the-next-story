#pragma once
#ifndef STD_MAP_H
#define STD_MAP_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <map>
#else

#include <functional>
#include <memory>
#include <msl_utility>
#include <stdio.h>
#include <stdlib.h>

#include "std/pair.h"

namespace std {

// Red-black tree of the runtime's C++ library. The names of the classes with their template arguments, insert_node_at,
// destroy and balance_insert are in LastWorld_tools.rso, the other names are descriptive. Only the parts that existing code
// needs are written out.

// A pointer to a node and the color of the node that has it, in the lowest bit.
template <class Pointer>
struct __pointer_plus_bit {
    explicit __pointer_plus_bit(Pointer pointer) : mValue((unsigned long)pointer) {}
    Pointer pointer() const { return (Pointer)(mValue & ~1); }
    // Reads the bit as const, unlike color(): balance_erase does not share the load with the color before it (0x800A2050).
    unsigned long bit() const { return mValue & 1; }
    void set_pointer(Pointer pointer) { mValue = (unsigned long)pointer | bit(); }
    unsigned long color() { return mValue & 1; }
    void set_color(unsigned long color) {
        if (color) {
            mValue |= 1;
        } else {
            mValue &= ~1;
        }
    }

    unsigned long mValue;
};

template <class Allocator>
struct __tree_node_base;

// The part that the end of a tree has as well: its left child is the root.
template <class Allocator>
struct __tree_anchor {
    __tree_node_base<Allocator>* mLeft;  // +0x00
};

template <class Allocator>
struct __tree_node_base : __tree_anchor<Allocator> {
    __tree_node_base* mRight;                       // +0x04
    __pointer_plus_bit<__tree_node_base*> mParent;  // +0x08

    __tree_node_base* parent() const { return mParent.pointer(); }
};

// The library has these functions once, for the nodes of allocator<void*>; all trees use them.
template <class NodePtr>
class __red_black_tree {
public:
    enum { black = 0, red = 1 };

    static void rotate_left(NodePtr node, NodePtr& root) {
        NodePtr top = node->mRight;
        if (root == node) {
            root = top;
        }
        node->mRight = top->mLeft;
        if (top->mLeft != 0) {
            top->mLeft->mParent.set_pointer(node);
        }
        top->mParent.set_pointer(node->parent());
        if (node == node->parent()->mLeft) {
            node->parent()->mLeft = top;
        } else {
            node->parent()->mRight = top;
        }
        top->mLeft = node;
        node->mParent.set_pointer(top);
    }
    static void rotate_right(NodePtr node, NodePtr& root) {
        NodePtr top = node->mLeft;
        if (root == node) {
            root = top;
        }
        node->mLeft = top->mRight;
        if (top->mRight != 0) {
            top->mRight->mParent.set_pointer(node);
        }
        top->mParent.set_pointer(node->parent());
        if (node == node->parent()->mLeft) {
            node->parent()->mLeft = top;
        } else {
            node->parent()->mRight = top;
        }
        top->mRight = node;
        node->mParent.set_pointer(top);
    }
    static NodePtr next(NodePtr node) {
        if (node->mRight != 0) {
            NodePtr other = node->mRight;
            while (other->mLeft != 0) {
                other = other->mLeft;
            }
            return other;
        }
        while (node != node->parent()->mLeft) {
            node = node->parent();
        }
        return node->parent();
    }

    static void balance_insert(NodePtr node, NodePtr root);
    static NodePtr balance_erase(NodePtr node, NodePtr root);
};

// Restores the colors after the node was added (0x8003E120). It takes the root by value: the rotations change the copy.
template <class NodePtr>
void __red_black_tree<NodePtr>::balance_insert(NodePtr node, NodePtr root) {
    node->mParent.set_color(red);
    while (node != root && node->parent()->mParent.color() == red) {
        NodePtr grand = node->parent()->parent();
        if (node->parent() == grand->mLeft) {
            NodePtr other = grand->mRight;
            if (other != 0 && other->mParent.color() == red) {
                node->parent()->mParent.set_color(black);
                other->mParent.set_color(black);
                node = node->parent()->parent();
                node->mParent.set_color(red);
            } else {
                if (node == node->parent()->mRight) {
                    node = node->parent();
                    rotate_left(node, root);
                }
                node->parent()->mParent.set_color(black);
                node->parent()->parent()->mParent.set_color(red);
                rotate_right(node->parent()->parent(), root);
            }
        } else {
            NodePtr other = grand->mLeft;
            if (other != 0 && other->mParent.color() == red) {
                node->parent()->mParent.set_color(black);
                other->mParent.set_color(black);
                node = node->parent()->parent();
                node->mParent.set_color(red);
            } else {
                if (node == node->parent()->mLeft) {
                    node = node->parent();
                    rotate_right(node, root);
                }
                node->parent()->mParent.set_color(black);
                node->parent()->parent()->mParent.set_color(red);
                rotate_left(node->parent()->parent(), root);
            }
        }
    }
    root->mParent.set_color(black);
}

// Takes the node out of the tree and returns the one behind it (0x800A1F84).
template <class NodePtr>
NodePtr __red_black_tree<NodePtr>::balance_erase(NodePtr node, NodePtr root) {
    NodePtr following = next(node);
    NodePtr removed = node;
    if (node->mLeft != 0 && node->mRight != 0) {
        removed = following;
    }
    NodePtr child = removed->mLeft != 0 ? removed->mLeft : removed->mRight;
    NodePtr parent = removed->parent();
    if (child != 0) {
        child->mParent.set_pointer(parent);
    }
    bool isLeft;
    if (removed == removed->parent()->mLeft) {
        removed->parent()->mLeft = child;
        isLeft = true;
    } else {
        removed->parent()->mRight = child;
        isLeft = false;
    }
    bool isUnbalanced = removed->mParent.color() != red;
    if (removed != node) {
        removed->mParent.set_pointer(node->parent());
        if (node == removed->parent()->mLeft) {
            removed->parent()->mLeft = removed;
        } else {
            removed->parent()->mRight = removed;
        }
        removed->mLeft = node->mLeft;
        if (removed->mLeft != 0) {
            removed->mLeft->mParent.set_pointer(removed);
        } else {
            parent = removed;
        }
        removed->mRight = node->mRight;
        if (removed->mRight != 0) {
            removed->mRight->mParent.set_pointer(removed);
        } else {
            parent = removed;
        }
        removed->mParent.set_color(node->mParent.color());
        if (root == node) {
            root = removed;
        }
    } else if (child == 0 && node == root) {
        isUnbalanced = false;
    }
    if (isUnbalanced) {
        while (child != root && (child == 0 || child->mParent.color() == black)) {
            if (isLeft) {
                NodePtr sibling = parent->mRight;
                if (sibling->mParent.color() == red) {
                    sibling->mParent.set_color(black);
                    parent->mParent.set_color(red);
                    rotate_left(parent, root);
                    sibling = parent->mRight;
                }
                if ((sibling->mLeft == 0 || sibling->mLeft->mParent.color() == black) &&
                    (sibling->mRight == 0 || sibling->mRight->mParent.color() == black)) {
                    sibling->mParent.set_color(red);
                    child = parent;
                    parent = child->parent();
                    isLeft = child == parent->mLeft;
                } else {
                    if (sibling->mRight == 0 || sibling->mRight->mParent.color() == black) {
                        sibling->mLeft->mParent.set_color(black);
                        sibling->mParent.set_color(red);
                        rotate_right(sibling, root);
                        sibling = parent->mRight;
                    }
                    sibling->mParent.set_color(parent->mParent.color());
                    parent->mParent.set_color(black);
                    sibling->mRight->mParent.set_color(black);
                    rotate_left(parent, root);
                    child = root;
                }
            } else {
                NodePtr sibling = parent->mLeft;
                if (sibling->mParent.color() == red) {
                    sibling->mParent.set_color(black);
                    parent->mParent.set_color(red);
                    rotate_right(parent, root);
                    sibling = parent->mLeft;
                }
                if ((sibling->mLeft == 0 || sibling->mLeft->mParent.color() == black) &&
                    (sibling->mRight == 0 || sibling->mRight->mParent.color() == black)) {
                    sibling->mParent.set_color(red);
                    child = parent;
                    parent = child->parent();
                    isLeft = child == parent->mLeft;
                } else {
                    if (sibling->mLeft == 0 || sibling->mLeft->mParent.color() == black) {
                        sibling->mRight->mParent.set_color(black);
                        sibling->mParent.set_color(red);
                        rotate_left(sibling, root);
                        sibling = parent->mLeft;
                    }
                    sibling->mParent.set_color(parent->mParent.color());
                    parent->mParent.set_color(black);
                    sibling->mLeft->mParent.set_color(black);
                    rotate_right(parent, root);
                    child = root;
                }
            }
        }
        if (child != 0) {
            child->mParent.set_color(black);
        }
    }
    return following;
}

// Descriptive name. Static, because its string is in the string pool of the file that uses it.
static inline void __tree_error(const char* message) {
    fprintf(stderr, message);
    abort();
}
static inline void __tree_length_error() { __tree_error("tree::insert length error"); }

// sizeof 0xC: count, root and first node; 0x10 with a compare object that has a member.
template <class T, class Compare, class Allocator>
class __tree_deleter {
public:
    typedef __tree_node_base<Allocator> node_base;
    struct node : node_base {
        T mValue;  // +0x0C

        // Go to the neighbour in the order of the keys.
        static void next(const node_base*& position) {
            const node_base* other = position->mRight;
            if (other != 0) {
                while (other->mLeft != 0) {
                    other = other->mLeft;
                }
                position = other;
            } else {
                while (position != (other = static_cast<const node*>(position)->mParent.pointer())->mLeft) {
                    position = other;
                }
                position = other;
            }
        }
        static void previous(const node_base*& position) {
            if (position->mLeft != 0) {
                const node_base* other = static_cast<const node*>(position)->mLeft;
                while (other->mRight != 0) {
                    other = other->mRight;
                }
                position = other;
            } else {
                const node_base* parent;
                while (position == (parent = static_cast<const node*>(position)->mParent.pointer())->mLeft) {
                    position = parent;
                }
                position = parent;
            }
        }
    };
    typedef typename Allocator::template rebind<node>::other node_allocator;
    typedef __tree_anchor<Allocator> anchor;
    // The nodes of all trees are converted for the same functions: the library has them once.
    typedef __tree_node_base<allocator<void*> >* balance_pointer;
    typedef __red_black_tree<balance_pointer> balance;

    __tree_deleter() {
        mSize.second() = 0;
        mAnchor.second().mLeft = 0;
        mFirst.second() = static_cast<node*>(end_node());
    }
    ~__tree_deleter() {
        if (root() != 0) {
            destroy(root());
        }
    }

    // End of a search that found nothing.
    node_base* end_node() { return static_cast<node_base*>(&mAnchor.second()); }
    node* root() { return static_cast<node*>(mAnchor.second().mLeft); }
    const node_base* end_node() const { return static_cast<const node_base*>(&mAnchor.second()); }
    const node* root() const { return static_cast<const node*>(mAnchor.second().mLeft); }
    node_base* first_node() { return mFirst.second(); }
    const node_base* first_node() const { return mFirst.second(); }
    const Compare& compare() const { return mFirst.first(); }
    unsigned long size() const { return mSize.second(); }
    bool empty() const { return mSize.second() == 0; }

    void clear() {
        if (root() != 0) {
            destroy(root());
            mSize.second() = 0;
            mAnchor.second().mLeft = 0;
            mFirst.second() = static_cast<node*>(end_node());
        }
    }
    // This order of the two is the order of their functions in every file, for example 0x8005AE70.
    node* insert_node_at(node* parent, bool left, bool first, const T& value);
    void destroy(node* position);

protected:
    Metrowerks::compressed_pair<Allocator, unsigned long> mSize;  // +0x00
    Metrowerks::compressed_pair<node_allocator, anchor> mAnchor;  // +0x04
    Metrowerks::compressed_pair<Compare, node*> mFirst;           // +0x08: first node, behind an object with members
};

template <class T, class Compare, class Allocator>
void __tree_deleter<T, Compare, Allocator>::destroy(node* position) {
    if (position->mLeft != 0) {
        destroy(static_cast<node*>(position->mLeft));
    }
    if (position->mRight != 0) {
        destroy(static_cast<node*>(position->mRight));
    }
    position->mValue.~T();
    mAnchor.first().deallocate(position, 1);
}

template <class T, class Compare, class Allocator>
typename __tree_deleter<T, Compare, Allocator>::node* __tree_deleter<T, Compare, Allocator>::insert_node_at(
    node* parent, bool left, bool first, const T& value) {
    if (mSize.second() == (unsigned long)-1) {
        __tree_length_error();
    }
    Metrowerks::alloc_ptr<node, node_allocator&, Metrowerks::number<unsigned long, 1> > hold(
        mAnchor.first(), mAnchor.first().allocate(1));
    Allocator().construct(&hold->mValue, value);
    node* position = hold.release();
    position->mRight = 0;
    position->mLeft = 0;
    new (&position->mParent) __pointer_plus_bit<node_base*>(parent);
    if (left) {
        parent->mLeft = position;
    } else {
        parent->mRight = position;
    }
    ++mSize.second();
    balance::balance_insert((balance_pointer)position, (balance_pointer)root());
    if (first) {
        mFirst.second() = position;
    }
    return position;
}

template <class T, class Compare, class Allocator>
class __tree_constructor : public __tree_deleter<T, Compare, Allocator> {
public:
    ~__tree_constructor() {}
};

template <class T, class Compare, class Allocator>
class __tree : public __tree_constructor<T, Compare, Allocator> {
    typedef __tree_constructor<T, Compare, Allocator> base;

public:
    typedef typename base::node node;
    typedef typename base::node_base node_base;
    typedef T value_type;

    class const_iterator;
    class iterator {
    public:
        explicit iterator(node_base* node) : mNode(node) {}
        iterator(const iterator& other) : mNode(other.mNode) {}  // user-defined: 0x805BF4B8 copies a pair by its members
        T& operator*() const { return static_cast<node*>(mNode)->mValue; }
        T* operator->() const { return &static_cast<node*>(mNode)->mValue; }
        bool operator==(const iterator& other) const { return mNode == other.mNode; }
        bool operator!=(const iterator& other) const { return mNode != other.mNode; }
        iterator& operator++() {
            node::next((const node_base*&)mNode);
            return *this;
        }

    private:
        friend class const_iterator;
        friend class __tree;

        node_base* mNode;
    };

    class const_iterator {
    public:
        explicit const_iterator(const node_base* node) : mNode(node) {}
        const_iterator(const iterator& other) : mNode(other.mNode) {}
        const T& operator*() const { return static_cast<const node*>(mNode)->mValue; }
        const T* operator->() const { return &static_cast<const node*>(mNode)->mValue; }
        bool operator==(const const_iterator& other) const { return mNode == other.mNode; }
        bool operator!=(const const_iterator& other) const { return mNode != other.mNode; }
        const_iterator& operator++() {
            node::next(mNode);
            return *this;
        }
        const_iterator& operator--() {
            node::previous(mNode);
            return *this;
        }

    private:
        friend class __tree;

        const node_base* mNode;
    };

    iterator begin() { return iterator(this->first_node()); }
    iterator end() { return iterator(static_cast<node_base*>(&this->mAnchor.second())); }
    const_iterator begin() const { return const_iterator(this->first_node()); }
    const_iterator end() const { return const_iterator(static_cast<const node_base*>(&this->mAnchor.second())); }

    ~__tree() {}

    // Inlined in 0x800A1060.
    void erase(iterator position) {
        node_base* erased = position.mNode;
        if (erased == this->mFirst.second()) {
            ++position;
            this->mFirst.second() = static_cast<node*>(position.mNode);
        }
        base::balance::balance_erase((typename base::balance_pointer)erased,
                                     (typename base::balance_pointer)this->root());
        node* last = static_cast<node*>(erased);
        last->mValue.~T();
        this->mAnchor.first().deallocate(last, 1);
        --this->mSize.second();
    }

    template <class Key>
    const_iterator lower_bound(const Key& key) const {
        const node* position = this->root();
        const node_base* result = this->end_node();
        while (position != 0) {
            if (!this->compare()(position->mValue.first, key)) {
                result = position;
                position = static_cast<const node*>(position->mLeft);
            } else {
                position = static_cast<const node*>(position->mRight);
            }
        }
        return const_iterator(result);
    }
    // Search below a node; result is the answer if every key there is smaller.
    template <class Key>
    iterator lower_bound(const Key& key, node* position, node_base* result) {
        while (position != 0) {
            if (!this->compare()(position->mValue.first, key)) {
                result = position;
                position = static_cast<node*>(position->mLeft);
            } else {
                position = static_cast<node*>(position->mRight);
            }
        }
        return iterator(result);
    }
    template <class Key>
    iterator lower_bound(const Key& key) {
        return lower_bound(key, this->root(), this->end_node());
    }
    template <class Key>
    iterator find(const Key& key) {
        iterator result = lower_bound(key, this->root(), this->end_node());
        if (result.mNode == this->end_node() || this->compare()(key, static_cast<node*>(result.mNode)->mValue.first)) {
            result = iterator(this->end_node());
        }
        return result;
    }
    template <class Key>
    const_iterator find(const Key& key) const {
        const_iterator result = lower_bound(key);
        if (result.mNode == this->end_node() || this->compare()(key, static_cast<const node*>(result.mNode)->mValue.first)) {
            result = const_iterator(this->end_node());
        }
        return result;
    }

    // The value with this key, a new one if there is none.
    template <class Value, class Key>
    Value& find_or_insert(const Key& key) {
        node* found;
        bool left;
        bool first;
        node* parent = find_insert_position(key, found, left, first);
        if (found == 0 || this->compare()(found->mValue.first, key)) {
            return this->insert_node_at(parent, left, first, Value(key, typename Value::second_type()))->mValue;
        }
        return found->mValue;
    }

    // Adds the value; the second result is false if there is already one with its key.
    // Defined outside of the class: only so find_insert_position comes last in files that use it (AudioDevice, TeamAI).
    pair<iterator, bool> insert(const T& value);

    // Place for a new node; found is the last one that is not greater, 0 if there is none.
    template <class Key>
    node* find_insert_position(const Key& key, node*& found, bool& left, bool& first);
};

template <class T, class Compare, class Allocator>
template <class Key>
typename __tree<T, Compare, Allocator>::node* __tree<T, Compare, Allocator>::find_insert_position(
    const Key& key, node*& found, bool& left, bool& first) {
    found = 0;
    node* parent = static_cast<node*>(this->end_node());
    node* position = this->root();
    left = true;
    first = true;
    while (position != 0) {
        parent = position;
        if (this->compare()(key, position->mValue.first)) {
            position = static_cast<node*>(position->mLeft);
            left = true;
        } else {
            found = position;
            position = static_cast<node*>(position->mRight);
            left = false;
            first = false;
        }
    }
    return parent;
}

template <class T, class Compare, class Allocator>
pair<typename __tree<T, Compare, Allocator>::iterator, bool> __tree<T, Compare, Allocator>::insert(const T& value) {
    node* found;
    bool left;
    bool first;
    node* parent = find_insert_position(value.first, found, left, first);
    if (found == 0 || this->compare()(found->mValue.first, value.first)) {
        return pair<iterator, bool>(iterator(this->insert_node_at(parent, left, first, value)), true);
    }
    return pair<iterator, bool>(iterator(found), false);
}

// The type of the values in the tree of a map with numbers: maps with pointers and maps with int share their functions
// (0x805B3124, 0x805B325C and 0x805B33BC for both maps of 0x805AF618). The types are in the names of LastWorld_tools.rso
// (map<i,i> has a __tree of pair<Ci,Ul>, map<i,b> one of pair<Ci,c>), the name of this class is descriptive.
template <class T>
struct __map_number {
    enum { value = 0 };
};
template <class T>
struct __map_number<T*> {
    enum { value = 1 };
    typedef unsigned long type;
};
template <>
struct __map_number<int> {
    enum { value = 1 };
    typedef unsigned long type;
};
template <>
struct __map_number<bool> {
    enum { value = 1 };
    typedef char type;
};

// Compares the elements of a map with numbers.
template <class Key, class T, class Compare>
class __base_value_compare : public binary_function<pair<const Key, T>, pair<const Key, T>, bool> {
public:
    bool operator()(const Key& a, const Key& b) const { return Compare()(a, b); }
};

// The base of a map with its tree. The last argument is true if the values are numbers: the tree has them as another type
// and the iterators convert it. For classes the iterators are those of the tree and value_compare is a class of its own.
template <class Key, class T, class Compare, class Allocator, bool Transform>
class __map_do_transform {
public:
    typedef pair<const Key, T> value_type;
    class value_compare : public binary_function<value_type, value_type, bool> {
    public:
        bool operator()(const Key& a, const Key& b) const { return comp(a, b); }

    protected:
        Compare comp;  // +0x00
    };

protected:
    typedef __tree<value_type, value_compare, Allocator> tree;

public:
    typedef typename tree::iterator iterator;
    typedef typename tree::const_iterator const_iterator;

    ~__map_do_transform() {}

protected:
    iterator find(const Key& key) { return mTree.find(key); }
    const_iterator find(const Key& key) const { return mTree.find(key); }

    // The value with this key, a new one if there is none. The default value is made before the pair (stack places in
    // 0x805B7B28), a map of numbers uses the function of the tree.
    value_type& find_or_insert(const Key& key) {
        typename tree::node* found;
        bool first;
        bool left;
        typename tree::node* parent = mTree.find_insert_position(key, found, left, first);
        if (found == 0 || mTree.compare()(found->mValue.first, key)) {
            const T& value = T();
            return mTree.insert_node_at(parent, left, first, value_type(key, value))->mValue;
        }
        return found->mValue;
    }

    tree mTree;  // +0x00
};
template <class Key, class T, class Compare, class Allocator>
class __map_do_transform<Key, T, Compare, Allocator, true> {
public:
    typedef pair<const Key, T> value_type;

protected:
    typedef pair<const Key, typename __map_number<T>::type> number_type;
    typedef __base_value_compare<Key, typename __map_number<T>::type, Compare> value_compare;
    typedef __tree<number_type, value_compare, typename Allocator::template rebind<number_type>::other> tree;

public:
    class const_iterator;
    class iterator {
    public:
        iterator(const typename tree::iterator& position) : mBase(position) {}
        iterator(const iterator& other) : mBase(other.mBase) {}
        value_type& operator*() const { return (value_type&)*mBase; }
        value_type* operator->() const { return &**this; }
        bool operator==(const iterator& other) const { return mBase == other.mBase; }
        bool operator!=(const iterator& other) const { return mBase != other.mBase; }
        operator typename tree::iterator() const { return mBase; }

    private:
        friend class const_iterator;

        typename tree::iterator mBase;
    };

    class const_iterator {
    public:
        const_iterator(const typename tree::const_iterator& position) : mBase(position) {}
        const_iterator(const iterator& other) : mBase(other.mBase) {}
        const value_type& operator*() const { return *(const value_type*)&*mBase; }
        const value_type* operator->() const { return &**this; }
        bool operator==(const const_iterator& other) const { return mBase == other.mBase; }
        bool operator!=(const const_iterator& other) const { return mBase != other.mBase; }
        const_iterator& operator++() {
            ++mBase;
            return *this;
        }
        const_iterator& operator--() {
            --mBase;
            return *this;
        }

    private:
        typename tree::const_iterator mBase;
    };

    ~__map_do_transform() {}

protected:
    iterator find(const Key& key) { return mTree.find(key); }
    const_iterator find(const Key& key) const { return mTree.find(key); }
    number_type& find_or_insert(const Key& key) { return mTree.template find_or_insert<number_type>(key); }

    tree mTree;  // +0x00
};

// A base class with the tree as a member: __sinit_ of CharaAi.cpp (0x8003E688) stores the count through the full address of
// the tree, which the compiler only does for a member object.
template <class Key, class T, class Compare = less<Key>, class Allocator = allocator<pair<const Key, T> > >
class map : public __map_do_transform<Key, T, Compare, Allocator, __map_number<T>::value> {
    typedef __map_do_transform<Key, T, Compare, Allocator, __map_number<T>::value> base;

public:
    typedef typename base::value_type value_type;
    typedef typename base::iterator iterator;
    typedef typename base::const_iterator const_iterator;

    ~map() {}

    unsigned long size() const { return this->mTree.size(); }
    bool empty() const { return this->mTree.empty(); }
    const_iterator begin() const { return this->mTree.begin(); }
    const_iterator end() const { return this->mTree.end(); }
    const_iterator lower_bound(const Key& key) const { return this->mTree.lower_bound(key); }
    pair<iterator, bool> insert(const value_type& value) {
        // Through a pointer: a cast to a reference would convert with the constructor of pair.
        return this->mTree.insert(*(const typename base::tree::value_type*)&value);
    }
    // Inlined in 0x80047628.
    void clear() { this->mTree.clear(); }
    iterator begin() { return this->mTree.begin(); }
    iterator end() { return this->mTree.end(); }
    iterator find(const Key& key) { return base::find(key); }
    const_iterator find(const Key& key) const { return base::find(key); }
    // Inlined in 0x800A1060.
    void erase(iterator position) { this->mTree.erase(position); }
    T& operator[](const Key& key) { return (T&)base::find_or_insert(key).second; }
};

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_MAP_H
