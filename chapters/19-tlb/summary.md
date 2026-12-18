# Chapter 19 — Paging: Faster Translations (TLBs)

**分页机制：加速地址转换**

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-tlbs.pdf) · [第 18 章](../18-paging/summary.md) · [离线交互实验](simulator.html)（下载后用浏览器打开）

这一章是上一章 Paging（分页机制）的延续，主要解决一个问题：

**分页机制虽然解决了内存分配的问题，但是每次访问内存都需要查询页表（Page Table），如何降低地址转换的开销？**

解决方案就是 TLB（Translation Lookaside Buffer，地址转换后备缓冲器，也称快表）。

TLB 是 MMU（Memory Management Unit，内存管理单元）中的一种高速硬件缓存，用于缓存虚拟页号（VPN）到物理页框号（PFN）的映射关系。

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| Introduction | 为什么需要 TLB | 1 | ★★★★★ |
| 19.1 TLB Basic Algorithm | TLB 基本工作流程 | 2–3 | ★★★★★ |
| 19.2 Example: Accessing An Array | 数组访问与局部性原理 | 3–5 | ★★★★★ |
| 19.3 Who Handles The TLB Miss? | 硬件与操作系统处理 TLB Miss | 6–8 | ★★★★★ |
| 19.4 TLB Contents | TLB 的内部结构 | 8 | ★★★★★ |
| 19.5 TLB Issue: Context Switches | 上下文切换与 ASID | 9–10 | ★★★★★ |
| 19.6 TLB Issue: Replacement Policy | TLB 替换策略 | 10–11 | ★★★★ |
| 19.7 A Real TLB Entry | 真实硬件中的 TLB | 11–12 | ★★★★ |
| 19.8 Summary | 本章总结 | 12 | ★★★ |
| Homework | TLB 性能测量实验 | 15–16 | ★★★★★ |

## 二、每个部分详细讲解

### Introduction：为什么需要 TLB？

上一章已经介绍了分页机制：

$$
VA=(VPN,Offset)
$$

$$
PA=(PFN,Offset)
$$

其中 VPN 到 PFN 的映射存储在 Page Table 中，而 Page Table 本身也存储在内存中。

因此，在最简单的单级页表模型下，如果没有 TLB，每次读取数据就需要两次逻辑上的内存访问：

![单级页表查询](images/walk.svg)

如果每次都要查询页表，开销就会很大。多级页表甚至可能需要更多次访问。

引入 TLB 后：

![TLB 命中](images/hit.svg)

TLB Hit 时，可以跳过页表查询。

需要注意，**TLB 缓存的是地址映射关系，而不是实际的数据。**

| 结构 | 存储内容 | 所在位置 |
|--------|--------|--------|
| Page Table | 页的映射关系 | 主存 |
| TLB | 部分地址映射关系 | CPU 内部 |
| CPU Cache | 指令或数据的副本 | CPU 内部 |
| RAM | 程序指令、数据等 | 主存 |

### 19.1 TLB Basic Algorithm

假设虚拟地址为 32 bits，Page Size 为 4 KB。

因为：

$$
4KB=2^{12}\text{ Bytes}
$$

所以：

`31 … 12：VPN（20 位） | 11 … 0：Offset（12 位）`

CPU 首先提取 VPN：

```c
VPN = VirtualAddress >> 12;
```

再提取 Offset：

```c
Offset = VirtualAddress & 0xFFF;
```

查询 TLB：

```c
TLB_Lookup(VPN);
```

如果命中，则直接获取 PFN，并检查访问权限。

```c
PhysicalAddress = (PFN << 12) | Offset;
```

如果没有命中，则查询 Page Table，获得映射关系后更新 TLB。

下面可以模拟整个地址转换过程。

[地址转换实验](simulator.html)中，VA = 0x1234，VPN = 1，页内偏移为 0x234。若 PFN = 7，则 PA = 0x7234。Hit 和 Miss 影响查找过程，最终地址相同。

假设页面有效、权限允许，且不考虑普通 CPU Cache。

### 19.2 Example: Accessing An Array

这一节介绍两个非常重要的概念：Spatial Locality 和 Temporal Locality。

教材假设：

