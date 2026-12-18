# OSTEP Chapter 10：Multiprocessor Scheduling（多处理器调度）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-sched-multi.pdf) · [上一章：比例份额调度](../09-proportional-share/summary.md) · [负载均衡实验](simulator.html)（下载 HTML 后用浏览器打开）

前面学习的 FIFO、SJF、STCF、Round Robin、MLFQ 和 Lottery Scheduling，主要讨论如何在单个 CPU 上调度多个进程。

这一章则讨论：**当计算机拥有多个 CPU 或 CPU Core 时，操作系统应该如何调度进程？**

核心问题包括：

- Cache Coherence（缓存一致性）
- Synchronization（同步）
- Cache Affinity（缓存亲和性）
- Single-Queue Scheduling（单队列调度）
- Multi-Queue Scheduling（多队列调度）
- Load Balancing（负载均衡）
- Process Migration（进程迁移）

这一章与 COMS 4118 HW4 的多处理器调度背景有较强的关联，比上一章 Lottery Scheduling 更值得重点学习。

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| Introduction | 多处理器调度问题 | 1–2 | ★★★★ |
| 10.1 Multiprocessor Architecture | 多处理器体系结构 | 2–4 | ★★★★★ |
| 10.2 Synchronization | 并发与锁 | 4–5 | ★★★★★ |
| 10.3 Cache Affinity | 缓存亲和性 | 5 | ★★★★★ |
| 10.4 Single-Queue Scheduling | 单队列调度 | 6–7 | ★★★★★ |
| 10.5 Multi-Queue Scheduling | 多队列调度 | 7–10 | ★★★★★ |
| 10.6 Linux Multiprocessor Schedulers | Linux 调度器 | 10 | ★★★★★ |
| 10.7 Summary | 章节总结 | 10 | ★★★ |
| Homework | 多处理器调度模拟实验 | 12–13 | ★★★★★ |

## 二、每个部分讲了什么？

### 10.1 Multiprocessor Architecture（多处理器体系结构）

首先理解 CPU、Cache 和 Memory 之间的关系。

~~~mermaid
flowchart TB
  A[CPU 0] --- C[私有 Cache 0]
  B[CPU 1] --- D[私有 Cache 1]
  C --- E[互连总线]
  D --- E
  E --- F[共享主内存]
~~~

每个 CPU 可以拥有自己的 Cache，但多个 CPU 可以访问同一块主内存。

Cache 能够提高性能，主要依赖两种局部性：

| 概念 | 含义 | 例子 |
|--------|--------|--------|
| Temporal Locality | 时间局部性 | 循环中反复访问变量 |
| Spatial Locality | 空间局部性 | 连续访问数组元素 |

例如：

```c
int sum = 0;

for (int i = 0; i < 1000; i++) {
    sum += arr[i];
}
```

`sum` 体现时间局部性，`arr[i]` 体现空间局部性。

**Cache Coherence（缓存一致性）**

假设 CPU 0 和 CPU 1 都访问变量 `x`，初始值为 10。

![缺少缓存一致性时两个 CPU 可能读到不同的值](images/coherence.svg)

假设没有缓存一致性机制，可能出现的数据冲突。

硬件需要保证不同 CPU 对共享内存的访问符合一致性要求，例如通过 Bus Snooping 及缓存失效机制。

**Cache Hit / Miss**　命中时直接从缓存读取，未命中时需要向下一级请求数据。采用 Write-back 时，修改后的脏缓存行可以暂时比主存更新。在总线嗅探模型中，其他缓存监听一致性事务，可能使旧副本失效，或由持有最新副本的一方提供数据。

### 10.2 Don't Forget Synchronization（不要忘记同步）

**Cache Coherence 不等于 Thread Safety。**

假设两个 CPU 同时执行：

```c
int counter = 0;

// CPU 0
counter++;

// CPU 1
counter++;
```

`counter++` 并不一定是原子操作。

| 执行步骤 | CPU 0 | CPU 1 |
|--------|--------|--------|
| 1 | 读取 0 | 读取 0 |
| 2 | 计算 1 | 计算 1 |
| 3 | 写入 1 | 写入 1 |

按这组读、改、写步骤，两次递增只留下了 1。这叫 **Lost Update（丢失更新）**。在 C 中，两个线程无同步地读写同一个普通整数会造成数据竞争，行为未定义。表格只演示一种可能的底层交错。

这就是 Race Condition（竞态条件）的典型例子。

解决方法之一是使用锁：

```c
pthread_mutex_lock(&lock);

counter++;

pthread_mutex_unlock(&lock);
```

Linux Kernel 中也有类似的同步机制，例如：

```c
spin_lock(&lock);

// Critical Section

spin_unlock(&lock);
```

这对于实现内核调度器尤其重要，因为多个 CPU 可能同时操作调度队列。

#### Figure 10.3 · 为什么 List_Pop() 要加锁？

多核能让多个线程并行运行。同一进程中的线程各有自己的栈，但能访问同一个堆和链表。下面用伪代码重现教材中的关键步骤。

