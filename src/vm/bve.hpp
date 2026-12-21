// -*- C++ -*-
/// @file bve.hpp
/// @brief Basic vector evaluator
// This file is part of
// Loom: a proof-of-concept virtual machine for SPMD execution
// Copyright (C) 2026 Roman Saldygashev (sldg.roman@gmail.com)
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, version 3 of the License.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.


#pragma once

#include "core.hpp"

#include <common/forbid.hpp>
#include <common/debug.hpp>
#include <common/functional.hpp>
#include <common/tuple.hpp>

#include <range/v3/range/operations.hpp>
#include <range/v3/view/chunk_by.hpp>
#include <range/v3/view/filter.hpp>
#include <range/v3/view/subrange.hpp>
#include <range/v3/view/zip_with.hpp>

#include <algorithm>
#include <compare>
#include <ranges>
#include <span>
#include <vector>

namespace loom::vm::bve
{
// division and modulo for 32 bit unsigned integer can be faster
using fsize_t = std::uint32_t;

constexpr inline fsize_t dynamic_extent = -1;

template <typename T,
          template <typename, typename> typename Vector,
          template <typename> typename Allocator>
struct vector_union
{
    using type = Vector<T, Allocator<T>>;
};

template <typename... Ts,
          template <typename, typename> typename Vector,
          template <typename> typename Allocator>
struct vector_union<Union<Ts...>, Vector, Allocator>
{
    using type = UnionVector<type_sequence<Ts...>, Allocator<std::byte>>;
};

template <typename T,
          template <typename, typename> typename Vector,
          template <typename> typename Allocator>
using vector_union_t = vector_union<T, Vector, Allocator>::type;

template <typename Data, typename Helper, typename _PC>
class ProxyRow
{
    Data&   m_data;
    fsize_t m_pos;

    void
    copy_values(const ProxyRow& rhs) noexcept
    {
        intlist::for_each(
            []<std::size_t I>(ProxyRow& lhs, const ProxyRow& rhs) noexcept
            {
                std::get<I>(lhs.m_data)[lhs.m_pos] =
                    std::get<I>(rhs.m_data)[rhs.m_pos];
            },
            std::make_index_sequence<std::tuple_size_v<Data>>{},
            *this,
            rhs);
    }

  public:
    using index_t = vartype<_PC>;

    FORBID_DEFAULT(ProxyRow);

    ProxyRow(const ProxyRow& other) noexcept :
        m_data(other.m_data), m_pos(other.m_pos)
    {
    }

    ProxyRow(ProxyRow&& other) noexcept :
        m_data(other.m_data), m_pos(other.m_pos)
    {
    }

    ProxyRow(Data& data, const fsize_t pos) noexcept : m_data(data), m_pos(pos)
    {
    }

    ProxyRow&
    operator=(const ProxyRow& rhs) noexcept
    {
        copy_values(rhs);

        return *this;
    }

    ProxyRow&
    operator=(ProxyRow&& rhs) noexcept
    {
        copy_values(rhs);

        return *this;
    }

    template <typename Var>
    std::add_const_t<std::add_lvalue_reference_t<vartype<Var>>>
    get() const noexcept
    {
        return Helper::template get<Var>(m_data)[m_pos];
    }

    std::add_const_t<std::add_lvalue_reference_t<index_t>>
    pc() const noexcept
    {
        return get<_PC>();
    }

    template <typename Var>
    decltype(auto)
    get() noexcept
    {
        return Helper::template get<Var>(m_data)[m_pos];
    }

    decltype(auto)
    pc() noexcept
    {
        return get<_PC>();
    }

    friend void
    swap(ProxyRow a, ProxyRow b) noexcept
    {
        loom::zip_with_for_each(
            [ia = a.m_pos, ib = b.m_pos](auto& l, auto& r) noexcept
            { std::swap(l[ia], r[ib]); },
            a.m_data,
            b.m_data);
    }
};

template <typename Data, typename Helper, typename _PC, fsize_t N>
class ProxyView
{
    Data&   m_data;
    fsize_t m_pos;

    fsize_t
    shift(fsize_t p) const noexcept
    {
        CHECK_INDEX(p, N);
        return m_pos + p;
    }

  public:
    FORBID_DEFAULT(ProxyView);

    ProxyView&
    operator=(const ProxyView& rhs) = delete;
    ProxyView&
    operator=(ProxyView&&) = delete;

    ProxyView(const ProxyView& other) noexcept :
        m_data(other.m_data), m_pos(other.m_pos)
    {
    }
    ProxyView(ProxyView&& other) noexcept :
        m_data(other.m_data), m_pos(other.m_pos) {};

    ProxyView(Data& data, fsize_t pos) noexcept : m_data(data), m_pos(pos) {}

    ProxyRow<Data, Helper, _PC>
    operator[](const fsize_t n) const noexcept
    {
        return {m_data, shift(n)};
    }

    template <fsize_t N2>
        requires(N2 <= N)
    ProxyView<Data, Helper, _PC, N2>
    view(const fsize_t pos = 0) const noexcept
    {
        ASSERT(N2 <= N - pos, "Extent too big");
        return {m_data, shift(pos)};
    }

