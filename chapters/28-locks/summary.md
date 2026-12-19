# OSTEP 第 28 章：Locks（锁）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/threads-locks.pdf) · [内核编程复习](kernel.md) · [WSL 实测](lab.md) · [下载交互实验](simulator.html)

> 复习时先解释普通读写为什么会让两个线程同时进入临界区，再比较等待者自旋、让出 CPU 和睡眠三种行为。下文的原子指令与队列锁用伪代码表示，真实 C 实现还要保证内存顺序。

这一章是操作系统并发（Concurrency）部分的核心章节。前面学习了线程的创建、`pthread_create()`、`pthread_join()` 和共享变量，这一章将进一步解决多个线程同时访问共享资源时产生的竞争问题。

本章的核心问题是：

**如何利用硬件提供的原子指令，以及操作系统提供的调度机制，实现一个正确、高效、公平的锁？**

不仅要学会使用锁，还要理解锁在底层是如何实现的。

## 28.1 Locks: The Basic Idea（锁的基本思想）

假设两个线程同时执行：

```c
counter = counter + 1;
```

这行 C 代码看起来是一个操作，但在机器指令层面，可以分解为：

```asm
load counter, register
add 1, register
store register, counter
```

假设 `counter = 0`，两个线程交替执行：

| 执行步骤 | Thread A | Thread B | counter |
| --- | --- | --- | --- |
| 1 | 读取 0 |  | 0 |
| 2 | 加 1 |  | 0 |
| 3 |  | 读取 0 | 0 |
| 4 |  | 加 1 | 0 |
| 5 |  | 写入 1 | 1 |
| 6 | 写入 1 |  | 1 |

预期结果是 2，实际结果却是 1。

这是丢失更新的一种可能时序。C 中非原子共享变量的无同步并发读写会产生数据竞争，行为未定义。

解决方法：

```c
lock(&mutex);
counter = counter + 1;
unlock(&mutex);
```

![临界区互斥](images/fig-1.svg)

使用同一把锁的线程不能同时进入受保护的临界区。

几个重要概念：

| 术语 | 含义 |
| --- | --- |
| Lock | 锁 |
| Critical Section | 临界区 |
| Mutual Exclusion | 互斥 |
| Atomicity | 原子性 |
| Lock Owner | 锁的持有者 |
| Contention | 锁竞争 |

注意：加锁并不意味着线程不会被操作系统中断，而是即使被中断，其他遵守同一锁协议的线程也无法进入临界区。

## 28.2 Pthread Locks（POSIX 线程锁）

在 C 语言中，我们通常使用 `pthread_mutex_t`。

下面是一个完整的可运行实验：

```c
#include <stdio.h>
#include <pthread.h>

int counter = 0;

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
    for (int i = 0; i < 1000000; i++) {
        pthread_mutex_lock(&lock);

        counter++;

        pthread_mutex_unlock(&lock);
    }

    return NULL;
}

int main(void) {
    pthread_t p1, p2;

    pthread_create(&p1, NULL, worker, NULL);
    pthread_create(&p2, NULL, worker, NULL);

    pthread_join(p1, NULL);
    pthread_join(p2, NULL);

    printf("counter = %d\n", counter);

    pthread_mutex_destroy(&lock);

    return 0;
}
```

编译运行：

```bash
gcc -O2 -Wall -pthread mutex.c -o mutex
./mutex
```

输出：

```text
counter = 2000000
```

这里有两个不同的同步机制：

| 函数 | 作用 |
| --- | --- |
| pthread_join() | 等待指定线程结束 |
| pthread_mutex_lock() | 获取互斥锁 |
| pthread_mutex_unlock() | 释放互斥锁 |
| pthread_mutex_destroy() | 销毁互斥锁 |

`pthread_join()` 不能代替 `pthread_mutex_lock()`，因为它不会阻止两个 worker 同时修改 `counter`。

### Coarse-grained vs. Fine-grained Locking

**Coarse-grained Lock**

一把锁保护多个数据结构，实现简单，并发度较低。

**Fine-grained Lock**

不同数据使用不同的锁，提高并发度，但管理更复杂。

## 28.3–28.4 Building and Evaluating Locks（实现与评价锁）

如何判断一把锁设计得好不好？

