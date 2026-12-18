# OSTEP 第 13 章：The Abstraction: Address Spaces

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-intro.pdf) · [地址转换模拟器](simulator.html) · [memory-user.c 逐行讲义](lab.md)

从这一章开始，OSTEP 正式从 **CPU Virtualization（CPU 虚拟化）** 进入 **Memory Virtualization（内存虚拟化）**。

前面几章讨论的是操作系统如何让每个进程感觉自己独占 CPU，而这一章讨论的是如何让每个进程感觉自己独占内存。

本章也是后续学习 Address Translation、Paging、Segmentation、TLB、Page Table 和 Virtual Memory 的基础。

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| 13.1 Early Systems | 早期内存管理 | 1–2 | ★★★ |
| 13.2 Multiprogramming and Time Sharing | 多道程序与分时系统 | 1–3 | ★★★★ |
| 13.3 The Address Space | 地址空间 | 3–5 | ★★★★★ |
| 13.4 Goals | 内存虚拟化的目标 | 5–6 | ★★★★★ |
| 13.5 Summary | 本章总结 | 6 | ★★★★ |
| Aside | 用户程序中的虚拟地址 | 7 | ★★★★★ |
| References | 参考文献 | 8 | ★ |
| Homework | Linux 内存管理实验 | 9 | ★★★★★ |

以上目录依据教材 Version 1.10，共 9 页。

## 二、每个部分讲了什么？

### 13.1 Early Systems（早期计算机系统）

早期计算机的内存管理非常简单，操作系统和一个正在运行的程序共同占用物理内存。

![早期物理内存](images/early.svg)

早期计算机的物理内存布局

这种方式实现简单，但是存在明显的局限性：

- 无法有效支持多个程序同时驻留。
- 缺少完善的内存保护机制。
- CPU 和内存资源利用率有限。

### 13.2 Multiprogramming and Time Sharing（多道程序与分时系统）

为了提高计算机资源利用率，操作系统开始支持多个进程同时驻留在内存中。

**Multiprogramming（多道程序）**：当一个进程等待 I/O 时，CPU 可以执行另一个进程。

**Time Sharing（分时系统）**：通过快速切换进程，为多个用户或任务提供交互式计算体验。

~~~text
低地址 → [操作系统] [进程 A] [进程 B] [空闲] [进程 C] → 高地址
~~~

为什么不在每次 Context Switch 时，将整个进程的内存保存到磁盘？

因为磁盘访问比寄存器和内存访问慢得多。频繁搬运整个进程的内存会造成巨大的性能开销。

因此，操作系统希望在切换进程时保留其内存，同时解决一个新的问题：

**如何防止 Process A 访问 Process B 的内存？**

这就引出了地址空间和内存保护。

---

### 13.3 The Address Space（地址空间）

这是本章最重要的部分。

**Address Space 是操作系统为进程提供的内存视图。**

每个进程拥有自己的虚拟地址空间，而不需要知道自己实际使用了哪些物理内存。

![16 KiB 地址空间](images/layout.svg)

教材中的简化 16 KB 地址空间（示意图不按比例）

#### 1\. Code Segment（代码段）

存储程序编译后的机器指令。

例如：

```c
int add(int a, int b) {
    return a + b;
}
```

编译后，`add()` 对应的机器指令位于代码段中。

代码段通常具有可读、可执行权限，但不可随意写入。

#### 2\. Heap（堆）

用于动态内存分配。

```c
int *p = malloc(100 * sizeof(int));
```

这里：

- `p` 如果是函数内的普通局部变量，通常位于 Stack，或者被编译器放在寄存器中。
- `p` 指向的动态分配区域通常属于 Heap 或其他匿名内存映射。
- `free(p)` 将这块内存交还给内存分配器。

#### 3\. Stack（栈）

主要用于保存函数调用相关的信息，例如局部变量、返回地址和部分函数参数。

```c
void func() {
    int x = 10;
    int y = 20;
}
```

在未进行相关优化的典型实现中，`x` 和 `y` 可以存放在栈上。

函数返回时，其栈帧通常被回收。

需要注意，现代处理器也经常使用寄存器传递函数参数和返回值。

#### 4\. 现代进程的完整地址空间