    ProxyView<Data, Helper, _PC, dynamic_extent>
    view(const fsize_t pos, const fsize_t ext) const noexcept
    {
        ASSERT(ext <= N - pos, "Extent too big");
        return {m_data, shift(pos), ext};
    }

    ProxyView<Data, Helper, _PC, dynamic_extent>
    view(const fsize_t pos = 0) const noexcept
    {
        return view(pos, size() - pos);
    }

    template <typename Var>
    std::span<vartype<Var>, N>
    get() const noexcept
    {
        return std::span<vartype<Var>, N>(
            std::addressof(Helper::template get<Var>(m_data)[m_pos]),
            N);
    }

    std::span<vartype<_PC>, N>
    pc() const noexcept
    {
        return get<_PC>();
    }

    constexpr fsize_t
    size() const noexcept
    {
        return N;
    }

    fsize_t
    offset() const noexcept
    {
        return m_pos;
    }
};

template <typename Data, typename Helper, typename _PC>
class ProxyView<Data, Helper, _PC, dynamic_extent>
{
    Data&   m_data;
    fsize_t m_pos;
    fsize_t m_ext;

    fsize_t
    shift(fsize_t p) const noexcept
    {
        CHECK_INDEX(p, size());
        return m_pos + p;
    }

  public:
    FORBID_DEFAULT(ProxyView);
    ProxyView&
    operator=(const ProxyView& rhs) = delete;
    ProxyView&
    operator=(ProxyView&&) = delete;

    ProxyView(const ProxyView& other) noexcept :
        m_data(other.m_data), m_pos(other.m_pos), m_ext(other.m_ext)
    {
    }
    ProxyView(ProxyView&& other) noexcept :
        m_data(other.m_data), m_pos(other.m_pos), m_ext(other.m_ext) {};

    ProxyView(Data& data, fsize_t pos, fsize_t ext) noexcept :
        m_data(data), m_pos(pos), m_ext(ext)
    {
    }

    ProxyRow<Data, Helper, _PC>
    operator[](const fsize_t n) const noexcept
    {
        return {m_data, shift(n)};
    }

    template <fsize_t N>
    ProxyView<Data, Helper, _PC, N>
    view(const fsize_t pos) const noexcept
    {
        ASSERT(N <= size() - pos, "Extent too big");
        return {m_data, shift(pos)};
    }

    ProxyView<Data, Helper, _PC, dynamic_extent>
    view(const fsize_t pos, const fsize_t ext) const noexcept
    {
        ASSERT(ext <= size() - pos, "Extent too big");
        return {m_data, shift(pos), ext};
    }

    ProxyView<Data, Helper, _PC, dynamic_extent>
    view(const fsize_t pos = 0) const noexcept
    {
        return view(pos, size() - pos);
    }

    template <typename Var>
    std::span<vartype<Var>, std::dynamic_extent>
    get() const noexcept
    {
        return {std::addressof(Helper::template get<Var>(m_data)[m_pos]),
                m_ext};
    }

    std::span<vartype<_PC>, std::dynamic_extent>
    pc() const noexcept
    {
        return get<_PC>();
    }

    fsize_t
    size() const noexcept
    {
        return m_ext;
    }

    fsize_t
    offset() const noexcept
    {
        return m_pos;
    }
};

template <typename Data, typename Helper, typename _PC>
class MemoryIterator : public std::contiguous_iterator_tag
{
    Data*   p_data = nullptr;
    fsize_t m_pos{};
    fsize_t m_size{};

  public:
    using difference_type = std::ptrdiff_t;
    using value_type      = ProxyRow<Data, Helper, _PC>;

    MemoryIterator() noexcept = default;

    MemoryIterator(Data* data, fsize_t pos, fsize_t size) noexcept :
        p_data(data), m_pos(pos), m_size(size)
    {
    }
    MemoryIterator(const MemoryIterator& other) noexcept :
        p_data(other.p_data), m_pos(other.m_pos), m_size(other.m_size)
    {
    }
    MemoryIterator(MemoryIterator&& other) noexcept :
        p_data(other.p_data), m_pos(other.m_pos), m_size(other.m_size)
    {
    }

    MemoryIterator&
    operator=(const MemoryIterator& rhs) noexcept
    {
        p_data = rhs.p_data;
        m_pos  = rhs.m_pos;
        m_size = rhs.m_size;

        return *this;
    }

    MemoryIterator&
    operator=(MemoryIterator&& rhs) noexcept
    {
        p_data = rhs.p_data;
        m_pos  = rhs.m_pos;
        m_size = rhs.m_size;

        return *this;
    }

    bool
    operator==(std::default_sentinel_t) const noexcept
    {
        return m_pos == m_size;
    }

    bool
    operator==(const MemoryIterator& rhs) const noexcept
    {
        return m_pos == rhs.m_pos;
    }

    std::strong_ordering
    operator<=>(const MemoryIterator& rhs) const noexcept
    {
        return m_pos <=> rhs.m_pos;
    }

    value_type
    operator*() const noexcept
    {
        CHECK_INDEX(m_pos, m_size);
        return {*p_data, m_pos};
    }

    MemoryIterator&
    operator++() noexcept
    {
        ++m_pos;
        return *this;
    }

