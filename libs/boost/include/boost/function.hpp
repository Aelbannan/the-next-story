#ifndef BOOST_FUNCTION_HPP_INCLUDED
#define BOOST_FUNCTION_HPP_INCLUDED

// Boost.Function library
//
//  Copyright Douglas Gregor 2001-2006
//  Copyright Emil Dotchevski 2007
//
//  Use, modification and distribution is subject to the Boost Software License, Version 1.0.
//  (See http://www.boost.org/LICENSE_1_0.txt)
//
//  Subset of Boost.Function 1.34.1 as used by the game, with the macros for the number of arguments
//  written out. The static tables of the functors are filled at run time behind a guard, so it is
//  older than 1.35.0, where they are constants. The try blocks of the assignments are left out: this
//  compiler refuses them without exceptions (1.35.0 has them under #ifndef BOOST_NO_EXCEPTIONS).

#include <memory>
#include <new>
#include <stdexcept>
#include <typeinfo>

#include <boost/mpl/bool.hpp>

namespace boost {

template <typename T>
T* addressof(T& v) {
    return reinterpret_cast<T*>(&const_cast<char&>(reinterpret_cast<const volatile char&>(v)));
}

template <bool B, class T = void>
struct enable_if_c {
    typedef T type;
};
template <class T>
struct enable_if_c<false, T> {};

template <typename T>
struct is_integral {
    enum { value = false };
};
template <>
struct is_integral<int> {
    enum { value = true };
};

class bad_function_call : public std::runtime_error {
public:
    bad_function_call() : std::runtime_error("call to empty boost::function") {}
};

// Defined by the program because it is built without exceptions; does nothing (0x800DCA6C).
void throw_exception(const std::exception& e);

class function_base;

namespace detail {
namespace function {

class X;

union function_buffer {
    void* obj_ptr;
    const void* const_obj_ptr;
    mutable void (*func_ptr)();
    struct bound_memfunc_ptr_t {
        void (X::*memfunc_ptr)(int);
        void* obj_ptr;
    } bound_memfunc_ptr;
    mutable char data;
};

enum functor_manager_operation_type {
    clone_functor_tag,
    destroy_functor_tag,
    check_functor_type_tag,
    get_functor_type_tag
};

struct function_ptr_tag {};
struct function_obj_tag {};

template <typename F>
struct get_function_tag {
    typedef function_obj_tag type;
};
template <typename F>
struct get_function_tag<F*> {
    typedef function_ptr_tag type;
};

template <typename F>
struct function_allows_small_object_optimization {
    static const bool value = sizeof(F) <= sizeof(function_buffer);
};

template <typename Functor, typename Allocator>
struct functor_manager {
private:
    typedef Functor functor_type;

    // Function objects that fit in the small-object buffer.
    static inline void manager(const function_buffer& in_buffer, function_buffer& out_buffer,
                               functor_manager_operation_type op, mpl::bool_<true>) {
        if (op == clone_functor_tag) {
            const functor_type* in_functor = reinterpret_cast<const functor_type*>(&in_buffer.data);
            new ((void*)&out_buffer.data) functor_type(*in_functor);
        } else if (op == destroy_functor_tag) {
            reinterpret_cast<functor_type*>(&out_buffer.data)->~functor_type();
        } else /* op == check_functor_type_tag */ {
            const std::type_info& check_type = *static_cast<const std::type_info*>(out_buffer.const_obj_ptr);
            if (check_type == typeid(Functor))
                out_buffer.obj_ptr = &in_buffer.data;
            else
                out_buffer.obj_ptr = 0;
        }
    }

    // Function objects that require heap allocation.
    static inline void manager(const function_buffer& in_buffer, function_buffer& out_buffer,
                               functor_manager_operation_type op, mpl::bool_<false>) {
        typedef typename Allocator::template rebind<functor_type>::other allocator_type;
        typedef typename allocator_type::pointer pointer_type;

        if (op == clone_functor_tag) {
            const functor_type* f = static_cast<const functor_type*>(in_buffer.obj_ptr);
            allocator_type allocator;
            pointer_type copy = allocator.allocate(1);
            allocator.construct(copy, *f);

            functor_type* new_f = static_cast<functor_type*>(copy);
            out_buffer.obj_ptr = new_f;
        } else if (op == destroy_functor_tag) {
            functor_type* f = static_cast<functor_type*>(out_buffer.obj_ptr);
            allocator_type allocator;
            pointer_type victim = static_cast<pointer_type>(f);
            allocator.destroy(victim);
            allocator.deallocate(victim, 1);
            out_buffer.obj_ptr = 0;
        } else /* op == check_functor_type_tag */ {
            const std::type_info& check_type = *static_cast<const std::type_info*>(out_buffer.const_obj_ptr);
            if (check_type == typeid(Functor))
                out_buffer.obj_ptr = in_buffer.obj_ptr;
            else
                out_buffer.obj_ptr = 0;
        }
    }

    static inline void manager(const function_buffer& in_buffer, function_buffer& out_buffer,
                               functor_manager_operation_type op, function_ptr_tag) {
        if (op == clone_functor_tag) {
            out_buffer.func_ptr = in_buffer.func_ptr;
        } else if (op == destroy_functor_tag) {
            out_buffer.func_ptr = 0;
        } else /* op == check_functor_type_tag */ {
            const std::type_info& check_type = *static_cast<const std::type_info*>(out_buffer.const_obj_ptr);
            if (check_type == typeid(Functor))
                out_buffer.obj_ptr = &in_buffer.func_ptr;
            else
                out_buffer.obj_ptr = 0;
        }
    }

