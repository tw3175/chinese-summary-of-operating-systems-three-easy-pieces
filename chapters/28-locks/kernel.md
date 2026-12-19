# COMS 4118 · 内核代码里怎么选锁？

[第 28 章](summary.md) · [计数器实验](lab.md)

先确认哪些路径会并发访问同一份数据，再确认这些路径能否睡眠。以下片段独立使用，按常规非 PREEMPT_RT Linux 内核讨论。

因为 Linux Kernel 已经实现了各种同步机制，你通常不需要自己实现 TAS Lock、Ticket Lock 或 Futex。

[CAS 复习与汇编阅读重点](cas.md) · 练习区分返回旧值与返回成功标志的接口。

## 一、本章学习优先级

针对 COMS 4118 的内核编程作业，我建议这样分配精力：

| 章节 | 内容 | 重要程度 |
| --- | --- | --- |
| 28.1 | 锁的基本思想 | ★★★★★ |
| 28.2 | Pthread Locks | ★★★ |
| 28.3–4 | 锁的实现与评价 | ★★★ |
| 28.5 | 关闭中断 | ★★★★ |
| 28.6 | 普通读写实现锁的错误 | ★★★★★ |
| 28.7 | Test-And-Set | ★★★ |
| 28.8 | Spin Lock | ★★★★★ |
| 28.9 | Compare-And-Swap | ★★★ |
| 28.10 | LL/SC | ★★ |
| 28.11 | Fetch-And-Add / Ticket Lock | ★★ |
| 28.12–13 | Spinning / Yield | ★★★ |
| 28.14 | 等待队列与休眠 | ★★★★ |
| 28.15 | Futex | ★★ |
| 28.16 | Two-Phase Lock | ★★ |

这是针对内核编程实践的优先级，而不是 Jason Nieh 期末考试的考点预测。

## 二、真正需要掌握的 Linux Kernel API

OSTEP 主要讲解锁的原理，而你写内核代码时，更需要掌握以下接口。

### 1. Mutex

```c
#include <linux/mutex.h>

static DEFINE_MUTEX(my_lock);

mutex_lock(&my_lock);

// Critical Section

mutex_unlock(&my_lock);
```

获取失败时可能休眠，因此不能在中断上下文或其他不允许休眠的上下文中使用。

### 2. Spinlock

```c
#include <linux/spinlock.h>

static DEFINE_SPINLOCK(my_lock);

spin_lock(&my_lock);

// Critical Section

spin_unlock(&my_lock);
```

持有普通内核 spinlock 时，不应该执行可能导致休眠的操作。

### 3. Spinlock + Interrupt Control

```c
unsigned long flags;

spin_lock_irqsave(&my_lock, flags);

// Critical Section

spin_unlock_irqrestore(&my_lock, flags);
```

如果本地硬中断处理程序也会获取同一把锁，中断打断持锁者后会一直等它释放，持锁者却无法继续执行。`spin_lock_irqsave()` 除了获取锁，还保存并关闭当前 CPU 的本地中断，释放锁时恢复原来的中断状态。

### 4. Atomic Operations

```c
#include <linux/atomic.h>

atomic_t counter = ATOMIC_INIT(0);

atomic_inc(&counter);
atomic_dec(&counter);
atomic_read(&counter);
```

### 5. Read-Write Lock

```c
static DEFINE_RWLOCK(lock);

read_lock(&lock);
read_unlock(&lock);

write_lock(&lock);
write_unlock(&lock);
```

允许多个读者同时访问，但写者需要独占访问。

## 三、与你之前 COMS 4118 作业的关系

| 作业 | 锁的实际用途 |
| --- | --- |
| HW4 Oven Scheduler | 保护调度队列、共享调度状态 |
| HW6 EZFS | 保护共享文件系统元数据、inode、bitmap 等 |
| 内核 System Call 编程 | 保护共享内核数据结构 |
| 进程管理 | 保护共享进程状态和数据结构 |

这些是典型的同步需求，具体采用哪种锁仍需根据作业要求和执行上下文决定。

## 四、你现在应该怎么学

考虑到你正在集中补习 OSTEP，而且 COMS 4118 期末临近，我建议这一章花 **30–45 分钟**，重点理解：

- 为什么需要锁。
- Mutex 和 Spinlock 的区别。
- 为什么持有 Spinlock 时不能休眠。
- 为什么关闭中断不能解决多核互斥问题。
- 如何确定临界区和锁的保护范围。
- 如何避免 Deadlock。

TAS、CAS、LL/SC、Ticket Lock 的具体实现可以暂时略读。

**对于现阶段的你，会正确使用 Linux Kernel 的锁，比会从零实现一把锁更加重要。** 等以后系统学习 HFT 和低延迟 C++ 编程，再回来深入研究原子指令、内存序和无锁数据结构。

## 自测

- 关本地中断能挡住另一颗 CPU 吗？不能。跨核互斥仍需要锁或其他同步机制。
- 两个字段必须一起变化时，分别执行原子加法够吗？读者仍可能看见更新到一半的状态。可以让所有访问路径用同一把锁保护这两个字段。
- 为什么持有自旋锁时不能睡眠？常规内核持有自旋锁时禁止抢占，不能调用可能调度睡眠的函数。若必须睡眠，先确认上下文允许，再考虑 mutex。
- 两条路径都要获取 A 和 B，如何避免循环等待？统一按 A、B 的顺序获取，按 B、A 的顺序释放。