    MemoryIterator
    operator++(int) noexcept
    {
        MemoryIterator ret(*this);
        ++m_pos;
        return ret;
    }

    MemoryIterator&
    operator--() noexcept
    {
        --m_pos;
        return *this;
    }

    MemoryIterator
    operator--(int) noexcept
    {
        MemoryIterator ret(*this);
        --m_pos;
        return ret;
    }

    MemoryIterator
    operator+(difference_type rhs) const noexcept
    {
        return {p_data, m_pos + static_cast<fsize_t>(rhs), m_size};
    }

    difference_type
    operator+(MemoryIterator rhs) const noexcept
    {
        return m_pos + rhs.m_pos;
    }

    MemoryIterator&
    operator+=(difference_type rhs) noexcept
    {
        m_pos += rhs;
        return *this;
    }

    MemoryIterator
    operator-(difference_type rhs) const noexcept
    {
        return {p_data, static_cast<fsize_t>(m_pos - rhs), m_size};
    }

    difference_type
    operator-(MemoryIterator rhs) const noexcept
    {
        return m_pos - rhs.m_pos;
    }

    MemoryIterator&
    operator-=(difference_type rhs) noexcept
    {
        m_pos -= rhs;
        return *this;
    }

    value_type
    operator[](difference_type n) const noexcept
    {
        CHECK_INDEX(n, count());
        return {*p_data, static_cast<fsize_t>(m_pos + n)};
    }

    fsize_t
    count() const noexcept
    {
        return m_size - m_pos;
    }

    friend MemoryIterator
    operator+(difference_type n, MemoryIterator j) noexcept
    {
        return {j.p_data, n + j.m_pos, j.m_size};
    }
};

template <typename RegTypes,
          typename RegNames,
          typename _PC,
          template <typename, typename> typename _Vector = std::vector,
          template <typename> typename Allocator         = std::allocator>
class Memory
{
    template <typename T>
    using Vector = _Vector<T, Allocator<T>>;

    template <typename T>
    using f = vector_union_t<T, _Vector, Allocator>;

    using helper = MemoryHelper<RegTypes, RegNames, std::tuple, f>;

    using Data = helper::data;

    Data m_data;

    template <fsize_t N>
    using proxy_view = ProxyView<Data, helper, _PC, N>;

  public:
    using value_type     = bve::ProxyRow<Data, helper, _PC>;
    using view_type      = proxy_view<dynamic_extent>;
    using iterator       = bve::MemoryIterator<Data, helper, _PC>;
    using const_iterator = bve::MemoryIterator<const Data, helper, _PC>;

    Memory() noexcept = default;
    explicit Memory(fsize_t n) { resize(n); }

    value_type
    operator[](const fsize_t n) noexcept
    {
        CHECK_INDEX(n, size());
        return {m_data, n};
    }

    value_type
    operator[](const fsize_t n) const noexcept
    {
        CHECK_INDEX(n, size());
        return {m_data, n};
    }

    template <fsize_t N>
    proxy_view<N>
    view(const fsize_t pos = 0) noexcept
    {
        CHECK_INDEX(pos, size());
        ASSERT(N <= size() - pos, "Extent too big");
        return {m_data, pos};
    }

    template <fsize_t N>
    proxy_view<N>
    view(const fsize_t pos = 0) const noexcept
    {
        CHECK_INDEX(pos, size());
        ASSERT(N <= size() - pos, "Extent too big");
        return {m_data, pos};
    }

    proxy_view<dynamic_extent>
    view(const fsize_t pos, const fsize_t ext) noexcept
    {
        CHECK_INDEX(pos, size());
        ASSERT(ext <= size() - pos, "Extent too big");
        return {m_data, pos, ext};
    }

    proxy_view<dynamic_extent>
    view(const fsize_t pos, const fsize_t ext) const noexcept
    {
        CHECK_INDEX(pos, size());
        ASSERT(ext <= size() - pos, "Extent too big");
        return {m_data, pos, ext};
    }

    proxy_view<dynamic_extent>
    view(const fsize_t pos = 0) noexcept
    {
        CHECK_INDEX(pos, size());
        return view(pos, size() - pos);
    }

    proxy_view<dynamic_extent>
    view(const fsize_t pos = 0) const noexcept
    {
        CHECK_INDEX(pos, size());
        return view(pos, size() - pos);
    }

    iterator
    begin() noexcept
    {
        return {&m_data, 0ul, size()};
    }

    iterator
    end() noexcept
    {
        return {&m_data, size(), size()};
    }

    const_iterator
    begin() const noexcept
    {
        return {&m_data, 0ul, size()};
    }

    const_iterator
    end() const noexcept
    {
        return {&m_data, size(), size()};
    }

    fsize_t
    size() const noexcept
    {
        return std::get<0>(m_data).size();
    }

    template <typename Var>
    std::span<vartype<Var>>
    get() noexcept
    {
        return {helper::template get<Var>(m_data).data(), size()};
    }

    template <typename Var>
    std::span<vartype<Var>>
    get() const noexcept
    {
        return {const_cast<std::add_pointer_t<vartype<Var>>>(
                    helper::template get<Var>(m_data).data()),
                size()};
    }

    std::span<vartype<_PC>>
    pc() noexcept
    {
        return get<_PC>();
    }

