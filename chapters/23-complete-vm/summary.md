# Chapter 23 — Complete Virtual Memory Systems（完整的虚拟内存系统）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-complete.pdf) · [上一章](../22-page-replacement/summary.md) · [父子进程内存实验](lab.md) · [离线交互演示](simulator.html)

这一章是 OSTEP 关于虚拟内存部分的综合性章节。前面学习的是各个独立的机制，这一章则介绍真实操作系统如何将这些机制组合起来，构建完整的虚拟内存系统。

教材主要介绍两个操作系统：

- **VAX/VMS**：早期具有代表性的虚拟内存系统。
- **Linux**：现代虚拟内存系统，以 x86 架构为主要讨论对象。

本章涉及性能优化、内存保护、安全性以及实际的内存管理机制。

## 一、知识体系

你之前学习的虚拟内存知识，在这一章基本串联起来了。

~~~mermaid
flowchart TD
 A[程序发出虚拟地址] --> B{TLB 命中}
 B -->|是| C[检查权限]
 B -->|否| D[遍历页表]
 D -->|有效且驻留| C
 C -->|允许| E[访问物理内存]
 C -->|写保护| F[内核判断 COW 或非法访问]
 D -->|未驻留或无映射| G[内核检查虚拟内存区域]
 G -->|合法| H[按需清零、文件读取或换入]
 H --> I[更新映射后重试]
 F -->|合法私有写| I
~~~

| 之前的章节 | 解决的问题 |
|--------|--------|
| Address Translation | 如何转换地址 |
| Segmentation | 如何划分地址空间 |
| Paging | 如何按页管理内存 |
| TLB | 如何加速地址转换 |
| Smaller Tables | 如何减少页表占用 |
| Swapping Mechanisms | 如何使用磁盘扩展内存 |
| Swapping Policies | 如何选择被淘汰的页面 |
| Complete VM Systems | 如何构建真实的内存管理系统 |

## 二、23.1 VAX/VMS Virtual Memory

### 1\. Memory Management Hardware

VAX 使用以下内存架构：

| 属性 | 数值 |
|--------|--------|
| 虚拟地址长度 | 32 bits |
| 虚拟地址空间 | 4 GB |
| Page Size | 512 B |
| VPN | 23 bits |
| Offset | 9 bits |

![VAX 地址拆分](images/vax.svg)

VAX 将 Segmentation 和 Paging 结合起来使用。

由于页面只有 512 bytes，如果采用单级线性页表，假设每个 PTE 占用 4 bytes，那么每个进程的完整页表需要：

$$
2^{23}\times4=32\text{ MiB}
$$

这对于当时的计算机而言非常大。

因此 VAX 将用户地址空间划分为不同区域，分别管理页表，甚至允许部分用户页表本身被换出到磁盘。

### 2\. A Real Address Space（真实的地址空间）

VAX/VMS 在 P0 区安排程序代码和堆，在 P1 区安排用户栈。两个区域各自管理页表。

这里有两个重要知识点。

**第一：为什么 NULL Pointer 会产生 Segmentation Fault？**

```c
int *p = NULL;
*p = 10;
```

**第一行合法**，它让指针变量保存空指针值。第二行试图通过空指针写入整数，属于 C 语言的未定义行为。即使 `&p` 是可用的地址，也不代表 `p` 指向有效对象。

![指针自身的位置和空指针值](images/null.svg)

操作系统通常不允许用户程序访问虚拟地址 0 附近的页面。

CPU 尝试访问该地址时，MMU 检查页表，发现访问不合法，触发异常。Linux 内核通常向进程发送 `SIGSEGV`。

这也解释了你之前使用 GDB 调试空指针时看到的错误。

**第二：为什么 Kernel 被映射到进程的虚拟地址空间？**

这样可以方便内核处理系统调用及访问用户数据。

例如：

```c
write(fd, buffer, size);
```

内核需要读取用户空间中 `buffer` 指向的数据。

但内核地址被映射，并不代表用户程序可以直接访问内核内存。CPU 特权级和页表权限会阻止这种访问。

### 3\. Page Replacement（页面置换）

VAX 的硬件没有提供 Reference Bit，因此实现 LRU 比较困难。

VMS 采用 **Segmented FIFO**，为每个进程限制驻留页面数量，并设置两个全局队列：

`进程 FIFO → 淘汰候选页 → 全局 Clean List（干净页）或 Dirty List（脏页）`

页面被真正回收前，如果原进程再次访问，可以重新取得该页面，避免磁盘 I/O。

相关概念：

| 概念 | 含义 |
|--------|--------|
| RSS | Resident Set Size，驻留在物理内存中的页面规模 |
| Clean Page | 内容未被修改的页面 |
| Dirty Page | 内容已经被修改的页面 |
| Clustering | 将多个待写回页面合并处理 |
| Reference Bit | 用于记录页面是否被访问过 |

### 4\. Demand Zeroing（按需清零）

假设程序申请了大量匿名内存：

```c
char *p = malloc(100 * 1024 * 1024);
```

操作系统不一定立即为这 100 MiB 分配全部物理页面。

