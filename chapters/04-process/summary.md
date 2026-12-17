这是经典操作系统教材 **《Operating Systems: Three Easy Pieces》（OSTEP）** 的第 4 章：

# The Abstraction: The Process（抽象：进程）

这一章是 CPU Virtualization（CPU 虚拟化）的入门章节，主要解决一个问题：

**计算机只有有限数量的 CPU，操作系统如何让多个程序看起来同时运行，并且让每个程序感觉自己独占 CPU？**

我看了原文，共 13 页，正文分为 6 个小节，后面附有参考文献和模拟实验。

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| Introduction | CPU 虚拟化、分时复用 | 1–2 | ★★★★★ |
| 4.1 The Abstraction: A Process | 进程的定义 | 2–3 | ★★★★★ |
| 4.2 Process API | 进程管理接口 | 3 | ★★★★ |
| 4.3 Process Creation | 进程如何创建 | 4–5 | ★★★★★ |
| 4.4 Process States | 进程状态及转换 | 5–7 | ★★★★★ |
| 4.5 Data Structures | 进程相关数据结构 | 7–9 | ★★★★★ |
| 4.6 Summary | 本章总结 | 9–10 | ★★★ |
| Homework | Python 进程模拟实验 | 12–13 | ★★★★ |

## 二、每个部分讲了什么

### 1\. CPU Virtualization（CPU 虚拟化）

操作系统通过分时复用（Time Sharing），让多个进程轮流使用 CPU。

单核 CPU 的执行时间线（示意）

![单核 CPU 轮流执行 P1、P2 和 P3](images/timeline.svg)

两个核心概念：

- **Mechanism（机制）**：如何切换进程？例如 Context Switch。
- **Policy（策略）**：接下来运行哪个进程？例如 Scheduling Algorithm。

### 2\. 4.1 什么是进程？

Program 是静态的程序，Process 是程序运行时的实例。

一个进程包含以下信息：

![进程的地址空间、寄存器和 I/O 信息](images/process.svg)

以下以 xv6 的 `struct proc` 为例，说明内核为每个进程保存了哪些信息。图中地址空间里的 Stack 是用户栈。

#### 1. Kernel Stack（内核栈）

每个进程都有自己的内核栈，用于存储该进程在**内核态执行代码时**产生的临时数据，包括：

- 函数的局部变量
- 函数调用的返回地址
- 临时保存的寄存器
- 内核函数的调用栈

例如，用户程序调用 `read()` 进入内核后，处理这次读取请求的内核函数就会使用该进程的 Kernel Stack。

同一个进程拥有用户栈和内核栈，分别服务于用户态和内核态的函数执行。

#### 2. Context（上下文）

Context 是操作系统进行**进程上下文切换（Context Switch）**时保存的寄存器状态。

例如，CPU 正在执行进程 A，现在需要切换到进程 B。内核会先保存进程 A 的 Context，以便下次恢复执行。

Context 通常包含：

- Stack Pointer（栈指针）
- 恢复执行所需的地址
- 上下文切换需要保存的其他寄存器

这样，下次进程 A 获得 CPU 时，就可以从之前暂停的位置继续执行。

**Context 可以理解为进程内核执行状态的存档。**

#### 3. Trap Frame（陷阱帧）

Trap Frame 用于保存进程从**用户态进入内核态时的用户态寄存器状态**。

进入内核态的原因包括系统调用、异常和中断。

##### Context 和 Trap Frame 的区别

| 比较项 | Context | Trap Frame |
| --- | --- | --- |
| 保存时机 | 进程切换时 | 从用户态陷入内核时 |
| 保存内容 | 内核执行上下文 | 用户态寄存器状态 |
| 主要目的 | 恢复进程的内核执行 | 恢复用户程序执行 |
| 涉及进程切换 | 是 | 不一定 |
| 涉及用户态与内核态切换 | 不一定 | 是 |

**注意：进入内核态不代表一定会切换进程。**

#### 4. Open Files（打开的文件）

操作系统需要记录每个进程当前打开了哪些文件。

例如：

```c
int fd = open("hello.txt", O_RDONLY);
```

