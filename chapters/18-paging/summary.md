# OSTEP 第 18 章：Paging: Introduction（分页机制）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-paging.pdf) · [第 17 章](../17-free-space/summary.md) · [分页地址转换与页表大小实验](simulator.html)（下载 HTML 后打开）

这一章是操作系统内存虚拟化（Memory Virtualization）中非常核心的一章。

前面学习的 Segmentation（分段机制）和 Free-Space Management（空闲空间管理），都涉及如何管理不同大小的内存空间，以及如何解决外部碎片问题。

而这一章介绍了一种新的解决方案：**不再按照不同大小的段分配物理内存，而是将内存划分成固定大小的块，即 Paging（分页）。**

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| 18.1 A Simple Example And Overview | 分页原理与地址转换 | 1–5 | ★★★★★ |
| 18.2 Where Are Page Tables Stored? | 页表的存储位置 | 5–6 | ★★★★★ |
| 18.3 What's Actually In The Page Table? | 页表项的数据结构 | 6–7 | ★★★★★ |
| 18.4 Paging: Also Too Slow | 分页机制的性能开销 | 8–9 | ★★★★★ |
| 18.5 A Memory Trace | 内存访问过程分析 | 9–12 | ★★★★ |
| 18.6 Summary | 本章总结 | 12 | ★★★ |
| Homework | 分页地址转换实验 | 文末 | ★★★★★ |

## 二、每个部分讲了什么？

### 18.1 A Simple Example And Overview

#### 1\. 什么是 Paging？

分页机制将虚拟内存和物理内存分别划分为相同大小的固定块。

| 概念 | 英文 | 含义 |
|--------|--------|--------|
| 页 | Page | 虚拟内存中的固定大小块 |
| 页框 | Page Frame | 物理内存中的固定大小块 |
| 页表 | Page Table | 记录虚拟页与物理页框的映射 |
| 虚拟页号 | VPN | Virtual Page Number |
| 物理页框号 | PFN | Physical Frame Number |
| 页内偏移量 | Offset | 页内部的字节位置 |

现代 Linux 中常见的基本页面大小为 4 KiB，即 4096 bytes。

教材使用了一个非常小的例子：

- 虚拟地址空间：64 bytes。
- 物理内存空间：128 bytes。
- Page Size：16 bytes。
- 虚拟页数量：4。
- 物理页框数量：8。

~~~text
虚拟页号    0   1   2   3
物理页框    3   7   5   2
~~~

教材 Figure 18.2 的映射关系：虚拟地址连续，但对应的物理地址不一定连续。

这就是 Paging 最重要的思想。

即使一个进程需要四个连续的虚拟页，操作系统也不需要找到四个连续的物理页框，只需要找到四个空闲页框即可。

因此，分页消除了固定页框分配层面的外部碎片问题，但仍可能存在内部碎片（Internal Fragmentation）。

#### 2\. 什么是 Page Table？

操作系统需要记录每个虚拟页被放到了哪个物理页框。

教材中的 Page Table 如下：

| VPN | PFN |
|--------|--------|
| 0 | 3 |
| 1 | 7 |
| 2 | 5 |
| 3 | 2 |

通常，每个进程拥有自己的虚拟地址空间及相应的页表。同一个虚拟地址在不同进程中可以对应完全不同的物理地址。

#### 3\. 地址转换（Address Translation）

虚拟地址由两部分组成：

$$
VA=VPN\times PageSize+Offset
$$

物理地址则为：

$$
PA=PFN\times PageSize+Offset
$$

假设 CPU 要访问虚拟地址 21。

因为虚拟地址空间为 64 bytes，所以地址需要 6 bits；页面大小为 16 bytes，所以 Offset 需要 4 bits，剩余 2 bits 为 VPN。

$$
21=(010101)_2
$$

[打开地址转换模拟器](simulator.html)，将 VA 从 31 调到 32。页内偏移从 15 回到 0，PFN 从 7 变成 5，物理地址从 127 跳到 80。

以 21 为例，虚拟地址 `01 | 0101` 变为物理地址 `111 | 0101`。

$$
VPN=\lfloor 21/16 \rfloor=1
$$

$$
Offset=21\bmod16=5
$$

查页表得到 PFN = 7。