    static inline void manager(const function_buffer& in_buffer, function_buffer& out_buffer,
                               functor_manager_operation_type op, function_obj_tag) {
        manager(in_buffer, out_buffer, op,
                mpl::bool_<(function_allows_small_object_optimization<functor_type>::value)>());
    }

public:
    static inline void manage(const function_buffer& in_buffer, function_buffer& out_buffer,
                              functor_manager_operation_type op) {
        switch (op) {
        case get_functor_type_tag:
            out_buffer.const_obj_ptr = &typeid(functor_type);
            return;
        default:
            manager(in_buffer, out_buffer, op, typename get_function_tag<functor_type>::type());
            return;
        }
    }
};

struct vtable_base {
    vtable_base() : manager(0) {}
    void (*manager)(const function_buffer& in_buffer, function_buffer& out_buffer,
                    functor_manager_operation_type op);
};

inline bool has_empty_target(...) { return false; }

template <typename FunctionObj, typename R>
struct void_function_obj_invoker0 {
    static void invoke(function_buffer& function_obj_ptr) {
        FunctionObj* f;
        if (function_allows_small_object_optimization<FunctionObj>::value)
            f = reinterpret_cast<FunctionObj*>(&function_obj_ptr.data);
        else
            f = reinterpret_cast<FunctionObj*>(function_obj_ptr.obj_ptr);
        (*f)();
    }
};

template <typename R, typename Allocator>
struct basic_vtable0 : vtable_base {
    typedef R result_type;
    typedef result_type (*invoker_type)(function_buffer&);

    template <typename F>
    basic_vtable0(F f) : vtable_base(), invoker(0) {
        init(f);
    }

    template <typename F>
    bool assign_to(F f, function_buffer& functor) {
        return assign_to(f, functor, function_obj_tag());
    }

    void clear(function_buffer& functor) {
        if (manager) manager(functor, functor, destroy_functor_tag);
    }

private:
    template <typename F>
    void init(F f) {
        init(f, function_obj_tag());
    }

    template <typename FunctionObj>
    void init(FunctionObj, function_obj_tag) {
        typedef void_function_obj_invoker0<FunctionObj, R> invoker_type;
        invoker = &invoker_type::invoke;
        manager = &functor_manager<FunctionObj, Allocator>::manage;
    }

    template <typename FunctionObj>
    bool assign_to(FunctionObj f, function_buffer& functor, function_obj_tag) {
        if (!detail::function::has_empty_target(boost::addressof(f))) {
            assign_functor(f, functor,
                           mpl::bool_<(function_allows_small_object_optimization<FunctionObj>::value)>());
            return true;
        } else {
            return false;
        }
    }

    template <typename FunctionObj>
    void assign_functor(FunctionObj f, function_buffer& functor, mpl::bool_<true>) {
        new ((void*)&functor.data) FunctionObj(f);
    }

    template <typename FunctionObj>
    void assign_functor(FunctionObj f, function_buffer& functor, mpl::bool_<false>) {
        typedef typename Allocator::template rebind<FunctionObj>::other allocator_type;
        typedef typename allocator_type::pointer pointer_type;
        allocator_type allocator;
        pointer_type copy = allocator.allocate(1);
        allocator.construct(copy, f);

        // Get back to the original pointer type
        functor.obj_ptr = static_cast<FunctionObj*>(copy);
    }

public:
    invoker_type invoker;
};

template <typename FunctionPtr, typename R, typename T0>
struct function_invoker1 {
    static R invoke(function_buffer& function_ptr, T0 a0) {
        FunctionPtr f = reinterpret_cast<FunctionPtr>(function_ptr.func_ptr);
        return f(a0);
    }
};

template <typename FunctionPtr, typename R, typename T0>
struct void_function_invoker1 {
    static void invoke(function_buffer& function_ptr, T0 a0) {
        FunctionPtr f = reinterpret_cast<FunctionPtr>(function_ptr.func_ptr);
        f(a0);
    }
};

template <typename FunctionPtr, typename R, typename T0>
struct get_function_invoker1 {
    typedef function_invoker1<FunctionPtr, R, T0> type;
};

template <typename FunctionPtr, typename T0>
struct get_function_invoker1<FunctionPtr, void, T0> {
    typedef void_function_invoker1<FunctionPtr, void, T0> type;
};

template <typename FunctionObj, typename R, typename T0>
struct function_obj_invoker1 {
    static R invoke(function_buffer& function_obj_ptr, T0 a0) {
        FunctionObj* f;
        if (function_allows_small_object_optimization<FunctionObj>::value)
            f = reinterpret_cast<FunctionObj*>(&function_obj_ptr.data);
        else
            f = reinterpret_cast<FunctionObj*>(function_obj_ptr.obj_ptr);
        return (*f)(a0);
    }
};

template <typename FunctionObj, typename R, typename T0>
struct void_function_obj_invoker1 {
    static void invoke(function_buffer& function_obj_ptr, T0 a0) {
        FunctionObj* f;
        if (function_allows_small_object_optimization<FunctionObj>::value)
            f = reinterpret_cast<FunctionObj*>(&function_obj_ptr.data);
        else
            f = reinterpret_cast<FunctionObj*>(function_obj_ptr.obj_ptr);
        (*f)(a0);
    }
};

template <typename FunctionObj, typename R, typename T0>
struct get_function_obj_invoker1 {
    typedef function_obj_invoker1<FunctionObj, R, T0> type;
};

template <typename FunctionObj, typename T0>
struct get_function_obj_invoker1<FunctionObj, void, T0> {
    typedef void_function_obj_invoker1<FunctionObj, void, T0> type;
};

template <typename R, typename T0, typename Allocator>
struct basic_vtable1 : vtable_base {
    typedef R result_type;
    typedef result_type (*invoker_type)(function_buffer&, T0);

    template <typename F>
    basic_vtable1(F f) : vtable_base(), invoker(0) {
        init(f);
    }

    template <typename F>
    bool assign_to(F f, function_buffer& functor) {
        return assign_to(f, functor, typename get_function_tag<F>::type());
    }

