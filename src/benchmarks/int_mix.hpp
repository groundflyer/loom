// -*- C++ -*-
// int_mix.hpp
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

#include <vm/core.hpp>
#include <vm/macros.hpp>
#include <vm/operators.hpp>

#include <cmath>
#include <concepts>
#include <utility>

class int_mix_ref
{
    template <std::signed_integral T>
    static T
    mix1(const T a, const T b, const T c) noexcept
    {
        const T d = static_cast<T>(a * b) + c;
        const T e = std::abs(static_cast<T>(d - static_cast<T>(b * c)));
        const T f = std::max(e, d);
        const T g = std::min(e, f);
        return d == e ? g : f;
    }

    template <std::signed_integral T>
    static T
    mix2(const T a, const T b) noexcept
    {
        const T x = a + b;
        const T y = a - b;
        const T z = x * y;
        return z > static_cast<T>(0) ? x : y;
    }

  public:
    template <std::signed_integral T>
    T
    operator()(const T a, const T b, const T c) const noexcept
    {
        const T x1 = mix1(a, b, c);
        const T x2 = mix1(a, c, b);
        const T x3 = mix1(b, a, c);
        const T x4 = mix1(c, b, a);

        const T y1 = mix2(x1, x2);
        const T y2 = mix2(x3, x4);

        const T z1 = mix1(static_cast<T>(x1 + x3),
                          static_cast<T>(y1 - y2),
                          static_cast<T>(a * c));

        const T z2 = mix1(static_cast<T>(x2 + x4),
                          static_cast<T>(y2 - y1),
                          static_cast<T>(b * c));

        return y1 <= y2 ? static_cast<T>(z1 * z2) : static_cast<T>(z2 - z1);
    }
};

// clang-format off
TMACRO8(mix1, dst, a, b, c, d, e, f, g)
    TMUL_CS(d, a, b),
    TADD_CS(d, d, c),
    TMUL_CS(e, b, c),
    TSUB_CS(e, d, e),
    TABS_CS(e, e),
    TMAX_CS(f, e, d),
    TMIN_CS(g, e, f),
    TEQ_CS(e, d, e),
    TCMOV_CS(dst, e, g, f)
MACRO_END;

TMACRO7(mix2, dst, a, b, x, y, z, tmp0)
    TADD_CS(x, a, b),
    TSUB_CS(y, a, b),
    TMUL_CS(z, x, y),
    TGT_CS(tmp0, z, CS(0)),
    TCMOV_CS(dst, tmp0, x, y)
MACRO_END;

template <std::signed_integral T>
TKERNEL3(int_mix_k, a, b, c)
    INSERT_TMACRO(mix1, CS(x1), CS(a), CS(b), CS(c), CS(tmp0), CS(tmp1), CS(tmp2), CS(tmp3)),
    INSERT_TMACRO(mix1, CS(x2), CS(a), CS(c), CS(b), CS(tmp0), CS(tmp1), CS(tmp2), CS(tmp3)),
    INSERT_TMACRO(mix1, CS(x3), CS(b), CS(a), CS(c), CS(tmp0), CS(tmp1), CS(tmp2), CS(tmp3)),
    INSERT_TMACRO(mix1, CS(x4), CS(c), CS(b), CS(a), CS(tmp0), CS(tmp1), CS(tmp2), CS(tmp3)),

    INSERT_TMACRO(mix2, CS(y1), CS(x1), CS(x2), CS(tmp0), CS(tmp1), CS(tmp2), CS(tmp3)),
    INSERT_TMACRO(mix2, CS(y2), CS(x3), CS(x4), CS(tmp0), CS(tmp1), CS(tmp2), CS(tmp3)),

    TADD(tmp0, x1, x3),
    TSUB(tmp1, y1, y2),
    TMUL(tmp2, a, c),
    INSERT_TMACRO(mix1, CS(z1), CS(tmp0), CS(tmp1), CS(tmp2), CS(tmp3), CS(tmp4), CS(tmp5), CS(tmp6)),

    TADD(tmp0, x2, x4),
    TSUB(tmp1, y2, y1),
    TMUL(tmp2, b, c),
    INSERT_TMACRO(mix1, CS(z2), CS(tmp0), CS(tmp1), CS(tmp2), CS(tmp3), CS(tmp4), CS(tmp5), CS(tmp6)),

    TMUL(tmp0, z1, z2),
    TSUB(tmp1, z2, z1),
    TLE(tmp2, y1, y2),
    TCMOV(a, tmp2, tmp0, tmp1)
TKERNEL_END1(a);