$$
PA=7\times16+5=117
$$

**地址转换只改变页号，不改变页内偏移量。**

### 18.2 Where Are Page Tables Stored?

页表存储在哪里？

答案是：**通常存储在由操作系统管理的物理内存中。**

为什么不直接存储在 CPU 寄存器中？因为页表太大了。

假设：

| 参数 | 数值 |
|--------|--------|
| 虚拟地址长度 | 32 bits |
| 虚拟地址空间 | 4 GiB |
| Page Size | 4 KiB |
| PTE Size | 4 bytes |
| Offset 长度 | 12 bits |
| VPN 长度 | 20 bits |

![32 位虚拟地址的页号与页内偏移](images/address.svg)

虚拟页数量：

$$
2^{20}=1,048,576
$$

如果使用线性页表，每个虚拟页对应一个 4-byte 的 PTE，那么：

$$
PageTableSize=2^{20}\times4=4\text{ MiB}
$$

100 个进程就需要 400 MiB 的内存来存储页表。

[线性页表大小计算器](simulator.html)支持 32、48、64 位虚拟地址。试试 48 位、4 KiB 页和 8 B 页表项，得到 2³⁶ × 8 B = 512 GiB。

以上是理论计算，假设为每个虚拟页都分配一个页表项，不代表现代 Linux 的实际页表占用。

这也就是为什么现代操作系统需要 Multi-Level Page Table（多级页表）。

### 18.3 What's Actually In The Page Table?

#### 1\. Page Table Entry（PTE）

页表是一种数据结构，而 PTE 是页表中的一个条目。

最简单的页表可以理解成一个数组。

```c
page_table[VPN]
```

但是 PTE 并不只是存储 PFN，它还包含其他信息。

| 字段 | 含义 | 作用 |
|--------|--------|--------|
| PFN | Physical Frame Number | 对应的物理页框 |
| Valid Bit | 有效位 | 映射是否合法 |
| Present Bit | 存在位 | 页面是否驻留于物理内存 |
| Protection Bits | 保护位 | 控制读、写、执行权限 |
| Dirty Bit | 脏位 | 页面是否被修改 |
| Accessed Bit | 访问位 | 页面是否被访问过 |

可以用一个简化的 C 结构体理解：

```c
struct pte {
    unsigned int pfn;
    bool valid;
    bool present;
    bool readable;
    bool writable;
    bool executable;
    bool dirty;
    bool accessed;
};
```

注意，这只是教学示意，实际硬件中的 PTE 通常使用紧凑的位字段编码。

#### 2\. x86 Page Table Entry

教材 Figure 18.5 展示了传统 32-bit x86 的 PTE 格式。

~~~text
位 31–12   11–9   8   7    6  5   4    3    2    1    0
   PFN     软件    G  PAT   D  A  PCD  PWT  U/S  R/W  P
~~~

传统 x86 4 KiB 页的 32-bit PTE 示意，并非现代 x86-64 的完整格式。

重点理解以下几个概念。

**Present Bit**

如果页面不在物理内存中，访问它会触发 Page Fault（缺页异常）。操作系统判断该访问是否合法，以及是否需要分配或加载页面。

**Dirty Bit**

例如：

```c
int x = 10;
x = 20;
```

写入内存可能使对应页面的 Dirty Bit 被设置。

如果页面之后需要被换出，操作系统可以利用这个信息判断是否需要保存修改后的内容。

**Protection Bits**

例如，代码所在页面通常可读、可执行，但不可写；普通栈和堆页面通常可读、可写，但不可执行。

**Accessed Bit**

记录页面是否被访问过，可以辅助操作系统进行页面置换决策。

### 18.4 Paging: Also Too Slow

分页虽然解决了外部碎片问题，但是引入了性能开销。

假设 CPU 执行：

```asm
movl 21, %eax
```

在最简单的分页模型中，CPU 不能直接访问物理地址 21，而是需要先查询页表。

| 步骤 | 操作 |
| --- | --- |
| 拆分 | VA 21 → VPN 1，Offset 5 |
| 第一次访存 | 读取页表项，得到 PFN 7 |
| 拼接 | PA = 7 × 16 + 5 = 117 |
| 第二次访存 | 读取物理地址 117 的数据 |

