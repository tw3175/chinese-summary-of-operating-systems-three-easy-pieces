# Chapter 9 — Scheduling: Proportional Share

**比例份额调度（Proportional-Share Scheduling）**

这一章节是 OSTEP 在介绍传统 CPU Scheduling 和 MLFQ 之后，介绍的另一种 CPU 调度思想：**按照一定比例公平地分配 CPU 时间，而不是单纯追求最短周转时间或响应时间。**

主要介绍两种调度算法：

- Lottery Scheduling（彩票调度）：通过随机抽奖分配 CPU 时间。
- Stride Scheduling（步长调度）：通过确定性的计算分配 CPU 时间。

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-sched-lottery.pdf) · [上一章 MLFQ](../08-mlfq/summary.md) · [离线交互实验](simulator.html)（下载 HTML 后用浏览器打开）

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| Introduction | 比例份额调度的目标 | 1 | ★★★★ |
| 9.1 Basic Concept | 彩票调度基本原理 | 1–2 | ★★★★★ |
| 9.2 Ticket Mechanisms | 彩票管理机制 | 3 | ★★★★ |
| 9.3 Implementation | 彩票调度代码实现 | 4 | ★★★★★ |
| 9.4 An Example | 公平性分析 | 5 | ★★★★ |
| 9.5 How To Assign Tickets? | 如何分配彩票 | 6 | ★★★ |
| 9.6 Stride Scheduling | 步长调度 | 6–7 | ★★★★★ |
| 9.7 Linux CFS | Linux 完全公平调度器 | 7–11 | ★★★★★ |
| 9.8 Summary | 本章总结 | 11 | ★★★ |
| Homework | Python 模拟实验 | 末尾 | ★★★★ |

## 二、每个部分讲了什么？

### 9.1 Basic Concept: Tickets Represent Your Share

每一个进程拥有一定数量的 tickets（彩票），彩票越多，获得 CPU 的概率越大。

假设存在两个进程：

| Process | Tickets | CPU Share |
|--------|--------|--------|
| A | 75 | 75% |
| B | 25 | 25% |
| Total | 100 | 100% |

计算公式：

$$
P_i=\frac{Tickets_i}{\sum_j Tickets_j}
$$

每次调度时，操作系统随机生成一个数字，决定哪个进程获得下一个 time slice。

**抽奖例题**　两个进程持续就绪，每次运行一个等长时间片。将 0–74 分给 A，75–99 分给 B。若依次抽到 12、80、75、42，运行顺序为 A、B、B、A。此时 A 只得到 50% 的 CPU 时间，理论份额仍为 75%。

在[模拟器](simulator.html)里固定票数，先抽几次，再连续抽几百次，比较实际份额和理论份额。

这里涉及概率论中的 **Law of Large Numbers（大数定律）**。

短期内不一定公平，但随着调度次数增加，实际分配比例趋近于理论比例。

### 9.2 Ticket Mechanisms（彩票管理机制）

介绍三种机制：

| 机制 | 含义 |
|--------|--------|
| Ticket Currency | 用户内部的彩票可以换算为系统统一的彩票 |
| Ticket Transfer | 进程之间可以临时转移彩票 |
| Ticket Inflation | 在可信环境中，进程可以调整自己的彩票数量 |

例如，Ticket Transfer 可以用于 Client-Server 模型。

![客户端临时转让彩票给服务器](images/transfer.svg)

Client 等待 Server 完成请求，将自己的 CPU 份额暂时交给 Server。

Server 完成工作后，再把彩票还给 Client。

### 9.3 Implementation（代码实现）

彩票调度可以通过 Linked List（链表）实现。

共 400 张票，按链表顺序分配。

| 进程 | 票数 | 中奖区间 |
| --- | --- | --- |
| A | 100 | 0–99 |
| B | 50 | 100–149 |
| C | 250 | 150–399 |

假设随机生成的中奖号码为 300。

可以用下面的简化 C 代码寻找中奖进程：

```c
int winner = rand() % total_tickets;
int sum = 0;

node_t *p = head;

while (p != NULL) {
    sum += p->tickets;

    if (winner < sum)
        break;

    p = p->next;
}
```

执行过程：

| 当前进程 | sum | winner | 是否中奖 |
|--------|--------|--------|--------|
| A | 100 | 300 | No |
| B | 150 | 300 | No |
| C | 400 | 300 | Yes |

最终选择 C 执行。

这里的 `rand() % total_tickets` 是教学用的简化写法，实际实现还需要考虑随机数取模偏差。