- Virtual Address：8 bits
- Page Size：16 Bytes
- 数组包含 10 个 int，每个占用 4 Bytes
- 数组起始虚拟地址为 100

TLB 初始为空，仅统计数组访问。下标 0、3、7 首次进入不同页，发生 3 次 Miss，其余 7 次 Hit，命中率 70%。

运行以下代码：

```c
int sum = 0;

for (int i = 0; i < 10; i++) {
    sum += a[i];
}
```

只考虑数组元素的访问：

| 元素 | Virtual Address | VPN | TLB |
|--------|--------|--------|--------|
| a$$
0
$$ | 100 | 6 | Miss |
| a$$
1
$$ | 104 | 6 | Hit |
| a$$
2
$$ | 108 | 6 | Hit |
| a$$
3
$$ | 112 | 7 | Miss |
| a$$
4
$$ | 116 | 7 | Hit |
| a$$
5
$$ | 120 | 7 | Hit |
| a$$
6
$$ | 124 | 7 | Hit |
| a$$
7
$$ | 128 | 8 | Miss |
| a$$
8
$$ | 132 | 8 | Hit |
| a$$
9
$$ | 136 | 8 | Hit |

虽然访问的是 10 个不同的虚拟地址，但是只涉及 3 个虚拟页，因此只需要缓存 3 个映射关系。

**Spatial Locality（空间局部性）**

访问某个地址后，很可能继续访问附近的地址。例如遍历数组。

**Temporal Locality（时间局部性）**

刚刚访问过的地址，很可能在短时间内再次被访问。例如循环中反复读取同一个数组。

如果再次遍历上述数组，而且三个映射仍然保留在 TLB 中，那么命中率就是 100%。

### 19.3 Who Handles The TLB Miss?

当发生 TLB Miss 时，由谁负责查询 Page Table？

有两种方案。

|  | Hardware-managed | Software-managed |
|--------|--------|--------|
| 处理者 | CPU 硬件 | OS Kernel |
| 代表架构 | x86、ARM64 | 经典 MIPS |
| 是否需要进入内核 | 普通 Miss 不需要 | 需要 |
| 页表格式 | 受硬件约束 | 更加灵活 |
| 查询方式 | Hardware Page Walk | TLB Miss Handler |

- **硬件管理**　TLB Miss → 硬件遍历页表 → 填入 TLB → 继续执行。
- **软件管理**　TLB Miss → 陷入内核 → 处理程序查页表并填入 TLB → 返回并重试原指令。

这里和之前学过的 Limited Direct Execution 有联系。

System Call 返回时，通常继续执行系统调用之后的指令；而软件处理 TLB Miss 后，需要重新执行导致异常的那条指令。

还有一个问题：如果 TLB Miss Handler 自己又发生 TLB Miss 怎么办？

可以通过固定保留部分 TLB Entry，或者让 Handler 使用不需要普通地址转换的内存区域来避免无限递归。

**TLB Miss 不等于 Page Fault。**

| 情况 | 含义 |
|--------|--------|
| TLB Hit | 缓存中存在地址映射 |
| TLB Miss | 缓存中没有地址映射 |
| Page Fault | 地址转换或访问无法正常完成，需要异常处理 |
| Segmentation Fault | 在 Linux 中，非法内存访问等情况可能导致 SIGSEGV |

普通 TLB Miss 完全可能发生在合法且已经驻留于物理内存的页面上。

### 19.4 TLB Contents: What's In There?

一个 TLB Entry 可以包含：

简化的 TLB Entry 结构

| 字段 | 含义 |
|--------|--------|
| VPN | Virtual Page Number |
| PFN | Physical Frame Number |
| Valid Bit | 该 TLB Entry 是否有效 |
| Protection Bits | 读、写、执行权限 |
| ASID | 地址空间标识符 |
| Dirty Bit | 页面是否被修改过（取决于架构） |

可以把它理解成下面这样的表：

| VPN | PFN | Valid | Protection | ASID |
|--------|--------|--------|--------|--------|
| 6 | 25 | 1 | rw- | 1 |
| 7 | 12 | 1 | rw- | 1 |
| 8 | 31 | 1 | r-x | 1 |
| — | — | 0 | — | — |