    void clear(function_buffer& functor) {
        if (manager) manager(functor, functor, destroy_functor_tag);
    }

private:
    template <typename F>
    void init(F f) {
        init(f, typename get_function_tag<F>::type());
    }

    template <typename FunctionPtr>
    void init(FunctionPtr, function_ptr_tag) {
        invoker = &get_function_invoker1<FunctionPtr, R, T0>::type::invoke;
        manager = &functor_manager<FunctionPtr, Allocator>::manage;
    }

    template <typename FunctionPtr>
    bool assign_to(FunctionPtr f, function_buffer& functor, function_ptr_tag) {
        this->clear(functor);
        if (f) {
            functor.func_ptr = reinterpret_cast<void (*)()>(f);
            return true;
        } else {
            return false;
        }
    }

    template <typename FunctionObj>
    void init(FunctionObj, function_obj_tag) {
        typedef typename get_function_obj_invoker1<FunctionObj, R, T0>::type invoker_type;
        invoker = &invoker_type::invoke;
        manager = &functor_manager<FunctionObj, Allocator>::manage;
    }

    template <typename FunctionObj>
    bool assign_to(FunctionObj f, function_buffer& functor, function_obj_tag) {
        if (!detail::function::has_empty_target(boost::addressof(f))) {
            assign_functor(f, functor,
                           mpl::bool_<(function_allows_small_object_optimization<FunctionObj>::value)>());
            return true;
        } else {
            return false;
        }
    }

    template <typename FunctionObj>
    void assign_functor(FunctionObj f, function_buffer& functor, mpl::bool_<true>) {
        new ((void*)&functor.data) FunctionObj(f);
    }

    template <typename FunctionObj>
    void assign_functor(FunctionObj f, function_buffer& functor, mpl::bool_<false>) {
        typedef typename Allocator::template rebind<FunctionObj>::other allocator_type;
        typedef typename allocator_type::pointer pointer_type;
        allocator_type allocator;
        pointer_type copy = allocator.allocate(1);
        allocator.construct(copy, f);

        // Get back to the original pointer type
        functor.obj_ptr = static_cast<FunctionObj*>(copy);
    }

public:
    invoker_type invoker;
};

template <typename FunctionPtr, typename R, typename T0, typename T1>
struct function_invoker2 {
    static R invoke(function_buffer& function_ptr, T0 a0, T1 a1) {
        FunctionPtr f = reinterpret_cast<FunctionPtr>(function_ptr.func_ptr);
        return f(a0, a1);
    }
};

template <typename FunctionPtr, typename R, typename T0, typename T1>
struct void_function_invoker2 {
    static void invoke(function_buffer& function_ptr, T0 a0, T1 a1) {
        FunctionPtr f = reinterpret_cast<FunctionPtr>(function_ptr.func_ptr);
        f(a0, a1);
    }
};

template <typename FunctionPtr, typename R, typename T0, typename T1>
struct get_function_invoker2 {
    typedef function_invoker2<FunctionPtr, R, T0, T1> type;
};

template <typename FunctionPtr, typename T0, typename T1>
struct get_function_invoker2<FunctionPtr, void, T0, T1> {
    typedef void_function_invoker2<FunctionPtr, void, T0, T1> type;
};

template <typename FunctionObj, typename R, typename T0, typename T1>
struct void_function_obj_invoker2 {
    static void invoke(function_buffer& function_obj_ptr, T0 a0, T1 a1) {
        FunctionObj* f;
        if (function_allows_small_object_optimization<FunctionObj>::value)
            f = reinterpret_cast<FunctionObj*>(&function_obj_ptr.data);
        else
            f = reinterpret_cast<FunctionObj*>(function_obj_ptr.obj_ptr);
        (*f)(a0, a1);
    }
};

template <typename R, typename T0, typename T1, typename Allocator>
struct basic_vtable2 : vtable_base {
    typedef R result_type;
    typedef result_type (*invoker_type)(function_buffer&, T0, T1);

    template <typename F>
    basic_vtable2(F f) : vtable_base(), invoker(0) {
        init(f);
    }

    template <typename F>
    bool assign_to(F f, function_buffer& functor) {
        return assign_to(f, functor, typename get_function_tag<F>::type());
    }

    void clear(function_buffer& functor) {
        if (manager) manager(functor, functor, destroy_functor_tag);
    }

private:
    template <typename F>
    void init(F f) {
        init(f, typename get_function_tag<F>::type());
    }

    template <typename FunctionPtr>
    void init(FunctionPtr, function_ptr_tag) {
        invoker = &get_function_invoker2<FunctionPtr, R, T0, T1>::type::invoke;
        manager = &functor_manager<FunctionPtr, Allocator>::manage;
    }

    template <typename FunctionPtr>
    bool assign_to(FunctionPtr f, function_buffer& functor, function_ptr_tag) {
        this->clear(functor);
        if (f) {
            functor.func_ptr = reinterpret_cast<void (*)()>(f);
            return true;
        } else {
            return false;
        }
    }

    template <typename FunctionObj>
    void init(FunctionObj, function_obj_tag) {
        typedef void_function_obj_invoker2<FunctionObj, R, T0, T1> invoker_type;
        invoker = &invoker_type::invoke;
        manager = &functor_manager<FunctionObj, Allocator>::manage;
    }

    template <typename FunctionObj>
    bool assign_to(FunctionObj f, function_buffer& functor, function_obj_tag) {
        if (!detail::function::has_empty_target(boost::addressof(f))) {
            assign_functor(f, functor,
                           mpl::bool_<(function_allows_small_object_optimization<FunctionObj>::value)>());
            return true;
        } else {
            return false;
        }
    }

    template <typename FunctionObj>
    void assign_functor(FunctionObj f, function_buffer& functor, mpl::bool_<true>) {
        new ((void*)&functor.data) FunctionObj(f);
    }

