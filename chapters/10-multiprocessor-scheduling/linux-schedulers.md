# 10.6 Linux Multiprocessor Schedulers（Linux 多处理器调度器）

[返回第 10 章](summary.md) · [教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-sched-multi.pdf) · [离线实验](linux-lab.html)（下载 HTML 后打开）

这一节介绍 Linux 历史上三种具有代表性的 CPU 调度器：

- **O(1) Scheduler**：通过优先级队列，实现常数时间的任务选择。
- **CFS（Completely Fair Scheduler）**：通过虚拟运行时间，实现 CPU 时间的公平分配。
- **BFS（Brain Fuck Scheduler）**：通过全局运行队列，追求简单性和桌面交互响应性能。

它们实际上代表了不同的操作系统设计思想：调度效率、公平性、可扩展性与交互响应速度之间的权衡。

## 一、O(1) Scheduler（常数时间调度器）

O(1) Scheduler 是 Linux 2.6 早期使用的调度器，主要采用 **Priority-based Scheduling（基于优先级的调度）**。

### 1\. 为什么叫 O(1)？

这里的 O(1) 就是算法课中的时间复杂度。

假设系统中有 $n$ 个等待运行的进程。

| 时间复杂度 | 选择下一个进程的开销 |
|--------|--------|
| $O(n)$ | 可能需要遍历所有进程 |
| $O(\log n)$ | 随进程数量对数增长 |
| $O(1)$ | 不随进程数量增长 |

即使有 100 万个进程，核心的任务选择操作仍然可以在常数时间内完成。

但这不意味着整个调度器的所有操作，包括多核负载均衡，都是 O(1)。

### 2\. Priority Array（优先级数组）

O(1) Scheduler 使用固定数量的优先级：

| 优先级编号 | 类型 |
|--------|--------|
| 0–99 | Real-time Tasks（实时任务） |
| 100–139 | Normal Tasks（普通任务） |

数字越小，优先级越高。

每个优先级对应一个链表，并使用 Bitmap（位图）记录哪些链表中存在可运行任务。

~~~text
优先级    100   101   102   103   104   105
队列       —    A→B    —     C     —     D
~~~

只看这六个位置，从左到右依次对应 100–105。最先选中 101 的队首 A。

假设 Bitmap 为：

```text
0 1 0 1 0 1
```

调度器可以通过位操作找到第一个置位的位置，而不需要遍历所有进程。

概念上类似：

```c
int priority = find_first_set(bitmap);

task = queue[priority].head;
```

这就是 O(1) 的来源。

### 3\. Active Array 和 Expired Array

每个 CPU 维护两套优先级数组：

| 数组 | 含义 |
|--------|--------|
| Active Array | 当前轮次还有剩余时间片的任务 |
| Expired Array | 当前轮次已经用完时间片的任务 |

假设有三个相同优先级的进程 A、B、C，每个进程拥有 10ms 时间片。

**调度过程模拟**

| 时刻 | 操作 | Active | Expired |
| --- | --- | --- | --- |
| 0 ms | 初始 | A B C | 空 |
| 10 ms | A 用完时间片 | B C | A |
| 20 ms | B 用完时间片 | C | A B |
| 30 ms | C 用完时间片 | 空 | A B C |
| 30 ms | 交换指针 | A B C | 空 |

[逐步演示](linux-lab.html)中，交换指针不消耗模拟时间。

当 Active Array 为空时，只需要交换两个数组的指针：

```c
tmp = active;
active = expired;
expired = tmp;
```

不需要重新复制所有任务。

以上是简化模型，历史实现还包含针对交互型任务的特殊处理。

### 4\. 多处理器如何实现？

O(1) Scheduler 使用 MQMS 架构。

每个 CPU 拥有自己的 Run Queue、Active Array、Expired Array 和保护队列的锁。

因此，不同 CPU 可以独立调度任务，但仍然需要 Load Balancing 机制。

### 5\. 为什么后来被替换？

O(1) Scheduler 虽然任务选择效率很高，但是动态优先级、交互型任务识别、时间片分配等机制逐渐变得复杂。

它与 MLFQ 有一定的思想相似性：通过优先级和任务行为调整调度决策，但两者不是同一个算法。

---

## 二、CFS（Completely Fair Scheduler）

完全公平调度器。