教材还介绍了 Fully Associative Cache（全相联缓存）。

它允许任意映射存放在任意 TLB Entry 中，硬件可以并行匹配多个 Entry。实际处理器也可能使用组相联、多级 TLB 等结构。

特别注意两个 Valid Bit 的区别：

- TLB Valid Bit = 0：这条缓存记录无效。
- Page Table Valid Bit = 0：在教材模型中，这个虚拟页没有有效映射。

前者不代表后者。

### 19.5 TLB Issue: Context Switches

这是本章非常重要的一个问题。

每个进程都有独立的虚拟地址空间，因此两个进程可以拥有相同的 VPN，却对应不同的 PFN。

![进程间映射冲突](images/switch.svg)

假设 Process 1 正在运行，TLB 中缓存了：

```text
VPN 10 → PFN 100
```

此时发生 Context Switch，CPU 开始运行 Process 2。

如果 Process 2 也访问 VPN 10，就可能错误地访问 PFN 100，而不是 PFN 170。

有两种解决方案。

**方案一：TLB Flush**

每次切换地址空间时，将相关 TLB Entry 标记为无效。

优点是简单，缺点是进程重新运行后需要重新建立缓存。

**方案二：ASID（Address Space Identifier）**

在 TLB Entry 中增加地址空间标识。

| ASID | VPN | PFN |
|--------|--------|--------|
| 1 | 10 | 100 |
| 2 | 10 | 170 |

[切换 ASID](simulator.html)，观察 VPN 10 如何在进程 1 指向 PFN 100，在进程 2 指向 PFN 170。

切换进程时，两个映射均可保留，硬件根据 ASID 和 VPN 共同匹配。

#### ASID 和 PID 有什么区别？

**ASID 标识虚拟地址空间。** 对普通的非全局映射，可以把 TLB 查询从 `TLB_Lookup(VPN)` 理解为 `TLB_Lookup(ASID, VPN)`。沿用上表，查找 (2, 10) 时，(1, 10) 即使有效也不能命中。若只有 (1, 10) 留在 TLB 中，结果是 Miss，硬件或内核需要查询第二个地址空间的页表。

|  | PID | ASID |
|--------|--------|--------|
| 全称 | Process Identifier | Address Space Identifier |
| 标识对象 | 进程 | 虚拟地址空间 |
| 主要使用者 | 操作系统 | MMU / TLB |
| 主要用途 | 进程管理 | 地址转换 |
| 数量 | 通常较多 | 受硬件位宽限制 |
| 是否可以复用 | 可以 | 可以，但需要处理旧缓存 |

同一进程中的多个线程通常共享同一个地址空间，因此可以使用相同的 ASID。

**标识符用完了怎么办？** 假设 ASID 有 8 位，最多有 256 种编码。这不限制系统只能有 256 个进程。旧地址空间退出后，若把 ASID 1 交给另一个地址空间，必须先确保旧的 (1, 10) 等记录不会再命中。否则即使 ASID 和 VPN 都匹配，也可能取到旧的 PFN。

MIPS、ARM 和 RISC-V 使用 ASID 这一术语。x86-64 的类似机制称为 PCID（Process Context Identifier）。

### 19.6 Issue: Replacement Policy

TLB 的容量是有限的。如果 TLB 已经满了，又需要加入新的映射关系，应该删除哪个 Entry？

这就是 Replacement Policy（替换策略）。

| 策略 | 全称 | 原理 |
|--------|--------|--------|
| LRU | Least Recently Used | 淘汰最久没有使用的 Entry |
| Random | Random Replacement | 随机淘汰一个 Entry |

假设 TLB 只能容纳 4 个 Entry，而程序循环访问 5 个不同的 Page：

```text
1 2 3 4 5 1 2 3 4 5 ...
```

[单步执行 LRU](simulator.html)。前四次填满 TLB，第五次淘汰 1，第六次访问 1 时又淘汰 2。每次重用前，目标页的映射刚好被淘汰。

这种情况下，LRU 的命中率为 0%。Random Replacement 反而可能表现得更好。

所以，看起来更智能的算法不一定在所有场景下都更有效。