    template <typename FunctionObj>
    void assign_functor(FunctionObj f, function_buffer& functor, mpl::bool_<false>) {
        typedef typename Allocator::template rebind<FunctionObj>::other allocator_type;
        typedef typename allocator_type::pointer pointer_type;
        allocator_type allocator;
        pointer_type copy = allocator.allocate(1);
        allocator.construct(copy, f);

        // Get back to the original pointer type
        functor.obj_ptr = static_cast<FunctionObj*>(copy);
    }

public:
    invoker_type invoker;
};

template <typename FunctionPtr, typename R, typename T0, typename T1, typename T2>
struct function_invoker3 {
    static R invoke(function_buffer& function_ptr, T0 a0, T1 a1, T2 a2) {
        FunctionPtr f = reinterpret_cast<FunctionPtr>(function_ptr.func_ptr);
        return f(a0, a1, a2);
    }
};

template <typename FunctionPtr, typename R, typename T0, typename T1, typename T2>
struct void_function_invoker3 {
    static void invoke(function_buffer& function_ptr, T0 a0, T1 a1, T2 a2) {
        FunctionPtr f = reinterpret_cast<FunctionPtr>(function_ptr.func_ptr);
        f(a0, a1, a2);
    }
};

template <typename FunctionPtr, typename R, typename T0, typename T1, typename T2>
struct get_function_invoker3 {
    typedef function_invoker3<FunctionPtr, R, T0, T1, T2> type;
};

template <typename FunctionPtr, typename T0, typename T1, typename T2>
struct get_function_invoker3<FunctionPtr, void, T0, T1, T2> {
    typedef void_function_invoker3<FunctionPtr, void, T0, T1, T2> type;
};

template <typename FunctionObj, typename R, typename T0, typename T1, typename T2>
struct void_function_obj_invoker3 {
    static void invoke(function_buffer& function_obj_ptr, T0 a0, T1 a1, T2 a2) {
        FunctionObj* f;
        if (function_allows_small_object_optimization<FunctionObj>::value)
            f = reinterpret_cast<FunctionObj*>(&function_obj_ptr.data);
        else
            f = reinterpret_cast<FunctionObj*>(function_obj_ptr.obj_ptr);
        (*f)(a0, a1, a2);
    }
};

template <typename R, typename T0, typename T1, typename T2, typename Allocator>
struct basic_vtable3 : vtable_base {
    typedef R result_type;
    typedef result_type (*invoker_type)(function_buffer&, T0, T1, T2);

    template <typename F>
    basic_vtable3(F f) : vtable_base(), invoker(0) {
        init(f);
    }

    template <typename F>
    bool assign_to(F f, function_buffer& functor) {
        return assign_to(f, functor, typename get_function_tag<F>::type());
    }

    void clear(function_buffer& functor) {
        if (manager) manager(functor, functor, destroy_functor_tag);
    }

private:
    template <typename F>
    void init(F f) {
        init(f, typename get_function_tag<F>::type());
    }

    template <typename FunctionPtr>
    void init(FunctionPtr, function_ptr_tag) {
        invoker = &get_function_invoker3<FunctionPtr, R, T0, T1, T2>::type::invoke;
        manager = &functor_manager<FunctionPtr, Allocator>::manage;
    }

    template <typename FunctionPtr>
    bool assign_to(FunctionPtr f, function_buffer& functor, function_ptr_tag) {
        this->clear(functor);
        if (f) {
            functor.func_ptr = reinterpret_cast<void (*)()>(f);
            return true;
        } else {
            return false;
        }
    }

    template <typename FunctionObj>
    void init(FunctionObj, function_obj_tag) {
        typedef void_function_obj_invoker3<FunctionObj, R, T0, T1, T2> invoker_type;
        invoker = &invoker_type::invoke;
        manager = &functor_manager<FunctionObj, Allocator>::manage;
    }

    template <typename FunctionObj>
    bool assign_to(FunctionObj f, function_buffer& functor, function_obj_tag) {
        if (!detail::function::has_empty_target(boost::addressof(f))) {
            assign_functor(f, functor,
                           mpl::bool_<(function_allows_small_object_optimization<FunctionObj>::value)>());
            return true;
        } else {
            return false;
        }
    }

    template <typename FunctionObj>
    void assign_functor(FunctionObj f, function_buffer& functor, mpl::bool_<true>) {
        new ((void*)&functor.data) FunctionObj(f);
    }

    template <typename FunctionObj>
    void assign_functor(FunctionObj f, function_buffer& functor, mpl::bool_<false>) {
        typedef typename Allocator::template rebind<FunctionObj>::other allocator_type;
        typedef typename allocator_type::pointer pointer_type;
        allocator_type allocator;
        pointer_type copy = allocator.allocate(1);
        allocator.construct(copy, f);

        // Get back to the original pointer type
        functor.obj_ptr = static_cast<FunctionObj*>(copy);
    }

public:
    invoker_type invoker;
};

}  // namespace function
}  // namespace detail

class function_base {
public:
    function_base() : vtable(0) {}

    bool empty() const { return !vtable; }

protected:
    detail::function::vtable_base* vtable;
    mutable detail::function::function_buffer functor;
};

// Comparison with 0, as in boost/function/function_base.hpp (0x80080C20).
namespace detail {
namespace function {
struct useless_clear_type {};
}  // namespace function
}  // namespace detail

inline bool operator==(const function_base& f, detail::function::useless_clear_type*) { return f.empty(); }
inline bool operator!=(const function_base& f, detail::function::useless_clear_type*) { return !f.empty(); }

template <typename R, typename Allocator = std::allocator<void> >
class function0 : public function_base {
private:
    typedef detail::function::basic_vtable0<R, Allocator> vtable_type;
    typedef function0 self_type;

    struct clear_type {};

    struct dummy {
        void nonnull() {}
    };
    typedef void (dummy::*safe_bool)();

public:
    typedef R result_type;

    function0() : function_base() {}

    template <typename Functor>
    function0(Functor f, typename enable_if_c<!is_integral<Functor>::value, int>::type = 0)
        : function_base() {
        this->assign_to(f);
    }

