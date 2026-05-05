#ifndef UTILS_CACHED_FACTORY_H 
#define UTILS_CACHED_FACTORY_H

#include <deque>
#include <memory>
#include <mutex>
#include <optional>

namespace chat {

template<typename T, typename AllocT = std::allocator<void>>
class CachedFactory : public std::enable_shared_from_this<CachedFactory<T, AllocT>> {
public:
    class Value;

    using element_type = std::decay_t<T>;
    using value_type = Value;

    using allocator_type = AllocT;

    static_assert(std::is_move_constructible_v<element_type>, "CachedFactory element type must be move constructible");

    explicit CachedFactory(const allocator_type & = allocator_type());

    CachedFactory(const CachedFactory &) = delete;

    CachedFactory(CachedFactory &&) = default;

    CachedFactory &operator=(const CachedFactory &) = delete;

    CachedFactory &operator=(CachedFactory &&) = default;

    std::size_t available() const;

    std::optional<value_type> get();

    template<typename... ArgTs>
    value_type get_or(ArgTs &&...);

    void insert(const element_type & = element_type(), std::size_t = 1);

    template<typename U>
    void insert(U &&);

    template<typename... ArgTs>
    void emplace(ArgTs &&...args);

    void clear();

    allocator_type get_allocator() const {
        return alloc_;
    }

private:
    using element_allocator_type = typename std::allocator_traits<AllocT>::template rebind_alloc<element_type>;

    using element_ref_type = std::reference_wrapper<element_type>;
    using element_ref_allocator_type = typename std::allocator_traits<AllocT>::template rebind_alloc<element_ref_type>;

    void cache(element_type &);

    mutable std::mutex mx_;
    std::deque<element_type, element_allocator_type> cache_;
    std::deque<element_ref_type, element_ref_allocator_type> values_;

    allocator_type alloc_;
};

template<typename T, typename AllocT>
class CachedFactory<T, AllocT>::Value {
public:
    Value(const Value &) = delete;

    Value(Value &&) = default;

    ~Value();

    Value &operator=(const Value &) = delete;

    Value &operator=(Value &&) = default;

    element_type &get() { return element_; }

    const element_type &get() const { return element_; }

    element_type &operator*() { return get(); }

    const element_type &operator*() const { return get(); }

    element_type *operator->() { return &get(); }

    const element_type *operator->() const { return &get(); }

    operator element_type &() { return get(); }

    operator const element_type &() { return get(); }

    bool valid() const { return factory_ != nullptr; }

private:
    friend class CachedFactory;

    Value(CachedFactory &, element_type &);

    std::shared_ptr<CachedFactory> factory_;
    std::reference_wrapper<element_type> element_;
};

template<typename T, typename AllocT>
CachedFactory<T, AllocT>::CachedFactory(const allocator_type &alloc)
    : cache_(element_allocator_type(alloc)),
      values_(element_ref_allocator_type(alloc)),
      alloc_(alloc) {
}

template<typename T, typename AllocT>
std::size_t CachedFactory<T, AllocT>::available() const {
    std::lock_guard lock(mx_);
    return values_.size();
}

template<typename T, typename AllocT>
auto CachedFactory<T, AllocT>::get() -> std::optional<value_type> {
    std::lock_guard lock(mx_);

    if (values_.empty()) {
        return std::nullopt;
    }

    const auto value = values_.back();
    values_.pop_back();

    return std::move(value_type(*this, value));
}

template<typename T, typename AllocT>
template<typename... ArgTs>
auto CachedFactory<T, AllocT>::get_or(ArgTs &&...args) -> value_type {
    std::lock_guard lock(mx_);
    
    if (values_.empty()) {
        cache_.emplace_back(std::forward<ArgTs>(args)...);
        return value_type(*this, cache_.back());
    }

    const auto value = values_.back();
    values_.pop_back();

    return value_type(*this, value);
}

template<typename T, typename AllocT>
void CachedFactory<T, AllocT>::insert(const element_type &e, std::size_t count) {
    std::lock_guard lock(mx_);

    for (; count > 0; --count) {
        cache_.emplace_back(e);
        values_.emplace_back(cache_.back());
    }
}
template<typename T, typename AllocT>
template<typename U>
void CachedFactory<T, AllocT>::insert(U &&e) {
    std::lock_guard lock(mx_);

    cache_.emplace_back(std::forward<U>(e));
    values_.emplace_back(cache_.back());
}

template<typename T, typename AllocT>
template<typename... ArgTs>
void CachedFactory<T, AllocT>::emplace(ArgTs &&...args) {
    std::lock_guard lock(mx_);

    cache_.emplace_back(std::forward<ArgTs>(args)...);
    values_.emplace_back(cache_.back());
}

template<typename T, typename AllocT>
void CachedFactory<T, AllocT>::clear() {
    std::lock_guard lock(mx_);

    values_.clear();
    cache_.clear();
}

template<typename T, typename AllocT>
void CachedFactory<T, AllocT>::cache(element_type &e) {
    std::lock_guard lock(mx_);
    values_.emplace_back(e);
}

template<typename T, typename AllocT>
CachedFactory<T, AllocT>::Value::Value(CachedFactory &factory, element_type &element)
    : factory_(factory.shared_from_this()),
      element_(element) {
}

template<typename T, typename AllocT>
CachedFactory<T, AllocT>::Value::~Value() {
    if (factory_ != nullptr) {
        factory_->cache(element_);
    }
}

}

#endif