这里只统计该指令的数据读取，暂不计取指。原本只需要一次内存访问，现在需要两次。

这里假设没有 TLB、缓存等优化，并且采用单级页表。

#### 1\. PTBR（Page Table Base Register）

页表本身也在内存中，那么 CPU 怎么知道页表在哪里？

通过 PTBR，即页表基址寄存器。

$$
PTEAddr=PTBR+VPN\times sizeof(PTE)
$$

例如：

```c
PTBR = 1024;
VPN = 3;
PTE_SIZE = 4;
```

那么：

$$
PTEAddr=1024+3\times4=1036
$$

注意：1036 是页表项本身的物理地址，而不是最终需要访问的数据地址。

#### 2\. 如何通过位运算进行地址转换？

假设页面大小为 4 KiB：

```c
unsigned long vpn = va >> 12;
unsigned long offset = va & 0xFFF;

unsigned long pfn = page_table[vpn].pfn;

unsigned long pa = (pfn << 12) | offset;
```

| 运算 | 作用 |
|--------|--------|
| `va >> 12` | 提取虚拟页号 |
| `va & 0xFFF` | 提取低 12 位偏移量 |
| `page_table[vpn]` | 查询对应页表项 |
| `pfn << 12` | 计算物理页框起始地址 |
| `\\| offset` | 合并页内偏移量 |

这就是分页地址转换的基本实现逻辑。

#### 3\. 如何解决性能问题？

分页机制面临两个主要问题：

| 问题 | 解决方案 |
|--------|--------|
| Page Table 太大 | Multi-Level Page Table |
| Address Translation 太慢 | TLB |

TLB（Translation Lookaside Buffer）是 MMU 中用于缓存地址转换结果的硬件结构。

如果 TLB 中已经存在 VPN 到 PFN 的映射，就可以避免重新遍历页表。

这也是下一章的主要内容。

### 18.5 A Memory Trace（内存访问追踪）

这一节通过一个简单的数组初始化程序，分析分页机制下实际发生了多少次内存访问。

```c
int array[1000];

for (int i = 0; i < 1000; i++) {
    array[i] = 0;
}
```

假设每个 `int` 占用 4 bytes，那么整个数组占用 4000 bytes。

教材将循环简化为四条汇编指令：

```asm
1024 movl $0x0,(%edi,%eax,4)
1028 incl %eax
1032 cmpl $0x03e8,%eax
1036 jne 1024
```

| 指令 | 作用 |
|--------|--------|
| `movl` | 将 array$$
i
$$ 设置为 0 |
| `incl` | i++ |
| `cmpl` | 比较 i 和 1000 |
| `jne` | 如果不相等，继续循环 |

其中：

- `%edi` 存储数组的起始地址。
- `%eax` 存储数组下标。
- `0x03e8` 是十六进制的 1000。

教材假设页面大小为 1024 bytes，页表基址为 1024，数组虚拟起始地址为 40000。

相关页表映射如下：

| VPN | PFN | 内容 |
|--------|--------|--------|
| 1 | 4 | Code |
| 39 | 7 | Array |
| 40 | 8 | Array |
| 41 | 9 | Array |
| 42 | 10 | Array |

例如，访问 `array[0]`：

$$
VPN=\lfloor40000/1024\rfloor=39
$$

$$
Offset=40000\bmod1024=64
$$

$$
PA=7\times1024+64=7232
$$

#### 一次循环需要访问多少次内存？

| 第一次迭代（假设 PTE 为 4 B） | PTE 物理地址 | 指令或数据物理地址 |
| --- | --- | --- |
| 取 movl | 1028 | 4096 |
| 写 array[0] | 1180 | 7232 |
| 取 incl | 1028 | 4100 |
| 取 cmpl | 1028 | 4104 |
| 取 jne | 1028 | 4108 |

**合计 10 次访存。** 指令都在虚拟页 1，所以每次取指都查询 1024 + 1 × 4 = 1028。数组首元素在虚拟页 39，对应页表项位于 1024 + 39 × 4 = 1180。

在没有 TLB 和缓存的简化模型中，每次循环有四次取指令、一次数据写入，以及五次对应的页表查询。

因此，1000 次循环就需要 10000 次内存访问。

