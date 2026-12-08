# Loom

**A proof-of-concept virtual machine for SPMD execution.**

## Overview

Loom is an experimental software framework exploring an alternative execution model
for data-parallel SPMD programs.
It uses dynamic thread regrouping and unordered scheduling to improve performance
on workloads with highly irregular control flow.

!!! example "Single Program Multiple Data"
    [SPMD](https://en.wikipedia.org/wiki/Single_program,_multiple_data) is quite a general term.
    Shaders and GPGPU compute kernels are canonical examples of SPMD programs.
    The project focuses on such kernels.

The main idea is simple: instead of keeping threads in their original order and relying on conventional SIMD/SIMT reconvergence,
we can sacrifice that ordering and dynamically regroup threads based on where they are in the program.
This allows threads following the same execution path to work together, potentially reducing the impact of control-flow divergence.

The project builds a virtual machine to explore this idea, develop the underlying execution and programming models,
and experiment with different scheduling strategies.

The main goal is to find out whether this approach can actually be efficient on contemporary hardware,
and whether it can offer an alternative to conventional ways of handling control-flow divergence.

## The problem of control-flow divergence

SIMD/SIMT architectures are particularly effective at compute-heavy, data-parallel workloads.
Their execution model groups multiple threads into a *warp* and executes the same instruction across all threads in the group.

!!! question "Warps or wavefronts"
    NVIDIA uses the term *warp*, while AMD uses *wavefront* to describe these groups of threads.

This approach works well when threads follow similar execution paths.
However, real-world workloads are not always that predictable.
Data-dependent branches can send threads in the same warp down different execution paths, significantly reducing execution efficiency.

!!! info "Control-flow divergence"
    Control-flow divergence occurs when threads within a warp take different execution paths due to data-dependent branches.
    The hardware handles this by executing each path separately, using different thread masks to enable only the threads that follow that path.
    Threads that are not active during a given execution step leave their processing lanes idle, reducing effective hardware utilization.

The impact becomes especially noticeable in workloads with highly irregular control flow,
where threads frequently diverge and follow different paths.
Conventional reconvergence mechanisms help manage this problem, but they cannot always prevent substantial lane underutilization.

This raises an interesting question:
**what if we stopped trying to keep threads in their original groups and instead regrouped them dynamically based on their current execution paths?**
[Read further.](arch/overview.md)

## Benchmarks

There are just a few benchmarks available. See [Getting Started](getting-started.md) on how to run them and [Benchmark Results](bm-results.md)
to compare the results across different hardware.

## Demo

The project comes with an interactive path-tracing demo showing execution of the same path-tracing kernel with different VM backends.
Executing the  kernel on the hybrid VM backend makes the path tracer inherently wavefront.

<video controls width="100%">
  <source src="assets/video/predicated-vs-hybrid.mp4" type="video/mp4">
  Your browser does not support video playback.
</video>

## Status

The project started as a virtual machine embedded in C++, mainly because this seemed to be the quickest way to put the concept to the test.
The prototype produced some promising results,
but its current design has reached several limitations that make further development increasingly difficult.

`Kernel development complexity`

:   The only way to write kernels is currently through assembly. Even relatively simple programs become cumbersome to write and maintain this way.
    The project provides libraries for running kernels and inspecting their execution state,
    but these help with debugging rather than the actual development process.

`C++ as the host language`

:   The situation is further complicated by the fact that the VM is embedded in C++.
    Kernels are effectively compiled together with the host code, relying heavily on C++ templates and metaprogramming.
    This makes the development experience rather unpleasant, especially when things go wrong.
    If you've ever seen the error messages produced by C++ compilers for deeply nested template instantiations, you probably know what I mean.

`Compilation memory consumption`

:   Deep template instantiation chains also come at a significant cost in compilation resources.
    Memory consumption grows rapidly with kernel complexity.
    For example, compiling the Path Tracer V2 kernel requires around 30 GB of RAM.
    This makes experimentation and development increasingly impractical.

`Performance scaling`

:   Despite extensive optimizations and vectorization, performance degrades significantly as control flow becomes more complex.
    The VM's execution model is implemented on top of C++, so its performance is inevitably affected by the limitations and overhead of
    the host language and runtime environment. Calling conventions are among the suspected bottlenecks.

These limitations  make the current implementation a poor foundation for further experimentation.
The project is therefore on hold while a more suitable implementation approach is being considered.

## Documentation

- [Getting Started](getting-started.md) -- Instructions how to build and benchmark.
- [Architecture Overview](arch/overview.md) -- Abstract machine, execution model and scheduling.
- [Article](arch/article.md) -- Academic approach to explain the concept.
- [API Reference](api.md) -- Generated C++ API documentation.