    // For a literal 0 (0x80317034).
    function0(clear_type*) : function_base() {}

    function0(const function0& f) : function_base() { this->assign_to_own(f); }

    ~function0() { clear(); }

    result_type operator()() const;

    function0& operator=(const function0& f) {
        if (&f == this) return *this;

        this->clear();
        this->assign_to_own(f);
        return *this;
    }

    void swap(function0& other) {
        if (&other == this) return;

        self_type tmp = *this;
        *this = other;
        other = tmp;
    }

    operator safe_bool() const { return (this->empty()) ? 0 : &dummy::nonnull; }
    bool operator!() const { return this->empty(); }

    void clear() {
        if (vtable) {
            static_cast<vtable_type*>(vtable)->clear(this->functor);
            vtable = 0;
        }
    }

private:
    void assign_to_own(const function0& f) {
        if (!f.empty()) {
            this->vtable = f.vtable;
            f.vtable->manager(f.functor, this->functor, detail::function::clone_functor_tag);
        }
    }

    template <typename Functor>
    void assign_to(Functor f) {
        static vtable_type stored_vtable(f);
        if (stored_vtable.assign_to(f, functor))
            vtable = &stored_vtable;
        else
            vtable = 0;
    }
};

template <typename R, typename Allocator>
typename function0<R, Allocator>::result_type function0<R, Allocator>::operator()() const {
    if (this->empty()) boost::throw_exception(bad_function_call());
    return static_cast<vtable_type*>(vtable)->invoker(this->functor);
}

template <typename R, typename T0, typename Allocator = std::allocator<void> >
class function1 : public function_base {
private:
    typedef detail::function::basic_vtable1<R, T0, Allocator> vtable_type;
    typedef function1 self_type;

    struct clear_type {};

    struct dummy {
        void nonnull() {}
    };
    typedef void (dummy::*safe_bool)();

public:
    typedef R result_type;

    function1() : function_base() {}

    template <typename Functor>
    function1(Functor f, typename enable_if_c<!is_integral<Functor>::value, int>::type = 0)
        : function_base() {
        this->assign_to(f);
    }

    function1(clear_type*) : function_base() {}

    function1(const function1& f) : function_base() { this->assign_to_own(f); }

    ~function1() { clear(); }

    result_type operator()(T0 a0) const;

    function1& operator=(const function1& f) {
        if (&f == this) return *this;

        this->clear();
        this->assign_to_own(f);
        return *this;
    }

    void swap(function1& other) {
        if (&other == this) return;

        self_type tmp = *this;
        *this = other;
        other = tmp;
    }

    operator safe_bool() const { return (this->empty()) ? 0 : &dummy::nonnull; }
    bool operator!() const { return this->empty(); }

    void clear() {
        if (vtable) {
            static_cast<vtable_type*>(vtable)->clear(this->functor);
            vtable = 0;
        }
    }

private:
    void assign_to_own(const function1& f) {
        if (!f.empty()) {
            this->vtable = f.vtable;
            f.vtable->manager(f.functor, this->functor, detail::function::clone_functor_tag);
        }
    }

    template <typename Functor>
    void assign_to(Functor f) {
        static vtable_type stored_vtable(f);
        if (stored_vtable.assign_to(f, functor))
            vtable = &stored_vtable;
        else
            vtable = 0;
    }
};

template <typename R, typename T0, typename Allocator>
typename function1<R, T0, Allocator>::result_type function1<R, T0, Allocator>::operator()(T0 a0) const {
    if (this->empty()) boost::throw_exception(bad_function_call());
    return static_cast<vtable_type*>(vtable)->invoker(this->functor, a0);
}

template <typename R, typename T0, typename T1, typename Allocator = std::allocator<void> >
class function2 : public function_base {
private:
    typedef detail::function::basic_vtable2<R, T0, T1, Allocator> vtable_type;
    typedef function2 self_type;

    struct clear_type {};

    struct dummy {
        void nonnull() {}
    };
    typedef void (dummy::*safe_bool)();

public:
    typedef R result_type;

    function2() : function_base() {}

    template <typename Functor>
    function2(Functor f, typename enable_if_c<!is_integral<Functor>::value, int>::type = 0)
        : function_base() {
        this->assign_to(f);
    }

    function2(clear_type*) : function_base() {}

    function2(const function2& f) : function_base() { this->assign_to_own(f); }

    ~function2() { clear(); }

    result_type operator()(T0 a0, T1 a1) const;

    function2& operator=(const function2& f) {
        if (&f == this) return *this;

        this->clear();
        this->assign_to_own(f);
        return *this;
    }

    void swap(function2& other) {
        if (&other == this) return;

        self_type tmp = *this;
        *this = other;
        other = tmp;
    }

    operator safe_bool() const { return (this->empty()) ? 0 : &dummy::nonnull; }
    bool operator!() const { return this->empty(); }

    void clear() {
        if (vtable) {
            static_cast<vtable_type*>(vtable)->clear(this->functor);
            vtable = 0;
        }
    }

private:
    void assign_to_own(const function2& f) {
        if (!f.empty()) {
            this->vtable = f.vtable;
            f.vtable->manager(f.functor, this->functor, detail::function::clone_functor_tag);
        }
    }

    template <typename Functor>
    void assign_to(Functor f) {
        static vtable_type stored_vtable(f);
        if (stored_vtable.assign_to(f, functor))
            vtable = &stored_vtable;
        else
            vtable = 0;
    }
};

template <typename R, typename T0, typename T1, typename Allocator>
typename function2<R, T0, T1, Allocator>::result_type function2<R, T0, T1, Allocator>::operator()(T0 a0, T1 a1) const {
    if (this->empty()) boost::throw_exception(bad_function_call());
    return static_cast<vtable_type*>(vtable)->invoker(this->functor, a0, a1);
}

template <typename R, typename T0, typename T1, typename T2, typename Allocator = std::allocator<void> >
class function3 : public function_base {
private:
    typedef detail::function::basic_vtable3<R, T0, T1, T2, Allocator> vtable_type;
    typedef function3 self_type;