2007 年，Linux 2.6.23 引入 CFS，取代此前的普通任务调度机制。

CFS 的核心思想与上一章的 Lottery Scheduling 和 Stride Scheduling 有一定联系：**按照权重公平分配 CPU 时间。**

### 1\. 什么是 Completely Fair？

假设有三个相同优先级的进程 A、B、C。

理想情况下，每个进程都获得 CPU 的三分之一计算能力。

在 30 ms 内，理想模型让 A、B、C 同时各获得 1/3 的算力。单核可以依次执行 `A → B → C`，每个任务运行 10 ms。通过分时运行，近似实现理想的公平 CPU。

真实 CPU 无法让三个普通任务同时在同一个逻辑 CPU 上运行，因此 CFS 通过记录每个任务已经获得的 CPU 时间来实现公平性。

### 2\. Virtual Runtime（虚拟运行时间）

这是 CFS 最重要的概念。

每个任务拥有一个变量：

```c
vruntime
```

它记录经过权重调整的 CPU 运行时间。

假设三个任务权重相同：

| Task | vruntime |
|--------|--------|
| A | 20ms |
| B | 5ms |
| C | 15ms |

CFS 会优先选择 B，因为 B 的 `vruntime` 最小。

B 获得的 CPU 时间相对较少，所以应该优先得到补偿。

经典 CFS 的核心思想可以简化为：

```c
task = task_with_minimum_vruntime();
```

任务运行之后：

```c
task->vruntime += weighted_runtime;
```

### 3\. Nice Value（进程优先级）

CFS 使用 Nice Value 影响普通任务的 CPU 权重。

Linux 的 nice 范围为 -20 到 +19。

| Nice | Weight | 相对优先级 |
|--------|--------|--------|
| \-20 | 88761 | 最高 |
| \-10 | 9548 | 高 |
| \-5 | 3121 | 较高 |
| 0 | 1024 | 默认 |
| \+5 | 335 | 较低 |
| \+10 | 110 | 低 |
| \+19 | 15 | 最低 |

权重越大，任务应该获得的 CPU 时间越多。

对于同一个 CPU 上持续可运行的任务，其理想 CPU 份额为：

$$
Share_i=\frac{Weight_i}{\sum_j Weight_j}
$$

而虚拟运行时间的增量可以简化表示为：

$$
\Delta vruntime= \Delta runtime\times\frac{1024}{Weight}
$$

因此，高优先级任务的 `vruntime` 增长更慢。

### 4\. CFS 权重交互实验

[打开权重计算器](linux-lab.html)，修改两个 nice 值。先预测谁会获得更大的份额，再比较两者实际运行 10 ms 后的虚拟时间增量。

| 任务 | nice | 权重 | 理论份额 | Δvruntime |
| --- | --- | --- | --- | --- |
| A | 0 | 1024 | 75.35% | 10 ms |
| B | 5 | 335 | 24.65% | 30.57 ms |

假设两个任务属于同一调度组、持续就绪并竞争同一个逻辑 CPU，不考虑其他调度开销。

你会发现，CFS 的公平并不是每个任务获得完全相同的时间，而是按照权重分配时间。

### 5\. Red-Black Tree（红黑树）

CFS 不再使用 O(1) Scheduler 的 Active 和 Expired Array，而是使用红黑树管理等待运行的调度实体。

树按照 `vruntime` 排序。

~~~text
           C 15（黑）
          /         \
     B 5（红）    A 20（红）
~~~

最左侧节点拥有最小 vruntime。

| 操作 | 时间复杂度 |
|--------|--------|
| 插入任务 | $O(\log n)$ |
| 删除任务 | $O(\log n)$ |
| 未缓存的红黑树中寻找最小节点 | $O(\log n)$ |
| 通过缓存的最左节点选择任务 | $O(1)$ |

因此，不能简单地说 CFS 的所有调度操作都是 O(log n)。

经典 CFS 的核心机制是选择虚拟运行时间最小的任务，并在任务执行后更新其运行时间。

### 6\. 与 Stride Scheduling 的关系

你刚刚学习过的 Stride Scheduling 与 CFS 在思想上非常相似。

| Stride Scheduling | CFS |
|--------|--------|
| Tickets | Weight |
| Stride | 虚拟时间增长速率 |
| Pass | vruntime |
| 选择最小 Pass | 选择最小 vruntime |
| 执行后增加 Pass | 执行后增加 vruntime |
| 确定性比例分配 | 加权公平分配 |

