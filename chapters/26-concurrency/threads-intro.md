# 官方 threads-intro 实验 · 从 t0.c 到 t1.c

[第 26 章](summary.md) · [官方目录](https://github.com/remzi-arpacidusseau/ostep-code/tree/master/threads-intro) · [加锁版源码](t1-mutex.c) · [六步模拟](simulator.html)

## 先运行，再对照源码

在 WSL 的官方仓库中执行：

~~~bash
cd ~/projects/operating-systems/ostep-code/threads-intro
make
./t0
./t1 1000000
~~~

Makefile 中的 `-I ../include` 用来查找 OSTEP 的辅助头文件，`-pthread` 启用线程支持。这个目录运行的是真实 C 程序。正文的 `x86.py` 在另一个仓库 `ostep-homework` 中，用于控制模拟中断的时机。

### [t0.c](https://github.com/remzi-arpacidusseau/ostep-code/blob/master/threads-intro/t0.c) · 等谁结束？

主线程先打印 begin，启动 A、B，再分别 join 两个线程，最后打印 end。本次运行顺序是 begin → A → B → end。B 也可能先打印。即使主线程正在等 A，B 仍可运行。

![线程创建与等待的一种时序](images/join.svg)

### [t1.c](https://github.com/remzi-arpacidusseau/ostep-code/blob/master/threads-intro/t1.c) · 哪些变量会冲突？

| 对象 | 访问方式 | 结论 |
| --- | --- | --- |
| max | main 在线程创建前写，两个 worker 只读 | 共享但没有并发写冲突 |
| i | 每次进入 mythread 都有自己的实例 | 循环下标互不影响 |
| counter | 两个 worker 都会读取和写回 | 必须保护整个读改写过程 |

## 1\. 头文件

```c
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

#include "common.h"
#include "common_threads.h"
```

| 头文件 | 作用 |
|--------|--------|
| `stdio.h` | `printf()`、`fprintf()` |
| `stdlib.h` | `atoi()`、`exit()` |
| `pthread.h` | POSIX 线程相关接口 |
| `common.h` | OSTEP 自定义辅助函数 |
| `common_threads.h` | OSTEP 自定义线程包装函数 |

注意，`Pthread_create()` 和 `pthread_create()` 并不完全一样。

大写版本是 OSTEP 对小写版本的封装，增加了错误检查。你自己写程序时直接使用小写版本即可，但应检查返回值。

## 2\. 全局变量

```c
int max;
volatile int counter = 0;
```

这两个变量都位于 `main()` 函数外部，因此是全局变量。

同一个进程中的所有线程共享这两个变量。

线程共享进程的地址空间，但各自拥有独立的栈。

这里还使用了 `volatile` 关键字。

```c
volatile int counter = 0;
```

它要求编译器按照 volatile 访问的规则执行对该变量的读写，而不是随意省略这些访问。

但是：

- `volatile` 不能保证原子性。
- `volatile` 不能保证线程安全。
- `volatile` 不能代替 mutex。
- `volatile` 不能消除 Race Condition。

这是一个非常重要的知识点。

## 3\. Worker Thread 函数

```c
void *mythread(void *arg) {
    char *letter = arg;
    int i;

    printf("%s: begin [addr of i: %p]\n", letter, (void *)&i);

    for (i = 0; i < max; i++) {
        counter = counter + 1;
    }

    printf("%s: done\n", letter);
    return NULL;
}
```

### 3.1 `char *letter = arg`

```c
char *letter = arg;
```

相当于：

```c
char *letter = (char *)arg;
```

在 C 语言中，`void *` 可以隐式转换为其他对象指针类型。

创建线程时：

```c
Pthread_create(&p1, NULL, mythread, "A");
Pthread_create(&p2, NULL, mythread, "B");
```

因此：

| 线程 | `arg` 指向的字符串 | `letter` 指向的字符串 |
|--------|--------|--------|
| Thread A | `"A"` | `"A"` |
| Thread B | `"B"` | `"B"` |

### 3.2 `int i`

```c
int i;
```

这是局部变量，通常存储在线程自己的 Stack 中。

虽然两个线程执行的是同一个函数，但是它们各自拥有独立的 `i`。

```c
printf("%s: begin [addr of i: %p]\n", letter, (void *)&i);
```

可能输出：

```text
A: begin [addr of i: 0x7f12a6ffdec4]
B: begin [addr of i: 0x7f12a67fcec4]
```

两个 `i` 的虚拟地址不同，证明它们是不同的变量实例。

不过，线程的 Stack 并不是受到独立地址空间保护的。如果一个线程获得另一个线程栈上变量的有效指针，也可以访问它。

### 3.3 `counter = counter + 1`

```c
for (i = 0; i < max; i++) {
    counter = counter + 1;
}
```

这是整个程序最核心的部分。

两个线程分别执行 `max` 次加一操作，但是操作的是同一个全局变量 `counter`。

如果：

```c
max = 1000000;
```

那么理论上：

$$
counter=1000000+1000000=2000000
$$

然而实际结果可能不是 2000000。

## 4\. 为什么会出现错误？

因为：

```c
counter = counter + 1;
```

不是一个 Atomic Operation（原子操作）。

在 x86 中，可以概念性地理解为以下三条指令：

```asm
mov counter, %eax
add $1, %eax
mov %eax, counter
```

分别代表：

读取内存 → 寄存器加一 → 写回内存。

若初始值是 0，A 和 B 可以先后读到 0，各自在寄存器里加成 1，再各自写回 1。两次操作只让结果增加了 1。[六步模拟器](simulator.html)从 50 开始展示同一过程。

这种现象叫作 **Lost Update（更新丢失）**。

即使只有一个 CPU Core，也可能因为线程上下文切换发生这种问题；多个 CPU Core 同时运行线程时，同样可能发生。

严格来说，在 C 语言标准中，这种未经同步的共享变量并发读写构成 Data Race，属于 Undefined Behavior（未定义行为）。

## 5\. `main()` 函数

### 5.1 接收命令行参数

```c
if (argc != 2) {
    fprintf(stderr, "usage: main-first <loopcount>\n");
    exit(1);
}

max = atoi(argv[1]);
```

假设在 Linux 中运行：

```bash
./t1 1000000
```

那么：

| 变量 | 数值 |
|--------|--------|
| `argc` | `2` |
| `argv[0]` | `"./t1"` |
| `argv[1]` | `"1000000"` |
| `max` | `1000000` |

`atoi()` 是 ASCII to Integer，将字符串转换成整数。

### 5.2 打印全局变量的地址

```c
printf("main: begin [counter = %d] [%x]\n",
       counter, (unsigned int)&counter);
```

这里原始教材代码存在一个不够规范的地方。

在现代 64 位系统中，指针通常是 64 位，而 `unsigned int` 通常是 32 位，可能导致地址被截断。

建议修改为：

```c
printf("main: begin [counter = %d] [%p]\n",
       counter, (void *)&counter);
```

`%p` 专门用于打印指针地址。

### 5.3 创建两个线程

```c
pthread_t p1, p2;

Pthread_create(&p1, NULL, mythread, "A");
Pthread_create(&p2, NULL, mythread, "B");
```

若两个工作线程都尚未退出，进程中就有三个线程：

- Main Thread
- Thread A
- Thread B

### 5.4 等待线程结束

```c
Pthread_join(p1, NULL);
Pthread_join(p2, NULL);
```

参看上方时序图。join 保证主线程在两个 worker 结束后读取最终结果。

注意，`pthread_join()` 只是等待线程结束，**并不会阻止两个 Worker Thread 同时修改 counter。**

因此，即使调用了 `pthread_join()`，仍然会出现 Race Condition。

## 6\. 如何修复这个程序？

使用 Mutex（Mutual Exclusion Lock，互斥锁）。

[完整版本 t1-mutex.c](t1-mutex.c) 使用标准 pthread 接口，不依赖教材头文件。它用 strtol 检查输入，限制次数以避免 max * 2 超出 int 的范围，并检查了线程接口的返回值。

~~~c
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;  // 两个线程共享
// 在 worker 的循环中
if (pthread_mutex_lock(&lock) != 0) abort();
counter = counter + 1;
if (pthread_mutex_unlock(&lock) != 0) abort();
~~~

![两个线程共用一把锁](images/shared-lock.svg)

这里也不再需要 `volatile`，因为 mutex 已经提供了所需的同步。

## 7. WSL 实测

在本章目录运行。将官方程序编译到当前目录，保留原仓库文件。

~~~bash
src=~/projects/operating-systems/ostep-code/threads-intro
gcc -Wall -pthread -I "$src/../include" "$src/t1.c" -o t1
gcc -Wall -Wextra -pthread t1-mutex.c -o t1-mutex
for n in 10 1000 1000000 10000000; do
    ./t1 "$n"
    ./t1-mutex "$n"
done
~~~

| 每线程次数 | 预期 | 官方无锁版 | 加锁版 |
| ---: | ---: | ---: | ---: |
| 10 | 20 | 20 | 20 |
| 1,000 | 2,000 | 2,000 | 2,000 |
| 1,000,000 | 2,000,000 | 1,221,766 | 2,000,000 |
| 10,000,000 | 20,000,000 | 11,889,581 | 20,000,000 |

每组各运行一次。前两组输出中，A 已打印 done，B 才打印 begin。小规模运行恰好正确不能证明程序安全。百万次那一组 A 和 B 的 i 地址分别为 `0x7b84971fee7c`、`0x7b84969fde7c`。编译原版时，GCC 也在打印 counter 地址的位置报告了 `-Wpointer-to-int-cast`。

可用 `time ./t1-mutex 10000000` 观察同步成本。若只需最后的总数，可把加法先放在各线程局部变量中，最后各加锁合并一次。参见[三种计数实现](lab.md)。

## 8\. 本实验需要掌握的知识点

| 知识点 | 含义 | 重要程度 |
|--------|--------|--------|
| Shared Memory | 线程共享地址空间 | ★★★★★ |
| Thread Stack | 每个线程拥有自己的栈 | ★★★★★ |
| Race Condition | 执行结果受到并发执行时序影响 | ★★★★★ |
| Data Race | 未经同步的冲突内存访问 | ★★★★★ |
| Atomicity | 操作在相关线程看来不可分割 | ★★★★★ |
| Critical Section | 访问共享资源、需要保护的代码区域 | ★★★★★ |
| Mutual Exclusion | 保证同一时间只有一个线程进入受保护的临界区 | ★★★★★ |
| Lost Update | 并发写入导致更新丢失 | ★★★★★ |
| `volatile` | 特殊的变量访问语义，不提供线程同步 | ★★★★ |
| `pthread_join()` | 等待指定线程结束 | ★★★★ |

这个实验实际上就是后面整个 Concurrency 部分的出发点。

**Virtualization 解决的是如何共享计算资源，而 Concurrency 解决的是多个执行流共享资源时，如何保证程序的正确性。**