注意：**淘汰 TLB Entry 并不意味着释放物理内存，也不意味着删除 Page Table Entry。** 它只是删除了一条缓存记录。

### 19.7 A Real TLB Entry

教材以 MIPS R4000 为例，介绍真实硬件中的 TLB。

教材简化的 MIPS TLB 结构（未按实际位宽绘制）

`VPN | G | ASID | PFN | C | D | V`

| 字段 | 含义 |
|--------|--------|
| VPN | Virtual Page Number |
| PFN | Physical Frame Number |
| G | Global Bit，置位时忽略 ASID |
| ASID | Address Space Identifier |
| C | 控制硬件缓存属性 |
| D | Dirty Bit，在该架构中用于控制写入 |
| V | Valid Bit |

MIPS 还提供了专门操作 TLB 的指令：

| 指令 | 功能 |
|--------|--------|
| TLBP | 查询指定映射 |
| TLBR | 读取 TLB Entry |
| TLBWI | 写入指定 Entry |
| TLBWR | 写入由随机替换机制选择的 Entry |

这些属于 Privileged Instructions（特权指令），普通用户程序不能随意执行。

否则，一个进程就可能通过修改 TLB 来访问其他进程的物理内存。

### 19.8 Summary

这一节还引入了一个重要概念：

**TLB Coverage / TLB Reach（TLB 覆盖范围）**

$$
\text{TLB Reach}=\text{Entries}\times\text{Page Size}
$$

假设 TLB 有 64 个 Entry：

[覆盖范围计算器](simulator.html)中，64 项 × 4 KiB = 256 KiB，64 项 × 2 MiB = 128 MiB。假设所有 Entry 均用于所选页面大小。

这就是为什么现代操作系统支持 Huge Pages（大页）。

对于数据库、科学计算、低延迟交易系统等需要频繁访问大量内存的应用，大页可以减少 TLB 压力。

不过，大页也可能增加内部碎片，并且实际硬件对不同大小页面支持的 TLB Entry 数量可能不同。

教材第 19 章的完整内容参见原文。

---

## 三、重要公式补充：Effective Access Time

这部分是额外补充的性能分析，不是教材的独立小节。

假设：

- TLB 查询时间：$t$
- 内存访问时间：$m$
- TLB 命中率：$h$

对于简单单级页表模型：

$$
EAT=h(t+m)+(1-h)(t+2m)
$$

化简：

$$
\boxed{EAT=t+(2-h)m}
$$

[性能计算器](simulator.html)中，设 h = 99%、m = 100 ns、t = 1 ns，得到 EAT = 1 + 1.01 × 100 = 102 ns。

简化串行访问模型，不考虑多级页表、流水线及 CPU Cache。

## 四、Homework（实验）

这次作业和之前的 Python 模拟器不同，需要自己编写 C 程序，在真实机器上测量 TLB 的性能。

教材作业位于 PDF 第 15–16 页。

### 1\. 作业要求

| Question | 任务 |
|--------|--------|
| Q1 | 研究计时器的精度 |
| Q2 | 编写 `tlb.c`，测量每页访问时间 |
| Q3 | 编写脚本，逐渐增加访问的页面数量 |
| Q4 | 绘制实验结果 |
| Q5 | 防止编译器优化掉实验循环 |
| Q6 | 将程序绑定到一个 CPU |
| Q7 | 提前初始化内存，避免首次访问开销 |

### 2\. 这个作业要学什么？

通过访问越来越多的 Page，观察平均访问时间是否出现明显的跳跃，从而推测 TLB 的容量以及是否存在多级 TLB。

![WSL 访存耗时](images/trace.svg)

[实测 CSV](result.csv) · [C 源码](tlb.c) · [运行脚本](run.sh) · [绘图脚本](plot.py)

本次 WSL 测试绑定 CPU 0，页大小 4096 B。每组共做 4,194,304 次读改写。8 页为 0.877 ns/次，16 页为 14.619 ns/次。相同页内偏移可能导致缓存组冲突，单次测量也可能受调度影响。这里测的是循环平均耗时，不能直接把跳变位置当作 TLB 容量。

### 3\. 创建实验目录