从算法角度来看，这其实就是 **Prefix Sum（前缀和）+ Random Sampling（随机采样）**。

链表实现的时间复杂度为 $O(n)$。如果使用 Fenwick Tree 或 Segment Tree，可以进一步优化到 $O(\log n)$。

### 9.4 An Example（公平性分析）

如何衡量两个从时刻 0 同时到达、具有相同运行需求和相同权重的进程是否被公平调度？

定义 Fairness Metric：

$$
F=\frac{T_{\text{first}}}{T_{\text{second}}}
$$

其中两个时间分别表示先完成和后完成的进程的完成时间。

例如：

| A 完成时间 | B 完成时间 | Fairness |
|--------|--------|--------|
| 10 | 20 | 0.50 |
| 18 | 20 | 0.90 |
| 19 | 20 | 0.95 |

越接近 1，说明在这个实验场景中越公平。

Lottery Scheduling 的主要缺点是短期随机波动。

### 9.5 How To Assign Tickets?

操作系统应该给每个进程多少 tickets？

这是一个 Policy（策略）问题，而不是 Mechanism（机制）问题。

- Mechanism：如何根据彩票进行调度。
- Policy：如何决定彩票的数量。

算法解决了前者，但没有给出普遍适用的后者。

### 9.6 Stride Scheduling（步长调度）

**本章最重要的算法之一。**

为了避免随机性，Stride Scheduling 使用两个变量：

| 变量 | 含义 |
|--------|--------|
| tickets | 进程拥有的资源权重 |
| stride | 每运行一次增加的步长 |
| pass | 当前累计的虚拟进度 |

计算公式：

$$
stride_i=\frac{K}{tickets_i}
$$

其中 $K$ 是一个较大的常数。

每次选择 pass 最小的进程运行，然后更新：

$$
pass_i=pass_i+stride_i
$$

例如，令 $K=10000$。

| Process | Tickets | Stride | Initial Pass |
|--------|--------|--------|--------|
| A | 100 | 100 | 0 |
| B | 50 | 200 | 0 |
| C | 250 | 40 | 0 |

### Stride Scheduling 执行过程

假设三个进程一直就绪，时间片等长，pass 相同时按 A、B、C 的顺序选。表中记录**运行后**的 pass。

| 时间片 | 选中 | A | B | C |
| --- | --- | --- | --- | --- |
| 1 | A | 100 | 0 | 0 |
| 2 | B | 100 | 200 | 0 |
| 3 | C | 100 | 200 | 40 |
| 4 | C | 100 | 200 | 80 |
| 5 | C | 100 | 200 | 120 |
| 6 | A | 200 | 200 | 120 |
| 7 | C | 200 | 200 | 160 |
| 8 | C | 200 | 200 | 200 |

第 5 片结束时，C 的 pass 为 120，超过 A 的 100，所以第 6 片选 A。8 片后，A、B、C 各运行 2、1、5 片，比例恰好等于 100∶50∶250。

实现时可以使用 **Min Heap（最小堆）**，每次取出 pass 最小的进程，更新后重新插入。

时间复杂度为 $O(\log n)$。

Stride Scheduling 的缺点是新进程加入时，需要合理初始化 pass。如果直接初始化为 0，可能导致新进程连续占用 CPU。

### 9.7 The Linux Completely Fair Scheduler（CFS）

Linux 经典的完全公平调度器。

#### 1\. Virtual Runtime（虚拟运行时间）

每一个进程维护一个变量：

```c
vruntime
```

基本思想是：优先运行 `vruntime` 最小的进程。

对于相同权重的进程，实际运行时间越长，`vruntime` 越大，因此下一次被选中的可能性就越低。

#### 2\. Scheduling Latency

假设：

```c
sched_latency = 48; // ms
```

有 $n$ 个相同权重的 runnable processes，则简化模型中的时间片为：

$$
time\_slice=\frac{sched\_latency}{n}
$$

| 进程数量 | Time Slice |
|--------|--------|
| 2 | 24 ms |
| 4 | 12 ms |
| 6 | 8 ms |
| 8 | 6 ms |

#### 3\. Minimum Granularity

如果进程太多，时间片就会变得很短，导致 Context Switch 过于频繁。

因此引入最小时间粒度：

```c
min_granularity = 6; // ms
```

在教材的简化模型中：

$$
time\_slice=\max\left( \frac{sched\_latency}{n}, min\_granularity \right)
$$

#### 4\. Niceness（进程优先级）

Linux 使用 nice value 表示普通进程的调度权重。