    std::span<vartype<_PC>>
    pc() const noexcept
    {
        return get<_PC>();
    }

    void
    resize(fsize_t new_size)
    {
        loom::for_each(m_data,
                        [new_size](auto& c) noexcept { c.resize(new_size); });
    }

    fsize_t
    offset() const noexcept
    {
        return 0;
    }

    friend iterator
    begin(Memory& m) noexcept
    {
        return m.begin();
    }

    friend std::default_sentinel_t
    end(Memory&) noexcept
    {
        return std::default_sentinel;
    }

    friend fsize_t
    size(Memory& m) noexcept
    {
        return m.size();
    }

    friend iterator
    begin(const Memory& m) noexcept
    {
        return m.begin();
    }

    friend std::default_sentinel_t
    end(const Memory&) noexcept
    {
        return std::default_sentinel;
    }

    friend fsize_t
    size(const Memory& m) noexcept
    {
        return m.size();
    }
};

// This specification is for fundamental types and testing sort.
template <std::random_access_iterator I>
struct sort_helper :
    std::type_identity<typename std::iterator_traits<I>::value_type>,
    std::identity
{
    static constexpr void
    iter_swap(I a, I b) noexcept
    {
        std::iter_swap(a, b);
    }
};

template <typename... Ts>
struct sort_helper<MemoryIterator<Ts...>>
{
    using type = ProxyRow<Ts...>::index_t;

    constexpr type
    operator()(ProxyRow<Ts...> r) const noexcept
    {
        return r.pc();
    }

    static void
    iter_swap(MemoryIterator<Ts...> a, MemoryIterator<Ts...> b) noexcept
    {
        swap(*a, *b);
    }
};

/// @brief Implements partion that guaranteed to use only swaps.
template <std::input_iterator                                          I,
          std::predicate<typename std::iterator_traits<I>::value_type> P>
I
partition(I first, I last, P p) noexcept
{
    using helper_type = sort_helper<I>;

    first = std::find_if_not(first, last, p);
    if(first == last) return first;

    for(auto i = first + 1; i != last; ++i)
        if(p(*i)) helper_type::iter_swap(i, first++);

    return first;
}

/// @brief Implements insertion sort that guaranteed to use only swaps.
template <
    std::random_access_iterator I,
    std::predicate<typename sort_helper<I>::type, typename sort_helper<I>::type>
        Cmp = std::less<typename sort_helper<I>::type>>
void
insertion_sort(I first, I last, Cmp cmp = Cmp{}) noexcept
{
    using helper_type = sort_helper<I>;

    constexpr helper_type helper{};

    for(auto i = first + 1; i != last; ++i)
        for(auto j = i; (j != first) && cmp(helper(*j), helper(*(j - 1))); --j)
            helper_type::iter_swap(j, j - 1);
}

template <std::random_access_iterator I>
constexpr inline std::iterator_traits<I>::difference_type insertion_sort_limit =
    24;

/// @brief Implements quicksort that guaranteed to use only swaps.
template <
    std::random_access_iterator I,
    std::predicate<typename sort_helper<I>::type, typename sort_helper<I>::type>
        Cmp = std::less<typename sort_helper<I>::type>>
void
quicksort(I first, I last, Cmp cmp = Cmp{}) noexcept
{
    using value_type      = std::iterator_traits<I>::value_type;
    using difference_type = std::iterator_traits<I>::difference_type;
    using helper_type     = sort_helper<I>;

    constexpr helper_type helper{};

    if(first == last) return;

    const difference_type len = std::distance(first, last);

    if(len <= insertion_sort_limit<I>) return insertion_sort(first, last, cmp);

    const auto pivot = helper(*(first + len / 2));

    I middle1 = bve::partition(first,
                               last,
                               [=](value_type elem)
                               { return cmp(helper(elem), pivot); });
    I middle2 = bve::partition(middle1,
                               last,
                               [=](value_type elem)
                               { return !cmp(pivot, helper(elem)); });

    quicksort(first, middle1);
    quicksort(middle2, last);
}

template <std::random_access_iterator I>
    requires(std::three_way_comparable<typename sort_helper<I>::type>)
I
median_of_3(I ia, I ib, I ic) noexcept
{
    using helper_type = sort_helper<I>;

    constexpr helper_type helper{};

    const auto a = helper(*ia);
    const auto b = helper(*ib);
    const auto c = helper(*ic);

    const bool alb = a < b;
    const bool blc = b < c;
    if(alb && blc) return ib;

    const bool alc  = a < c;
    const bool cleb = c <= b;
    if(alc && cleb) return ic;

    const bool blea = b <= a;
    if(alc && blea) return ia;

    const bool clea = c <= a;
    if(blc && clea) return ic;

    if(clea && alb) return ia;

    // if(cleb && blea)
    return ib;
}

template <
    std::random_access_iterator I,
    std::predicate<typename sort_helper<I>::type, typename sort_helper<I>::type>
        Cmp = std::less<typename sort_helper<I>::type>>
void
introsort_impl(I first, I last, const unsigned depth, Cmp cmp = Cmp{}) noexcept
{
    using value_type      = std::iterator_traits<I>::value_type;
    using difference_type = std::iterator_traits<I>::difference_type;
    using helper_type     = sort_helper<I>;

    constexpr helper_type helper{};

    if(first == last) return;

    const difference_type len = last - first;

    if(len <= insertion_sort_limit<I>) return insertion_sort(first, last, cmp);

    if(depth == 0u) return quicksort(first, last, cmp);

    const auto pivot = helper(*median_of_3(first, first + len / 2, last - 1));

    I m = bve::partition(first,
                         last,
                         [=](value_type val) noexcept
                         { return cmp(helper(val), pivot); });

    introsort_impl(first, m, depth - 1);
    introsort_impl(m, last, depth - 1);
}

/// @brief Introsort that guaranteed to use only swaps.
template <
    std::random_access_iterator I,
    std::predicate<typename sort_helper<I>::type, typename sort_helper<I>::type>
        Cmp = std::less<typename sort_helper<I>::type>>
    requires(std::three_way_comparable<typename sort_helper<I>::type>)
void
introsort(I first, I last, Cmp cmp = Cmp{}) noexcept
{
    introsort_impl(
        first,
        last,
        2u * static_cast<unsigned>(std::floor(std::log(last - first))),
        cmp);
}

/// @brief Fit program counter into bins.
template <std::unsigned_integral I>
constexpr I
fit_in_bins(const I pc, const I halt_pos) noexcept
{
    return std::min(pc, halt_pos);
}

/// @brief Counting sort implementation.
/// @tparam H number of concurrent histograms.
template <Kernel K, std::size_t H = 4, typename _Memory>
    requires(H > 0)
fsize_t
counting_sort(_Memory& in, _Memory& out) noexcept
{
    ASSERT(in.size() == out.size(), "Sizes must match");

    using index_t = K::index_t;

    constexpr fsize_t num_bins = K::num_blocks + 1;
    constexpr index_t halt_pos = static_cast<index_t>(K::num_blocks);

    using bins_t =
        typelist::to<typelist::repeat<H, std::array<fsize_t, num_bins>>,
                     std::tuple>;
    using bins_idxs = std::make_index_sequence<H>;

    bins_t bins{};

    // histogram
    std::size_t i = 0;
    for(; i + H <= in.size(); i += H)
        intlist::for_each(
            []<std::size_t I>(_Memory& in, bins_t& bins, std::size_t i) noexcept
            { std::get<I>(bins)[fit_in_bins(in[i + I].pc(), halt_pos)]++; },
            bins_idxs{},
            in,
            bins,
            i);

    for(; i < in.size(); ++i)
        std::get<0>(bins)[fit_in_bins(in[i].pc(), halt_pos)]++;

    const fsize_t ret = fold_tuple(
        map_tuple(bins, [](const auto& h) noexcept { return h[num_bins - 1]; }),
        std::plus<index_t>{},
        static_cast<index_t>(0));

    // prefix sum
    fsize_t full_h[num_bins] = {};
    for(index_t k = 0; k < num_bins; ++k)
        full_h[k] = fold_tuple(
            map_tuple(bins, [k](const auto& h) noexcept { return h[k]; }),
            std::plus<fsize_t>{},
            static_cast<fsize_t>(0));

    for(fsize_t k = 1; k < num_bins; ++k)
        full_h[k] += full_h[static_cast<fsize_t>(k - 1)];

    // fill out
    for(int k = in.size() - 1; k >= 0; --k)
        out[--full_h[fit_in_bins(in.pc()[k], halt_pos)]] = in[k];

    return ret;
}

template <Kernel K, typename _Memory>
class SimpleSorter
{
    static constexpr bool is_straightline = K::is_straightline;