~~~c
node_t *first = head;       // 各线程的局部指针可能指向同一个节点
if (!first) return NULL;    // 空表检查也必须受保护
head = first->next;         // 修改共享表头
void *data = first->data;   // 取出载荷指针
free(first);                // 释放节点
return data;
~~~

若两个线程都在对方更新表头前读到节点 A，又都在释放前取完数据，就可能对 A 调用两次 `free`（Double Free）。若一个线程先释放，另一个再读 A，就会访问已释放的内存。用同一把锁保护检查、读取和摘链，空表返回前也要解锁。确认节点只归当前线程所有后，才可在锁外释放。

### 10.3 Cache Affinity（缓存亲和性）

假设进程 A 已经在 CPU 0 上运行了一段时间。

| 调度决定 | 缓存状态 | 影响 |
| --- | --- | --- |
| 留在 CPU 0 | Warm Cache | 可能复用已有数据 |
| 迁移到 CPU 1 | Cold Cache | 可能需要重新加载工作集 |

因此，调度器通常希望进程尽量回到之前运行的 CPU，以减少 Cache Miss 和 TLB Miss。

在 Linux 中，可以使用：

```bash
taskset -c 0 ./test
```

将程序限制在 CPU 0 上运行。

```bash
taskset -c 0,1 ./test
```

允许程序在 CPU 0 和 CPU 1 上运行。

注意，CPU Affinity 是允许在哪些 CPU 上运行的约束，而 Cache Affinity 是调度时考虑的性能因素，两者相关但不完全相同。

### 10.4 Single-Queue Scheduling（单队列调度）

简称 SQMS（Single-Queue Multiprocessor Scheduling）。

所有 CPU 共用一个 Run Queue。

优点是实现简单，任务容易分配给空闲 CPU。

缺点是所有 CPU 都需要竞争同一队列的锁，而且任务可能频繁切换 CPU，影响缓存亲和性。

例如使用 Round Robin：

假设共享队列初始为 A、B、C，三个任务一直就绪。每轮 CPU 0 先取任务，时间片结束后按 CPU 编号依次归队。

| 时间片 | 1 | 2 | 3 | 4 |
| --- | --- | --- | --- | --- |
| CPU 0 | A | C | B | A |
| CPU 1 | B | A | C | B |

A 第一次在 CPU 0 运行，下一次就到了 CPU 1。共享队列可能让任务频繁迁移。

### 10.5 Multi-Queue Scheduling（多队列调度）

简称 MQMS（Multi-Queue Multiprocessor Scheduling）。

每个 CPU 拥有自己的 Run Queue。

每个 CPU 可以独立运行自己的调度算法，例如 RR、MLFQ 或其他算法。

这种设计减少锁竞争，并且有利于 Cache Affinity。

但是，会产生一个新的问题。

**Load Imbalance（负载不均衡）**

假设 A、B、C、D 都在 CPU 0 的队列里，每个任务需要 10 ms。忽略迁移和切换开销。

| 方案 | CPU 0 | CPU 1 | 全部完成 | 整体利用率 |
| --- | --- | --- | --- | --- |
| 初始分配 | A B C D | 空闲 | 40 ms | 50% |
| 迁移 D | A B C | D | 30 ms | 66.67% |
| 再迁移 C | A B | C D | 20 ms | 100% |

**整体利用率 = 总忙碌时间 ÷（CPU 数量 × 总经过时间）**。初始时 CPU 0 利用率已经达到 100%，但 CPU 1 全程空闲，所以整体只有 40 ÷ (2 × 40) = 50%。

在[负载均衡实验](simulator.html)中改变任务分配，观察第二次迁移为什么仍能缩短总时间。

**Migration（进程迁移）**

将任务从一个 CPU 的 Run Queue 转移到另一个 CPU 的 Run Queue。

**Work Stealing（工作窃取）**

让负载较低的 CPU 主动检查其他 CPU 的队列，并在适当的时候取走任务。

但检查过于频繁也会增加系统开销。

因此，调度器需要在以下三个目标之间进行权衡：

- Load Balancing：让 CPU 尽可能充分利用。
- Cache Affinity：避免不必要的迁移。
- Scheduling Overhead：减少调度和同步开销。

#### 满负载时仍可能不公平

两个 CPU 上有三个等权、始终就绪的任务。CPU 0 轮转 A、B，CPU 1 独占给 C。两颗 CPU 都满载，但 A、B、C 各得到 0.5、0.5、1 颗 CPU 的算力。理想份额是每个任务 2/3 颗 CPU。

| 等长时段 | CPU 0 | CPU 1 | 等待 |
| --- | --- | --- | --- |
| 1 | A | B | C |
| 2 | A | C | B |
| 3 | B | C | A |

重复上表能均分 CPU 时间，但 B 频繁迁移，A、C 保留了缓存亲和性。这就是 **Affinity Fairness** 的问题。轮换承担迁移的任务可以分摊代价。工作窃取检查太勤会增加锁竞争，太少又会让空闲 CPU 更晚发现积压。

### 10.6 Linux Multiprocessor Schedulers

