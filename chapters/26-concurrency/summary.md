# OSTEP 第 26 章：Concurrency: An Introduction（并发导论）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/threads-intro.pdf) · [官方 t0.c、t1.c 源码与实测](threads-intro.md) · [线程编程答疑与实测](lab.md) · [丢失更新模拟器](simulator.html)（下载 HTML 后打开）

前面学习的 CPU Scheduling、Virtual Memory 都属于 **Virtualization（虚拟化）**。从这一章开始，正式进入 OSTEP 的第二大核心主题：**Concurrency（并发）**。

这一章主要解决以下问题：

- 什么是 Thread（线程）？
- Thread 和 Process 有什么区别？
- 为什么需要多线程？
- 多线程如何共享地址空间？
- 什么是 Race Condition（竞态条件）？
- 什么是 Critical Section（临界区）？
- 为什么需要 Atomicity（原子性）？

## 一、Thread（线程）的基本概念

此前我们学习的 Process，默认只有一个执行流，即只有一个 Program Counter（PC）。

而一个多线程进程可以拥有多个执行流，每个线程都可以独立执行指令。

~~~text
单线程进程   [代码 | 全局数据 | 堆 | 空闲空间 | 主线程栈]
多线程进程   [代码 | 全局数据 | 堆 | 线程 B 栈 | 线程 A 栈 | 主线程栈]
~~~

图 26.1 的简化布局。各线程使用独立的栈，但栈仍位于同一地址空间。若一个线程把局部变量地址传给另一个线程，要保证对象仍然存活并正确同步。

同一个 Process 中的线程共享：

- Code Segment
- Data Segment / BSS
- Heap
- Page Table
- Open File Descriptors

但是每个 Thread 独立拥有：

- Program Counter（PC）
- Registers（寄存器状态）
- Stack Pointer（SP）
- Stack（栈）
- Thread Control Block（TCB）

注意，每个线程有自己的 Stack，但这些 Stack 仍然位于同一个虚拟地址空间内，并不是硬件层面相互隔离的。

### Process 和 Thread 的区别

| 属性 | Process | 同一 Process 内的 Thread |
|--------|--------|--------|
| 地址空间 | 独立 | 共享 |
| Page Table | 通常独立 | 共享 |
| Heap | 独立 | 共享 |
| Stack | 独立 | 每个线程独立 |
| PC | 独立 | 独立 |
| Registers | 独立 | 独立 |
| 数据通信 | IPC、共享内存等 | 直接访问共享变量 |
| 上下文切换 | 通常开销较大 | 通常开销较小 |

联系之前学习的 TLB、Page Table 和 COW：

当两个线程属于同一个进程时，相同的 VPN 通常映射到相同的 PFN。因此，一个线程修改共享内存，另一个线程也能够访问修改后的数据，不需要像 `fork()` 那样通过 COW 创建独立页面。

同一进程内部进行 Thread Context Switch 时，通常也不需要切换 Page Table。

---

## 二、26.1 Why Use Threads?

使用线程主要有两个原因。

### 1\. Parallelism（并行计算）

假设有一个包含 100 万个元素的数组，需要对每个元素加 1。

单线程处理下标 0–999999。四个线程可各处理 250000 个元素，按左闭右开区间划分为 `[0, 250000)`、`[250000, 500000)`、`[500000, 750000)`、`[750000, 1000000)`。

如果任务能够均匀拆分，且忽略同步和内存访问等额外开销，理论上可以获得接近 4 倍的加速。

### 2\. Avoid Blocking（避免阻塞）

例如，一个 Web Server 有三个线程。

![阻塞与调度](images/blocking.svg)

Thread 1 等待磁盘或者网络 I/O 时，CPU 可以调度 Thread 2 和 Thread 3。

即使只有一个 CPU Core，多线程也具有价值。

| 概念 | 含义 |
|--------|--------|
| Concurrency | 多个任务在重叠的时间段内推进 |
| Parallelism | 多个任务在同一时刻实际执行 |

单核 CPU 可以实现 Concurrency，多核 CPU 可以实现 Parallelism。

---

## 三、26.2 An Example: Thread Creation

下面是根据教材示例改写的、可以直接在你的 WSL 中运行的代码。