这一节最重要的知识点是：**不仅访问变量需要进行地址转换，CPU 获取指令本身也需要进行地址转换。**

### 18.6 Summary（总结）

分页机制的优势与缺点：

| 优势 | 缺点 |
|--------|--------|
| 消除基本页框分配中的外部碎片 | 可能产生内部碎片 |
| 不要求物理内存连续 | 页表占用额外内存 |
| 支持稀疏虚拟地址空间 | 地址转换产生额外开销 |
| 方便实现内存保护 | 需要硬件支持 |
| 方便实现页面共享 | 增加内存管理复杂度 |

以上覆盖了教材第 18.1–18.6 节的主要知识点。

---

## 三、Paging 与之前章节的关系

你之前学习过 `malloc()`、`brk()`、`mmap()`、Segmentation 和 Free-Space Management。现在可以把这些知识串联起来了。

例如：

```c
int *p = malloc(10000 * sizeof(int));

if (p != NULL) p[0] = 100;
```

整个过程可以分为以下几个层次：

~~~mermaid
flowchart TD
 A[应用调用 malloc] --> B[分配器查找并分割空闲块]
 B -->|空间不足| C[通过 brk 或 mmap 申请空间]
 C --> D[内核管理虚拟内存区域]
 D --> E[分配成功后写入首元素]
 B -->|已有空间| E
 E --> F[MMU 查询 TLB 或页表]
 F -->|映射有效且有写权限| G[写入物理内存]
 F -->|页面尚未驻留| H[缺页处理后重试]
 H --> F
~~~

需要注意，Linux 可以采用 Demand Paging（按需分页），因此 `malloc()` 成功返回并不意味着所有对应的物理页框都已经分配。

### Segmentation 和 Paging 的区别

| 对比 | Segmentation | Paging |
|--------|--------|--------|
| 分配单位 | Segment | Page |
| 单位大小 | 可变 | 固定 |
| 地址组成 | Segment + Offset | VPN + Offset |
| 地址转换 | Base + Offset | PFN × Page Size + Offset |
| 物理连续性 | 单个段通常需要连续 | 不同页框不需要连续 |
| 外部碎片 | 存在 | 基本页框分配层面不存在 |
| 内部碎片 | 相对较少 | 存在 |
| 管理结构 | Segment Table | Page Table |

**采用 Paging 后，Code、Heap、Stack、BSS 等逻辑区域依然存在。**

只不过这些区域在底层都可以由若干个 Page 组成，不再要求每个区域对应一整块连续的物理内存。

---

## 四、Homework（实验）