    _Memory m_mem;

  public:
    SimpleSorter() noexcept = default;
    explicit SimpleSorter(fsize_t n) : m_mem(n) {};

    _Memory&
    mem() noexcept
    {
        return m_mem;
    }

    const _Memory&
    mem() const noexcept
    {
        return m_mem;
    }

    void
    sort() noexcept
    {
        if constexpr(!is_straightline) introsort(m_mem.begin(), m_mem.end());
    }
};

#define MK_COUNTING_SORTER(NM)                                                \
    template <Kernel K, typename _Memory, std::size_t H = 4>                  \
    class CountingSorter                                                      \
    {                                                                         \
        static constexpr auto    halt_pos = K::halt_pos;                      \
        static constexpr fsize_t num_bins = K::num_blocks + 1;                \
        _Memory                  m_buf0;                                      \
        _Memory                  m_buf1;                                      \
        _Memory*                 p_main = &m_buf0;                            \
        _Memory*                 p_aux  = &m_buf1;                            \
                                                                              \
      public:                                                                 \
        CountingSorter() noexcept = default;                                  \
        CountingSorter(const CountingSorter& other) noexcept :                \
            m_buf0(other.m_buf0), m_buf1(other.m_buf1),                       \
            p_main(other.p_main == &other.m_buf0 ? &m_buf0 : &m_buf1),        \
            p_aux(other.p_aux == &other.m_buf1 ? &m_buf1 : &m_buf0)           \
        {                                                                     \
        }                                                                     \
        CountingSorter(CountingSorter&& other) noexcept :                     \
            m_buf0(std::move(other.m_buf0)), m_buf1(std::move(other.m_buf1)), \
            p_main(other.p_main == &other.m_buf0 ? &m_buf0 : &m_buf1),        \
            p_aux(other.p_aux == &other.m_buf1 ? &m_buf1 : &m_buf0)           \
        {                                                                     \
        }                                                                     \
        CountingSorter&                                                       \
        operator=(const CountingSorter& rhs) noexcept                         \
        {                                                                     \
            m_buf0 = rhs.m_buf0;                                              \
            m_buf1 = rhs.m_buf1;                                              \
            if(rhs.p_main == &rhs.m_buf0)                                     \
            {                                                                 \
                p_main = &m_buf0;                                             \
                p_aux  = &m_buf1;                                             \
            }                                                                 \
            else                                                              \
            {                                                                 \
                p_main = &m_buf1;                                             \
                p_aux  = &m_buf0;                                             \
            }                                                                 \
            return *this;                                                     \
        }                                                                     \
        CountingSorter&                                                       \
        operator=(CountingSorter&& rhs) noexcept                              \
        {                                                                     \
            m_buf0 = std::move(rhs.m_buf0);                                   \
            m_buf1 = std::move(rhs.m_buf1);                                   \
            if(rhs.p_main == &rhs.m_buf0)                                     \
            {                                                                 \
                p_main = &m_buf0;                                             \
                p_aux  = &m_buf1;                                             \
            }                                                                 \
            else                                                              \
            {                                                                 \
                p_main = &m_buf1;                                             \
                p_aux  = &m_buf0;                                             \
            }                                                                 \
            return *this;                                                     \
        }                                                                     \
        CountingSorter(fsize_t n) : m_buf0(n), m_buf1(n) {}                   \
        _Memory&                                                              \
        mem() noexcept                                                        \
        {                                                                     \
            return *p_main;                                                   \
        }                                                                     \
        const _Memory&                                                        \
        mem() const noexcept                                                  \
        {                                                                     \
            return *p_main;                                                   \
        }                                                                     \
        fsize_t                                                               \
        sort() noexcept                                                       \
        {                                                                     \
            const fsize_t ret = NM::counting_sort<K, H>(*p_main, *p_aux);     \
            std::swap(p_main, p_aux);                                         \
            return ret;                                                       \
        }                                                                     \
    };

MK_COUNTING_SORTER(bve)

template <Kernel K,
          template <typename, typename> typename _Vector = std::vector,
          template <typename> typename Allocator         = std::allocator,
          typename Sorter                                = SimpleSorter<K,
                                                                        Memory<typename K::reg_types,
                                                                               typename K::reg_names,
                                                                               typename K::pc,
                                                                               _Vector,
                                                                               Allocator>>>
class MemoryFacade : public Sorter
{
    using reg_names   = K::reg_names;
    using reg_types   = K::reg_types;
    using pc_var      = K::pc;
    using input_vars  = K::input_vars;
    using output_vars = K::output_vars;
    using index_t     = K::index_t;