```c
#include <stdio.h>
#include <pthread.h>

void *mythread(void *arg) {
    printf("%s\n", (char *)arg);
    return NULL;
}

int main() {
    pthread_t p1, p2;

    printf("main: begin\n");

    pthread_create(&p1, NULL, mythread, "A");
    pthread_create(&p2, NULL, mythread, "B");

    pthread_join(p1, NULL);
    pthread_join(p2, NULL);

    printf("main: end\n");

    return 0;
}
```

编译运行：

```bash
gcc -Wall -pthread test.c -o test
./test
```

可能输出：

```text
main: begin
A
B
main: end
```

也可能输出：

```text
main: begin
B
A
main: end
```

[完整程序 hello.c](hello.c) 包含错误检查。[实验讲义](lab.md)解释函数指针、参数生命周期和删除 join 的后果。

### 3.1 pthread\_create()

函数原型：

```c
int pthread_create(
    pthread_t *thread,
    const pthread_attr_t *attr,
    void *(*start_routine)(void *),
    void *arg
);
```

| 参数 | 含义 |
|--------|--------|
| `thread` | 保存新线程的标识符 |
| `attr` | 线程属性，NULL 表示默认属性 |
| `start_routine` | 新线程要执行的函数指针 |
| `arg` | 传给该函数的参数 |

例如：

```c
pthread_create(&p1, NULL, mythread, "A");
```

相当于创建一个新的执行流，让它执行：

```c
mythread("A");
```

但与普通函数调用不同，调用者不需要等待 `mythread()` 执行结束。

### 3.2 pthread\_join()

```c
pthread_join(p1, NULL);
```

等待线程 `p1` 执行结束。

它与之前学习的 `wait()` 有些类似。

| Process API | Thread API |
|--------|--------|
| `fork()` | `pthread_create()` |
| `wait()` / `waitpid()` | `pthread_join()` |
| `exit()` | `pthread_exit()`（仅结束调用线程） |
| `getpid()` | `pthread_self()` |

这些接口只是功能上近似，并非完全等价。

特别注意：先创建的线程不一定先执行。具体执行顺序由 Scheduler 决定。

---

## 四、26.3 Why It Gets Worse: Shared Data

这是本章最重要的部分。

假设两个线程分别对同一个全局变量执行 1000 万次加 1。

```c
#include <stdio.h>
#include <pthread.h>

volatile int counter = 0;

void *worker(void *arg) {
    for (int i = 0; i < 10000000; i++) {
        counter++;
    }
    return NULL;
}

int main() {
    pthread_t t1, t2;

    pthread_create(&t1, NULL, worker, NULL);
    pthread_create(&t2, NULL, worker, NULL);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);

    printf("counter = %d\n", counter);

    return 0;
}
```

理论上预期的结果：

$$
10,000,000+10,000,000=20,000,000
$$

但是实际运行可能得到不同的数值，而且往往小于 2000 万。

例如：

```text
counter = 12352143
```

为什么？

因为 `counter++` 并不是一个有原子性保证的操作。

---

## 五、26.4 The Heart of the Problem: Uncontrolled Scheduling

### 5.1 counter++ 在底层发生了什么？

```c
counter++;
```

可能被编译成类似下面的三条 x86 指令：

```asm
mov counter, %eax
add $1, %eax
mov %eax, counter
```

分别对应：

| 操作 | 含义 |
|--------|--------|
| Load | 从内存读取 counter 到寄存器 |
| Modify | 寄存器中的值加 1 |
| Store | 将寄存器中的值写回内存 |

这就是 **Read-Modify-Write（RMW）**。

假设 `counter = 50`，两个线程分别执行一次 `counter++`。

#### [六步模拟：逐条执行两次自增](simulator.html)

| 步骤 | 动作 | T1 寄存器 | T2 寄存器 | 共享 counter |
| --- | --- | --- | --- | --- |
| 1 | T1 读 | 50 | — | 50 |
| 2 | T1 加一 | 51 | — | 50 |
| 3 | T2 读 | 51 | 50 | 50 |
| 4 | T2 加一 | 51 | 51 | 50 |
| 5 | T1 写回 | 51 | 51 | 51 |
| 6 | T2 写回 | 51 | 51 | 51 |

这就是 **Lost Update（更新丢失）**。

注意，这里的两个 EAX 并不是说单核 CPU 拥有两套物理 EAX 寄存器，而是 Context Switch 会保存和恢复各线程的寄存器状态。

