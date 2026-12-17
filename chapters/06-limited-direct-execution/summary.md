# Chapter 6 — Mechanism: Limited Direct Execution（受限直接执行）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-mechanisms.pdf) · [第 5 章](../05-process-api/summary.md) · [笔记目录](../../README.md)

前面两章讲了什么是进程，以及如何通过 `fork()`、`exec()`、`wait()` 等系统调用操作进程。

这一章则开始深入操作系统内核，解释一个核心问题：

**操作系统如何让程序直接在 CPU 上运行，同时又不失去对 CPU 的控制权？**

它是理解系统调用（System Call）、用户态（User Mode）、内核态（Kernel Mode）、中断（Interrupt）和上下文切换（Context Switch）的基础，也是学习 Linux Kernel 非常重要的一章。

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| Introduction | CPU 虚拟化的核心挑战 | 1 | ★★★★ |
| 6.1 Basic Technique | 受限直接执行 | 1–2 | ★★★★★ |
| 6.2 Restricted Operations | 特权操作、系统调用、用户态与内核态 | 2–7 | ★★★★★ |
| 6.3 Switching Between Processes | 时钟中断、进程切换、上下文切换 | 7–11 | ★★★★★ |
| 6.4 Worried About Concurrency? | 并发与中断处理 | 12 | ★★★★ |
| 6.5 Summary | 本章总结 | 12 | ★★★ |
| Homework | 系统调用与上下文切换的性能测量 | 15–16 | ★★★★ |

## 二、每个部分讲了什么？

### 6.1 Basic Technique: Limited Direct Execution（受限直接执行）

操作系统需要同时满足两个目标：

- **Performance（性能）：** 让程序高效地使用 CPU。
- **Control（控制）：** 保证操作系统始终拥有对计算机资源的控制权。

Direct Execution 指的是让程序的机器指令直接在 CPU 上执行，而不是由操作系统逐条解释。

但是，如果程序可以无限制地执行，就会产生两个问题：

1. 如何阻止程序执行未经授权的操作？
2. 如果程序一直占用 CPU，操作系统如何夺回控制权？

这就是本章接下来要解决的两个问题。

### 6.2 Problem \#1: Restricted Operations（受限制的操作）

#### 1\. User Mode 和 Kernel Mode

CPU 提供不同的特权级别。

```mermaid
flowchart TB
    U["用户态 · 普通计算和合法内存访问"] -->|"系统调用或陷入"| K["内核态 · 检查权限和执行特权操作"]
    K -->|"恢复用户现场并返回"| U
    K --> H["受保护的硬件资源 · 定时器、页表、设备"]
```

| 操作 | User Mode | Kernel Mode |
|--------|--------|--------|
| 普通算术运算 | 可以 | 可以 |
| 访问合法的用户内存 | 可以 | 可以 |
| 直接访问受保护的硬件 | 不可以 | 可以 |
| 修改页表 | 不可以 | 可以 |
| 配置硬件定时器 | 不可以 | 可以 |
| 执行特权指令 | 不可以 | 可以 |

注意：Linux 中的 root 用户运行的普通程序也通常处于 User Mode。root 权限与 CPU 的 Kernel Mode 不是同一个概念。

#### 2\. System Call（系统调用）

第 5 章用过的 `fork()`、`wait()`、`open()`、`write()` 都会请求内核服务。`execvp()` 是库函数，底层会使用 `execve()` 等系统调用。以 `write()` 为例，控制权怎样从用户程序交到内核，再回到用户程序？

例如：

```c
#include <unistd.h>

int main(void)
{
    write(STDOUT_FILENO, "Hello\n", 6);
    return 0;
}
```

其底层执行过程可以简化为：

```mermaid
sequenceDiagram
    participant A as 用户程序
    participant L as libc
    participant K as 内核
    A->>L: write 请求写入 6 字节
    L->>K: 准备编号和参数，执行系统调用指令
    K->>K: 检查文件描述符与用户缓冲区，处理写入
    K-->>L: 返回用户态
    L-->>A: 返回实际写入字节数或报告错误
```

这就是为什么你在 C 语言中调用 `write()` 时，不需要自己编写进入内核的汇编代码。