教材为了便于理解，只强调三个主要区域。实际上 Linux 进程还有其他内存区域。

| 区域 | 用途 |
|--------|--------|
| Text Segment | 机器指令 |
| Data Segment | 已初始化的可写全局变量 |
| BSS Segment | 未初始化或零初始化的全局变量 |
| Heap | 动态内存分配 |
| Memory Mapping | 共享库、文件映射、匿名映射 |
| Stack | 函数调用和局部变量 |

例如：

```c
#include <stdio.h>
#include <stdlib.h>

int a = 100;
int b;

int main(void) {
    int c = 200;
    int *d = malloc(sizeof(int));

    if (!d) return 1;
    *d = 300;

    free(d);
    return 0;
}
```

| 对象 | 通常所在区域 |
|--------|--------|
| `main()` 的机器指令 | Text |
| `a` | Data |
| `b` | BSS |
| `c` | Stack |
| 指针变量 `d` | Stack |
| `d` 指向的内存 | Heap |

`a` 通常在已初始化数据段，`b` 在 BSS，`c` 和指针 `d` 本身可能在栈或寄存器中，`*d` 在动态分配区。以上是典型布局，实际位置也受到编译器优化和内存分配器实现的影响。

---

### 13.3 补充：Virtual Address 和 Physical Address

这是理解整个内存虚拟化机制的关键。

| 类型 | 含义 |
|--------|--------|
| Virtual Address（VA） | 进程使用的虚拟地址 |
| Physical Address（PA） | 实际物理内存中的地址 |
| Address Translation | 将 VA 转换成 PA |
| MMU | 执行地址转换和权限检查的硬件 |

两个进程完全可以使用相同的虚拟地址，却访问不同的物理内存。

![不同进程的地址映射](images/mapping.svg)

相同的虚拟地址可以映射到不同的物理地址

操作系统负责建立和管理映射关系，硬件负责在执行指令时进行地址转换。

这也是之后学习 Page Table 的根本原因。

#### 一个简单的地址转换模拟

假设采用连续内存分配和 Base Register 机制：

**PA = Base + VA**，前提是 0 ≤ VA < 16,384 字节。越界时触发异常。

[下载地址转换模拟器](simulator.html)，用浏览器打开 HTML。固定 VA = 1,024 B，切换进程试算。

| 进程 | Base | PA（字节） |
| --- | --- | --- |
| A | 320 KiB | 327,680 + 1,024 = 328,704 |
| B | 192 KiB | 196,608 + 1,024 = 197,632 |
| C | 64 KiB | 65,536 + 1,024 = 66,560 |

这里使用的是为了教学而简化的 Base Register 模型，并非现代 Linux 的完整分页机制。

---

### 13.4 Goals（内存虚拟化的目标）

内存虚拟化有三个核心目标。

| 目标 | 含义 |
|--------|--------|
| Transparency | 程序无需感知地址转换过程 |
| Efficiency | 尽量减少时间和空间开销 |
| Protection | 防止未经授权的内存访问 |

#### 1\. Transparency（透明性）

程序员可以直接编写：

```c
int x = 100;
printf("%p\n", (void *)&x);
```

而不需要知道：

- `x` 实际位于哪个物理内存位置。
- 操作系统如何管理页表。
- 其他进程正在使用哪些内存。

#### 2\. Efficiency（效率）

每次读取数据、写入数据或获取指令，都可能涉及地址转换。

如果每次转换都需要大量额外操作，程序运行速度就会明显下降。

因此现代 CPU 使用 **TLB（Translation Lookaside Buffer）** 缓存近期使用的地址转换结果。

![TLB 与地址转换](images/tlb.svg)

这就是你之前问过的 TLB 在整个内存管理体系中的位置。

#### 3\. Protection（保护性）

操作系统需要隔离不同进程，并保护内核内存。

例如，用户程序不能随意：

- 读取其他进程的私有内存。
- 修改操作系统的内核代码。
- 向只读内存区域写入数据。

如果程序非法访问内存，在 Linux 中可能收到 `SIGSEGV` 信号，并出现：

```text
Segmentation fault (core dumped)
```

这里还涉及一个重要的系统设计原则：**Isolation（隔离性）**。