在实际访问尚未建立物理映射的页面时，才触发缺页异常，由操作系统准备相应的页面。

清零的目的之一是防止进程读取其他进程遗留的数据。

这是一种 **Lazy Allocation（延迟分配）** 思想。

### 5\. Copy-on-Write（写时复制）

这是本章非常重要的知识点。

之前学习 `fork()` 时，你知道子进程会继承父进程的地址空间。但现代操作系统通常不会立即复制所有物理页面。

**子进程写入后，父进程什么时候同步？** 对普通私有页面，修改不会自动同步。内核只在需要时为写入方建立私有副本。即使父进程执行了 `wait()`，它读到的仍然是自己的值。

![同一 VPN 在父子页表中指向不同 PFN](images/cow.svg)

[逐步演示 fork、写入异常与 execvp](simulator.html) · [页表、TLB 与共享内存对照实验](lab.md)

## 三、23.2 The Linux Virtual Memory System

相比 VAX/VMS，这部分更值得你重点学习。

### 1\. The Linux Address Space

经典的 32-bit Linux 将虚拟地址空间划分为 3 GB 用户空间和 1 GB 内核空间。

注意，这是经典的 32 位 Linux 布局，并不是现代 64 位 Linux 的固定地址划分方式。

Linux 内核有两种值得区分的内存分配接口：

| 属性 | `kmalloc()` | `vmalloc()` |
|--------|--------|--------|
| 使用者 | Kernel | Kernel |
| 虚拟地址连续 | 是 | 是 |
| 物理地址连续 | 是 | 不保证 |
| 释放函数 | `kfree()` | `vfree()` |
| 典型用途 | 内核数据结构 | 大型缓冲区 |

你之前学习的 `malloc()` 是用户空间的内存分配接口，而 `kmalloc()` 和 `vmalloc()` 是内核空间的内存分配接口。

### 2\. Page Table Structure（页表结构）

x86-64 通常采用四级页表，也支持五级页表。

以常见的 48-bit 虚拟地址、4 KiB 页面为例：

$$
9+9+9+9+12=48
$$

地址转换过程：

`CR3 → PML4 → Page Directory Pointer Table → Page Directory → Page Table → 物理页框基址 + Offset`

这就是之前 Chapter 20 Smaller Tables 中多级页表在真实硬件中的应用。

### 3\. Large Page Support（大页支持）

Linux 不仅支持普通的 4 KiB 页面，也支持 Huge Pages。

| Page Size | 映射 1 GiB 所需的页面数 |
|--------|--------|
| 4 KiB | 262,144 |
| 2 MiB | 512 |
| 1 GiB | 1 |

Huge Page 最大的优势是提高 TLB Coverage（TLB 覆盖范围）。

[TLB 覆盖范围计算器](simulator.html)可比较相同表项数量下的三种页大小。理论覆盖范围 = TLB Entries × Page Size。实际 CPU 对不同页大小的 TLB 容量可能不同。

Huge Pages 的优缺点：

| 优点 | 缺点 |
|--------|--------|
| 减少 TLB Miss | 增加内部碎片 |
| 减少页表开销 | 物理内存分配更困难 |
| 减少页表遍历层数 | 可能增加回收和交换成本 |

Linux 还提供 THP（Transparent Huge Pages），可以在不修改应用程序的情况下使用大页。

**这部分对于低延迟系统、高频交易、数据库和高性能计算都很有价值。**

### 4\. The Page Cache（页面缓存）

Page Cache 的主要作用是减少磁盘 I/O。

`应用 → 普通文件 read / write 或文件映射 → Page Cache ⇄ 后备存储`

假设第一次执行：

```c
read(fd, buffer, 4096);
```

如果文件内容不在缓存中，内核可能需要从磁盘读取数据。

第二次读取同一部分文件时，如果数据仍在 Page Cache 中，就可以直接从 RAM 获取。

#### 2Q Replacement Algorithm

教材介绍了一种基于两个队列的页面管理策略：

新页面先进入 Inactive List，再次访问时可能提升到 Active List。内存紧张时，优先从不活跃页面中选回收对象。

这样可以避免一次性读取大型文件时，把其他经常使用的数据全部淘汰。

需要注意，教材对 Linux 页面回收和后台写回线程的描述具有历史性。现代 Linux 还存在 Multi-Gen LRU 等机制，不能将教材中的实现完全等同于当前内核。

### 5\. Memory Mapping（内存映射）

你之前问过 `mmap()` 是否独立于 Heap、Stack 和 BSS。

这一章进一步说明了 `mmap()` 的实际应用：可执行文件、动态链接库和普通文件都可以映射到虚拟地址空间。

```c
int fd = open("test.txt", O_RDONLY);

char *p = mmap(NULL, 4096, PROT_READ,
               MAP_PRIVATE, fd, 0);

printf("%c\n", p[0]);
```

这里可以通过指针访问文件内容，而不需要显式调用 `read()`。

尚未加载的文件页面可以在访问时通过 Demand Paging 载入内存。

### 6\. Security and Buffer Overflows（内存安全）

例如：