从本仓库根目录执行 `cd chapters/19-tlb`。可用 `getconf PAGE_SIZE` 检查页大小。Q1 可通过 `clock_getres(CLOCK_MONOTONIC, &res)` 查询标称分辨率，再对比连续计时的最小正差值。

### 4\. 编写 tlb.c

下面是一个可以用于实验的实现：

```c
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr,
                "Usage: %s <pages> <trials>\n",
                argv[0]);
        return 1;
    }

    char *tail;
    long pages = strtol(argv[1], &tail, 10);
    if (*tail || pages <= 0 || pages > INT_MAX) return 1;
    long trials = strtol(argv[2], &tail, 10);
    if (*tail || trials <= 0 || trials > INT_MAX) return 1;

    long page_size = sysconf(_SC_PAGESIZE);

    if (page_size <= 0 || (size_t)pages > SIZE_MAX / (size_t)page_size)
        return 1;

    size_t jump = page_size / sizeof(unsigned int);
    size_t length = (size_t)pages * jump;

    volatile unsigned int *a =
        calloc(length, sizeof(unsigned int));

    if (a == NULL)
        return 1;

    // Initialize one element per page
    for (size_t i = 0; i < length; i += jump)
        a[i] = 1;

    struct timespec start, end;

    clock_gettime(CLOCK_MONOTONIC, &start);

    for (int t = 0; t < trials; t++) {
        for (size_t i = 0; i < length; i += jump) {
            a[i] += 1;
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);

    double elapsed =
        (end.tv_sec - start.tv_sec) * 1e9
        + (end.tv_nsec - start.tv_nsec);

    double average =
        elapsed / ((double)pages * trials);

    printf("%ld,%.3f\n", pages, average);

    free((void *)a);

    return 0;
}
```

### 5\. 解释核心代码

首先：

```c
long page_size = sysconf(_SC_PAGESIZE);
```

获取操作系统的 Page Size，通常是 4096 Bytes。

```c
size_t jump = page_size / sizeof(unsigned int);
```

假设 unsigned int 为 4 Bytes：

$$
jump=\frac{4096}{4}=1024
$$

因此下面的循环：

```c
for (size_t i = 0; i < length; i += jump) {
    a[i] += 1;
}
```

每次跳过 1024 个 unsigned int，也就是跳过 4096 Bytes。

我们故意不连续访问数组，而是每次访问不同的 Page，从而增加 TLB 的压力。

这里的 `volatile` 和你之前做内存分配实验时使用的 `volatile` 类似，可以防止编译器直接消除这些内存访问。

### 6\. 编译和运行

```bash
gcc -O2 -Wall tlb.c -o tlb
```

#### 三种 GCC 编译命令的区别

| 编译命令 | 优化级别 | 调试信息 | 编译警告 |
|--------|--------|--------|--------|
| `gcc -O2 -Wall tlb.c -o tlb` | O2 优化 | 无 | 常用警告 |
| `gcc -g tlb.c -o tlb` | 默认 O0 | 有 | 默认警告 |
| `gcc tlb.c -o tlb` | 默认 O0 | 无 | 默认警告 |

**1\. `-O2`：Optimization**

让编译器优化程序，提高执行效率。

GCC 常见的优化级别：

| 参数 | 含义 |
|--------|--------|
| `-O0` | 不进行大部分优化，默认选项 |
| `-O1` | 基础优化 |
| `-O2` | 较全面的性能优化 |
| `-O3` | 更激进的性能优化 |
| `-Os` | 优化程序体积 |
| `-Og` | 兼顾优化与调试 |
| `-Ofast` | 更激进的优化，可能放宽语言标准约束 |

例如：

```c
int x = 10;
int y = 20;
int z = x + y;
printf("%d\n", z);
```

编译器可能直接优化成：

```c
printf("%d\n", 30);
```

这称为 Constant Folding（常量折叠）。

**2\. `-Wall`：Warning**

开启一组常用的编译警告。

例如：

```c
int main() {
    int x = 10;
    return 0;
}
```

使用 `-Wall` 编译可能得到：

```text
warning: unused variable 'x'
```

注意，`-Wall` 并不是开启所有警告，也不会直接提高程序运行速度。

通常推荐：

```bash
gcc -O2 -Wall -Wextra tlb.c -o tlb
```