    static constexpr index_t halt_pos = K::halt_pos;

    template <typename _Memory>
    struct var_setter
    {
        _Memory* mem;

        explicit var_setter(_Memory* _mem) noexcept : mem(_mem) {}

        template <typename Var, std::ranges::input_range Rng>
        std::ranges::iterator_t<Rng>
        operator()(Rng&& rng) const noexcept
        {
            decltype(auto) column = mem->template get<Var>();
            return std::ranges::copy_n(std::ranges::begin(rng),
                                       column.size(),
                                       column.begin())
                .in;
        }

        template <typename Var, typename Val>
            requires(std::is_nothrow_convertible_v<Val, vartype<Var>>)
        auto
        operator()(Val val) const noexcept
        {
            return std::ranges::fill(mem->template get<Var>(), val);
        }
    };

    template <typename _Memory>
    var_setter(_Memory*) -> var_setter<_Memory>;

  public:
    using Sorter::Sorter;

    template <typename _ProxyRow, typename... Args>
    static void
    set_row_input(_ProxyRow row, Args&&... args) noexcept
    {
        typelist::for_each_arg(
            input_vars{},
            [row]<typename Var>(auto&& arg) constexpr noexcept
            { row.template get<Var>() = arg; },
            std::forward<Args>(args)...);

        // reset
        if constexpr(!K::is_straightline) row.pc() = 0;
    }

    template <typename _ProxyRow>
    static auto
    get_row_output(_ProxyRow row) noexcept
    {
        return typelist::maybe_collect<std::tuple>(
            output_vars{},
            [row]<typename Var>() constexpr noexcept
            { return row.template get<Var>(); });
    }

    template <std::ranges::input_range Input>
        requires(
            is_tuple_v<std::ranges::range_value_t<Input>> &&
            std::is_nothrow_convertible_v<std::ranges::range_value_t<Input>,
                                          input_type<K>>)
    std::ranges::iterator_t<Input>
    set_inputs(Input&& input) noexcept
    {
        std::ranges::iterator_t<Input> i = std::ranges::begin(input);
        std::ranges::for_each(Sorter::mem(),
                              [&i](auto row) noexcept
                              {
                                  std::apply([row](const auto... args) noexcept
                                             { set_row_input(row, args...); },
                                             *i++);
                              });

        return i;
    }

