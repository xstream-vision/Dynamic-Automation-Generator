// Copyright (c) 2026 Kefren Productions
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <cstdint>
namespace dag_native {
using Send = bool (*)(void*, int, int, float);
struct Context { void* data = nullptr; Send send = nullptr; };
inline thread_local Context current{};
struct Scope { Context previous; explicit Scope(Context c) noexcept : previous(current) { current=c; } ~Scope() { current=previous; } };
inline bool emit(int parameter, int offset, float value) noexcept { return current.send && current.send(current.data, parameter, offset, value); }
}
