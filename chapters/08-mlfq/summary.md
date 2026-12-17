# OSTEP 第 8 章：Scheduling — The Multi-Level Feedback Queue

**CPU 调度：多级反馈队列（MLFQ）**

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-sched-mlfq.pdf) · [上一章：CPU 调度导论](../07-scheduling/summary.md)

这一章承接上一章的 CPU Scheduling，主要解决一个非常现实的问题：

**操作系统在不知道进程需要运行多长时间的情况下，如何同时优化周转时间（Turnaround Time）和响应时间（Response Time）？**

上一章介绍的调度算法存在以下局限：

| 调度算法 | 优点 | 缺点 |
|--------|--------|--------|
| FIFO | 实现简单 | Convoy Effect |
| SJF | 优化平均周转时间（任务同时到达时） | 需要提前知道运行时间 |
| STCF | 支持抢占，优化周转时间 | 需要知道剩余运行时间 |
| RR | 响应时间较好 | 周转时间可能较差 |
| MLFQ | 兼顾响应时间和周转时间 | 需要设计优先级及调整策略 |

MLFQ 的核心思想是：**根据进程过去的运行行为，动态调整其调度优先级，而不需要提前知道进程的运行时间。**

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| Introduction | MLFQ 的设计目标 | 1–2 | ★★★★★ |
| 8.1 MLFQ: Basic Rules | 基本调度规则 | 2–3 | ★★★★★ |
| 8.2 Attempt \#1: How To Change Priority | 动态调整优先级 | 3–6 | ★★★★★ |
| 8.3 Attempt \#2: The Priority Boost | 优先级提升 | 6–7 | ★★★★★ |
| 8.4 Attempt \#3: Better Accounting | CPU 时间累计机制 | 7–8 | ★★★★★ |
| 8.5 Tuning MLFQ And Other Issues | 参数调整 | 8–10 | ★★★★ |
| 8.6 MLFQ: Summary | 最终五条规则 | 10 | ★★★★★ |
| Homework | Python 调度模拟实验 | 12 | ★★★★ |

## 二、每个部分讲了什么？

### 8.1 MLFQ: Basic Rules（基本规则）

MLFQ 维护多个 Ready Queue（就绪队列），每个队列具有不同的优先级。

~~~text
高  Q2   [ A ] ⇄ [ B ]   同级轮转
中  Q1   [ C ]           等 Q2 无就绪任务
低  Q0   [ D ]           等 Q2、Q1 都无就绪任务
~~~

**Rule 1：** 不同优先级，优先级高的进程先运行。

**Rule 2：** 相同优先级，使用 Round Robin（RR）。

例如上图，CPU 会在 A 和 B 之间轮流切换，只要最高优先级队列中仍有就绪进程，C 和 D 就无法运行。

### 8.2 Attempt \#1: How To Change Priority（如何改变优先级）

首先区分两种类型的进程：

|  | CPU-bound | I/O-bound |
|--------|--------|--------|
| 中文 | CPU 密集型 | I/O 密集型 |
| 特点 | 长时间计算 | 经常等待 I/O |
| 例子 | 矩阵乘法、模型训练 | 文本编辑器、交互式终端 |
| CPU 使用方式 | 连续使用 | 间歇使用 |
| MLFQ 倾向 | 较低优先级 | 较高优先级 |

初始设计：

- Rule 3：新进程进入最高优先级队列。
- Rule 4a：用完当前级别的 CPU 时间配额，降低优先级。
- Rule 4b：提前主动释放 CPU，则保留优先级，并重置配额。

#### Example 1：长时间运行的进程

假设进程 A 需要运行 50 ms，每一级的时间片和配额都是 10 ms。

| 时间（ms） | 0–10 | 10–20 | 20–30 | 30–40 | 40–50 |
| --- | --- | --- | --- | --- | --- |
| A 所在队列 | Q2 | Q1 | Q0 | Q0 | Q0 |

A 首先在 Q2 运行，随后降到 Q1，最终留在 Q0 直到完成。

