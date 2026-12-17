# OSTEP Chapter 7 — Scheduling: Introduction（CPU 调度导论）

[教材原文 · Scheduling: Introduction](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-sched.pdf)

这一章主要介绍**操作系统如何决定下一个运行的进程是谁**，也就是 CPU Scheduling（CPU 调度）。

从第 4 章到第 7 章，依次回答四个问题：

- Chapter 4：什么是进程（Process）？
- Chapter 5：如何通过 `fork()`、`exec()`、`wait()` 操作进程？
- Chapter 6：如何通过 Limited Direct Execution 实现 CPU 虚拟化？
- Chapter 7：当多个进程都需要 CPU 时，应该让谁先运行？

Chapter 6 讲的是调度的 **Mechanism（机制）**，而 Chapter 7 讲的是调度的 **Policy（策略）**。

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| 7.1 Workload Assumptions | 工作负载假设 | 1–2 | ★★★ |
| 7.2 Scheduling Metrics | 调度评价指标 | 2 | ★★★★★ |
| 7.3 First In, First Out | FIFO 先来先服务 | 2–4 | ★★★★★ |
| 7.4 Shortest Job First | SJF 最短任务优先 | 4–5 | ★★★★★ |
| 7.5 Shortest Time-to-Completion First | STCF 最短剩余时间优先 | 5–6 | ★★★★★ |
| 7.6 A New Metric: Response Time | 响应时间 | 6–7 | ★★★★★ |
| 7.7 Round Robin | RR 时间片轮转 | 7–9 | ★★★★★ |
| 7.8 Incorporating I/O | 考虑 I/O 的调度 | 9–10 | ★★★★★ |
| 7.9 No More Oracle | 无法预测任务运行时间 | 10 | ★★★★ |
| 7.10 Summary | 本章总结 | 11 | ★★★ |
| Homework | Python 调度模拟实验 | 13 | ★★★★ |

星级仅供复习参考。

## 二、每个部分讲了什么？

### 7.1 Workload Assumptions（工作负载假设）

为了简化调度问题，教材首先提出五个理想化假设：

1. 所有任务的运行时长相同。
2. 所有任务同时到达。
3. 任务一旦开始运行，就必须运行至结束。
4. 所有任务只使用 CPU，不进行 I/O。
5. 操作系统提前知道每个任务的运行时长。

随着本章推进，这五个假设将被逐步取消，使调度模型越来越接近真实操作系统。

### 7.2 Scheduling Metrics（调度评价指标）

如何评价一个调度算法的好坏？

首先引入 Turnaround Time（周转时间）。

$$
T_{\text{turnaround}}=T_{\text{completion}}-T_{\text{arrival}}
$$

| 变量 | 含义 |
|--------|--------|
| Arrival Time | 任务到达时间 |
| Completion Time | 任务完成时间 |
| Turnaround Time | 从到达到完成的总时间 |
| Burst Time | 任务所需的 CPU 执行时间 |
| Waiting Time | 在就绪队列中等待的总时间 |
| Response Time | 到达后等待第一次运行的时间 |

例如，一个进程在第 2 秒到达，第 5 秒首次运行，第 12 秒结束。

- 周转时间 = 12 − 2 = **10 s**
- 响应时间 = 5 − 2 = **3 s**
- 无 I/O 时，等待时间 = 周转时间 − CPU 执行时间。发生阻塞时，还要扣除阻塞时间。

### 7.3 First In, First Out（FIFO）

也称为 FCFS（First Come, First Served）。

先到达的任务先运行，运行结束后才执行下一个任务。

假设三个进程同时到达：

| Process | Arrival Time | Burst Time |
|--------|--------|--------|
| A | 0 | 100 |
| B | 0 | 10 |
| C | 0 | 10 |

**FIFO Scheduling**

`0 → A → 100 → B → 110 → C → 120`

平均周转时间（秒）

$$
\frac{100+110+120}{3}=110
$$

优点：实现简单。

缺点：短任务可能被长任务阻塞。

这种现象称为 **Convoy Effect（护航效应）**。

### 7.4 Shortest Job First（SJF）

优先执行运行时间最短的任务。

继续使用刚才的例子。

**SJF Scheduling**

`0 → B → 10 → C → 20 → A → 120`