Stride Scheduling：

```c
task = find_min_pass();

task->pass += task->stride;
```

经典 CFS 的简化模型：

```c
task = find_min_vruntime();

task->vruntime += delta_exec * 1024 / weight;
```

CFS 不是直接照搬 Stride Scheduling，但理解 Stride 后，理解 CFS 会容易很多。

### 7\. 多处理器架构

CFS 同样采用 MQMS。

每个 CPU 独立维护自己的调度数据结构，并通过负载均衡在 CPU 之间迁移任务。

这既能够减少全局锁竞争，也有利于 Cache Affinity。

---

## 三、BFS（Brain Fuck Scheduler）

BFS 是 Con Kolivas 在 2009 年提出的 Linux 替代调度器。

它与前两者最大的区别是：**BFS 使用 Single-Queue Multiprocessor Scheduling（SQMS）。**

BFS 从未成为 Linux 主线内核的默认调度器。

### 1\. Global Run Queue（全局运行队列）

所有 CPU 从同一个全局队列中选择任务。

这样设计的一个好处是，不需要像 MQMS 那样频繁考虑各个独立队列之间的负载是否均衡。

### 2\. Virtual Deadline（虚拟截止时间）

BFS 对普通任务采用虚拟截止时间等机制决定执行顺序。

OSTEP 将其描述为基于比例份额思想，并借鉴 EEVDF 的调度器。

假设有三个可在当前 CPU 上运行的普通任务：

| Task | Virtual Deadline |
|--------|--------|
| A | 120 |
| B | 80 |
| C | 150 |

在简化的相同调度类别场景下，调度器优先考虑 B，因为它的虚拟截止时间最早。

```c
task = find_earliest_virtual_deadline();
```

这里的 deadline 并不是现实世界的任务完成期限，而是调度器内部用于决定执行顺序的指标。

实际 BFS 还需要考虑调度类别、优先级和 CPU Affinity。

### 3\. 为什么使用单队列？

BFS 主要面向桌面计算机和交互型应用，希望降低调度复杂性和交互延迟。

例如：

| Task | 类型 |
|--------|--------|
| A | 后台编译 Linux Kernel |
| B | 浏览网页 |
| C | 播放音乐 |
| D | 操作图形界面 |

对于桌面用户而言，鼠标、键盘、音乐播放和窗口操作的响应速度非常重要，而不只是后台计算任务的总吞吐量。

### 4\. BFS 的缺点

BFS 在普通任务选择过程中可能需要扫描候选任务，因此最坏情况下的选择复杂度可以达到 O(n)。

更重要的是，全局 Run Queue 存在锁竞争问题。

~~~mermaid
flowchart LR
  A[CPU 0] --> L[同一把锁]
  B[CPU 1] --> L
  C[其他 CPU] --> L
  L --> Q[全局运行队列]
~~~

即使多个 CPU 同时空闲，受同一把锁保护的队列修改也只能依次完成。

因此，BFS 的主要设计取舍是以较简单的全局队列换取一定的交互性能优势，但在大量 CPU 的服务器环境下，可扩展性可能不如多队列方案。

---

## 四、三种调度器的详细对比

| 特性 | O(1) | CFS | BFS |
|--------|--------|--------|--------|
| 出现时间 | 2002 年前后 | 2007 | 2009 |
| 调度思想 | Priority | Weighted Fairness | Virtual Deadline |
| 队列架构 | MQMS | MQMS | SQMS |
| 数据结构 | 数组、链表、位图 | 红黑树 | 全局任务队列 |
| 核心指标 | Priority | vruntime | Virtual Deadline |
| 任务选择 | 最高非空优先级 | 最小 vruntime | 最早虚拟截止时间等 |
| 时间片机制 | 优先级相关时间片 | 按权重分配 | 时间片与虚拟截止时间 |
| Lock Contention | 相对较低 | 相对较低 | 相对较高 |
| Load Balancing | 需要 | 需要 | 相对简单 |
| Scalability | 较好 | 较好 | 相对有限 |
| Linux 主线 | 历史默认 | 历史默认 | 非主线 |

## 五、现代 Linux：EEVDF