    struct clear_type {};

    struct dummy {
        void nonnull() {}
    };
    typedef void (dummy::*safe_bool)();

public:
    typedef R result_type;

    function3() : function_base() {}

    template <typename Functor>
    function3(Functor f, typename enable_if_c<!is_integral<Functor>::value, int>::type = 0)
        : function_base() {
        this->assign_to(f);
    }

    function3(clear_type*) : function_base() {}

    function3(const function3& f) : function_base() { this->assign_to_own(f); }

    ~function3() { clear(); }

    result_type operator()(T0 a0, T1 a1, T2 a2) const;

    function3& operator=(const function3& f) {
        if (&f == this) return *this;

        this->clear();
        this->assign_to_own(f);
        return *this;
    }

    void swap(function3& other) {
        if (&other == this) return;

        self_type tmp = *this;
        *this = other;
        other = tmp;
    }

    operator safe_bool() const { return (this->empty()) ? 0 : &dummy::nonnull; }
    bool operator!() const { return this->empty(); }

    void clear() {
        if (vtable) {
            static_cast<vtable_type*>(vtable)->clear(this->functor);
            vtable = 0;
        }
    }

private:
    void assign_to_own(const function3& f) {
        if (!f.empty()) {
            this->vtable = f.vtable;
            f.vtable->manager(f.functor, this->functor, detail::function::clone_functor_tag);
        }
    }

    template <typename Functor>
    void assign_to(Functor f) {
        static vtable_type stored_vtable(f);
        if (stored_vtable.assign_to(f, functor))
            vtable = &stored_vtable;
        else
            vtable = 0;
    }
};

template <typename R, typename T0, typename T1, typename T2, typename Allocator>
typename function3<R, T0, T1, T2, Allocator>::result_type function3<R, T0, T1, T2, Allocator>::operator()(T0 a0, T1 a1, T2 a2) const {
    if (this->empty()) boost::throw_exception(bad_function_call());
    return static_cast<vtable_type*>(vtable)->invoker(this->functor, a0, a1, a2);
}

// Layout only for the other signatures: the game's uses of them are not decompiled yet.
template <typename Signature, typename Allocator = std::allocator<void> >
class function : public function_base {
public:
    function();
    function(const function& f);
    ~function();
    function& operator=(const function& f);
};

template <typename R, typename Allocator>
class function<R(), Allocator> : public function0<R, Allocator> {
    typedef function0<R, Allocator> base_type;
    typedef function self_type;

    struct clear_type {};

public:
    function() : base_type() {}

    template <typename Functor>
    function(Functor f, typename enable_if_c<!is_integral<Functor>::value, int>::type = 0)
        : base_type(f) {}

    function(clear_type*) : base_type() {}

    function(const self_type& f) : base_type(static_cast<const base_type&>(f)) {}

    function(const base_type& f) : base_type(f) {}

    self_type& operator=(const self_type& f) {
        self_type(f).swap(*this);
        return *this;
    }
};

template <typename R, typename T0, typename Allocator>
class function<R(T0), Allocator> : public function1<R, T0, Allocator> {
    typedef function1<R, T0, Allocator> base_type;
    typedef function self_type;

    struct clear_type {};

public:
    function() : base_type() {}

    template <typename Functor>
    function(Functor f, typename enable_if_c<!is_integral<Functor>::value, int>::type = 0)
        : base_type(f) {}

    function(clear_type*) : base_type() {}

    function(const self_type& f) : base_type(static_cast<const base_type&>(f)) {}

    function(const base_type& f) : base_type(f) {}

    self_type& operator=(const self_type& f) {
        self_type(f).swap(*this);
        return *this;
    }
};

template <typename R, typename T0, typename T1, typename Allocator>
class function<R(T0, T1), Allocator> : public function2<R, T0, T1, Allocator> {
    typedef function2<R, T0, T1, Allocator> base_type;
    typedef function self_type;

    struct clear_type {};

public:
    function() : base_type() {}

    template <typename Functor>
    function(Functor f, typename enable_if_c<!is_integral<Functor>::value, int>::type = 0)
        : base_type(f) {}

    function(clear_type*) : base_type() {}

    function(const self_type& f) : base_type(static_cast<const base_type&>(f)) {}

    function(const base_type& f) : base_type(f) {}

    self_type& operator=(const self_type& f) {
        self_type(f).swap(*this);
        return *this;
    }
};

template <typename R, typename T0, typename T1, typename T2, typename Allocator>
class function<R(T0, T1, T2), Allocator> : public function3<R, T0, T1, T2, Allocator> {
    typedef function3<R, T0, T1, T2, Allocator> base_type;
    typedef function self_type;

    struct clear_type {};

public:
    function() : base_type() {}

    template <typename Functor>
    function(Functor f, typename enable_if_c<!is_integral<Functor>::value, int>::type = 0)
        : base_type(f) {}

    function(clear_type*) : base_type() {}

    function(const self_type& f) : base_type(static_cast<const base_type&>(f)) {}

    function(const base_type& f) : base_type(f) {}

    self_type& operator=(const self_type& f) {
        self_type(f).swap(*this);
        return *this;
    }
};

namespace detail {
namespace function {

template <typename FunctionObj, typename R, typename T0, typename T1, typename T2, typename T3>
struct void_function_obj_invoker4 {
    static void invoke(function_buffer& function_obj_ptr, T0 a0, T1 a1, T2 a2, T3 a3) {
        FunctionObj* f;
        if (function_allows_small_object_optimization<FunctionObj>::value)
            f = reinterpret_cast<FunctionObj*>(&function_obj_ptr.data);
        else
            f = reinterpret_cast<FunctionObj*>(function_obj_ptr.obj_ptr);
        (*f)(a0, a1, a2, a3);
    }
};

template <typename R, typename T0, typename T1, typename T2, typename T3, typename Allocator>
struct basic_vtable4 : vtable_base {
    typedef R result_type;
    typedef result_type (*invoker_type)(function_buffer&, T0, T1, T2, T3);