平均周转时间（秒）

$$
\frac{10+20+120}{3}=50
$$

当所有任务同时到达、运行时长已知时，SJF 可以最小化平均周转时间。

但是 SJF 是 **Non-preemptive（非抢占式）** 调度算法。

如果一个长任务已经开始执行，即使有更短的任务到达，也不能中断它。

### 7.5 Shortest Time-to-Completion First（STCF）

也称为：

- PSJF（Preemptive Shortest Job First）
- SRTF（Shortest Remaining Time First）

STCF 是 SJF 的抢占式版本。

它始终选择剩余执行时间最短的就绪任务。

假设：

| Process | Arrival Time | Burst Time |
|--------|--------|--------|
| A | 0 | 100 |
| B | 10 | 10 |
| C | 10 | 10 |

| 策略 | CPU 时间线（秒） | 平均周转时间 |
| --- | --- | --- |
| SJF | `0 → A → 100 → B → 110 → C → 120` | [100 + (110 − 10) + (120 − 10)] / 3 ≈ **103.33 s** |
| STCF | `0 → A → 10 → B → 20 → C → 30 → A → 120` | [120 + (20 − 10) + (30 − 10)] / 3 = **50 s** |

第 10 秒时，A 还需要 90 秒，B、C 各需 10 秒。两者同长，约定 B 先运行。

当 B 和 C 到达时，操作系统暂停 A，执行更短的任务，随后恢复 A。

这里就用到了上一章学习的知识：

- Timer Interrupt（时钟中断）
- Context Switch（上下文切换）
- Preemption（抢占）
- Scheduler（调度器）

### 7.6 A New Metric: Response Time（响应时间）

周转时间短，不代表用户体验好。

例如，你打开一个浏览器，即使网页需要很长时间才能加载完成，你也希望浏览器立即响应你的操作。

因此，引入另一个指标：

$$
T_{\text{response}}=T_{\text{firstrun}}-T_{\text{arrival}}
$$

注意两者的区别：

| 指标 | 衡量什么 |
|--------|--------|
| Turnaround Time | 多久能够完成 |
| Response Time | 多久能够开始运行 |

SJF 和 STCF 在教材的理想条件下能够优化平均周转时间，但不一定能提供良好的响应时间。

### 7.7 Round Robin（RR，时间片轮转）

RR 将 CPU 时间划分为 Time Slice（时间片），也称为 Scheduling Quantum。

每个进程轮流运行一个时间片。如果没有运行完，就重新进入就绪队列等待下一轮。

假设 A、B、C 同时到达，各需要 5 秒 CPU 时间。

**RR 实验**　按 A、B、C 的顺序轮转，忽略切换开销。时间片为 2 秒时，执行顺序为 `A B C | A B C | A B C`，最后一轮每个任务只需 1 秒。

| 时间片（秒） | A、B、C 完成时刻（秒） | 平均响应（秒） | 平均周转（秒） | 进程间切换次数 |
| --- | --- | --- | --- | --- |
| 1 | 13、14、15 | 1 | 14 | 14 |
| 2 | 13、14、15 | 2 | 14 | 8 |
| 3 | 11、13、15 | 3 | 13 | 5 |
| 5 | 5、10、15 | 5 | 10 | 2 |

时间片从 2 秒缩短到 1 秒，首次响应更快，平均周转时间保持不变，切换次数却多了 6 次。

| 时间片 | 优点 | 缺点 |
|--------|--------|--------|
| 太短 | 响应快 | 上下文切换开销大 |
| 太长 | 切换开销小 | 响应慢 |
| 无限长 | 退化为 FIFO | 交互体验差 |

Context Switch 的开销不仅来自保存和恢复寄存器，还可能涉及 CPU Cache、TLB 和 Branch Predictor 的性能损失。

### 7.8 Incorporating I/O（考虑输入输出）

许多进程会交替进行 CPU 计算和 I/O。

例如，进程 A 需要读取磁盘文件。在等待磁盘返回数据时，CPU 可以执行进程 B。

假设 A 先计算 10 ms，等待 I/O 20 ms，再计算 10 ms。B 需要 20 ms CPU 时间。下表每格 10 ms。