#### Example 2：突然出现一个短进程

假设 A 是长进程，B 是后来到达的短进程。

沿用上例，假设 B 在第 25 ms 到达，只需 5 ms。忽略切换开销和周期提升。

| 时间（ms） | 0–10 | 10–20 | 20–25 | 25–30 | 30–55 |
| --- | --- | --- | --- | --- | --- |
| CPU | A · Q2 | A · Q1 | A · Q0 | B · Q2 | A · Q0 |

B 的响应时间为 0，周转时间为 5 ms。A 共运行 50 ms，周转时间为 55 ms。

B 到达后抢占 A，完成后 A 恢复运行。这就是 MLFQ 在不知道任务长度的情况下近似实现 SJF 的方式。

#### Example 3：频繁进行 I/O 的进程

例如，一个文本编辑器等待键盘输入：

```c
while (1) {
    read(STDIN_FILENO, buffer, sizeof(buffer));
    // Process user input
}
```

当没有输入时，阻塞式 `read()` 会使进程进入 Blocked 状态，CPU 可以交给其他进程。

这种进程通常只需要短暂的 CPU burst，因此调度器倾向于让它保持较高优先级。

#### 初始设计存在的三个问题

| 问题 | 含义 |
|--------|--------|
| Starvation | 低优先级进程长期得不到 CPU |
| Gaming the Scheduler | 进程利用调度规则获得不公平的 CPU 份额 |
| Behavior Change | 进程行为发生变化后，原有优先级可能不再合适 |

### 8.3 Attempt \#2: The Priority Boost（优先级提升）

为了解决 Starvation，引入 Rule 5：每经过一段时间 S，将所有进程提升至最高优先级。

例如，A 在 Q0 等待，Q2 不断有新任务到达。到达提升时刻后，A 回到 Q2，能和其他就绪任务轮转。提升也让从计算密集转为交互式的任务重新获得快速响应的机会。阻塞中的任务仍需等待 I/O 完成。

S 太大，低优先级进程可能等待过久；S 太小，则优先级区分的效果减弱。

### 8.4 Attempt \#3: Better Accounting（更好的时间统计机制）

这是本章非常重要的一个改进。

假设某一级的 CPU 时间配额为 10 ms，一个进程多次执行，每次使用 3 ms CPU。

旧规则可能在进程主动释放 CPU 后重置配额，新规则则累计实际使用的 CPU 时间。

假设每次计划运行 3 ms 后发起 I/O，且期间没有优先级提升。只统计当前层的 CPU 时间。

| 第几次运行 | 本层新增（ms） | 本层累计（ms） | 剩余配额（ms） |
| --- | --- | --- | --- |
| 初始 | 0 | 0 | 10 |
| 1 | 3 | 3 | 7 |
| 2 | 3 | 6 | 4 |
| 3 | 3 | 9 | 1 |
| 4 | 1 | 10 | 0，降级 |

**第四次只运行 1 ms 就耗尽了本层配额。** 剩下的 2 ms 要在下一层继续计算。等待 I/O 的时间不扣配额。

最终 Rule 4：无论进程中途释放 CPU 多少次，只要累计使用时间达到当前级别的配额，就降低优先级。

这里需要区分两个概念：

| 概念 | 含义 |
|--------|--------|
| Time Slice / Quantum | 一次连续调度允许使用的 CPU 时间 |
| Allotment | 在某个优先级允许累计使用的 CPU 时间 |

例如，Time Slice 为 10 ms，Allotment 为 30 ms，那么一个进程可以在同一级别累计运行三个完整时间片，然后才降级。

### 8.5 Tuning MLFQ And Other Issues（参数调整）

MLFQ 的主要参数包括队列数量、时间片长度、时间配额和优先级提升周期。

一般而言，优先级越高，时间片越短；优先级越低，时间片越长。

| 示例队列 | Q3（最高） | Q2 | Q1 | Q0（最低） |
| --- | --- | --- | --- | --- |
| 时间片 | 5 ms | 10 ms | 20 ms | 40 ms |