**3\. `-g`：Debug Information**

在可执行文件中加入调试信息，让 GDB 能够识别源代码、变量名称、行号等信息。

```bash
gcc -g tlb.c -o tlb
gdb ./tlb
```

在 GDB 中运行后，用 `next` 单步执行到 `pages` 赋值语句之后再打印。所需步数随源码行号变化。

```text
(gdb) break main
(gdb) run 16 1000000
(gdb) next
(gdb) print pages
(gdb) backtrace
```

`-g` 和 `-O2` 并不冲突，可以同时使用：

```bash
gcc -g -O2 -Wall tlb.c -o tlb
```

不过，优化后的代码可能让 GDB 难以跟踪某些变量和指令。

**一般来说，调试时使用 `-g -O0`，性能测试时使用 `-O2`。**

#### 改变访问页数

先进行几次测试：

```bash
./tlb 1 1000000
./tlb 16 1000000
./tlb 64 1000000
./tlb 1024 1000000
```

两个参数分别表示访问的页面数量和重复实验的次数。

输出格式为：

```text
页面数量,平均每次访问的纳秒数
```

#### 四组原始输出怎么读？

以下来自分享中的终端记录，每组遍历 1,000,000 轮。与前面 [13 组绑核数据](result.csv) 的总访问次数和运行条件不同，分开记录。这里测的是每次 `a[i] += 1` 的平均耗时，包含循环开销。覆盖范围按页数乘页大小计算，每页只读改写一个元素。

| Pages | 访问地址覆盖范围 | 平均耗时 | 相对 1 Page |
|--------|--------|--------|--------|
| 1 | 4 KiB | 0.846 ns | 1× |
| 16 | 64 KiB | 13.693 ns | 16.19× |
| 64 | 256 KiB | 27.768 ns | 32.82× |
| 1024 | 4 MiB | 27.307 ns | 32.28× |

假设你的 Page Size 为 4096 Bytes。

**1\. 当 Pages = 1**

```text
1,0.846
```

内层循环每轮只访问一个元素，相当于反复执行：

```c
a[0] += 1;
a[0] += 1;
a[0] += 1;
```

始终访问同一个虚拟地址。

因此，在预热之后：

- TLB 很可能一直命中。
- L1 Data Cache 很可能一直命中。
- 时间局部性极强。

所以访问速度非常快。

**2\. 当 Pages = 16**

```text
16,13.693
```

程序反复访问 16 个不同的页面：

```c
a[0] += 1;
a[1024] += 1;
a[2048] += 1;
// ...
a[15360] += 1;
```

访问延迟明显增加。

但是，这不一定是因为 TLB Miss，还有可能是 CPU Cache Conflict（缓存冲突）。

因为每次访问的地址相差 4096 Bytes，在许多 CPU 的 L1 Data Cache 设计中，这些地址可能映射到相同的 Cache Set。

**3\. 当 Pages = 64**

```text
64,27.768
```

访问时间进一步增加。

可能涉及 TLB 容量压力、CPU Cache 冲突、缓存替换以及更高层级的缓存访问。

**4\. 当 Pages = 1024**

```text
1024,27.307
```

与 64 Pages 的结果基本持平，相差约 1.7%。

说明在这两个测试点之间，没有观察到进一步明显的平均延迟增长。

但这并不意味着你的 TLB 有 1024 个 Entry。

**能从这些结果推出 TLB 有多少项吗？** 四个点只能表明 64 页和 1024 页两次平均耗时接近。中间的变化、缓存组冲突与 TLB 未命中各占多少都无法从这四次计时分辨。可用下一节脚本增加采样点，再检查运行环境。

同时查看你的 CPU 信息：

```bash
lscpu
```

查看 Page Size：

```bash
getconf PAGESIZE
```

查看 CPU Cache：

```bash
lscpu -C
```

如果你的 WSL 支持硬件性能计数器，还可以使用：

```bash
perf stat -e dTLB-loads,dTLB-load-misses,cache-misses \
    ./tlb 64 1000000
```

事件是否可用取决于硬件、WSL 和权限。`cache-misses` 也不直接等同于 L1 数据缓存冲突次数。