| 时间（ms） | 0–10 | 10–20 | 20–30 | 30–40 | 40–50 | 50–60 |
| --- | --- | --- | --- | --- | --- | --- |
| A 的 I/O | — | 进行中 | 进行中 | — | — | — |
| CPU 空等 | A | 空闲 | 空闲 | A | B | B |
| CPU 与 I/O 重叠 | A | B | B | A | 已完成 | 已完成 |

让 B 利用 A 阻塞的时间，两个任务的总完成时间从 60 ms 缩短到 40 ms。

这里涉及 Chapter 4 中学习的进程状态转换。

![就绪、运行与阻塞状态转换](images/states.svg)

当进程发出阻塞式 I/O 请求时，操作系统可以调度其他进程。I/O 完成后，设备中断可以通知操作系统，使原进程重新进入 Ready 状态。

这样能够提高 CPU 和 I/O 设备的利用率。

### 7.9 No More Oracle（无法预知未来）

SJF 和 STCF 有一个根本性的问题：

**操作系统怎么知道一个程序还需要运行多久？**

例如：

```c
while (1) {
    // Do something
}
```

操作系统通常无法提前确定程序的执行时间。

因此，需要设计一种能够根据进程历史行为动态调整优先级的调度算法。

这就引出了下一章：

**MLFQ（Multi-Level Feedback Queue，多级反馈队列）。**

### 7.10 Summary（总结）

本章的核心是不同调度目标之间的 Trade-off（权衡）。

## 三、四种调度算法对比

| 特征 | FIFO | SJF | STCF | RR |
|--------|--------|--------|--------|--------|
| 调度依据 | 到达顺序 | 任务长度 | 剩余时间 | 时间片 |
| 抢占式 | 否 | 否 | 是 | 是 |
| 需要预知运行时长 | 否 | 是 | 是 | 否 |
| 周转时间 | 一般 | 优秀\* | 优秀\* | 可能较差 |
| 响应时间 | 一般 | 可能较差 | 可能较差 | 较好 |
| 公平性 | 按到达顺序 | 较差 | 较差 | 较好 |
| 实现难度 | 低 | 低 | 中 | 低 |

\*指满足相应理想化假设的情况。

## 四、调度算法交互实验

下载 [CPU 调度模拟器](simulator.html)（打开文件页后点击 Download raw file），用浏览器打开即可离线运行。

1. 默认载入 7.5 的例题。切换 SJF 和 STCF，观察 A 在第 10 秒是否继续运行。
2. 点击「RR 实验」，依次输入 1、2、3、5，核对 7.7 的表格。
3. 修改到达时间和运行时长，先手画甘特图，再核对各进程的完成、周转、等待和响应时间。图中以标注的起止时间为准。

假设单核 CPU、无 I/O、无上下文切换开销，时间单位为秒。同等优先级按到达时间及进程编号处理；RR 中同时到达的新任务先于时间片耗尽的任务入队。

## 五、必须掌握的英文术语

| 英文 | 中文 |
|--------|--------|
| Scheduler | 调度器 |
| Scheduling Policy | 调度策略 |
| Workload | 工作负载 |
| Turnaround Time | 周转时间 |
| Response Time | 响应时间 |
| Waiting Time | 等待时间 |
| Burst Time | CPU 执行时长 |
| Preemptive | 抢占式 |
| Non-preemptive | 非抢占式 |
| Convoy Effect | 护航效应 |
| Time Slice | 时间片 |
| Scheduling Quantum | 调度时间片 |
| Run Queue | 运行队列 |
| Amortization | 摊销 |
| CPU Utilization | CPU 利用率 |
| Fairness | 公平性 |
| Starvation | 饥饿 |

## 六、COMS 4118 期末复习重点

- [ ] 能够手动画出 FIFO、SJF、STCF、RR 的 Gantt Chart（甘特图）。
- [ ] 能够计算平均 Turnaround Time、Response Time 和 Waiting Time。
- [ ] 理解抢占式与非抢占式调度的区别。
- [ ] 理解时间片大小与上下文切换开销的关系。
- [ ] 理解 I/O 阻塞与进程调度之间的关系。
- [ ] 理解为什么真实操作系统不能直接依赖 SJF。

**一句话总结：Chapter 6 解决 CPU 如何切换进程，Chapter 7 解决 CPU 应该切换到哪个进程。**