    template <typename... Args>
    auto
    set_inputs(Args&&... args) noexcept
    {
        return typelist::maybe_collect_arg<std::tuple>(
            input_vars{},
            var_setter(&Sorter::mem()),
            std::forward<Args>(args)...);
    }

    auto
    get_outputs() const noexcept
    {
        return typelist::maybe_collect<std::tuple>(
            output_vars{},
            [&mem = Sorter::mem()]<typename Var>() noexcept
            { return std::views::all(mem.template get<Var>()); });
    }

    auto
    get_outputs() noexcept
    {
        return typelist::maybe_collect<std::tuple>(
            output_vars{},
            [&mem = Sorter::mem()]<typename Var>() noexcept
            { return std::views::all(mem.template get<Var>()); });
    }

    auto
    get_output_zipped() const noexcept
    {
        if constexpr(typelist::length<output_vars> > 1)
            return std::views::transform(Sorter::mem(),
                                         [](auto row) noexcept
                                         { return get_row_output(row); });
        else
            return get_outputs();
    }

    auto
    get_output_zipped() noexcept
    {
        if constexpr(typelist::length<output_vars> > 1)
            return std::views::transform(Sorter::mem(),
                                         [](auto row) noexcept
                                         { return get_row_output(row); });
        else
            return get_outputs();
    }

    template <typename F>
    auto
    visit(F&& f) noexcept
    {
        return std::invoke(std::forward<F>(f), Sorter::mem());
    }

    void
    reset() noexcept
    {
        if constexpr(!K::is_straightline) std::ranges::fill(Sorter::mem().pc(), 0);
    }

    auto
    done() noexcept
    {
        if constexpr(!K::is_straightline)
            return Sorter::mem().pc().front() == halt_pos;
    }

    fsize_t
    size() const noexcept
    {
        return Sorter::mem().size();
    }

    void
    resize(fsize_t n) noexcept
    {
        Sorter::mem().resize(n);
    }
};

template <typename _MemoryFacade, typename Input, typename Iter>
auto
exchange_from(_MemoryFacade& facade, Input&& input, Iter bgn) noexcept
{
    return ranges::views::zip_with(
        [](auto row, auto inputs)
        {
            ASSERT(row.pc() ==
                       static_cast<std::remove_cvref_t<decltype(row.pc())>>(-1),
                   "Exchanging with incomplete program!");

            auto val = _MemoryFacade::get_row_output(row);

            invopply([row](auto... args) constexpr noexcept
                     { _MemoryFacade::set_row_input(row, args...); },
                     inputs);

            return val;
        },
        ranges::subrange(bgn, std::ranges::end(facade.mem())),
        std::forward<Input>(input));
}

template <Kernel K,
          template <typename, typename> typename _Vector = std::vector,
          template <typename> typename Allocator         = std::allocator,
          typename Sorter                                = SimpleSorter<K,
                                                                        Memory<typename K::reg_types,
                                                                               typename K::reg_names,
                                                                               typename K::pc,
                                                                               _Vector,
                                                                               Allocator>>>
class StreamFacade : public MemoryFacade<K, _Vector, Allocator, Sorter>
{
    using reg_names   = K::reg_names;
    using reg_types   = K::reg_types;
    using pc_var      = K::pc;
    using input_vars  = K::input_vars;
    using output_vars = K::output_vars;
    using index_t     = K::index_t;

    static constexpr index_t halt_pos = K::halt_pos;

    using facade = MemoryFacade<K, _Vector, Allocator, Sorter>;

  public:
    using facade::facade;

    template <std::ranges::input_range Input>
        requires(
            std::is_nothrow_convertible_v<std::ranges::range_value_t<Input>,
                                          input_type<K>>)
    auto
    exchange(Input&& input) noexcept
    {
        return exchange_from(
            static_cast<facade&>(*this),
            std::forward<Input>(input),
            std::ranges::find_if(facade::mem(),
                                 [](auto row) constexpr noexcept
                                 { return row.pc() == halt_pos; }));
    }
};

template <typename Command, typename LabelMap>
struct vector_eval;

template <typename Op, typename Dst, typename... Args, typename LabelMap>
struct vector_eval<Compute<Op, Dst, Args...>, LabelMap>
{
    template <typename _Memory>
    constexpr void
    operator()(_Memory&& mem) const noexcept
    {
        std::ranges::for_each(std::forward<_Memory>(mem),
                              [](auto row) constexpr noexcept
                              {
                                  row.template get<Dst>() =
                                      std::invoke(Op{},
                                                  get_value<Args>(row)...);
                              });
    }
};

template <typename Target, typename LabelMap>
struct vector_eval<Jump<Target>, LabelMap>
{
    using constant = typelist::lookup<Target, LabelMap>;
    static constexpr constant f{};

    template <typename _Memory>
    constexpr void
    operator()(_Memory&& mem) const noexcept
    {
        std::ranges::for_each(std::forward<_Memory>(mem),
                              [](auto row) constexpr noexcept
                              { row.pc() = std::invoke(f); });
    }
};

template <typename Var, typename Labels, typename LabelMap>
struct vector_eval<ParmJump<Var, Labels>, LabelMap>
{
    static constexpr auto table = jmp_arr<ParmJump<Var, Labels>, LabelMap>;