[官方实验目录](https://github.com/remzi-arpacidusseau/ostep-homework/tree/master/vm-paging)

在你的 WSL Ubuntu 环境中执行：

```bash
cd ~/projects/operating-systems/ostep-homework/vm-paging

ls -l

python3 paging-linear-translate.py -h
```

### 参数介绍

| 参数 | 含义 |
|--------|--------|
| `-P` | Page Size，页面大小 |
| `-a` | Address Space Size，虚拟地址空间大小 |
| `-p` | Physical Memory Size，物理内存大小 |
| `-v` | 显示详细页表信息 |
| `-n` | 生成的虚拟地址数量 |
| `-u` | 有效虚拟页的目标百分比 |
| `-s` | 随机种子 |
| `-c` | 显示计算结果 |

### Question 1：虚拟地址空间大小对页表的影响

运行：

```bash
python3 paging-linear-translate.py -P 1k -a 1m -p 512m -v -n 0

python3 paging-linear-translate.py -P 1k -a 2m -p 512m -v -n 0

python3 paging-linear-translate.py -P 1k -a 4m -p 512m -v -n 0
```

假设每个 PTE 占用 4 bytes：

| Address Space | Page Size | PTE 数量 | 页表大小 |
|--------|--------|--------|--------|
| 1 MiB | 1 KiB | 1024 | 4 KiB |
| 2 MiB | 1 KiB | 2048 | 8 KiB |
| 4 MiB | 1 KiB | 4096 | 16 KiB |

结论：页面大小不变时，虚拟地址空间越大，线性页表越大。

### Question 2：Page Size 对页表的影响

```bash
python3 paging-linear-translate.py -P 1k -a 1m -p 512m -v -n 0

python3 paging-linear-translate.py -P 2k -a 1m -p 512m -v -n 0

python3 paging-linear-translate.py -P 4k -a 1m -p 512m -v -n 0
```

| Address Space | Page Size | PTE 数量 | 页表大小 |
|--------|--------|--------|--------|
| 1 MiB | 1 KiB | 1024 | 4 KiB |
| 1 MiB | 2 KiB | 512 | 2 KiB |
| 1 MiB | 4 KiB | 256 | 1 KiB |

为什么不把 Page Size 设置得特别大？

因为页面越大，可能浪费的页内空间也越大，而且会降低内存管理的粒度。

### Question 3：手动进行地址转换

```bash
python3 paging-linear-translate.py -P 1k -a 16k -p 32k -v -u 50
```

然后自己根据输出的页表计算：

```text
VPN = VA / PageSize
Offset = VA % PageSize
PFN = PageTable[VPN]
PA = PFN * PageSize + Offset
```

如果对应的 PTE 无效，那么此次地址访问非法。

计算完成后，使用 `-c` 检查答案：

```bash
python3 paging-linear-translate.py -P 1k -a 16k -p 32k -v -u 50 -c
```

**WSL 实测（默认种子）**　VA 13189 = 12 × 1024 + 901，查表得到 PFN 15，所以 PA = 15 × 1024 + 901 = 16261。VA 8989 对应 VPN 8，该项无效，不能继续计算物理地址。

然后分别将 `-u` 改为 0、25、50、75、100，观察有效映射数量和非法访问概率的变化。

### Question 4：不同的页面大小和随机种子

```bash
python3 paging-linear-translate.py -P 8 -a 32 -p 1024 -v -s 1

python3 paging-linear-translate.py -P 8k -a 32k -p 1m -v -s 2

python3 paging-linear-translate.py -P 1m -a 256m -p 512m -v -s 3
```

观察不同配置下的页号、偏移量、页表长度和物理地址。

例如，8 bytes 的页面对于现代通用操作系统来说过小，会产生巨大的页表管理开销。

### Question 5：探索模拟器的限制

```bash
python3 paging-linear-translate.py -P 4k -a 64m -p 32m -v
```

观察当虚拟地址空间大于物理内存时，模拟器如何处理。

需要区分模拟器的限制与真实操作系统的能力。真实操作系统可以支持大于物理内存的虚拟地址空间，因为虚拟页面不必全部同时驻留于物理内存。

**WSL 核对结果**　Q1 三组分别有 1024、2048、4096 项，Q2 为 1024、512、256 项。Q4 加 `-n 0` 仅统计页表项，三组为 4、4、256 项。Q5 的模拟器明确要求物理内存大于地址空间，拒绝了这组参数。

---

## 五、本章必须掌握的公式

假设虚拟地址长度为 $m$ bits，页面大小为 $2^n$ bytes。

| 计算内容 | 公式 |
|--------|--------|
| Offset Bits | $n$ |
| VPN Bits | $m-n$ |
| Virtual Page Count | $2^{m-n}$ |
| Page Table Size | $2^{m-n}\times sizeof(PTE)$ |
| VPN | $\lfloor VA/PageSize\rfloor$ |
| Offset | $VA\bmod PageSize$ |
| Physical Address | $PFN\times PageSize+Offset$ |
| PTE Address（线性页表） | $PTBR+VPN\times sizeof(PTE)$ |

## 六、后续章节

| 章节 | 内容 | 解决的问题 |
|--------|--------|--------|
| Chapter 18 | Paging | 如何实现分页 |
| Chapter 19 | TLB | 如何加快地址转换 |
| Chapter 20 | Smaller Tables | 如何减少页表占用 |
| Chapter 21 | Swapping: Mechanisms | 如何使用磁盘扩展内存 |
| Chapter 22 | Swapping: Policies | 如何选择需要换出的页面 |

对于你的 COMS 4118 Operating Systems 学习，这一章属于必须掌握的基础知识。尤其是 VPN、PFN、PTE、PTBR 和 Offset 之间的关系，后面的 TLB、多级页表、Page Fault、Demand Paging 和 Copy-on-Write 都建立在这些概念之上。
