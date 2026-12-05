// -*- C++ -*-
// threefry.cpp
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

#include "bm.hpp"
#include "utils.hpp"

#include <common/random.hpp>
#include <common/timer.hpp>
#include <tests/generators.hpp>
#include <vm/lib/random.hpp>
#include <vm/simd.hpp>

#include <algorithm>

using namespace loom;

constexpr std::uint32_t k0 = 0xdead;
constexpr std::uint32_t k1 = 0xbeef;
// constexpr std::uint32_t k2 = 0x1bd11bda ^ k0 ^ k1; // 0x1bd17b98
constexpr std::uint32_t ctr_inc = 39916801;

// clang-format off

template <std::same_as<std::uint32_t> T>
TKERNEL2(threefry_k, c0, c1)
    TMOV(u0, c0),
    TMOV(u1, c1),
    INSERT_MACRO(vm::threefry2x32r32, CS(u0), CS(u1), CS(0xdead), CS(0xbeef), CS(0x1bd17b98), CS(tmp0), CS(tmp1)),
    INSERT_MACRO(vm::bump_ctr, CS(c0), CS(c1), CS(39916801), CS(tmp0), CS(tmp1), CS(tmp2))
TKERNEL_END4(u0, u1, c0, c1);

// clang-format on

struct Ref
{
    template <std::same_as<std::uint32_t> T>
    std::tuple<T, T, T, T>
    operator()(const T c0, const T c1) const noexcept
    {
        std::array<T, 2> c{c0, c1};

        const auto [u0, u1]   = threefry2x32r32<k0, k1>(c);
        const auto [rc0, rc1] = bump_ctr(c, ctr_inc);

        return {u0, u1, rc0, rc1};
    }
};

template <std::same_as<std::uint32_t> T>
struct GM_I2
{
    auto
    operator()(loom::RandomState& rs) const noexcept
    {
        return [g_i = GMIntRange<T, 0, 100000>{}(rs)]() mutable noexcept
        { return std::tuple{g_i(), g_i()}; };
    }
};

int
main(int argc, char* argv[])
{
    const auto parse_results =
        argparse::parse(make_opts(sample_size_opt<def_sample_size * 10>),
                        {argc, argv});
    Logger            logger      = get_logger(parse_results);
    const std::size_t sample_size = get_sample_size(logger, parse_results);
    const std::size_t num_runs    = get_num_runs(logger, parse_results);
    std::FILE*        file        = get_file(logger, parse_results);
    RandomState       rs{parse_results.template get_opt<'S'>().value()};

    log_info(logger, num_runs);

    print_results(
        StandardBenchmarkSuite<threefry_k, GM_I2, Ref>{}.template
        operator()<std::uint32_t>(sample_size, rs, logger, file, num_runs));

    return 0;
}