一个进程崩溃，不应该直接导致其他进程或者整个操作系统崩溃。

### 13.5 Summary（本章总结）

内存虚拟化为进程提供独立的地址空间，通过软硬件协作实现地址转换、资源共享和访问保护。

本章主要建立概念，尚未深入讲解具体的分页和地址转换算法。

---

## 三、教材附加实验：Every Address You See Is Virtual

普通用户态 C 程序打印出来的指针是虚拟地址，而不是物理地址。

可以在你的 WSL 中运行下面这个改编自教材的实验。

```c
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int x = 3;
    void *p = malloc(1024);

    printf("Code  : %p\n", (void *)main);
    printf("Heap  : %p\n", p);
    printf("Stack : %p\n", (void *)&x);

    free(p);
    return 0;
}
```

编译运行：

```bash
gcc va.c -o va
./va
```

### WSL 实测 · 为什么 Code 总以 1a9 结尾？

以下是原实验 `./test` 连续运行三次的输出。上面的 `va.c` 是同类示例，重新编译后偏移可能不同。

| 次数 | Code | Heap | Stack |
| --- | --- | --- | --- |
| 1 | `0x5708561511a9` | `0x57088933e010` | `0x7fff5746b2fc` |
| 2 | `0x5b694821a1a9` | `0x5b697c757010` | `0x7ffd076db43c` |
| 3 | `0x612311c3f1a9` | `0x6123265bf010` | `0x7ffebca0c82c` |

~~~bash
getconf PAGE_SIZE
cat /proc/sys/kernel/randomize_va_space
~~~

若页大小为 4096 B = 2¹² B，低 12 位就是页内偏移，对应末尾三个十六进制数字。第一次的代码地址拆成虚拟页号 `0x570856151` 和偏移 `0x1a9`。同一份 PIE 可执行文件的加载基址可随 ASLR（地址空间布局随机化）改变，但基址按页对齐，函数在映像内的相对位置固定。三次 Code 都以 `1a9` 结尾，Stack 却连低位也有变化。

在允许的 WSL 环境中，可重复执行 `setarch "$(uname -m)" -R ./test` 对照。该选项只对本次启动的程序及其子进程关闭地址随机化，不改变系统配置。

这些值都是虚拟地址。CPU 访问 `&x` 时，MMU 通过 TLB 或页表查找映射，得到物理页框号并保留页内偏移。

---

## 四、Homework（实验）

这一章的 Homework 不再使用之前的 Python 调度模拟器，而是要求你直接使用 Linux 内存管理工具。

教材共有 8 个实验问题，可以归纳为以下几个实验。

### 实验一：查看系统内存

```bash
man free
```

```bash
free -m
```

或者：

```bash
free -h
```

输出可能类似：

```text
               total   used   free  shared  buff/cache  available
Mem:            7.7G   1.2G   5.1G     20M        1.4G       6.2G
Swap:           2.0G     0B   2.0G
```

| 字段 | 含义 |
|--------|--------|
| total | 总内存 |
| used | 已使用内存 |
| free | 完全空闲的内存 |
| shared | 共享内存相关用量 |
| buff/cache | 缓冲区和缓存 |
| available | 预计可供新程序使用的内存 |
| Swap | 交换空间 |

在 WSL2 中，看到的通常是 Linux 虚拟机的内存情况，不一定等于 Windows 主机的全部物理内存。

### 实验二：编写 memory-user.c

教材要求编写一个程序，根据命令行参数申请指定大小的内存，并持续访问它。

[下载 memory-user.c](memory-user.c) · [逐行讲义与重定向实验](lab.md)

~~~c
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <MiB>\n", argv[0]);
        return 1;
    }

    char *end;
    unsigned long input = strtoul(argv[1], &end, 10);

    if (argv[1][0] < '0' || argv[1][0] > '9' || *end || input == 0 || input > 1024) {
        fprintf(stderr, "Use 1-1024 MiB for this experiment\n");
        return 1;
    }

    size_t mb = input;
    size_t size = mb * 1024 * 1024;

    volatile unsigned char *p = malloc(size);

    if (p == NULL) {
        perror("malloc");
        return 1;
    }

    printf("PID: %d\n", getpid());
    printf("Allocated: %zu MiB\n", mb);
    fflush(stdout);

    while (1) {
        for (size_t i = 0; i < size; i++) {
            p[i] = 1;
        }

        sleep(1);
    }
}
~~~