即使只有一个 CPU Core，也会发生这种问题。

### 5.2 四个重要概念

| 概念 | 中文 | 含义 |
|--------|--------|--------|
| Race Condition | 竞态条件 | 正确性依赖执行时序 |
| Data Race | 数据竞争 | 未正确同步的冲突内存访问，至少一次为写入 |
| Critical Section | 临界区 | 需要同步保护的代码区域 |
| Mutual Exclusion | 互斥 | 同一时刻最多一个线程进入受同一互斥机制保护的临界区 |

在这个例子中：

```c
counter++;
```

就是需要保护的 Critical Section。

另外，按照现代 C 语言标准，未同步的普通变量数据竞争属于 Undefined Behavior。即使使用 `volatile`，也不能保证线程安全。

---

## 六、26.5 The Wish for Atomicity（原子性）

我们希望 `counter++` 在其他线程看来是一个不可分割的操作。

这就是 **Atomicity（原子性）**。

### 6.1 使用 Lock（锁）

```c
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
```

将原来的代码：

```c
counter++;
```

修改为：

```c
pthread_mutex_lock(&lock);

counter++;

pthread_mutex_unlock(&lock);
```

![互斥访问](images/mutex.svg)

即使 Thread 1 在临界区中发生 Context Switch，Thread 2 也不能获得同一把锁并进入临界区。

因此，**Lock 并不是禁止 Context Switch，而是限制其他线程访问受保护的资源。**

### 6.2 Hardware Support（硬件支持）

CPU 提供了一些能够实现原子操作的指令和机制。

| 机制 | 作用 |
|--------|--------|
| Test-and-Set | 原子地读取并设置变量 |
| Compare-and-Swap（CAS） | 比较并有条件地修改变量 |
| Fetch-and-Add | 原子地增加变量并返回旧值 |
| Load-Linked / Store-Conditional | 有条件地完成原子更新 |

操作系统和线程库可以利用这些硬件机制实现更复杂的同步工具。

在现代 C 中，还可以使用：

```c
#include <stdatomic.h>

atomic_int counter = 0;
```

然后执行：

```c
atomic_fetch_add(&counter, 1);
```

对于单个计数器，不一定需要使用 Mutex。

---

## 七、26.6 One More Problem: Waiting For Another

并发编程不仅需要解决共享资源访问问题，还需要解决线程之间的执行依赖。

例如，Thread 1 负责生产数据，Thread 2 负责处理数据。

![等待与通知](images/signal.svg)

Thread 2 必须等待 Thread 1 完成生产，才能处理数据。

这就引出了后续章节的内容：

| 同步机制 | 主要用途 |
|--------|--------|
| Mutex | 互斥访问 |
| Spinlock | 自旋等待锁 |
| Condition Variable | 等待某个条件成立 |
| Semaphore | 资源计数与线程同步 |
| Barrier | 等待多个线程到达同步点 |

---

## 八、26.7 Summary: Why in OS Class?

为什么操作系统课程需要学习并发？

因为 Kernel 本身就是一个高度并发的系统。

例如，两个进程同时调用：

```c
write(fd, buffer, size);
```

Kernel 可能需要修改相同的文件系统数据结构。

如果缺乏同步机制，就可能导致文件大小更新错误、磁盘块重复分配或者 inode 信息不一致。

操作系统中大量数据结构都需要同步保护。

| Kernel 数据结构 | 潜在并发问题 |
|--------|--------|
| Page Table | 多线程同时修改页面映射 |
| Process List | 同时创建、删除进程 |
| Run Queue | 多个 CPU 同时操作调度队列 |
| Inode | 同时修改文件元数据 |
| Memory Allocator | 同时申请和释放物理页面 |
| File Descriptor Table | 同时打开和关闭文件 |

这也是为什么学习 Linux Kernel 必须掌握 Locks、Atomic Operations 和 Synchronization。

---

## 九、Homework（实验）