**为什么保留 volatile？** 编译器可能消除没有可观察结果的数组写入。通过 volatile 指针读写能保留这些操作，但不会禁用 CPU Cache，也不强制触发 TLB Miss。

#### 对照实验 · 优化级别越高就一定越快吗？

~~~bash
for opt in 0 2 3; do
    gcc -O"$opt" -Wall tlb.c -o "tlb_O$opt"
done
for opt in 0 2 3 2 3 0 3 0 2; do
    echo "O$opt"
    taskset -c 0 "./tlb_O$opt" 64 1000000
done
~~~

WSL 实测，固定 CPU 0 和 64 页，每次遍历 1,000,000 轮，每轮测试改变三个程序的启动顺序。单位为 ns/次。

| 优化级别 | 第一轮 | 第二轮 | 第三轮 | 中位数 |
| --- | ---: | ---: | ---: | ---: |
| `-O0` | 14.530 | 13.765 | 14.225 | 14.225 |
| `-O2` | 29.932 | 28.773 | 27.853 | 28.773 |
| `-O3` | 26.471 | 27.306 | 27.593 | 27.306 |

这三轮中 `-O0` 的平均访问耗时都最低。这里只比较了一个程序在一种工作负载下的表现，不能推出关闭优化普遍更快，也无法据此判断 TLB 命中率。比较不同页数时，应保持编译选项一致。

### 7\. 编写 Bash 脚本

创建 `run.sh`：

```bash
#!/bin/bash
set -eu
cpu=${CPU:-0}

echo "pages,ns_per_access"

for pages in 1 2 4 8 16 32 64 128 256 512 1024 2048 4096
do
    taskset -c "$cpu" ./tlb "$pages" "$(( 4194304 / pages ))"
done
```

运行：

```bash
bash run.sh > local.csv
cat local.csv
```

这里的：

```bash
taskset -c 0
```

表示将程序绑定到 CPU 0，避免调度器在不同 CPU 之间迁移程序，影响实验结果。如果 CPU 0 不在允许使用的 CPU 集合中，需要换成其他可用 CPU。

这也和 Chapter 10 Multiprocessor Scheduling 中的 Cache Affinity 有联系。

### 8\. 绘制实验结果

仓库的 `plot.py` 默认读取实测 `result.csv`。绘制自己的数据时，将文件名改为 `local.csv`。需要 Python 3 与 Matplotlib。

```python
import csv
import matplotlib.pyplot as plt

pages = []
times = []

with open("result.csv") as f:
    for row in csv.DictReader(f):
        pages.append(int(row["pages"]))
        times.append(float(row["ns_per_access"]))

plt.plot(pages, times, marker="o")
plt.xscale("log", base=2)

plt.xlabel("Number of Pages")
plt.ylabel("Time per Access (ns)")
plt.title("TLB Size Measurement")

plt.grid()
plt.savefig("tlb.png", dpi=200)
```

运行：

```bash
python3 plot.py
```

WSL 的虚拟化环境、CPU Cache、Huge Pages、调度以及硬件预取都可能影响测量结果，因此不能仅凭延迟曲线精确确定 TLB 容量。

## 五、本章必须掌握的知识点

| 知识点 | 重要程度 |
|--------|--------|
| TLB 与 Page Table 的区别 | ★★★★★ |
| TLB Hit / TLB Miss | ★★★★★ |
| TLB Miss 与 Page Fault 的区别 | ★★★★★ |
| Spatial / Temporal Locality | ★★★★★ |
| Hardware / Software Managed TLB | ★★★★★ |
| Context Switch 与 TLB Flush | ★★★★★ |
| ASID / PCID | ★★★★★ |
| LRU / Random Replacement | ★★★★ |
| TLB Coverage | ★★★★★ |
| Huge Pages | ★★★★ |
| TLB 性能测量 | ★★★★★ |

这一章对于你以后学习 HFT（高频交易）和 Low-Latency Systems 也很有价值，因为 TLB Miss、CPU Cache Miss、Page Fault、CPU Affinity 都是低延迟系统中需要考虑的性能问题。

**下一章 Chapter 20 — Paging: Smaller Tables** 将解决分页机制的另一个问题：如何减少 Page Table 本身占用的内存空间。
