## Introduction

Let me briefly remind you what this project is about:
we're executing [SPMD](https://en.wikipedia.org/wiki/Single_program,_multiple_data) kernels in a somewhat unconventional way.

The core idea is simple: instead of executing threads in groups defined by the programming model or hardware,
we dynamically sort them by their current [program counter](https://en.wikipedia.org/wiki/Program_counter) and regroup them at runtime.
Threads at the same execution point can then execute together.

This sounds simple enough, but taking this approach has a few interesting implications:

1. **We need a sufficiently large pool of threads.**
To form useful execution groups, we need enough kernel instances in flight, especially when control flow is highly irregular.

2. **We need a fixed-size program state.**
Keeping a fixed number of instances makes it possible to efficiently sort, regroup, and process them in batches.

3. **We need efficient state movement.**
Regrouping threads means moving their execution state around.
And since we also want efficient memory access patterns
([memory coalescing](https://docs.nvidia.com/cuda/cuda-programming-guide/02-basics/writing-cuda-kernels.html#coalesced-global-memory-access)),
this movement shouldn't become a bottleneck.

4. **We cannot rely on execution order.**
Threads may be regrouped and executed in an order different from the one in which they were originally created.
This has consequences for how kernels interact with the outside world.

These requirements shape the architecture of the VM.
Let's start with the first problem: how do we represent a program so that it can be executed this way?

## Program Representation

Conventional SPMD frameworks (CUDA, OpenCL, ispc, etc.) generally expose thread identity as part of their programming model.
Kernel instances use their local thread indices to identify which elements of shared data structures they should read and modify.

This works well for conventional SPMD execution, but it doesn't fit our approach.
Since kernel instances can be freely regrouped and executed in an arbitrary order,
we don't want their identity or original ordering to dictate how they access data.

Instead, we make the data interface explicit: a kernel declares what it takes as input and what it returns as the result of its computation.
Data access is no longer implicitly tied to thread identity.

### Execution state

How do we represent the execution state of an individual kernel instance?

Our execution model is fairly low-level, so let's start with something familiar: assembly language and registers.

Each kernel instance has its own set of mutable, persistent virtual registers.
They hold the instance's execution state and retain their values across scheduling and regrouping operations.

### Control flow

For control flow, we'll borrow another familiar concept from conventional assembly: labels and jumps.

But let's go a little further than ordinary conditional jumps. We also support multi-way jumps,
allowing a single instruction to select between several possible destinations.

As we'll see later, this turns out to be particularly useful for our execution model.

One restriction worth mentioning is that we don't support indirect jumps.
The program's control-flow topology must be known at compile time, even though the actual execution path is determined at runtime.

### Types

Finally, we need type annotations for registers.
Throughout this document, we'll refer to a typed register (a register together with its type) as a *variable*.

### Example

Here is a small example implementing Fibonacci numbers:

```asm title="fibonacci"
%kernel fib n:u64
    le @u64 cmp n 1
    cmov @u64 c cmp n 1
    jmp cmp 0: work 1: HALT
work:
    mov @u64 p 0
    mov @u64 c 1
    mov @u64 i 2
loop:
    add @u64 t p c
    mov @u64 p c
    mov @u64 c t
    add @u64 i i 1
    le @u64 cmp i n
    jmp cmp 0: HALT 1: loop
%endkernel c:u64
```

The assembly programming covered in more detail in the [tutorial](guide/asm.md).

## Abstract Machine

Before we get to the abstract machine itself, let's agree on what we mean by a [program counter](https://en.wikipedia.org/wiki/Program_counter) (PC).

On conventional scalar processors, the PC points to the next instruction to execute.
However, since control flow is central to our execution model, it makes more sense to work at a slightly higher level of abstraction.
We consider a [basic block](https://en.wikipedia.org/wiki/Basic_block) to be the smallest control-flow unit of our program.
Consequently, our PC is actually a *basic block pointer*.

!!! question "Why basic blocks?"
    A basic block is a sequence of instructions with a single entry point and no branches except at its end.
    This gives us a convenient unit for tracking execution progress and grouping kernel instances.

    However, experiments show that basic blocks are still too small for efficient execution on contemporary hardware.
    We'll revisit this issue when discussing scheduling.

Another detail I didn't mention in the previous section: we have two special labels with rather obvious meanings:
*START* and *HALT*.

Now that we know how programs are represented, let's look at how they are executed and how input and output are handled.

A useful way to describe an execution model is through an [abstract machine](https://en.wikipedia.org/wiki/Abstract_machine).
An abstract machine defines the state of a computation and the rules governing its transitions,
without tying them to a particular hardware implementation.

Our machine is somewhat unusual compared to familiar sequential models, such as the Turing machine:
it is explicitly parallel and designed to execute multiple instances of a kernel concurrently.

In fact, the abstract machine has no sequential execution mode at all.
It operates on multiple instances in parallel and assumes an arbitrary number of processing elements (PEs).
In other words, its available parallelism is theoretically unlimited.
Of course, real hardware has finite resources, and practical implementations have to deal with those limitations.

!!! info "Processing element (PE)"
    A processing element is an abstraction for a resource capable of performing computation.
    The term is commonly used in parallel-computing literature to describe individual computational resources
    without committing to a particular hardware architecture.

    Depending on the implementation, a PE might correspond to a CPU core, a SIMD lane, or a GPU execution lane.
    These are not necessarily equivalent hardware units, but they can all serve as processing resources for our abstract machine.

    This distinction is particularly important for this project because we want the same execution model to
    work across scalar, SIMD, and GPU-oriented hardware.

### Basic algorithm

Let's start with a simplified case: the entire input task set fits into our thread pool,
and we have enough PEs to execute all kernel instances concurrently.

Each input task is assigned to a persistent kernel instance.
Every instance maintains its own execution state, including its registers and current PC.

Before execution begins, the thread pool is populated with kernel instances, one for each input task.
Every instance initialized to `START` state.
Once all instances have finished (reached `HALT`), their results are collected and returned as the output of the computation.
Between these two stages, the execution proceeds in a loop:

1. **Group.** All instances currently pointing to the same basic block form an execution group.
2. **Execute.** Each group executes the operation associated with its common PC. All instances in the group perform the same operation in parallel.
Depending on the operation, an instance may advance to another basic block, jump to a different one, or terminate.
4. **Sort.** Sort the instances by their updated PC.

We repeat this process until every kernel instance terminates.

Notice that execution within a group requires no predication: all its instances execute the same operation.
When control flow diverges, instances simply end up in different gangs and continue independently.
They may eventually converge again when they reach the same basic block.

### Bounded thread pool

So far, we've assumed that the entire input task set fits into the thread pool.
That's a rather convenient assumption, but not a particularly realistic one.

In practice, the number of input tasks can be much larger than the pool capacity.
We therefore need a way to feed new work into the machine as existing instances finish.

The solution is an *exchange* operation. Whenever kernel instances terminate, their slots become available for new tasks.
The exchange operation replaces terminated instances with pending input tasks, all in one operation.

In other words, it takes as many new tasks as there are available slots, or as many as remain in the input task set, whichever is smaller.

This allows the thread pool to stay populated while input tasks are being consumed, without waiting for all currently active instances to finish.

The execution algorithm itself doesn't change: we still group instances by PC, execute their groups, and sort them.
The only addition is that completed instances can be replaced with new work.

Here is a flowchart of the algorithm:

```mermaid
---
config:
  theme: redux
  layout: elk
---
flowchart TB
    Populate["Populate"] --> Group["Group"]
    Group --> Execute["Execute"]
    Execute --> Sort["Sort"]
    Sort --> Tasks{"Tasks available?"}
    Tasks -- Yes --> Exchange["Exchange"]
    Exchange --> Group
    Tasks -- No --> Complete{"All instances complete?"}
    Complete -- No --> Group
    Complete -- Yes --> Retrieve["Retrieve"]

    Populate@{ shape: rounded}
    Exchange@{ shape: rounded}
    Retrieve@{ shape: rounded}
    style Populate fill:#4dbd58
    style Group fill:#6aa9f7
    style Execute fill:#ffa966
    style Sort fill:#FFF9C4
    style Tasks fill:#cccccc
    style Exchange fill:#4dbd58
    style Complete fill:#cccccc
    style Retrieve fill:#4dbd58
```

To illustrate the process of thread pool state evolution, let's consider a kernel with unstructured control flow and three basic blocks:

| Kernel's CFG  | Thread pool state evolution |
|:-:|:-:|
| ![cfg](../assets/svg/cfg1.svg){width=400}  | ![transitions](../assets/svg/states.svg){width=400}  |

## Further Reading

- [Article](article.md)
- [Implementation](implementation.md)
- [Programming Tutorial](guide/asm.md)
