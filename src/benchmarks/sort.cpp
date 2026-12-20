// -*- C++ -*-
// sort.cpp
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

#include <tests/generators.hpp>
#include <tests/programs.hpp>
#include <tests/vm_test_suite_utils.hpp>
#include <vm/bve.hpp>
#include <vm/simd.hpp>

using namespace loom;
using namespace vm;

template <typename Sorter, typename T, unsigned num_blocks, unsigned num_vars>
    requires(sizeof(T) <= 8 && num_blocks < 63)
class SortBenchmark
{
    using index_t = uint_of_size_t<sizeof(T)>;

    static constexpr auto ti = TypeInfo<T>::chars;

  public:
    std::size_t  sample_size;
    RandomState& rs;

    std::string
    info() const noexcept
    {
        constexpr std::size_t nh = num_hist<Sorter>::value;
        if constexpr(nh)
            return fmt::format(
                "{};value_type:{};num_histograms:{};num_blocks:{};num_vars:{};"
                "sample_size:{}",
                sorter_name<Sorter>::chars,
                ti,
                nh,
                num_blocks,
                num_vars,
                sample_size);
        else
            return fmt::format("{};value_type:{};num_blocks:{};num_vars:{};"
                               "sample_size:{}",
                               sorter_name<Sorter>::chars,
                               ti,
                               num_blocks,
                               num_vars,
                               sample_size);
    }

    std::chrono::steady_clock::duration
    operator()() const noexcept
    {
        auto [_, pcgen] = make_pc_gen<index_t, num_blocks>(rs);

        Sorter sorter(sample_size);

        std::ranges::generate(sorter.mem().pc(), pcgen);

        ElapsedTimer<> timer;

        sorter.sort();

        return timer.elapsed();
    }
};

template <typename Params>
class SortBenchmarkSuite
{
    using type = typelist::head<Params>;

    static constexpr unsigned num_blocks = typelist::at<1, Params>::value;
    static constexpr unsigned num_vars   = typelist::at<2, Params>::value;

    template <unsigned I>
    using mk_var = Variable<type, intlist::cons<'r', i2s<I>>>;

    using vars      = intlist::map_t<mk_var, intlist::range<0u, num_vars>>;
    using K         = mock_kernel<num_blocks, vars>;
    using reg_names = K::reg_names;
    using reg_types = K::reg_types;
    using pc        = K::pc;
    using index_t   = K::index_t;

    using memory = bve::Memory<reg_types,
                               reg_names,
                               pc,
                               std::vector,
                               CacheLineAlignedAllocator>;

    template <unsigned H>
    using sb_bve_ct = SortBenchmark<bve::CountingSorter<K, memory, H>,
                                    type,
                                    num_blocks,
                                    num_vars>;

  public:
    template <typename... Args>
    auto
    operator()(unsigned     sample_size,
               RandomState& rs,
               Args&&... args) const noexcept
    {
        return run_benchmarks(std::forward<Args>(args)...,
                              sb_bve_ct<1>{sample_size, rs},
                              sb_bve_ct<4>{sample_size, rs},
                              sb_bve_ct<8>{sample_size, rs},
                              sb_bve_ct<16>{sample_size, rs},
                              SortBenchmark<simd::CountingSorter<K, memory>,
                                            type,
                                            num_blocks,
                                            num_vars>{sample_size, rs});
    }
};

template <typename T, unsigned nb, unsigned nv>
using mk_param = type_sequence<T,
                               std::integral_constant<unsigned, nb>,
                               std::integral_constant<unsigned, nv>>;

int
main(int argc, char* argv[])
{
    const auto parse_results =
        argparse::parse(make_opts(sample_size_opt<>), {argc, argv});
    Logger            logger      = get_logger(parse_results);
    const std::size_t sample_size = get_sample_size(logger, parse_results);
    const std::size_t num_runs    = get_num_runs(logger, parse_results);
    std::FILE*        file        = get_file(logger, parse_results);
    RandomState       rs{get_seed(logger, parse_results)};

    log_info(logger, num_runs);

    bm_suite_types(
        type_sequence<mk_param<float, 10, 10>,
                      mk_param<float, 10, 60>,
                      mk_param<float, 60, 10>,
                      mk_param<float, 60, 60>,
                      mk_param<float, 30, 30>,
                      mk_param<double, 10, 10>,
                      mk_param<double, 10, 60>,
                      mk_param<double, 60, 10>,
                      mk_param<double, 60, 60>,
                      mk_param<double, 30, 30>,
                      mk_param<std::int8_t, 10, 10>,
                      mk_param<std::int8_t, 10, 60>,
                      mk_param<std::int8_t, 60, 10>,
                      mk_param<std::int8_t, 60, 60>,
                      mk_param<std::int8_t, 30, 30>,
                      mk_param<std::int16_t, 10, 10>,
                      mk_param<std::int16_t, 10, 60>,
                      mk_param<std::int16_t, 60, 10>,
                      mk_param<std::int16_t, 60, 60>,
                      mk_param<std::int16_t, 30, 30>>{},
        []<typename P, typename... Args>(Args&&... args) noexcept
        { return SortBenchmarkSuite<P>{}(std::forward<Args>(args)...); },
        sample_size,
        rs,
        logger,
        file,
        num_runs);

    return 0;
}