编译：

```bash
gcc memory-user.c -o memory-user
```

运行：

```bash
./memory-user 100
```

程序会申请并持续访问 100 MiB 内存。

这里使用 `volatile` 是为了避免编译器将实验中的内存访问优化掉。我也额外设置了 1024 MiB 的申请上限，以降低实验耗尽系统内存的风险。

### 实验三：观察内存变化

打开另一个 WSL 终端：

```bash
watch -n 1 free -m
```

然后在原来的终端分别测试：

```bash
./memory-user 100
```

```bash
./memory-user 200
```

```bash
./memory-user 500
```

每次使用 `Ctrl+C` 结束上一个进程。

比较启动前、写入后和退出后的 `available`。用 `grep -E "VmSize|VmRSS" /proc/1234/status` 查看单个进程，记得替换 PID。VmSize 反映虚拟空间大小，VmRSS 反映驻留物理内存的规模。

| 操作 | 预期现象 |
|--------|--------|
| 申请并访问 100 MiB | 内存占用增加 |
| 申请并访问 500 MB | 内存占用进一步增加 |
| 结束进程 | 进程占用的内存被回收 |
| 内存压力过大 | 可能发生 Swap 或 OOM |

为什么程序不能仅仅调用 `malloc()`，而需要真正访问内存？

因为 Linux 通常采用按需分配机制。申请虚拟内存不一定意味着所有对应的物理内存都已经分配。

### 实验四：使用 pmap 查看地址空间

首先查看手册：

```bash
man pmap
```

查看当前运行的进程：

```bash
ps auxw
```

或者：

```bash
pgrep memory-user
```

假设进程 PID 为 1234：

```bash
pmap 1234
```

查看更加详细的信息：

```bash
pmap -X 1234
```

也可以直接读取 Linux 提供的进程内存映射信息：

```bash
cat /proc/1234/maps
```

你将看到类似这样的地址空间布局：

`r-xp`：可读、可执行的代码区域

`rw-p`：可读写的私有映射

`[heap]`：传统堆区域

`libc.so`：C 标准库映射

`[stack]`：栈区域

`[vdso]`：内核提供的特殊用户态映射

大块 `malloc` 可能使用独立匿名映射。即使 `[heap]` 增长很小，也要检查其他可写映射的大小和 RSS。

---

## 五、与 COMS 4118 的关系

这一章与你之前做的 **COMS 4118 HW5 内存管理作业**直接相关，但属于基础概念部分。

| 知识点 | 与内存管理作业的相关程度 |
|--------|--------|
| Virtual Address | ★★★★★ |
| Physical Address | ★★★★★ |
| Address Space | ★★★★★ |
| Heap / Stack | ★★★★★ |
| Memory Protection | ★★★★★ |
| Address Translation | ★★★★★ |
| TLB | ★★★★★ |
| Page Table | ★★★★★ |

不过，本章还不足以让你独立完成内核级内存管理作业。后续章节才会深入讨论具体实现。

## 六、后续学习路线

第 14 章内存 API → 第 15 章地址转换 → 第 16 章分段 → 第 17 章空闲空间管理 → 第 18 章分页 → 第 19 章 TLB。

## 七、本章必须掌握的知识

学完这一章，你应该能够回答以下问题：

- [ ] 如何定义地址空间，为什么需要进程隔离？
- [ ] Code、Heap、Stack 分别保存什么？
- [ ] 相同 VA 如何对应不同 PA？
- [ ] 内存虚拟化的三个目标是什么？
- [ ] MMU 和 TLB 各做什么？
- [ ] 为什么 malloc 成功后 RSS 可能还没明显增加？
- [ ] 怎样用 free、pmap 和 /proc/PID/maps 核对内存变化？

**一句话总结：CPU 虚拟化让每个进程感觉自己独占 CPU，而内存虚拟化让每个进程感觉自己拥有独立的内存。**

[第 14 章 Memory API](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-api.pdf)将正式介绍 `malloc()`、`free()`、内存泄漏、野指针等 C 语言内存管理问题。