```c
void func(char *input) {
    char buffer[100];
    strcpy(buffer, input);
}
```

如果输入超过缓冲区能够容纳的范围，就可能覆盖其他内存数据。

现代操作系统使用多种保护机制。

| 机制 | 功能 |
|--------|--------|
| NX Bit | 禁止执行指定页面中的指令 |
| ASLR | 随机化用户虚拟地址空间布局 |
| KASLR | 随机化内核地址空间布局 |
| Page Protection | 限制页面的读、写、执行权限 |

你之前多次运行 C 程序，发现 Code、Heap、Stack 的地址每次都不一样，这正是 ASLR 等地址随机化机制的体现。

### 7\. Meltdown and Spectre

这部分涉及现代 CPU 的 Speculative Execution（推测执行）。

CPU 为了提高性能，会提前执行可能需要执行的指令。如果预测错误，会撤销这些指令对架构状态的影响，但某些微架构状态可能留下痕迹。

这些痕迹可能造成信息泄露。

教材进一步介绍 **KPTI（Kernel Page Table Isolation）**。

**传统方式**

用户和内核映射位于同一套页表中，依靠权限隔离。

**KPTI**

大部分内核映射从用户页表中移除。

KPTI 可以缓解部分安全问题，但也会增加用户态和内核态切换的开销，并不能解决所有 Spectre 类漏洞。

## 四、Homework（实验）

本章原文没有单独设置 Homework。下面是我为你的 WSL Ubuntu 环境补充的实验。

### 实验1：查看真实进程地址空间

```bash
cat /proc/$$/maps
```

或者：

```bash
pmap -x $$
```

其中 `$$` 是当前 Shell 的 PID。

观察输出中的：

- `[heap]`
- `[stack]`
- `libc.so`
- 匿名内存映射
- `r-xp`、`rw-p` 等页面权限

### 实验2：观察 Copy-on-Write

[下载 cow.c](cow.c) 和 [shared.c](shared.c)，参照[实验讲义](lab.md)编译。WSL 实测，私有变量的父进程读到 10，共享映射的父进程读到 20。

这个实验展示了父子进程地址空间的独立性，但仅凭输出不能直接证明底层物理页面发生了 COW。

### 实验3：查看 Huge Pages

```bash
getconf PAGE_SIZE
```

```bash
grep -i huge /proc/meminfo
```

查看 THP 配置：

```bash
cat /sys/kernel/mm/transparent_hugepage/enabled
```

### 实验4：查看 Page Cache

```bash
free -h
```

```bash
grep -E 'Cached|Dirty|Writeback' /proc/meminfo
```

### 实验5：查看 ASLR

```bash
cat /proc/sys/kernel/randomize_va_space
```

| 数值 | 含义 |
|--------|--------|
| 0 | 禁用 ASLR |
| 1 | 部分地址随机化 |
| 2 | 更完整的地址随机化 |

**本次 WSL 快照**　Shell 的 maps 有 25 行，基础页大小 4096 B，Hugepagesize 为 2048 kB，HugePages_Total 为 0，THP 为 `madvise`。专用大页池与透明大页是两种机制。Cached 为 406908 kB，Dirty 和 Writeback 均为 0，ASLR 配置值为 2。这些数值随环境和采样时刻变化。

## 五、本章学习优先级

结合你的 COMS 4118 和未来 HFT Quant Developer 方向，我建议按照以下优先级掌握，而不是花大量时间记忆 VAX 的历史实现。

| 知识点 | 重要程度 |
|--------|--------|
| Copy-on-Write | ★★★★★ |
| Demand Paging / Demand Zeroing | ★★★★★ |
| Linux Address Space | ★★★★★ |
| Huge Pages | ★★★★★ |
| Page Cache | ★★★★★ |
| 多级页表 | ★★★★★ |
| `kmalloc()` / `vmalloc()` | ★★★★☆ |
| `mmap()` | ★★★★★ |
| ASLR / NX Bit | ★★★★☆ |
| KPTI | ★★★☆☆ |
| Meltdown / Spectre | ★★★☆☆ |
| VAX/VMS 历史架构 | ★★☆☆☆ |

## 六、23.3 Summary

到这里，你已经阅读到了 OSTEP 虚拟内存部分的最后一个实质性章节。

整个 Virtualization 部分可以归纳为两个核心问题：

| CPU Virtualization | Memory Virtualization |
|--------|--------|
| Process | Address Space |
| Context Switch | Address Translation |
| Limited Direct Execution | Memory Protection |
| CPU Scheduling | Paging |
| MLFQ / CFS | TLB |
| Multiprocessor Scheduling | Swapping |
| CPU Sharing | Page Replacement |

CPU 虚拟化让每个进程感觉自己拥有独立的 CPU；内存虚拟化让每个进程感觉自己拥有独立的地址空间。

接下来是 Chapter 24 的虚拟化总结，然后进入 **Chapter 25：Concurrency（并发）**，开始学习 Thread、Lock、Condition Variable、Semaphore 和 Deadlock。

并发部分对于 COMS 4118、Linux 内核开发以及高频交易系统同样非常重要。