    template <typename _Memory>
    constexpr void
    operator()(_Memory&& mem) const noexcept
    {
        std::ranges::for_each(std::forward<_Memory>(mem),
                              [](auto row) noexcept
                              { row.pc() = table[row.template get<Var>()]; });
    }
};

enum SORT
{
    INTROSORT,
    COUNTING_SORT
};

template <SORT sort_method>
struct select_sorter;

template <>
struct select_sorter<INTROSORT>
{
    template <Kernel K, typename _Memory>
    using type = SimpleSorter<K, _Memory>;
};

template <>
struct select_sorter<COUNTING_SORT>
{
    template <Kernel K, typename _Memory>
    using type = CountingSorter<K, _Memory>;
};

template <Kernel K, SORT sort_method>
class basic_vector_compiler
{
    using labelmap  = K::labelmap;
    using blocks    = K::blocks;
    using reg_names = K::reg_names;
    using reg_types = K::reg_types;
    using pc        = K::pc;
    using vars      = K::variables;
    using index_t   = K::index_t;

    static constexpr bool    is_straightline = K::is_straightline;
    static constexpr index_t halt_pos = K::halt_pos;

    template <typename C>
    using compile_block = standard_compiler<C, labelmap, vector_eval>;

    using compiled_blocks = typelist::map<compile_block, blocks>;

    using memory = Memory<reg_types, reg_names, pc>;

    static constexpr SORT final_sort_method =
        is_straightline ? INTROSORT : sort_method;
    using sorter = select_sorter<final_sort_method>::template type<K, memory>;

    using memory_facade = MemoryFacade<K, std::vector, std::allocator, sorter>;
    using stream_facade = StreamFacade<K, std::vector, std::allocator, sorter>;

    class single_block_evaluator : public memory_facade
    {
        static constexpr typelist::head<compiled_blocks> block{};

      public:
        using program = K;
        using memory_facade::memory_facade;

        template <bool zip_outputs = false, typename... Args>
        auto
        operator()(Args&&... args) noexcept
        {
            memory_facade::set_inputs(std::forward<Args>(args)...);
            memory_facade::visit(block);
            if constexpr(zip_outputs)
                return memory_facade::get_output_zipped();
            else
                return memory_facade::get_outputs();
        }
    };

    struct visitor
    {
        static constexpr typename typelist::to<compiled_blocks, std::tuple>
                              blocks{};
        static constexpr auto halt_pos = K::halt_pos;

        void
        operator()(memory& mem) const noexcept
        {
            std::ranges::for_each(
                ranges::views::filter(mem,
                                      [](auto row) constexpr noexcept
                                      { return row.pc() != halt_pos; }) |
                    ranges::views::chunk_by(
                        [](auto a, auto b) constexpr noexcept
                        { return a.pc() == b.pc(); }),
                [](auto grp) constexpr noexcept
                {
                    visit_at(
                        ranges::front(grp).pc(),
                        [grp](auto block) constexpr noexcept { block(grp); },
                        blocks,
                        sink);
                });
        }
    };

    class evaluator : public memory_facade
    {
#if 0
        void
        print() const noexcept
        {
            auto columns = typelist::maybe_collect<std::tuple>(
                vars{},
                [&]<typename Var>() constexpr noexcept
                {
                    return memory_facade::visit(
                        [](memory& mem) noexcept
                        { return std::views::all(mem.template get<Var>()); });
                });

            typelist::for_each(vars{},
                               []<typename Var>()
                               {
                                   using name       = varname<Var>;
                                   constexpr auto l = intlist::length<name>;
                                   constexpr auto a = intlist::array<name>;
                                   constexpr std::string_view s(a, l);
                                   fmt::print("{:>10}", s);
                               });
            putchar('\n');
            for(fsize_t i = 0; i < memory_facade::size(); ++i)
            {
                loom::for_each(columns,
                                [i](const auto& c)
                                { fmt::print("{:>10}", c[i]); });
                putchar('\n');
            }
        }
#endif

      public:
        using program = K;
        using memory_facade::memory_facade;

        template <bool zip_outputs = false, typename... Args>
        auto
        operator()(Args&&... args) noexcept
        {
            memory_facade::set_inputs(std::forward<Args>(args)...);

            while(!memory_facade::done())
            {
                memory_facade::visit(visitor{});
                memory_facade::sort();
            }

            if constexpr(zip_outputs)
                return memory_facade::get_output_zipped();
            else
                return memory_facade::get_outputs();
        }
    };

  public:
    using function =
        std::conditional_t<K::is_straightline, single_block_evaluator, evaluator>;

    class stream : public stream_facade
    {
        static_assert(!K::is_straightline);

      public:
        using program = K;
        using stream_facade::stream_facade;

        void
        operator()() noexcept
        {
            stream_facade::visit(visitor{});
        }
    };
};

template <Kernel K, SORT sort_method>
using function = basic_vector_compiler<K, sort_method>::function;

template <Kernel K, SORT sort_method>
    requires(!K::is_straightline)
using stream = basic_vector_compiler<K, sort_method>::stream;
} // namespace loom::vm::bve