    template <typename F>
    basic_vtable4(F f) : vtable_base(), invoker(0) {
        init(f);
    }

    template <typename F>
    bool assign_to(F f, function_buffer& functor) {
        return assign_to(f, functor, function_obj_tag());
    }

    void clear(function_buffer& functor) {
        if (manager) manager(functor, functor, destroy_functor_tag);
    }

private:
    template <typename F>
    void init(F f) {
        init(f, function_obj_tag());
    }

    template <typename FunctionObj>
    void init(FunctionObj, function_obj_tag) {
        typedef void_function_obj_invoker4<FunctionObj, R, T0, T1, T2, T3> invoker_type;
        invoker = &invoker_type::invoke;
        manager = &functor_manager<FunctionObj, Allocator>::manage;
    }

    template <typename FunctionObj>
    bool assign_to(FunctionObj f, function_buffer& functor, function_obj_tag) {
        if (!detail::function::has_empty_target(boost::addressof(f))) {
            assign_functor(f, functor,
                           mpl::bool_<(function_allows_small_object_optimization<FunctionObj>::value)>());
            return true;
        } else {
            return false;
        }
    }

    template <typename FunctionObj>
    void assign_functor(FunctionObj f, function_buffer& functor, mpl::bool_<true>) {
        new ((void*)&functor.data) FunctionObj(f);
    }

    template <typename FunctionObj>
    void assign_functor(FunctionObj f, function_buffer& functor, mpl::bool_<false>) {
        typedef typename Allocator::template rebind<FunctionObj>::other allocator_type;
        typedef typename allocator_type::pointer pointer_type;
        allocator_type allocator;
        pointer_type copy = allocator.allocate(1);
        allocator.construct(copy, f);

        // Get back to the original pointer type
        functor.obj_ptr = static_cast<FunctionObj*>(copy);
    }

public:
    invoker_type invoker;
};

template <typename FunctionObj, typename R, typename T0, typename T1, typename T2, typename T3, typename T4, typename T5>
struct void_function_obj_invoker6 {
    static void invoke(function_buffer& function_obj_ptr, T0 a0, T1 a1, T2 a2, T3 a3, T4 a4, T5 a5) {
        FunctionObj* f;
        if (function_allows_small_object_optimization<FunctionObj>::value)
            f = reinterpret_cast<FunctionObj*>(&function_obj_ptr.data);
        else
            f = reinterpret_cast<FunctionObj*>(function_obj_ptr.obj_ptr);
        (*f)(a0, a1, a2, a3, a4, a5);
    }
};

template <typename R, typename T0, typename T1, typename T2, typename T3, typename T4, typename T5, typename Allocator>
struct basic_vtable6 : vtable_base {
    typedef R result_type;
    typedef result_type (*invoker_type)(function_buffer&, T0, T1, T2, T3, T4, T5);

    template <typename F>
    basic_vtable6(F f) : vtable_base(), invoker(0) {
        init(f);
    }

    template <typename F>
    bool assign_to(F f, function_buffer& functor) {
        return assign_to(f, functor, function_obj_tag());
    }

    void clear(function_buffer& functor) {
        if (manager) manager(functor, functor, destroy_functor_tag);
    }

private:
    template <typename F>
    void init(F f) {
        init(f, function_obj_tag());
    }

    template <typename FunctionObj>
    void init(FunctionObj, function_obj_tag) {
        typedef void_function_obj_invoker6<FunctionObj, R, T0, T1, T2, T3, T4, T5> invoker_type;
        invoker = &invoker_type::invoke;
        manager = &functor_manager<FunctionObj, Allocator>::manage;
    }

    template <typename FunctionObj>
    bool assign_to(FunctionObj f, function_buffer& functor, function_obj_tag) {
        if (!detail::function::has_empty_target(boost::addressof(f))) {
            assign_functor(f, functor,
                           mpl::bool_<(function_allows_small_object_optimization<FunctionObj>::value)>());
            return true;
        } else {
            return false;
        }
    }

    template <typename FunctionObj>
    void assign_functor(FunctionObj f, function_buffer& functor, mpl::bool_<true>) {
        new ((void*)&functor.data) FunctionObj(f);
    }

    template <typename FunctionObj>
    void assign_functor(FunctionObj f, function_buffer& functor, mpl::bool_<false>) {
        typedef typename Allocator::template rebind<FunctionObj>::other allocator_type;
        typedef typename allocator_type::pointer pointer_type;
        allocator_type allocator;
        pointer_type copy = allocator.allocate(1);
        allocator.construct(copy, f);

        // Get back to the original pointer type
        functor.obj_ptr = static_cast<FunctionObj*>(copy);
    }

public:
    invoker_type invoker;
};

}  // namespace function
}  // namespace detail

template <typename R, typename T0, typename T1, typename T2, typename T3, typename Allocator = std::allocator<void> >
class function4 : public function_base {
private:
    typedef detail::function::basic_vtable4<R, T0, T1, T2, T3, Allocator> vtable_type;
    typedef function4 self_type;

    struct clear_type {};

    struct dummy {
        void nonnull() {}
    };
    typedef void (dummy::*safe_bool)();

public:
    typedef R result_type;

    function4() : function_base() {}

    template <typename Functor>
    function4(Functor f, typename enable_if_c<!is_integral<Functor>::value, int>::type = 0)
        : function_base() {
        this->assign_to(f);
    }

    function4(clear_type*) : function_base() {}

    function4(const function4& f) : function_base() { this->assign_to_own(f); }