[教材实验仓库](https://github.com/remzi-arpacidusseau/ostep-homework/tree/master/threads-intro) · [WSL 复现结果](lab.md)

进入 WSL 实验目录：

```bash
cd ~/projects/operating-systems/ostep-homework/threads-intro
ls -l
```

教材共有 10 道模拟实验题，使用 `x86.py` 模拟线程调度与汇编指令执行。

### 实验一：单线程寄存器变化（Q1）

```bash
python3 x86.py -t 1 -p loop.s -i 100 -R dx -c
```

### 实验二：多线程独立寄存器（Q2–Q3）

```bash
python3 x86.py -p loop.s -t 2 -i 100 -a dx=3,dx=3 -R dx -c
```

改变中断频率：

```bash
python3 x86.py -p loop.s -t 2 -i 3 -r -R dx -a dx=3,dx=3 -c
```

观察两个线程的寄存器状态是否相互影响。

### 实验三：共享内存与 Race Condition（Q4–Q8）

```bash
python3 x86.py -p looping-race-nolock.s -t 1 -M 2000 -c
```

然后使用两个线程：

```bash
python3 x86.py -p looping-race-nolock.s -t 2 -a bx=3 -M 2000 -c
```

随机改变中断时机：

```bash
python3 x86.py -p looping-race-nolock.s -t 2 -M 2000 -i 4 -r -s 0 -c
```

尝试改变 `-s`、`-i` 和 `bx` 的值，观察什么情况下发生 Lost Update。

### 实验四：线程等待（Q9–Q10）

```bash
python3 x86.py -p wait-for-me.s -a ax=1,ax=0 -R ax -M 2000 -c
```

交换两个线程的初始值：

```bash
python3 x86.py -p wait-for-me.s -a ax=0,ax=1 -R ax -M 2000 -c
```

观察 Busy Waiting（忙等待）是否浪费 CPU 时间。

### 参数说明

| 参数 | 含义 |
|--------|--------|
| `-t` | 线程数量 |
| `-p` | 汇编程序文件 |
| `-i` | 中断间隔 |
| `-r` | 随机中断间隔 |
| `-s` | 随机种子 |
| `-R` | 追踪指定寄存器 |
| `-M` | 追踪指定内存地址 |
| `-a` | 初始化寄存器 |
| `-c` | 显示计算结果 |

### 补充实验：在真实 Linux 环境中观察 Race Condition

将前面的共享计数器 C 程序保存为 `test.c`，或直接使用[三种模式的 counter.c](counter.c)，编译命令见[实验讲义](lab.md)。

```bash
gcc -O0 -g -Wall -pthread test.c -o test
```

连续执行十次：

```bash
for i in {1..10}; do ./test; done
```

查看汇编指令：

```bash
objdump -d -S test
```

也可以限制程序在一个可用的 CPU Core 上执行，例如 CPU 0：

```bash
taskset -c 0 ./test
```

验证单核 CPU 是否也会出现 Race Condition。

最后分别使用 Mutex 和 `atomic_int` 修复程序，对比结果。

以上 C 语言代码是为了方便独立编译而改写的教学示例，并非教材源码的逐字复制；实验结果需要在你的实际环境中验证。

---

## 十、本章知识点掌握清单

- [ ] 区分进程与线程，解释页表共享
- [ ] 说明每个线程为何需要独立的栈和寄存器状态
- [ ] 读懂 pthread_create 和 pthread_join
- [ ] 区分并发与并行
- [ ] 拆解 Read-Modify-Write
- [ ] 手推一次 Lost Update
- [ ] 解释 volatile 为什么不能保证原子性
- [ ] 确定临界区和互斥锁的作用域
- [ ] 比较 Mutex 与 atomic_fetch_add
- [ ] 区分互斥与等待条件

## 十一、与 COMS 4118 和 HFT 的关系

这一章非常重要，建议完整掌握，不要跳过。

尤其是对于你学习的 Linux Kernel 和未来希望从事的 HFT Quant Developer：

| 知识点 | 重要程度 |
|--------|--------|
| Thread Context Switch | ★★★★★ |
| Race Condition | ★★★★★ |
| Atomic Operations | ★★★★★ |
| Locks | ★★★★★ |
| Shared Memory | ★★★★★ |
| Synchronization | ★★★★★ |

后续学习 Lock-free Data Structures、Memory Ordering、Cache Coherence 和低延迟并发编程，都需要建立在这一章的基础上。

**本章最核心的逻辑：**

多个线程访问共享数据 → 找出可能冲突的操作 → 划定临界区 → 使用互斥锁或原子操作保护。

[第 27 章 Thread API](https://pages.cs.wisc.edu/~remzi/OSTEP/threads-api.pdf)将正式学习 POSIX Threads 的编程接口。