#### 3\. Trap（陷入）

Trap 是教材中描述受保护的控制权转移所使用的术语。

| 名称 | 含义 |
|--------|--------|
| Trap Instruction | 触发进入内核的特殊指令 |
| Trap Handler | 内核中处理对应事件的代码 |
| Trap Table | 保存事件处理入口的表 |
| Return from Trap | 从内核返回原执行环境 |
| Trap Frame | 保存进入内核前的执行状态的数据结构 |

不同 CPU 架构的具体实现有所不同。

#### 4\. Trap Table（陷入表）

操作系统启动时，会配置相应的事件处理入口。

下面是一个概念上的示例，并非真实的 Linux 表结构：

| 事件 | 对应处理程序 |
|--------|--------|
| System Call | System Call Handler |
| Timer Interrupt | Timer Interrupt Handler |
| Keyboard Interrupt | Keyboard Handler |
| Page Fault | Page Fault Handler |
| Divide by Zero | Exception Handler |

用户程序不能任意指定进入内核的位置，而必须通过 CPU 和操作系统规定的入口。

---

#### 5. 每个进程都要从用户态进入内核态，再回到用户态吗？

普通用户程序由内核准备执行环境后进入用户态。加法和循环通常直接在用户态执行。整个生命周期中可以多次进入内核，也可能在某一次进入后就结束。Linux 内核线程则可以一直执行内核代码。

| 进入内核的原因 | 谁触发 | 例子 |
| --- | --- | --- |
| System Call（系统调用） | 程序主动请求服务 | `write()`、`read()` |
| Interrupt（中断） | 硬件异步通知 | 时钟、键盘中断 |
| Exception（异常） | CPU 在执行当前指令时检测到事件 | 缺页、整数除零 |

```mermaid
flowchart LR
    A["A 在用户态运行"] --> K["进入内核"]
    K -->|"请求完成"| AA["返回 A 的用户态"]
    K -->|"调度器选择 B"| B["切换上下文，返回 B 的用户态"]
    K -->|"A 退出"| E["A 不再返回用户态"]
```

**判断题**　进程 A 执行系统调用时还能处于 Running 吗？可以。User / Kernel 描述 CPU 的执行权限，Running / Ready / Blocked 描述任务的调度状态。要判断是否发生任务切换，得看 CPU 是否改为执行另一个任务。

<details>
<summary>衔接第 5 章：execvp 的实参与进入内核的关系</summary>

```c
execvp(args[0], args);
```

按这种惯用写法组织数组时，请注意：

- `args[0]` 是你想执行的程序名称。
- `args[1]` 开始是传给程序的命令行参数。
- 数组最后一个元素必须是 `NULL`。

例如：

| Linux 命令 | args 数组 |
|--------|--------|
| `ls` | `{"ls", NULL}` |
| `ls -l` | `{"ls", "-l", NULL}` |
| `wc p3.c` | `{"wc", "p3.c", NULL}` |
| `cat hello.txt` | `{"cat", "hello.txt", NULL}` |
| `gcc main.c -o main` | `{"gcc", "main.c", "-o", "main", NULL}` |

无论上面哪一种情况，都可以统一写成：

```c
execvp(args[0], args);
```

完整示例：

```c
#include <stdio.h>
#include <unistd.h>

int main(void)
{
    char *args[] = {"ls", "-l", NULL};

    execvp(args[0], args);

    perror("execvp failed");
    return 1;
}
```

注意，这是一种通用的惯用写法，而不是强制要求。第一个参数也可以单独指定。

**实际上，Linux Shell 执行外部命令的基本原理就是解析命令，构造参数数组，再通过 `fork()` 和 `execvp()` 或其他 `exec` 系列函数执行程序。**