调用成功后，操作系统会在该进程的文件描述符表中添加对应记录。

在 xv6 的 `struct proc` 中，文件描述符表定义如下：

```c
struct file *ofile[NOFILE];
```

数组下标就是文件描述符（File Descriptor，FD），数组元素是指向打开文件对象的指针。

文件对象还会记录读写权限、当前文件偏移量等信息。

#### 5. 四者总结

| 数据结构 | 一句话理解 |
| --- | --- |
| Kernel Stack | 内核执行函数时使用的栈 |
| Context | 进程切换时保存的内核执行状态 |
| Trap Frame | 进入内核时保存的用户态执行状态 |
| Open Files | 进程当前打开的文件记录 |

**Kernel Stack 是执行空间，Context 和 Trap Frame 是状态存档，Open Files 是资源记录。**

### 3\. 4.2 Process API（进程接口）

对应到 Linux 中，你会接触以下接口：

| 功能 | Linux 接口举例 |
|--------|--------|
| 创建进程 | `fork()` |
| 执行新程序 | `execve()` |
| 退出进程 | `exit()` |
| 等待子进程 | `wait()` |
| 发送信号 | `kill()` |
| 获取进程 ID | `getpid()` |

这一节只介绍概念，具体编程将在后续章节展开。

### 4\. 4.3 Process Creation（进程创建）

磁盘上的可执行程序如何变成进程？

![从可执行文件到程序入口的五个步骤](images/creation.svg)

### 5\. 4.4 Process States（进程状态）

这是本章最重要的部分之一，也是理解 Scheduler 的基础。

![进程在 Running、Ready 和 Blocked 之间的状态转换](images/states.svg)

注意 Ready 和 Blocked 的区别：

- Ready：想运行，但没有分配到 CPU。
- Blocked：即使分配 CPU，目前也无法继续执行。
- Running：正在执行指令。

### 6\. 4.5 Data Structures（数据结构）

操作系统如何记录每一个进程的信息？

通过 PCB（Process Control Block，进程控制块）。

教材使用 xv6 的 `struct proc` 举例。在 Linux 中，对应的核心结构是 `struct task_struct`。

| 信息 | 作用 |
|--------|--------|
| PID | 进程编号 |
| State | 进程状态 |
| Parent | 父进程 |
| Context | 保存寄存器上下文 |
| Kernel Stack | 内核栈 |
| Open Files | 打开的文件 |
| Trap Frame | 保存陷入内核时的相关状态 |

理解这些数据结构之后，就可以进一步学习进程切换和调度。

## 三、与 COMS 4118 的关系

结合你之前学习 COMS 4118 时遇到的 Scheduler、Context Switch、文件描述符和 inode 等概念，这一章非常适合用来重新建立操作系统的基础知识。

| 知识点 | 本章是否涉及 |
|--------|--------|
| Process | 是 |
| PCB / task\_struct | 是，概念层面 |
| Context Switch | 初步介绍 |
| CPU Scheduling | 初步介绍 |
| System Call 实现 | 尚未展开 |
| Linux Kernel 编程 | 尚未展开 |
| Virtual Memory | 尚未展开 |
| File System | 尚未展开 |

## 四、接下来的阅读顺序

| 章节 | 内容 |
|--------|--------|
| Chapter 4 | [The Process](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-intro.pdf) |
| Chapter 5 | [Process API](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-api.pdf) |
| Chapter 6 | [Limited Direct Execution](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-mechanisms.pdf) |
| Chapter 7 | [CPU Scheduling](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-sched.pdf) |
| Chapter 8 | [Multi-Level Feedback Queue](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-sched-mlfq.pdf) |
| Chapter 9 | [Lottery Scheduling](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-sched-lottery.pdf) |
| Chapter 10 | [Multiprocessor Scheduling](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-sched-multi.pdf) |

**第四章基本不要求你编写 C 代码。** 它主要是建立概念，课后实验也是使用 Python 模拟器观察进程运行。

如果你想系统地重新学习操作系统，可以从这一章开始逐页精读，不必直接进入复杂的 Linux 内核源代码。

---

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-intro.pdf) · [返回目录](../../README.md)