    ~function4() { clear(); }

    result_type operator()(T0 a0, T1 a1, T2 a2, T3 a3) const;

    function4& operator=(const function4& f) {
        if (&f == this) return *this;

        this->clear();
        this->assign_to_own(f);
        return *this;
    }

    void swap(function4& other) {
        if (&other == this) return;

        self_type tmp = *this;
        *this = other;
        other = tmp;
    }

    operator safe_bool() const { return (this->empty()) ? 0 : &dummy::nonnull; }
    bool operator!() const { return this->empty(); }

    void clear() {
        if (vtable) {
            static_cast<vtable_type*>(vtable)->clear(this->functor);
            vtable = 0;
        }
    }

private:
    void assign_to_own(const function4& f) {
        if (!f.empty()) {
            this->vtable = f.vtable;
            f.vtable->manager(f.functor, this->functor, detail::function::clone_functor_tag);
        }
    }

    template <typename Functor>
    void assign_to(Functor f) {
        static vtable_type stored_vtable(f);
        if (stored_vtable.assign_to(f, functor))
            vtable = &stored_vtable;
        else
            vtable = 0;
    }
};

template <typename R, typename T0, typename T1, typename T2, typename T3, typename Allocator>
typename function4<R, T0, T1, T2, T3, Allocator>::result_type function4<R, T0, T1, T2, T3, Allocator>::operator()(T0 a0, T1 a1, T2 a2, T3 a3) const {
    if (this->empty()) boost::throw_exception(bad_function_call());
    return static_cast<vtable_type*>(vtable)->invoker(this->functor, a0, a1, a2, a3);
}

template <typename R, typename T0, typename T1, typename T2, typename T3, typename T4, typename T5, typename Allocator = std::allocator<void> >
class function6 : public function_base {
private:
    typedef detail::function::basic_vtable6<R, T0, T1, T2, T3, T4, T5, Allocator> vtable_type;
    typedef function6 self_type;

    struct clear_type {};

    struct dummy {
        void nonnull() {}
    };
    typedef void (dummy::*safe_bool)();

public:
    typedef R result_type;

    function6() : function_base() {}

    template <typename Functor>
    function6(Functor f, typename enable_if_c<!is_integral<Functor>::value, int>::type = 0)
        : function_base() {
        this->assign_to(f);
    }

    function6(clear_type*) : function_base() {}

    function6(const function6& f) : function_base() { this->assign_to_own(f); }

    ~function6() { clear(); }

    result_type operator()(T0 a0, T1 a1, T2 a2, T3 a3, T4 a4, T5 a5) const;

    function6& operator=(const function6& f) {
        if (&f == this) return *this;

        this->clear();
        this->assign_to_own(f);
        return *this;
    }

    void swap(function6& other) {
        if (&other == this) return;

        self_type tmp = *this;
        *this = other;
        other = tmp;
    }

    operator safe_bool() const { return (this->empty()) ? 0 : &dummy::nonnull; }
    bool operator!() const { return this->empty(); }

    void clear() {
        if (vtable) {
            static_cast<vtable_type*>(vtable)->clear(this->functor);
            vtable = 0;
        }
    }

private:
    void assign_to_own(const function6& f) {
        if (!f.empty()) {
            this->vtable = f.vtable;
            f.vtable->manager(f.functor, this->functor, detail::function::clone_functor_tag);
        }
    }

    template <typename Functor>
    void assign_to(Functor f) {
        static vtable_type stored_vtable(f);
        if (stored_vtable.assign_to(f, functor))
            vtable = &stored_vtable;
        else
            vtable = 0;
    }
};

template <typename R, typename T0, typename T1, typename T2, typename T3, typename T4, typename T5, typename Allocator>
typename function6<R, T0, T1, T2, T3, T4, T5, Allocator>::result_type function6<R, T0, T1, T2, T3, T4, T5, Allocator>::operator()(T0 a0, T1 a1, T2 a2, T3 a3, T4 a4, T5 a5) const {
    if (this->empty()) boost::throw_exception(bad_function_call());
    return static_cast<vtable_type*>(vtable)->invoker(this->functor, a0, a1, a2, a3, a4, a5);
}

template <typename R, typename T0, typename T1, typename T2, typename T3, typename Allocator>
class function<R(T0, T1, T2, T3), Allocator> : public function4<R, T0, T1, T2, T3, Allocator> {
    typedef function4<R, T0, T1, T2, T3, Allocator> base_type;
    typedef function self_type;

    struct clear_type {};

public:
    function() : base_type() {}

    template <typename Functor>
    function(Functor f, typename enable_if_c<!is_integral<Functor>::value, int>::type = 0)
        : base_type(f) {}

    function(clear_type*) : base_type() {}

    function(const self_type& f) : base_type(static_cast<const base_type&>(f)) {}

    function(const base_type& f) : base_type(f) {}

    self_type& operator=(const self_type& f) {
        self_type(f).swap(*this);
        return *this;
    }
};

template <typename R, typename T0, typename T1, typename T2, typename T3, typename T4, typename T5, typename Allocator>
class function<R(T0, T1, T2, T3, T4, T5), Allocator> : public function6<R, T0, T1, T2, T3, T4, T5, Allocator> {
    typedef function6<R, T0, T1, T2, T3, T4, T5, Allocator> base_type;
    typedef function self_type;

    struct clear_type {};

public:
    function() : base_type() {}

    template <typename Functor>
    function(Functor f, typename enable_if_c<!is_integral<Functor>::value, int>::type = 0)
        : base_type(f) {}

    function(clear_type*) : base_type() {}

    function(const self_type& f) : base_type(static_cast<const base_type&>(f)) {}

    function(const base_type& f) : base_type(f) {}

    self_type& operator=(const self_type& f) {
        self_type(f).swap(*this);
        return *this;
    }
};

}  // namespace boost

#endif  // BOOST_FUNCTION_HPP_INCLUDED