[详解 O(1)、经典 CFS、BFS 与 EEVDF](linux-schedulers.md) · [双数组轮换与 CFS 权重实验](linux-lab.html)

先看任务在哪个队列，再看队列里谁先运行。O(1) 和经典 CFS 都使用每 CPU 队列，前者找最高非空优先级，后者比较虚拟运行时间。BFS 让多个 CPU 共享一个队列，选择普通任务时考虑虚拟截止时间。

教材介绍了三种具有代表性的 Linux 调度器。

| 调度器 | 队列结构 | 调度思想 |
|--------|--------|--------|
| O(1) Scheduler | 多队列 | 优先级调度 |
| CFS | 多队列 | 公平份额调度 |
| BFS | 单队列 | 比例份额调度 |

需要注意，这部分主要是历史性的介绍。现代 Linux 自 6.6 起逐步采用 [EEVDF 调度机制](https://docs.kernel.org/scheduler/sched-eevdf.html)，不能完全按照教材中的历史实现理解当前 Linux 内核。

### 10.7 Summary（章节总结）

| 特性 | SQMS | MQMS |
|--------|--------|--------|
| Run Queue | 全局共享 | 每个 CPU 独立 |
| 实现难度 | 较低 | 较高 |
| Scalability | 较差 | 较好 |
| Lock Contention | 较高 | 较低 |
| Cache Affinity | 较差 | 较好 |
| Load Balancing | 相对容易 | 需要额外机制 |
| Migration | 可能频繁发生 | 可以主动控制 |

以上章节结构及核心概念依据原版教材整理，代码和交互示例为辅助理解而补充。

## 三、与 COMS 4118 HW4 的关系

结合你之前学习的 Oven Scheduler，可以重点关注以下概念。

| 知识点 | HW4 相关程度 |
|--------|--------|
| Run Queue | ★★★★★ |
| Per-CPU Run Queue | ★★★★★ |
| Load Balancing | ★★★★★ |
| Task Migration | ★★★★★ |
| Spinlock | ★★★★★ |
| Race Condition | ★★★★★ |
| Cache Affinity | ★★★★ |
| Cache Coherence | ★★★ |
| Lottery Scheduling | ★ |

在 Linux Kernel 调度器中，你会接触到类似的概念：

```c
struct task_struct
struct rq
struct sched_class
```

以及类似的调度器操作：

```c
enqueue_task()
dequeue_task()
pick_next_task()
select_task_rq()
task_tick()
```

它们分别涉及任务入队、出队、选择下一个任务、选择 CPU 和调度时钟事件。

这里是按照 HW4 的调度器背景进行的概念关联，并未逐项核对 HW4 原始要求。

## 四、Homework（实验）

[官方实验目录](https://github.com/remzi-arpacidusseau/ostep-homework/tree/master/cpu-sched-multi) · [模拟器源码](https://github.com/remzi-arpacidusseau/ostep-homework/blob/master/cpu-sched-multi/multi.py)

在 WSL 中进入实验目录。

```bash
cd ~/projects/operating-systems/ostep-homework/cpu-sched-multi

ls -l
```

查看模拟器参数：

```bash
python3 multi.py -h
```

**实验 1：单 CPU 执行多个任务**

```bash
python3 multi.py -n 1 -j 4 -c
```

**实验 2：双 CPU 执行多个任务**

```bash
python3 multi.py -n 2 -j 4 -c
```

**实验 3：四 CPU 执行多个任务**

```bash
python3 multi.py -n 4 -j 4 -c
```

**实验 4：比较独立队列与共享队列**

```bash
python3 multi.py -n 2 -j 4 -c

python3 multi.py -n 2 -j 4 -p -c
```

| 参数 | 含义 |
|--------|--------|
| `-n` | CPU 数量 |
| `-j` | 任务数量 |
| `-c` | 计算并显示结果 |
| `-p` | 使用每 CPU 独立队列 |

对照两次运行时，可在命令末尾都加上 `-t -C -S`，跟踪任务在哪个 CPU 执行、缓存状态及调度队列。先观察迁移，再比较完成时间。以上命令未在本机 WSL 实测。

## 五、本章需要掌握的英文术语

| 英文 | 中文 |
|--------|--------|
| Multiprocessor | 多处理器 |
| Multicore | 多核 |
| Cache Coherence | 缓存一致性 |
| Cache Affinity | 缓存亲和性 |
| Temporal Locality | 时间局部性 |
| Spatial Locality | 空间局部性 |
| Synchronization | 同步 |
| Mutual Exclusion | 互斥 |
| Lock Contention | 锁竞争 |
| Race Condition | 竞态条件 |
| Run Queue | 运行队列 |
| Scalability | 可扩展性 |
| Load Balancing | 负载均衡 |
| Load Imbalance | 负载不均衡 |
| Migration | 迁移 |
| Work Stealing | 工作窃取 |
| Per-CPU | 每 CPU 独立 |

**对于你目前的 COMS 4118 期末复习，我建议重点精读 10.2–10.5。** 这几节是从理解传统 CPU 调度算法过渡到理解实际 Linux Kernel 调度器的重要桥梁。