第一个实参指定查找哪个文件，第二个实参提供完整的参数数组。`argv[0]` 按约定是程序名，程序可以读取它，末尾的空指针不计入 `argc`。构造数组属于用户态操作，库函数查找程序后通过 `execve()` 请求内核替换映像。成功后仍是同一 PID，但进入新程序，不再返回旧调用点。详见 [p3 参数实验](../05-process-api/cpu-api-lab.md#execvp-args)。

</details>

### 6.3 Problem \#2: Switching Between Processes（进程切换）

这是本章最重要的部分之一。

假设你运行以下 C 程序：

```c
int main(void)
{
    while (1) {
    }

    return 0;
}
```

这个程序没有任何系统调用，也永远不会主动结束。

那么，为什么你的 Linux 系统不会因此完全卡死？

#### 1\. Cooperative Approach（协作式调度）

操作系统依赖程序主动交出 CPU，例如执行系统调用或者 `yield()`。

缺点是：如果程序一直运行且不主动交出 CPU，操作系统就可能无法重新取得该 CPU 的控制权。

##### 主动让出 CPU：`sched_yield()`

教材的 `yield()` 表示让调度器重新选择。假设单核上 A 正在运行，B、C 已就绪。A 主动让出后，B 可能运行，A 仍有运行资格。若调度器再次选中 A，其他任务可能根本没有执行。

```c
#include <stdio.h>
#include <sched.h>

int main(void)
{
    printf("Before yield\n");

    sched_yield();

    printf("After yield\n");

    return 0;
}
```

函数原型：

```c
int sched_yield(void);
```

- 不接受任何参数。
- 成功返回 `0`。
- 失败返回 `-1`。
- 不保证一定切换到其他进程，也可能继续运行当前进程。

查看 Linux 手册：

```bash
man 2 sched_yield
```

**对比让出、睡眠、等待和退出**

| 函数 | 作用 | 调用后的典型状态 |
|--------|--------|--------|
| `sched_yield()` | 主动让出 CPU | 仍可运行，可能立即继续 |
| `sleep(1)` | 暂停执行约一秒 | Blocked |
| `wait(NULL)` | 等待子进程结束 | Blocked（如果需要等待） |
| `exit(0)` | 结束当前进程 | Terminated |

最重要的区别是：`yield()` 不会让进程进入阻塞状态，它仍然具备被立即调度的资格。

程序输出 Before 和 After 只能说明调用前后的代码都执行了，无法证明中间运行过 B。实际行为受调度策略影响，不要用它替代同步机制。

#### 2\. Non-Cooperative Approach（非协作式调度）

解决方案是 **Timer Interrupt（时钟中断）**。

硬件定时器可以在指定时间触发中断，使 CPU 暂停当前程序并执行内核的中断处理代码。

![时钟中断后，内核既可以继续运行 A，也可以切换到 B](images/timer.svg)

示意图中的 10 ms 仅为讲解方便。**时钟中断给了内核做决定的机会，调度器仍可选择原进程。**

即使 Process A 不愿意主动停止，操作系统也能通过硬件中断重新获得控制权。

这种机制支持 **Preemptive Scheduling（抢占式调度）**。

#### 3\. Context Switch（上下文切换）

你在 Chapter 4 中问过 Context、Kernel Stack 和 Trap Frame 分别是什么。这一节正好将这些概念串联起来。

假设 CPU 正在运行 Process A，现在操作系统决定切换到 Process B。

Context Switch 涉及保存和恢复执行状态，包括：

| 信息 | 作用 |
|--------|--------|
| PC / IP | 程序执行的位置 |
| SP | 栈指针 |
| General-purpose Registers | 通用寄存器 |
| Kernel Stack Pointer | 内核栈的位置 |
| Processor Flags | CPU 状态标志 |

![从 A 的用户态经过内核切换到 B 的用户态](images/context.svg)

以教材的 xv6 模型为例，A 的用户现场先保存在它的 Trap Frame 中。切换代码保存 A 的内核寄存器与栈指针，再恢复 B 的内核上下文。此时 CPU 已经在 B 的内核栈上执行，最后通过 B 的 Trap Frame 返回 B 的用户态。这里省略了中间的调度器上下文。

#### 4\. Trap Frame 和 Context 的区别

这是非常容易混淆的知识点。

|  | Trap Frame | Context |
|--------|--------|--------|
| 主要用途 | 保存被中断的执行状态 | 保存任务切换所需的状态 |
| 发生时机 | 进入内核时 | 任务切换时 |
| 保存内容 | 用户态寄存器、PC 等 | 内核执行所需的寄存器、栈指针等 |
| 保存者 | 硬件与内核入口代码 | 内核切换代码 |
| 是否一定切换进程 | 否 | 通常涉及任务切换 |

例如，你调用 `write()` 进入内核，随后返回原来的进程，这发生了 Mode Switch，但不一定发生 Context Switch。

**Mode Switch ≠ Context Switch。**

---

### 6.4 Worried About Concurrency?（并发问题）

假设操作系统正在处理中断，这时候又发生了另一个中断，会怎么样？

这可能导致内核共享数据处于不一致的状态。

教材在这里初步引入：

- Interrupt Disabling（禁用中断）
- Interrupt Enabling（启用中断）
- Lock（锁）
- Concurrency（并发）

在多核系统中，仅仅禁用当前 CPU 的中断，并不能阻止其他 CPU 同时访问共享数据，因此还需要锁等同步机制。

这部分为后续的并发章节埋下伏笔。

### 6.5 Summary（总结）

本章建立了 CPU 虚拟化所需要的底层机制。

操作系统借助 CPU 硬件提供的特权级别、中断和状态保存机制，在高效运行程序的同时维持系统控制权。

---

## 三、Linux 实践

结合你前面学习的 Linux C Programming，可以进行以下实验。

### 实验 1：观察系统调用

编写 `test.c`：

```c
#include <unistd.h>

int main(void)
{
    write(STDOUT_FILENO, "Hello\n", 6);
    return 0;
}
```

编译并执行：

```bash
gcc test.c -o test
strace ./test
```

只观察 `write` 系统调用：

```bash
strace -e trace=write ./test
```

你将看到类似：

```text
write(1, "Hello\n", 6) = 6
```

`strace` 可以帮助你观察用户程序向内核发出的系统调用。

#### 怎样读懂这一次 `write`？

先确认 VS Code 终端已进入 Ubuntu。若提示符是 PowerShell 的 `PS ...>`，先执行 `wsl -d Ubuntu`。用 `command -v strace` 检查工具，缺失时在 Ubuntu 中执行 `sudo apt update` 和 `sudo apt install strace`，并用 Linux GCC 重新编译源码。

```bash
gcc test.c -o test
strace -e trace=write -o trace.txt ./test
cat trace.txt
```

这里 GCC 的 `-o` 指定可执行文件名，strace 的 `-o` 指定跟踪日志。程序向标准输出打印 Hello，跟踪工具默认向标准错误写日志。两者在同一终端可能交错，分开后就容易看清。

```text
write(1, "Hello\n", 6) = 6
+++ exited with 0 +++
```

| 字段 | 解释 |
| --- | --- |
| `1` | 标准输出 fd，来自 `<unistd.h>` 中的 `STDOUT_FILENO`。0 和 2 分别为标准输入和标准错误 |
| `"Hello\n"` | 缓冲区中的数据，末尾换行占一个字节 |
| 括号内的 `6` | 请求写入 6 字节，不含字符串的终止符 |
| `= 6` | 本次实际写入 6 字节。一般情况下也可能短写，出错返回 -1 |
| `exited with 0` | 进程退出码为 0，与返回的字节数含义不同 |

```text
下标     0   1   2   3   4   5    6
内容     H   e   l   l   o   \n   \0
写入     └─────── 6 字节 ─────┘    不写入
```

| 特性 | `printf()` | `write()` |
|--------|--------|--------|
| 类型 | C 标准库函数 | POSIX 系统调用接口 |
| 头文件 | `stdio.h` | `unistd.h` |
| 格式化输出 | 支持 | 不支持 |
| 用户空间缓冲 | 通常有 | 无 stdio 缓冲 |
| 抽象层次 | 较高 | 较低 |
| 是否每次调用都进入内核 | 不一定 | 通常是 |

`printf()` 先在用户态格式化并缓冲，刷新时通常才通过 `write()` 请求内核写出。一次系统调用可以直接返回当前进程，不能用 `strace` 输出的行数代替上下文切换次数。

### 实验 2：观察上下文切换次数

```bash
grep ctxt_switches /proc/$$/status
```

这里的 `$$` 指当前 Bash 的 PID。若使用 `cat /proc/self/status`，看到的是读取文件的 `cat` 自身。以下两个值是累计次数。

```text
voluntary_ctxt_switches
nonvoluntary_ctxt_switches
```

| 名称 | 含义 |
|--------|--------|
| voluntary\_ctxt\_switches | 自愿上下文切换次数 |
| nonvoluntary\_ctxt\_switches | 非自愿上下文切换次数 |

也可以观察整个系统：

```bash
vmstat 1 5
```

跳过首行自启动以来的平均值，观察后续采样。其中 `cs` 表示每秒上下文切换次数，`in` 表示每秒中断次数。

### 实验 3：验证抢占式调度

```c
int main(void)
{
    while (1) {
    }
}
```

```bash
gcc loop.c -o loop
timeout 10s ./loop
```

打开另一个终端：

```bash
top
```

多核系统上，其他进程可能使用另一颗核心。要观察同一核心上的竞争，可在两个终端分别执行 `taskset -c 0 timeout 10s ./loop`（假设 CPU 0 可用），在 `top` 中观察两个进程如何分享 CPU。

10 秒后自动结束，也可按 `Ctrl+C` 提前终止。

#### 1. `timeout 10s ./loop` 具体做什么？

`timeout` 启动当前目录中的 `loop`，经过 10 秒仍在运行时默认发送 `SIGTERM`。对这个普通无限循环，紧接着执行 `echo $?` 通常会看到 124，表示超时。这里的 10 秒是运行时限，和调度时间片无关。单位还可以用 `m`、`h`。若程序忽略终止信号，`timeout -k 2s 10s ./loop` 会在额外等待 2 秒后发送 `SIGKILL`。

**本次排错**　执行 `gcc test.c -o test` 后运行 `timeout 10s ./loop`，得到 `No such file or directory`。编译器生成的是 `test`。用 `ls -l` 核对后，运行 `timeout 10s ./test` 即可。下文统一使用 `loop.c` 和 `./loop`，避免与实验 1 混淆。

#### 2. 读懂 top 的截图

先启动 `top`，再在另一个 Ubuntu 终端执行 `timeout 60s ./loop`。大写 `P` 按 CPU 使用率排序。若程序已经超时，列表中就找不到它了。

```text
Tasks: 38 total, 2 running, 36 sleeping
%Cpu(s): 6.3 us, 0.0 sy, 0.0 ni, 93.7 id
```

原记录中共有 38 个任务，2 个处于运行或可运行状态，36 个睡眠。两个 R 状态的 PID 为 192855 和 192811，截图没有显示 COMMAND 列，无法确认各自的程序名。

| 字段 | 含义 |
|--------|--------|
| PID | 进程 ID |
| USER | 进程所属用户 |
| PR | 调度优先级 |
| NI | Nice 值 |
| VIRT | 虚拟内存大小 |
| RES | 驻留物理内存大小 |
| SHR | 可共享的驻留内存大小 |
| S | 进程状态 |
| %CPU | CPU 使用率 |
| %MEM | 内存使用率 |
| COMMAND | 程序名称 |

**S 列是状态，列里的 S 表示可中断睡眠。**

| 状态 | 含义 |
|--------|--------|
| R | Running / Runnable |
| S | Interruptible Sleep（可中断睡眠） |
| D | Uninterruptible Sleep（不可中断睡眠） |
| T | Stopped（停止） |
| Z | Zombie（僵尸进程） |

**为什么单个任务接近 100%，顶部却只有 6.3%？** 默认常见显示方式下，进程行以一颗逻辑 CPU 为基准，顶部汇总全部逻辑 CPU。本机 WSL 运行 `nproc` 得到 16。假设一个单线程占满一颗，其余空闲，整体占用就是 1 ÷ 16 = 6.25%。

```text
一颗忙碌，其余空闲（示意）
■ □ □ □   □ □ □ □   □ □ □ □   □ □ □ □
```

`us` 是用户态时间占比，`sy` 是内核态占比，`ni` 是调整过 nice 的用户任务占比，`id` 是空闲占比。显示 0.0% 可能来自舍入。6.3% 与上述估算吻合，但它反映整个采样窗口，不能全部归给某个 PID。

#### 3. 怎样验证抢占？

先让两个终端共用一颗允许使用的逻辑 CPU。用 `taskset -pc $$` 查看当前 Bash 可用的编号，本机为 0–15。若没有 0，请在两条命令中换成同一个可用编号。

```bash
# 终端 A
taskset -c 0 timeout 60s ./loop

# 终端 B
taskset -c 0 top -d 1
```

```text
CPU 0 上一种可能的执行顺序，时间向右
loop ──► top 刷新 ──► loop ──► top 刷新 ──► loop
```

多核机器上，若未绑定 CPU，`top` 可能在另一核心上运行。绑到同一 CPU 后，即使循环从不主动让出，`top` 仍有机会运行。

按 `q` 离开 top，执行下面的命令。若列表中有多个同名进程，核对 PID 后只选本次实验的一个。

```bash
pgrep -ax loop
read -p '输入本次 loop 的 PID: ' pid
top -p "$pid"                       # 按 q 后继续
grep ctxt_switches "/proc/$pid/status"
watch -n 1 "grep ctxt_switches /proc/$pid/status"
```

进程退出后对应的 `/proc` 条目会消失。按 Ctrl+C 结束 watch。若沿用原来的程序名，把查找命令改成 `pgrep -ax test`。

**同核对照实测**　另外启动两个绑定 CPU 0 的无限循环，各限时 3 秒，间隔约 1 秒读取两次累计计数。

| 任务 | voluntary | nonvoluntary | 非自愿切换增量 |
| --- | --- | --- | ---: |
| 循环 A | 10 → 10 | 37 → 162 | 125 |
| 循环 B | 6 → 6 | 34 → 158 | 124 |

两个循环都没有在循环体中调用 `sched_yield()`、`sleep()` 或系统调用。采样期间，自愿切换次数不变，非自愿切换次数增加，说明两个任务都被抢占过。两个 `timeout` 最后均返回 124。计数是本次测量值，不能据此推断固定时间片，也不能把每次中断都算作一次任务切换。

### 课后测量：怎样估算开销？

测系统调用时，重复执行大量轻量调用，扣除空循环等基准成本后再除以次数。测上下文切换时，可以把两个进程绑定到同一个 CPU，用两条管道往返传递一个字节。一次往返通常涉及两次交接，结果还包含管道读写、唤醒等成本。`strace` 适合观察调用，计时应单独进行。

## 四、本章必须掌握的知识点

- [ ] Limited Direct Execution（受限直接执行）
- [ ] User Mode / Kernel Mode（用户态与内核态）
- [ ] Privileged Instruction（特权指令）
- [ ] System Call（系统调用）
- [ ] Trap / Trap Handler / Trap Table
- [ ] Trap Frame（陷入帧）
- [ ] Timer Interrupt（时钟中断）
- [ ] Cooperative / Non-Cooperative Scheduling
- [ ] Context Switch（上下文切换）
- [ ] Mode Switch 与 Context Switch 的区别
- [ ] Kernel Stack 在进程切换中的作用
- [ ] Interrupt Disabling 与并发的关系

## 五、从进程抽象到调度策略

| 章节 | 核心问题 | 关键词 |
| --- | --- | --- |
| [第 4 章](../04-process/summary.md) | 什么是进程？ | PCB、进程状态、内核栈 |
| [第 5 章](../05-process-api/summary.md) | 程序如何操作进程？ | `fork`、`exec`、`wait` |
| 第 6 章 | 内核如何控制 CPU 并切换执行现场？ | Trap、中断、上下文切换 |
| [第 7 章](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-sched.pdf) | 下一个运行谁？ | FIFO、SJF、STCF、Round Robin |

尤其要理解 **Mechanism（机制）与 Policy（策略）的区别**：

- Mechanism：操作系统**如何**完成进程切换。
- Policy：操作系统**何时、选择哪个**进程进行切换。

Chapter 6 讲的是机制，Chapter 7 开始讲策略。