高优先级使用短时间片，可以改善交互体验；低优先级使用长时间片，可以减少 Context Switch 的开销。

教材还提到了 Solaris、FreeBSD 等系统中的相关调度策略，以及 Linux/UNIX 中的 `nice` 命令。

```bash
nice -n 10 ./test
```

这条命令以较低的普通调度优先级倾向启动程序 `test`。不过，现代 Linux 的普通进程调度器并不是教材中这个简单的 MLFQ 实现。

### 8.6 MLFQ: Summary（最终规则）

以下五条规则是本章最核心的内容。

| Rule | 内容 |
|--------|--------|
| Rule 1 | 高优先级进程优先运行 |
| Rule 2 | 同优先级进程使用 RR |
| Rule 3 | 新进程进入最高优先级队列 |
| Rule 4 | 累计 CPU 时间配额耗尽后降级 |
| Rule 5 | 定期将所有进程提升至最高优先级 |

~~~mermaid
flowchart TD
  N[新任务] --> H[Q2 高优先级]
  H -->|配额耗尽| M[Q1 中优先级]
  M -->|配额耗尽| L[Q0 低优先级]
  L -->|配额耗尽仍留在最低层| L
  M -.周期提升.-> H
  L -.周期提升.-> H
~~~

每次调度都从最高的非空就绪队列选任务。时间片到期但配额尚有剩余时，任务排到同级队尾。任务完成就退出。

## 三、Homework 实验

[官方模拟器与参数说明](https://github.com/remzi-arpacidusseau/ostep-homework/tree/master/cpu-sched-mlfq)

**已在 WSL 克隆过仓库**，从任意目录运行以下命令即可。

~~~bash
cd ~/projects/operating-systems/ostep-homework/cpu-sched-mlfq
python3 mlfq.py -h
~~~

如果已经在 `ostep-homework` 根目录，只需 `cd cpu-sched-mlfq`。相对路径从当前目录开始解析，重复写仓库名会多找一层。注意 `ostep-code` 存放教材示例代码，调度模拟器在 `ostep-homework`。

**第一次下载**时，从准备存放仓库的目录运行以下命令。

```bash
git clone https://github.com/remzi-arpacidusseau/ostep-homework.git

cd ostep-homework/cpu-sched-mlfq

python3 mlfq.py -h
```

常用参数：

| 参数 | 含义 |
|--------|--------|
| `-n` | 队列数量 |
| `-q` | 时间片长度 |
| `-a` | 每级配额（以时间片数量表示） |
| `-B` | Priority Boost 周期 |
| `-j` | 任务数量 |
| `-l` | 手动指定任务 |
| `-c` | 输出计算结果 |

例如：

```bash
python3 mlfq.py -n 3 -q 10 -a 1 -B 100 -j 3 -c
```

**复现 Example 2**。每个任务按「到达时间, CPU 时长, I/O 间隔」填写，间隔 0 表示没有 I/O。先去掉 `-c` 手算，再加回来核对。

~~~bash
python3 mlfq.py -n 3 -q 10 -a 1 -l 0,50,0:25,5,0 -c
~~~

## 四、期末考试需要掌握什么？

- [ ] 能复述 MLFQ 的五条最终规则
- [ ] 能手画 MLFQ 调度时间线
- [ ] 能计算 Turnaround Time 和 Response Time
- [ ] 能区分 CPU-bound 和 I/O-bound
- [ ] 能解释 Starvation 和 Priority Boost 的关系
- [ ] 能解释累计配额如何防止 Gaming the Scheduler
- [ ] 能区分 Time Slice 和 Allotment
- [ ] 能说明 MLFQ 如何近似 SJF

## 五、一句话总结

**MLFQ = Priority Scheduling + Round Robin + Dynamic Priority Adjustment + Priority Boost。**

它最重要的思想不是多级队列本身，而是 **Feedback（反馈）**：操作系统通过观察进程过去的 CPU 使用行为，预测其未来行为，并据此动态调整调度策略。
