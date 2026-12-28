/* DipStick hal (GPL v3 or later): a callback that holds a small lambda without using the heap.
 * See hal/README.md.
 *
 * small_function<R(Args...)> stores any callable of up to two pointers' size that can be copied
 * byte by byte (a lambda capturing a pointer or two, a plain function pointer), and calls it.
 * Larger or non-trivial callables are refused at compile time. Default-constructed it is empty;
 * it converts to false then, and calling it does nothing (returns R()). */
#pragma once
#include <stdint.h>
#include <string.h>
#include <type_traits>
#include <utility>

/* In the global namespace, where the V2 firmware expects it (and in mculib's, below) */
template<class Sig> class small_function;

template<class R, class... Args>
class small_function<R(Args...)> {
	using Invoker = R (*)(const void *store, Args... args);
	alignas(void *) unsigned char store_[2 * sizeof(void *)];
	Invoker invoke_;

	template<class F>
	static R call(const void *store, Args... args) {
		return (*reinterpret_cast<F *>(const_cast<void *>(store)))(std::forward<Args>(args)...);
	}
public:
	small_function() : invoke_(nullptr) { memset(store_, 0, sizeof store_); }

	template<class Callable, class F = typename std::decay<Callable>::type,
	         class = typename std::enable_if<!std::is_same<F, small_function>::value>::type,
	         class = decltype(R(std::declval<F &>()(std::declval<Args>()...)))>
	small_function(Callable &&f) {
		static_assert(sizeof(F) <= sizeof(store_), "small_function: the callable is too large (two pointers at most)");
		static_assert(alignof(F) <= alignof(void *), "small_function: the callable needs a larger alignment");
		static_assert(std::is_trivially_copyable<F>::value, "small_function: the callable must be trivially copyable");
		memset(store_, 0, sizeof store_);
		F tmp(static_cast<Callable &&>(f));
		memcpy(store_, &tmp, sizeof(F));
		invoke_ = &call<F>;
	}

	small_function(const small_function &) = default;
	small_function &operator=(const small_function &) = default;

	R operator()(Args... args) const {
		if (!invoke_) return R();
		return invoke_(store_, std::forward<Args>(args)...);
	}
	explicit operator bool() const { return invoke_ != nullptr; }
};

namespace mculib { using ::small_function; }