| 评价指标 | 核心问题 |
| --- | --- |
| Correctness | 能否保证互斥？ |
| Fairness | 每个线程是否都有机会获得锁？ |
| Performance | 获取和释放锁的开销有多大？ |

Performance 还需要区分无竞争、单核竞争和多核竞争的情况。

## 28.5 Controlling Interrupts（控制中断）

早期单处理器系统可以通过关闭中断来实现互斥。

```c
void lock() {
    DisableInterrupts();
}

void unlock() {
    EnableInterrupts();
}
```

关闭中断后，在不主动阻塞或让出 CPU 的情况下，当前线程可以避免被时钟中断抢占。

但这种方法有明显缺陷：

- 用户程序不能随意执行关闭中断这种特权操作。
- 可能导致操作系统无法及时处理硬件事件。
- 在多核系统上，关闭当前 CPU 的中断不会阻止其他 CPU 执行线程。

因此，它不能作为通用的用户态锁实现，但在内核中仍有特定用途。

## 28.6 A Failed Attempt: Just Using Loads/Stores

### 为什么不能直接用一个 int 实现锁？

假设我们自己定义：

```c
typedef struct {
    int flag;
} lock_t;
```

其中 `flag = 0` 表示未上锁，`flag = 1` 表示已上锁。

尝试实现：

```c
void lock(lock_t *l) {
    while (l->flag == 1)
        ;

    l->flag = 1;
}

void unlock(lock_t *l) {
    l->flag = 0;
}
```

看起来合理，但实际上是错误的。

| Thread A | Thread B | flag |
| --- | --- | --- |
| 检查 flag，发现为 0 |  | 0 |
| 被抢占 |  | 0 |
|  | 检查 flag，发现为 0 | 0 |
|  | 设置 flag = 1 | 1 |
|  | 进入临界区 | 1 |
| 恢复执行，设置 flag = 1 |  | 1 |
| 进入临界区 |  | 1 |

两个线程同时获得了锁。

根本原因是检查和设置是两个独立操作。即使将 `flag` 声明为 `volatile int`，也无法解决这个问题。

**我们需要把检查与修改合并成一个原子操作。**

## 28.7 Test-And-Set（测试并设置）

Test-And-Set，简称 TAS，是一种硬件支持的原子操作。

其语义可以用以下伪代码表示：

```c
int TestAndSet(int *ptr, int new_value) {
    int old = *ptr;
    *ptr = new_value;
    return old;
}
```

注意：这段普通 C 代码本身不是原子的，它只是描述硬件指令的行为。

TAS 做三件事情：读取旧值、写入新值、返回旧值。整个内存读改写操作不可被其他竞争访问拆开。

使用 TAS 实现锁：

```c
void lock(lock_t *l) {
    while (TestAndSet(&l->flag, 1) == 1)
        ;
}
```

### Test-And-Set 交互模拟