虽然教材只介绍了上述三个调度器，但学习现代 Linux Kernel 时还需要知道 EEVDF。

EEVDF 全称：

**Earliest Eligible Virtual Deadline First**

最早合格虚拟截止时间优先。

根据 [Linux 内核文档](https://docs.kernel.org/scheduler/sched-eevdf.html)，从 Linux 6.6 开始，普通任务的公平调度机制逐步转向 EEVDF。

它主要考虑两个问题：

1. **Eligibility**：哪些任务还没有获得应得的 CPU 时间？
2. **Virtual Deadline**：在符合资格的任务中，谁应该最先运行？

可以用简化伪代码表示：

```c
eligible_tasks = find_eligible_tasks();

next_task = find_earliest_deadline(eligible_tasks);
```

EEVDF 保留了加权公平分配的思想，同时改善对任务延迟需求的处理。它不是 BFS 的直接后继版本。

## 六、在 WSL 中进行实验

### 实验 1：查看当前 Linux Kernel 版本

```bash
uname -r
```

### 实验 2：查看进程优先级和所在 CPU

```bash
ps -eo pid,comm,ni,pri,psr
```

| 字段 | 含义 |
|--------|--------|
| PID | 进程编号 |
| COMM | 程序名称 |
| NI | Nice Value |
| PRI | 优先级 |
| PSR | 最近执行该任务的 CPU 编号 |

### 实验 3：查看进程调度信息

```bash
cat /proc/$/sched
```

`$` 指当前 shell 的 PID。若使用 `/proc/self/sched`，读到的是打开文件的 `cat` 自身。可能看到以下字段。

```text
se.vruntime
se.sum_exec_runtime
se.load.weight
nr_switches
nr_voluntary_switches
nr_involuntary_switches
```

这些字段分别涉及虚拟运行时间、实际执行时间、任务权重、上下文切换次数等。

具体字段取决于内核版本及配置。

### 实验 4：观察不同 Nice Value 的 CPU 时间分配

创建 `loop.c`：

```c
#include <time.h>
int main(void)
{
    time_t start = time(NULL);
    while (difftime(time(NULL), start) < 60) {}

    return 0;
}
```

编译：

```bash
gcc loop.c -o loop
```

先用 `taskset -pc $` 确认允许使用 CPU 0，否则把下面两个 0 号 CPU 都换成同一个可用编号。假设 shell 的 nice 为 0，`nice -n` 按相对值调整。每个进程最多运行 60 秒。

```bash
taskset -c 0 nice -n 0 ./loop &
PID_A=$!

taskset -c 0 nice -n 5 ./loop &
PID_B=$!
```

观察 CPU 使用率：

```bash
top -p "$PID_A,$PID_B"
```

理论上，在没有其他任务竞争、两个进程属于同一调度组的情况下：

**Task A（nice 0）**

**75.35%**

**Task B（nice 5）**

**24.65%**

按 `q` 离开 top。若任务仍在运行，可提前结束实验。

```bash
kill "$PID_A" "$PID_B"
```

以上实验为补充教学示例，未在你的 WSL 环境中实际运行。

## 七、COMS 4118 需要掌握什么？

对于你的 Operating Systems 课程，我建议重点掌握以下内容：

| 知识点 | 重要程度 |
|--------|--------|
| Per-CPU Run Queue | ★★★★★ |
| Global Run Queue | ★★★★★ |
| Priority Array | ★★★★ |
| Active / Expired Array | ★★★★ |
| Bitmap | ★★★★ |
| Virtual Runtime | ★★★★★ |
| Nice / Weight | ★★★★★ |
| Red-Black Tree | ★★★★ |
| Load Balancing | ★★★★★ |
| Task Migration | ★★★★★ |
| Virtual Deadline | ★★★★ |
| EEVDF | ★★★★ |

尤其是你之前接触的 HW4 Oven Scheduler，理解 Per-CPU Run Queue、任务迁移、锁竞争和负载均衡，比记忆这三个历史调度器的具体实现更重要。

**一句话记住三个调度器：**

- O(1)：谁的优先级最高，就优先运行谁。
- CFS：谁的加权虚拟运行时间最少，就优先运行谁。
- BFS：通过全局队列，结合虚拟截止时间等指标选择任务。

它们都是在解决同一个问题：**如何高效、公平地将有限的 CPU 计算资源分配给多个任务。**
