#ifndef STD_LIST_H
#define STD_LIST_H

#ifndef __MWERKS__
// The port uses the native library. Below is the MSL version of the Wii, for reference.
#include <list>
#else

#include <memory>
#include <msl_utility>

namespace std {

template <typename T, typename Allocator>
class __list_imp;

// Doubly linked list with the element count first, as laid out by the runtime's C++ library. The names __list_deleter,
// __list_imp, node_base and node, their template arguments and the types of the two pairs are in LastWorld_tools.rso. The
// destructor of 0x8046D9B0 has a test of its address for each of the three classes.
template <typename T, typename Allocator>
class __list_deleter {
public:
    class const_iterator;
protected:
    struct node_base {
        node_base* mPrev;
        node_base* mNext;
    };
    struct node : node_base {
        T mValue;
    };
    typedef typename Allocator::template rebind<node>::other node_allocator;

public:
    class iterator {
        friend class __list_deleter;
        friend class const_iterator;
        friend class __list_imp<T, Allocator>;

    public:
        // The comparisons are friends that take both sides, as in the runtime: the registers of 0x8046F4D4 need it.
        explicit iterator(node_base* node) : mNode(node) {}
        iterator(const iterator& other) : mNode(other.mNode) {}
        T& operator*() const { return static_cast<node*>(mNode)->mValue; }
        T* operator->() const { return &static_cast<node*>(mNode)->mValue; }
        iterator& operator++() {
            mNode = mNode->mNext;
            return *this;
        }
        friend bool operator==(const iterator& a, const iterator& b) { return a.mNode == b.mNode; }
        friend bool operator!=(const iterator& a, const iterator& b) { return a.mNode != b.mNode; }

    private:
        node_base* mNode;
    };

    class const_iterator {
        friend class __list_deleter;
        friend class __list_imp<T, Allocator>;

    public:
        explicit const_iterator(const node_base* node) : mNode(node) {}
        const_iterator(const iterator& other) : mNode(other.mNode) {}
        const_iterator(const const_iterator& other) : mNode(other.mNode) {}
        const T& operator*() const { return static_cast<const node*>(mNode)->mValue; }

    private:
        const node_base* mNode;
    };

protected:
    __list_deleter() {
        size() = 0;
        node_base& end = mEnd.second();
        end.mPrev = end.mNext = &end;
    }
    ~__list_deleter() { clear(); }

    // Const, as the destructors need it: 0x8046D9B0, 0x804D14BC and 0x804FC2F4. __list_imp has its own, for the loops of
    // the game and for clear() in 0x8054FBE4.
    iterator begin() const { return iterator(mEnd.second().mNext); }
    iterator end() const { return iterator(const_cast<node_base*>(&mEnd.second())); }

    void clear() { erase(begin(), end()); }

    // Each element is destroyed before the next one is looked up (0x804FC2F4).
    iterator erase(iterator first, iterator last) {
        if (first != last) {
            node_base* back = last.mNode->mPrev;
            first.mNode->mPrev->mNext = back->mNext;
            back->mNext->mPrev = first.mNode->mPrev;
            while (first != last) {
                (*first).~T();
                node_base* erased = first.mNode;
                ++first;
                mEnd.first().deallocate(static_cast<node*>(erased), 1);
                --size();
            }
        }
        return last;
    }

    void DeleteNode(node* erased) {
        erased->mValue.~T();
        mEnd.first().deallocate(erased, 1);
        --size();
    }

    unsigned long& size() { return mSize.second(); }
    const unsigned long& size() const { return mSize.second(); }

    Metrowerks::compressed_pair<Allocator, unsigned long> mSize;    // +0x00
    Metrowerks::compressed_pair<node_allocator, node_base> mEnd;  // +0x04: allocator and end of the list
};

template <typename T, typename Allocator>
class __list_imp : private __list_deleter<T, Allocator> {
    typedef __list_deleter<T, Allocator> base;
    typedef typename base::node_base node_base;
    typedef typename base::node node;
    typedef typename base::node_allocator node_allocator;
    typedef Metrowerks::alloc_ptr<node, node_allocator&, Metrowerks::number<unsigned long, 1> > node_holder;

public:
    typedef typename base::iterator iterator;
    typedef typename base::const_iterator const_iterator;
    using base::erase;

    iterator begin() { return iterator(mEnd.second().mNext); }
    iterator end() { return iterator(&mEnd.second()); }
    void clear() { erase(begin(), end()); }

    bool empty() const { return size() == 0; }
    T& front() { return *begin(); }
    // Inlined in 0x8050D7F0.
    T& back() { return static_cast<node*>(mEnd.second().mPrev)->mValue; }

    void push_back(const T& value) { insert(&mEnd.second(), value); }
    // Inlined in 0x8046C3FC.
    void push_front(const T& value) { insert(begin(), value); }
    // Inlined in Event::Manager (0x8047FCC0).
    void pop_front() { erase(begin()); }

    iterator erase(const_iterator position) {
        node_base* erased = const_cast<node_base*>(position.mNode);
        node_base* next = erased->mNext;
        erased->mPrev->mNext = erased->mNext;
        erased->mNext->mPrev = erased->mPrev;
        DeleteNode(static_cast<node*>(erased));
        return iterator(next);
    }

    iterator insert(iterator position, const T& value) { return iterator(insert(position.mNode, value)); }

private:
    // Inlined in Loader::Request (0x80470604 and others).
    node_base* insert(node_base* position, const T& value) {
        node_holder hold(mEnd.first(), mEnd.first().allocate(1));
        new (&hold->mValue) T(value);
        node_base* added = hold.release();
        position->mPrev->mNext = added;
        added->mPrev = position->mPrev;
        position->mPrev = added;
        added->mNext = position;
        ++size();
        return added;
    }
};

template <typename T, typename Allocator = allocator<T> >
class list : public __list_imp<T, Allocator> {};

// All lists of pointers share the code of one type: the RSO has __list_imp only for const void*, not for the pointer
// types of the lists, such as list<LoadCore*>.
template <typename T, typename Allocator>
class list<T*, Allocator> : private __list_imp<const void*, allocator<const void*> > {
    typedef __list_imp<const void*, allocator<const void*> > Base;

public:
    class const_iterator;
    class iterator {
        friend class list;
        friend class const_iterator;

    public:
        iterator(Base::iterator it) : mBase(it) {}
        // The runtime's iterator is a template with a constructor for the non-const one, which is also its copy
        // constructor. A returned iterator is in memory because of it (0x8046BEE4).
        iterator(const iterator& other) : mBase(other.mBase) {}
        T*& operator*() const { return (T*&)*mBase; }
        iterator& operator++() {
            ++mBase;
            return *this;
        }
        friend bool operator==(const iterator& a, const iterator& b) { return a.mBase == b.mBase; }
        friend bool operator!=(const iterator& a, const iterator& b) { return a.mBase != b.mBase; }

    private:
        Base::iterator mBase;
    };
    class const_iterator {
        friend class list;

    public:
        const_iterator(const iterator& other) : mBase(other.mBase) {}
        const_iterator(const const_iterator& other) : mBase(other.mBase) {}

    private:
        Base::const_iterator mBase;
    };

    iterator begin() { return Base::begin(); }
    iterator end() { return Base::end(); }
    bool empty() const { return Base::empty(); }
    // Inlined in 0x8046BF88 and 0x8046DD60.
    iterator erase(const_iterator position) { return Base::erase(position.mBase); }
    void push_back(T* const& value) { Base::push_back(value); }
    void clear() { Base::clear(); }
};

}  // namespace std

#endif  // __MWERKS__

#endif  // STD_LIST_H