[打开 TAS 实验](simulator.html#tas)，依次让 A、B 尝试。A 读到旧值 0 后持锁，B 读到 1 后自旋。A 释放后，B 必须再试才能获得锁。

这种锁被称为 Spin Lock（自旋锁），因为等待的线程会不断循环尝试获取锁。

## 28.8 Evaluating Spin Locks（评价自旋锁）

| 指标 | TAS Spin Lock |
| --- | --- |
| Mutual Exclusion | 可以保证 |
| Fairness | 无保证 |
| Starvation | 可能发生 |
| 单核性能 | 通常较差 |
| 多核、短临界区 | 可能较好 |

### 单核与多核的自旋区别

单核上，如果持锁线程被抢占，等待者自旋期间持锁者无法运行，必须等调度器再次分配 CPU。

在多核系统中，持锁线程和等待线程可以同时运行。因此，如果临界区非常短，自旋可能比线程休眠和唤醒更加高效。

## 28.9 Compare-And-Swap（比较并交换）

**先看返回值。** 本节伪代码返回操作前的旧值。分享中的 `sete` 版本返回成功标志，两个版本的自旋条件正好相反。详见 [CAS 与 x86 内联汇编](cas.md)。

```c
int CompareAndSwap(int *ptr, int expected, int new_value) {
    int old = *ptr;

    if (old == expected)
        *ptr = new_value;

    return old;
}
```

同样，这是描述原子指令行为的伪代码。

CAS 有三个参数：

| 参数 | 含义 |
| --- | --- |
| ptr | 要操作的内存地址 |
| expected | 预期旧值 |
| new_value | 希望写入的新值 |

例如：

```c
int x = 10;

CompareAndSwap(&x, 10, 20);
```

执行成功，`x = 20`。

如果接下来执行：

```c
CompareAndSwap(&x, 10, 30);
```

执行失败，因为 `x` 已经不是 10，因此仍然是 20。

### CAS 原子操作模拟

[打开 CAS 实验](simulator.html#cas)，连续两次用 10 作为预期值，观察第二次为何失败。

使用 CAS 实现锁：

```c
void lock(lock_t *l) {
    while (CompareAndSwap(&l->flag, 0, 1) != 0)
        ;
}
```

CAS 与 TAS 的区别是，CAS 只有在当前值符合预期时才进行修改。

CAS 不仅可以用于实现锁，还可以用于 Lock-free Data Structures（无锁数据结构），对于低延迟并发系统尤其重要。

## 28.10 Load-Linked and Store-Conditional

简称 LL/SC，是另一种实现原子更新的硬件机制。

主要包含两条指令：

| 指令 | 功能 |
| --- | --- |
| Load-Linked（LL） | 读取内存并建立硬件保留状态 |
| Store-Conditional（SC） | 在保留状态仍然有效时写入 |

使用 LL/SC 实现锁的伪代码：

```c
void lock(lock_t *l) {
    while (1) {
        while (LoadLinked(&l->flag) == 1)
            ;

        if (StoreConditional(&l->flag, 1))
            return;
    }
}
```

假设两个线程同时尝试获得锁：

| 步骤 | Thread A | Thread B | flag |
| --- | --- | --- | --- |
| 1 | LL，读取 0 |  | 0 |
| 2 |  | LL，读取 0 | 0 |
| 3 | SC，写入成功 |  | 1 |
| 4 |  | SC，写入失败 | 1 |

虽然两个线程都读取到了 0，但只有一个线程能够成功写入。

LL/SC 常见于 ARM、MIPS、RISC-V 等架构。

需要注意，真实硬件的 SC 也可能因为其他导致保留状态失效的原因而失败，因此通常需要循环重试。

## 28.11 Fetch-And-Add（获取并增加）

简称 FAA。

```c
int FetchAndAdd(int *ptr) {
    int old = *ptr;
    *ptr = old + 1;
    return old;
}
```

这也是原子操作的语义描述。

例如，假设 `x = 0`，三个线程分别执行 `FetchAndAdd(&x)`，它们将分别获得 0、1、2，最终 `x = 3`。

利用这个特性，我们可以实现一种更加公平的锁。

### Ticket Lock（排队锁）

```c
typedef struct {
    int ticket;
    int turn;
} lock_t;
```

两个变量的含义：

- ticket：下一个可以分配的号码。
- turn：当前正在服务的号码。

算法伪代码：

```c
void lock(lock_t *l) {
    int myturn = FetchAndAdd(&l->ticket);

    while (l->turn != myturn)
        ;
}

void unlock(lock_t *l) {
    l->turn++;
}
```

类似于银行排队取号。

[打开 Ticket Lock 实验](simulator.html#ticket)，让三个线程依次取号，再逐个释放。比较下一张票号和正在服务的票号。

Ticket Lock 保证按照取号顺序获得锁。在持锁线程最终释放锁、等待线程能够被调度的前提下，可以避免饥饿。

但是，它仍然是一种自旋锁。

注意，这里的 Ticket Lock 和之前 CPU Scheduling 章节中的 Lottery Scheduling 完全不同。前者按照号码顺序获得锁，后者通过随机抽签分配 CPU 时间。

## 28.12 Too Much Spinning: What Now?

自旋锁解决了互斥问题，但没有解决 CPU 浪费问题。

假设有 100 个线程竞争同一把锁，其中一个线程持有锁后被抢占，其他 99 个线程可能不断空转。

因此，需要操作系统介入。

到这里，本章的研究重点从 **Hardware Support（硬件支持）** 转向 **OS Support（操作系统支持）**。

## 28.13 Just Yield（主动让出 CPU）

之前学习 CPU Scheduling 时已经接触过 `yield()`。

在 Linux 中可以使用：

```c
#include <sched.h>

sched_yield();
```

将自旋锁修改为：

```c
void lock(lock_t *l) {
    while (TestAndSet(&l->flag, 1) == 1)
        sched_yield();
}
```

获取失败后，不再一直占用 CPU，而是主动让出 CPU。

但 `yield()` 不等于 sleep。

![线程状态变化](images/fig-2.svg)

| 操作 | 状态变化 |
| --- | --- |
| Spin | Running，继续占用 CPU |
| Yield | Running → Ready（让出 CPU，仍可被调度） |
| Sleep / Park | Running → Blocked |
| Wakeup / Unpark | Blocked → Ready |

Yield 仍然会产生调度开销，而且不能保证公平性。

## 28.14 Using Queues: Sleeping Instead of Spinning

更好的解决方法是让获取锁失败的线程进入等待队列，并休眠。

教材使用 Solaris 的三个接口说明这一机制：

| 接口 | 作用 |
| --- | --- |
| park() | 让当前线程休眠 |
| unpark(tid) | 唤醒指定线程 |
| setpark() | 提前声明即将休眠，防止丢失唤醒 |

### 锁的数据结构

```c
typedef struct {
    int flag;
    int guard;
    queue_t *q;
} lock_t;
```

这里出现了两个锁相关变量。

| 成员 | 作用 |
| --- | --- |
| flag | 保护用户的临界区 |
| guard | 保护锁自身的内部状态 |
| q | 保存等待获得锁的线程 |

为什么需要 `guard`？

因为锁本身也是共享数据结构，多个线程同时修改等待队列也会发生 Race Condition。

### 获取锁的流程

```c
void lock(lock_t *m) {
    acquire_guard(m);

    if (m->flag == 0) {
        m->flag = 1;
        release_guard(m);
    } else {
        queue_add(m->q, gettid());
        setpark();
        release_guard(m);
        park();
    }
}
```

### 释放锁的流程

```c
void unlock(lock_t *m) {
    acquire_guard(m);

    if (queue_empty(m->q)) {
        m->flag = 0;
    } else {
        unpark(queue_remove(m->q));
    }

    release_guard(m);
}
```

以上是根据教材机制简化的伪代码。

特别注意，当等待队列不为空时，`unlock()` 不会将 `flag` 设置为 0，而是直接将锁的所有权交给被唤醒的线程，避免其他线程插队。

### Lost Wakeup（丢失唤醒）

假设没有 `setpark()`，可能出现如下情况：

| Thread A（持锁） | Thread B（等待） |
| --- | --- |
|  | 加入等待队列 |
|  | 准备调用 park()，但被抢占 |
| 释放锁 |  |
| 调用 unpark(B) |  |
|  | 恢复运行 |
|  | 调用 park() |
|  | 可能永久休眠 |

`setpark()` 用于解决这种休眠与唤醒之间的竞争。

### Priority Inversion（优先级反转）

假设三个线程：

| 线程 | 优先级 |
| --- | --- |
| H | High |
| M | Medium |
| L | Low |

L 持有 H 所需要的锁，H 因此阻塞。但 M 的优先级比 L 高，可以持续抢占 L。

最终，高优先级线程 H 反而被中优先级线程 M 间接阻塞。

解决方法之一是 Priority Inheritance（优先级继承）：临时提高 L 的优先级，使其尽快完成临界区并释放锁。

## 28.15 Different OS, Different Support

### Linux Futex

Futex 的全称是 **Fast Userspace Mutex**。

这是 Linux 并发编程中非常重要的机制。

其核心思想是：

无竞争时尽量在用户态完成加锁与解锁；出现竞争、需要休眠或唤醒时，再进入内核态。

教材中的简化接口：

```c
futex_wait(address, expected);
futex_wake(address);
```

| 接口 | 作用 |
| --- | --- |
| futex_wait() | 检查指定内存值，满足条件时阻塞 |
| futex_wake() | 唤醒等待该地址的线程 |

`futex_wait()` 将检查内存值和进入等待状态协调为原子操作，从而解决典型的丢失唤醒问题。

![Futex 快速路径与等待路径](images/fig-3.svg)

普通 Linux mutex 的简化 fast path / slow path 模型。

这也解释了为什么 `pthread_mutex_lock()` 并不一定触发 System Call。

它本身是 Library Call，内部可能通过硬件原子指令直接完成操作，也可能调用 Linux 的 `futex` 系统调用。

## 28.16 Two-Phase Locks（两阶段锁）

两阶段锁结合了自旋和休眠。

```c
// Pseudocode

void lock(lock_t *l) {
    for (int i = 0; i < MAX_SPINS; i++) {
        if (try_lock(l))
            return;
    }

    sleep_until_lock_acquired(l);
}
```

第一阶段：短暂自旋，尝试获得锁。

第二阶段：如果仍然无法获得锁，则休眠等待。

这样既能避免短时间等待所产生的上下文切换开销，也能避免长时间自旋浪费 CPU。

## 28.17 Summary（本章总结）

教材通过逐步改进锁的实现，将硬件原子操作与操作系统调度机制联系起来。

四种硬件原子操作需要重点掌握：

| 原子操作 | 读取 | 修改 | 修改条件 |
| --- | --- | --- | --- |
| TAS | 旧值 | 新值 | 无条件 |
| CAS | 旧值 | 新值 | 等于 expected |
| LL/SC | 旧值 | 新值 | 保留状态有效 |
| FAA | 旧值 | 旧值 + 增量 | 无条件 |

### 

## Homework（动手实验）

[补充实验源码与实测记录](lab.md)

### 实验一：自己实现 Spin Lock

你可以在 WSL 中使用 C11 的 `stdatomic.h` 实现真正的原子操作，而不是直接使用教材中的伪代码。

```c
#include <stdio.h>
#include <pthread.h>
#include <stdatomic.h>

atomic_int flag = 0;

int counter = 0;

void lock(void) {
    while (atomic_exchange(&flag, 1) == 1)
        ;
}

void unlock(void) {
    atomic_store(&flag, 0);
}

void *worker(void *arg) {
    for (int i = 0; i < 1000000; i++) {
        lock();
        counter++;
        unlock();
    }

    return NULL;
}

int main(void) {
    pthread_t p1, p2;

    pthread_create(&p1, NULL, worker, NULL);
    pthread_create(&p2, NULL, worker, NULL);

    pthread_join(p1, NULL);
    pthread_join(p2, NULL);

    printf("counter = %d\n", counter);

    return 0;
}
```

编译：

```bash
gcc -std=c11 -O2 -Wall -pthread spin.c -o spin
./spin
```

预期输出：

```text
counter = 2000000
```

这里的 `atomic_exchange()` 就对应教材中的 Test-And-Set。

### 实验二：比较不同锁的性能

分别实现四个版本：

| 版本 | 实现方式 |
| --- | --- |
| A | 不加锁 |
| B | pthread_mutex_lock() |
| C | atomic_exchange() 自旋锁 |
| D | 自旋锁 + sched_yield() |

按 [实验页](lab.md) 编译四个版本。以下以自旋锁为例。

```bash
time ./spin
```

限制程序只能使用一个逻辑 CPU：

```bash
taskset -c 0 ./spin
```

允许使用两个逻辑 CPU：

```bash
taskset -c 0,1 ./spin
```

观察 `real`、`user`、`sys` 时间以及最终的 counter 数值。实际性能取决于硬件、调度器和锁竞争程度，不一定存在固定的快慢顺序。

上述实验是为理解本章设计的补充实验，并非官方 Homework 的逐题翻译；代码尚未在你的 WSL 环境中实际运行。

## 并发与低延迟编程复习

这一章值得认真学习，尤其是以下内容：

| 知识点 | 学习优先级 |
| --- | --- |
| Race Condition | ★★★★★ |
| Mutex | ★★★★★ |
| Spin Lock | ★★★★★ |
| CAS | ★★★★★ |
| Atomic Operations | ★★★★★ |
| Futex | ★★★★★ |
| Ticket Lock | ★★★★ |
| Priority Inversion | ★★★★ |
| LL/SC | ★★★ |

对于你未来希望从事的 HFT Quant Developer 方向，CAS、原子操作、自旋锁、缓存一致性、内存序以及无锁数据结构都是非常有价值的底层知识。

你前面学习的 CPU Scheduling、Context Switch、User Mode / Kernel Mode，以及现在的 Thread API，在这一章实际上已经串联起来了。

**本章最重要的思想：锁不是一个简单的变量，而是由硬件原子操作、内存同步机制和操作系统调度共同实现的同步机制。**