| Nice Value | Priority | Weight |
|--------|--------|--------|
| \-20 | 最高 | 88761 |
| \-5 | 较高 | 3121 |
| 0 | 默认 | 1024 |
| 5 | 较低 | 335 |
| 19 | 最低 | 15 |

Nice 越小，CPU 权重越大。

带权重的时间片计算公式：

$$
time\_slice_i= \frac{weight_i}{\sum_j weight_j} \times sched\_latency
$$

虚拟运行时间更新公式：

$$
vruntime_i\leftarrow vruntime_i+ \frac{1024}{weight_i}\times runtime_i
$$

#### CFS 权重计算示例

| 进程 | nice | weight | CPU 份额 | 时间片 |
| --- | --- | --- | --- | --- |
| A | 0 | 1024 | 1024 / 1359 ≈ 75.35% | 36.17 ms |
| B | 5 | 335 | 335 / 1359 ≈ 24.65% | 11.83 ms |

假设两个进程持续可运行，sched\_latency = 48 ms，暂不考虑最小时间粒度等限制。

所以，高优先级进程的 `vruntime` 增长得更慢，因此能够获得更多 CPU 时间。

#### 5\. Red-Black Tree（红黑树）

经典 CFS 使用红黑树管理可运行任务，以 `vruntime` 作为排序依据。

~~~text
        20（黑）
       /       \
   10（红）   30（红）
~~~

节点数字代表 vruntime，最左侧节点拥有最小的 vruntime。

| 操作 | 时间复杂度 |
|--------|--------|
| 插入进程 | $O(\log n)$ |
| 删除进程 | $O(\log n)$ |
| 获取缓存的最左节点 | $O(1)$ |

注意：教材讲解的是经典 CFS 模型。Linux 从 6.6 开始逐步采用 [EEVDF 调度机制](https://docs.kernel.org/scheduler/sched-eevdf.html)，因此不要把教材中的 CFS 实现直接等同于最新 Linux 内核实现。

## 三、目前学过的 CPU Scheduling 算法对比

| Algorithm | 调度依据 | 主要目标 |
|--------|--------|--------|
| FIFO | 到达顺序 | 简单 |
| SJF | 最短任务 | 降低周转时间 |
| STCF | 最短剩余时间 | 降低周转时间 |
| RR | 轮流运行 | 降低响应时间 |
| MLFQ | 动态优先级 | 兼顾响应和周转时间 |
| Lottery | 随机抽奖 | 概率公平 |
| Stride | 最小 pass | 确定性比例公平 |
| CFS | 虚拟运行时间 | 高效的加权公平 |

## 四、Homework（实验）

从 WSL 进入[官方实验目录](https://github.com/remzi-arpacidusseau/ostep-homework/tree/master/cpu-sched-lottery)。

```bash
cd ~/projects/operating-systems/ostep-homework/cpu-sched-lottery
ls -l
```

然后查看模拟器参数：

```bash
python3 lottery.py -h
```

运行两个相同权重的进程：

```bash
python3 lottery.py -l 10:100,10:100 -c
```

运行两个不同权重的进程：

```bash
python3 lottery.py -l 100:75,100:25 -c
```

**观察重点**　第二组的 75∶25 只适用于两者同时就绪的阶段。一个任务完成后，另一个独占 CPU。两者最终各运行 100 个时间单位，不能用整场实验的总运行时间验证票数比例。

参数含义：

| 参数 | 含义 |
|--------|--------|
| `-l` | 指定任务列表 |
| `100:75` | 运行时间为 100，彩票数量为 75 |
| `-c` | 显示计算结果 |
| `-s` | 指定随机种子 |
| `-q` | 指定时间片大小 |

## 五、期末考试重点

针对你的 COMS 4118 复习，我建议重点掌握以下内容（这是基于知识重要性的建议，并非教授公布的考试范围）：

- [ ] ★★★★★ 手动模拟 Lottery Scheduling。
- [ ] ★★★★★ 手动计算 Stride 和 Pass，写出调度顺序。
- [ ] ★★★★★ 理解 CFS 的 `vruntime`。
- [ ] ★★★★★ 计算 nice、weight 和 CPU share 之间的关系。
- [ ] ★★★★ 比较 Lottery、Stride 和 CFS。
- [ ] ★★★★ 理解公平性与 Context Switch 开销之间的权衡。
- [ ] ★★★ 理解 Ticket Currency、Transfer 和 Inflation。

**本章最核心的三个概念：Tickets、Pass、Virtual Runtime。** 掌握这三个变量，就掌握了本章三种主要调度算法的基本思想。
