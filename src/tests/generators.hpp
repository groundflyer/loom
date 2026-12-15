// -*- C++ -*-
// programs_generators.hpp
//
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

#include <common/math.hpp>
#include <common/random.hpp>
#include <common/test.hpp>

#include <concepts>
#include <utility>

template <std::integral T, T min, T max>
struct GMIntRange
{
    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return rs.make_gen<T>(min, max);
    }
};

template <std::floating_point T>
struct GMCanon
{
    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return rs.make_gen<T>();
    }
};

template <std::floating_point T>
struct GMFloat
{
    static constexpr T l = -1e6;
    static constexpr T h = 1e6;

    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return rs.make_gen<T>(l, h);
    }
};

template <std::floating_point T>
struct GMFloatPositive
{
    static constexpr T l = 1e-6;
    static constexpr T h = 1e6;

    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return rs.make_gen<T>(l, h);
    }
};

template <std::floating_point T>
struct GMTrig
{
    static constexpr T l = -loom::Pi<T>;
    static constexpr T r = loom::Pi<T>;

    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return rs.make_gen<T>(l, r);
    }
};

template <std::integral T>
using GM_2_10 = GMIntRange<T, 2, 10>;

template <std::unsigned_integral T>
using GM_FAC = GMIntRange<T, 0, sizeof(T) == 8 ? 20 : 12>;

template <std::integral T>
using GM_Incr = GMIntRange<T,
                           std::numeric_limits<T>::lowest(),
                           std::numeric_limits<T>::max() - 1>;

template <std::unsigned_integral T>
using GM_0U = GMIntRange<T, 0, static_cast<T>(-1)>;

template <std::unsigned_integral T>
using GM_U3 = GMIntRange<T, 0, 3>;

template <std::unsigned_integral T>
using GM_FIB = GMIntRange<T, 0, 80>;

template <std::floating_point T>
inline constexpr GMCanon<T> gm_canon{};

template <std::floating_point T>
inline constexpr GMFloat<T> gm_float{};

template <std::integral T>
inline constexpr GM_2_10<T> gm_2_10{};

template <std::unsigned_integral T>
inline constexpr GM_FAC<T> gm_fac{};

template <std::unsigned_integral T>
inline constexpr GM_0U<T> gm_0u{};

template <std::unsigned_integral T>
inline constexpr GM_U3<T> gm_u3{};

template <std::integral T>
inline constexpr GMIntRange<T,
                            std::numeric_limits<T>::lowest(),
                            std::numeric_limits<T>::max()>
    gm_int_full{};

template <std::floating_point T>
struct GM_J4
{
    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return [g_u3    = gm_u3<loom::uint_of_size_t<sizeof(T)>>(rs),
                g_canon = gm_canon<T>(rs)]() mutable noexcept
        { return std::pair{g_u3(), g_canon()}; };
    }
};

template <std::integral T>
struct GM_Bool
{
    using U = loom::uint_of_size_t<sizeof(T)>;

    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return rs.make_gen<bool>(0.5);
    }
};

template <std::integral T>
struct GM_Bool_Bin
{
    using U = loom::uint_of_size_t<sizeof(T)>;

    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return [g = rs.make_gen<bool>(0.5)]() mutable noexcept
        { return std::tuple{g(), g()}; };
    }
};

template <std::integral T>
struct GM_Bit_Bin
{
    using U = loom::uint_of_size_t<sizeof(T)>;

    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return [g_0u = gm_0u<U>(rs)]() mutable noexcept
        { return std::tuple{g_0u(), g_0u()}; };
    }
};

template <std::unsigned_integral T>
struct GM_Shift
{
    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return [g = gm_2_10<T>(rs)]() mutable noexcept
        { return std::tuple{g(), g()}; };
    }
};

template <std::floating_point T>
struct GM_F2
{
    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return [g_f = gm_float<T>(rs)]() mutable noexcept
        { return std::pair{g_f(), g_f()}; };
    }
};

template <std::floating_point T>
struct GM_F3
{
    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return [g = gm_float<T>(rs)]() mutable noexcept
        { return std::tuple{g(), g(), g()}; };
    }
};

template <std::integral T>
struct GM_I3
{
    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return [g = gm_int_full<T>(rs)]() mutable noexcept
        { return std::tuple{g(), g(), g()}; };
    }
};
