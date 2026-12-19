# OSTEP 第20章：Paging — Smaller Tables（分页：更小的页表）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-smalltables.pdf) · [第 19 章 TLB](../19-tlb/summary.md) · [页表交互实验](simulator.html)（下载 HTML 后打开） · [三组实验记录](lab.md)

本章沿用教材记号，KB、MB、GB 分别按 2¹⁰、2²⁰、2³⁰ 字节计算。

这一章是前面 Paging（分页机制）和 TLB（地址转换后备缓冲器）的延续。

前面几章分别解决了不同的问题：

| 章节 | 核心问题 | 解决方案 |
|--------|--------|--------|
| Segmentation | 如何管理不同的内存区域 | 分段 |
| Paging | 如何解决外部碎片 | 固定大小的页 |
| TLB | 如何加速虚拟地址转换 | 缓存页表项 |
| Smaller Tables | 如何减少页表占用的内存 | 优化页表结构 |

**TLB 解决的是时间开销，而本章解决的是空间开销。**

## 一、章节目录

| 小节 | 内容 | 重要程度 |
|--------|--------|--------|
| 20.1 Simple Solution: Bigger Pages | 增大页面大小 | ★★★★ |
| 20.2 Hybrid Approach | 分段与分页结合 | ★★★★ |
| 20.3 Multi-level Page Tables | 多级页表 | ★★★★★ |
| 20.4 Inverted Page Tables | 反向页表 | ★★★★ |
| 20.5 Swapping the Page Tables to Disk | 将页表换出到磁盘 | ★★★ |
| 20.6 Summary | 本章总结 | ★★★ |
| Homework | 多级页表模拟实验 | ★★★★★ |

## 二、为什么页表太大？

假设一个系统具有：

- 32-bit 虚拟地址空间，即 4 GB。
- Page Size = 4 KB。
- PTE（Page Table Entry）= 4 Bytes。
- 每个进程拥有自己的页表。

虚拟页的数量为：

$$
\frac{2^{32}}{2^{12}}=2^{20}
$$

因此，每个进程的线性页表大小为：

$$
2^{20}\times 4=4\text{ MB}
$$

若 100 个进程各自维护完整的线性页表，仅页表就需要 400 MB。

注意，这些内存仅仅用于存储地址映射关系，甚至还没有存储程序真正的数据。

而且一个进程通常只使用虚拟地址空间的一小部分，很多 PTE 都是 invalid，却依然占据内存。

这就是本章需要解决的问题。

## 三、各小节详细讲解

### 20.1 Simple Solution: Bigger Pages（增大页面）

最简单的方法就是增大 Page Size。

假设将页面从 4 KB 增大到 16 KB。

| Page Size | VPN 位数 | Offset 位数 | 每进程线性页表 |
| --- | --- | --- | --- |
| 4 KB | 20 | 12 | 4 MB |
| 16 KB | 18 | 14 | 1 MB |

因为页面越大，虚拟页的数量越少，需要的 PTE 也越少。

[页表大小计算器](simulator.html)可调整页面大小和进程数量，观察总开销。

增大页面可能加剧 **Internal Fragmentation（内部碎片）**。

![页大小与内部碎片](images/fragmentation.svg)

现代 Linux 支持 Huge Pages，例如 x86-64 上的 2 MB 和 1 GB 页面。除了减少页表开销，还可以提高 TLB 的覆盖范围，这对于数据库、高性能计算等场景非常有用。

### 20.2 Hybrid Approach: Paging and Segments（分段与分页结合）

之前学习的 Segmentation 和 Paging 并不是完全互斥的。

我们可以给 Code、Heap、Stack 分别建立自己的页表，而不是给整个虚拟地址空间建立一张巨大的页表。

假设仍然是 32-bit 虚拟地址，4 KB 页面。

虚拟地址可以划分成：

`SN（2 位） | 段内 VPN（18 位） | Offset（12 位）`

SN：Segment Number，段编号

| SN | Segment |
|--------|--------|
| 00 | Unused |
| 01 | Code |
| 10 | Heap |
| 11 | Stack |

每个 Segment 都有自己的 Base Register 和 Bounds Register。

但是这里的 Base 和之前纯分段机制的 Base 不一样。

| 寄存器 | 纯分段机制 | 分段与分页结合 |
|--------|--------|--------|
| Base | 段的物理起始地址 | 该段页表的物理起始地址 |
| Bounds | 段的长度 | 页表的有效索引范围 |

寻找 PTE 的公式为：

$$
PTEAddr=Base[SN]+VPN\times sizeof(PTE)
$$

之后再根据 PTE 中的 PFN 完成地址转换。

缺点是仍然依赖固定的分段结构，无法很好地处理段内部稀疏的地址空间，而且不同大小的页表可能重新引入外部碎片。

因此，我们需要一种更加通用的解决方案。

### 20.3 Multi-level Page Tables（多级页表）

**这是本章最重要的部分，也是现代操作系统虚拟内存管理的核心知识。**

其本质是将原本的一维数组变成一棵树，按需分配页表。

假设原本的线性页表占据四个物理页面，其中第二、第三个页面完全没有有效 PTE。

新增的数据结构叫作 **Page Directory（页目录）**。

这里需要区分两个概念：

| 名称 | 全称 | 指向什么 |
|--------|--------|--------|
| PDE | Page Directory Entry | 下一级页表所在的物理页 |
| PTE | Page Table Entry | 程序数据所在的物理页 |

两者都可以包含 PFN 和 Valid Bit，但是它们指向的对象不同。

PDE 无效时，不需要为对应的下一级页表分配物理内存。

#### 为什么有四个 PDE，却只占三个物理页？

**两级是查找的深度，四项是目录的宽度，三页是当前分配给页表结构的物理空间。** 这里只计算存放映射信息的页，不包括程序的数据页。

假设虚拟空间为 16 MB，页大小 4 KB，PTE 占 4 B，目录按一整页分配。

1. 每张下级页表容纳 4096 ÷ 4 = 1024 个 PTE，能覆盖 1024 × 4 KB = 4 MB。
2. 16 MB ÷ 4 MB = 4，所以要给四个区间各留一个目录项。24 位虚拟地址拆成 `2 位目录索引 | 10 位页表索引 | 12 位偏移`。
3. 假设只有首尾两个区间存在映射。目录里的四个槽位都在，实际只需分配两张下级页表。

| 目录项 | 虚拟地址区间 | Valid | 下级页表 |
| --- | --- | --- | --- |
| PDE 0 | [0, 4 MB) | 1 | 已分配 |
| PDE 1 | [4, 8 MB) | 0 | 未分配 |
| PDE 2 | [8, 12 MB) | 0 | 未分配 |
| PDE 3 | [12, 16 MB) | 1 | 已分配 |

| 布局 | 目录页 | 存放 PTE 的页 | 合计 |
| --- | ---: | ---: | ---: |
| 完整线性页表 | 0 | 4 | 4 页 |
| 二级页表，仅首尾有映射 | 1 | 2 | **3 页** |
| 二级页表，四个区间均有映射 | 1 | 4 | 5 页 |

**中间两项无效，会少命中吗？** 本例中间 8 MB 目前没有任何有效映射。PDE 有效只说明可以继续查下级表，具体虚拟页是否映射还要看 PTE。TLB Hit 则表示所需的地址转换已经在缓存里。多建两张全是无效 PTE 的表，不会增加可用映射，也不会让 TLB 多命中。

**如果首次映射 5 MB 处的页面呢？** 目录索引是 1，在该 4 MB 区间内的偏移为 1 MB，对应下级表索引 256。操作系统分配并初始化一张下级表，填好第 256 项，让 PDE 1 指向它并生效。其余 1023 个 PTE 仍可无效。此时页表结构共 4 页。若这次还需要新数据页，另行计数。

[切换四个区间的映射状态](simulator.html)，对照上表。多级页表节省的是稀疏空间中下级表的存储开销。TLB 未命中时，成功转换反而多查一级。

#### 1\. 二级页表地址转换

使用一个典型的 32-bit 系统作为例子：

| 参数 | 数值 |
|--------|--------|
| Virtual Address | 32 bits |
| Page Size | 4 KB |
| PTE Size | 4 Bytes |
| Offset | 12 bits |
| VPN | 20 bits |
| 每页可容纳的 PTE | 1024 |

因为每张下级页表可以存储：

$$
\frac{4096}{4}=1024=2^{10}
$$

所以可以将 VPN 拆成两个 10-bit 的 Index。

`31–22：PD Index | 21–12：PT Index | 11–0：Offset`

整个过程可以分为三步：

第一步，找到 PDE：

$$
PDEAddr=PDBase+PDIndex\times4
$$

第二步，根据 PDE 找到下级页表，再找到 PTE：

$$
PTEAddr=PDE.PFN\times4096+PTIndex\times4
$$

第三步，根据 PTE 找到最终的物理地址：

$$
PA=PTE.PFN\times4096+Offset
$$

注意，Offset 从虚拟地址转换到物理地址的过程中始终保持不变。

#### 2\. C 语言中的位运算

```c
unsigned int pd_index = (va >> 22) & 0x3FF;
unsigned int pt_index = (va >> 12) & 0x3FF;
unsigned int offset   = va & 0xFFF;
```

其中：

- `0x3FF`：二进制低 10 位全部为 1。
- `0xFFF`：二进制低 12 位全部为 1。
- `>>`：右移运算。
- `&`：通过掩码提取指定的二进制位。

[虚拟地址拆分实验](simulator.html)中输入 `0x00401005`，得到目录索引 1、下级页表索引 1、偏移 5。

#### 3\. 多级页表的优缺点

| 优点 | 缺点 |
|--------|--------|
| 按需分配页表 | TLB Miss 时查找开销增加 |
| 适合稀疏地址空间 | 硬件和操作系统实现更加复杂 |
| 页表不需要整体物理连续 | 每一级都可能产生额外访存 |
| 节省大量物理内存 | 密集映射时存在额外目录开销 |

这里又出现了计算机科学中非常经典的 **Time-Space Trade-off（时间与空间的权衡）**。

假设不考虑 CPU Cache：

| 页表结构 | TLB Hit | TLB Miss 后成功访问 |
|--------|--------|--------|
| 一级页表 | 1 次访存 | 2 次访存 |
| 二级页表 | 1 次访存 | 3 次访存 |
| 四级页表 | 1 次访存 | 5 次访存 |
| 五级页表 | 1 次访存 | 6 次访存 |

这也解释了为什么 TLB 对现代操作系统如此重要。

#### 4\. 现代 Linux 的多级页表

在典型的 x86-64 四级分页模式下，使用 48-bit 虚拟地址和 4 KB 页面。

每一级使用 9 bits 进行索引，因为在 x86-64 中普通页表项占据 8 Bytes：

$$
4096/8=512=2^9
$$

`PGD（9 位）→ PUD（9 位）→ PMD（9 位）→ PTE（9 位）→ 页内偏移（12 位）`

Linux 还支持五级页表，在 PGD 和 PUD 之间增加 P4D。在四级分页模式下，P4D 被折叠。

在 Linux 内核代码中，你会经常遇到这些类型：

```c
pgd_t
p4d_t
pud_t
pmd_t
pte_t
```

这些就是不同层级的页表项类型。

#### 5\. 教材 Figure 20.5 的计算实例

教材使用了一个更小的地址空间，方便手动计算。

| 参数 | 数值 |
|--------|--------|
| Address Space | 16 KB |
| Page Size | 64 Bytes |
| Virtual Address | 14 bits |
| VPN | 8 bits |
| Offset | 6 bits |
| PD Index | 4 bits |
| PT Index | 4 bits |

假设需要转换虚拟地址 `0x3F80`。

`11 1111 1000 0000` 按 4、4、6 位拆为 `1111 | 1110 | 000000`。目录第 15 项指向页框 101，其中第 14 项指向数据页框 55。最终 PA = 55 × 64 + 0 = 3520 = **0x0DC0**。

这里每页只有 64 B，区别于前面 16 MB 例子。

原本需要 16 个物理页存储线性页表，现在只需要一个目录页和两个下级页表页，共 3 个物理页。

节省了：

$$
\frac{16-3}{16}=81.25\%
$$

#### 6\. 如何计算需要几级页表？

假设：

$$
n=\text{虚拟地址位数}
$$

$$
p=\log_2(\text{Page Size})
$$

$$
k=\log_2\left(\frac{\text{Page Size}}{\text{Entry Size}}\right)
$$

那么，在各级表项大小相同、每张表限制在一个页面内的情况下：

$$
Levels=\left\lceil\frac{n-p}{k}\right\rceil
$$

例如教材中的另一个例子：

| 参数 | 数值 |
|--------|--------|
| Virtual Address | 30 bits |
| Page Size | 512 Bytes |
| Entry Size | 4 Bytes |
| Offset | 9 bits |
| VPN | 21 bits |
| 每级 Index | 7 bits |

因此需要三级页表。

$$
\lceil21/7\rceil=3
$$

#### 7\. 多级页表与 TLB 的完整工作流程

~~~mermaid
flowchart TD
 A[虚拟地址] --> B{TLB 命中}
 B -->|是| E[检查权限并组合物理地址]
 B -->|否| C[读取 PDE]
 C -->|有效| D[读取 PTE]
 D -->|有效且驻留| F[填入 TLB] --> E
 E -->|允许| G[访问数据]
 C -->|无效| H[异常处理]
 D -->|无效或未驻留| H
 E -->|拒绝| H
~~~

如果 PDE、PTE 无效，或者权限检查失败，则进入异常处理流程。

**即使使用五级页表，只要 TLB Hit，就不需要遍历这五级页表。**

### 20.4 Inverted Page Tables（反向页表）

传统页表以虚拟页为索引，而反向页表以物理页为索引。

沿用 0x3F80 的例子，假设 PID = 7，完整 VPN 为 15 × 16 + 14 = 254。

**Traditional Page Table**

每个进程拥有自己的页表

| VPN | PFN |
|--------|--------|
| 254 | 55 |

VPN → PFN

**Inverted Page Table**

整个系统共享一张表

| PFN | PID | VPN |
|--------|--------|--------|
| 55 | 7 | 254 |

PFN → (PID, VPN)

假设物理内存为 8 GB，Page Size 为 4 KB。

物理页的数量为：

$$
\frac{2^{33}}{2^{12}}=2^{21}
$$

整个系统的反向页表只需要约 209 万个基本表项，而不是每个进程都为整个虚拟地址空间建立页表。

但是 CPU 发出的仍然是虚拟地址，因此需要根据 `(PID, VPN)` 反向查找 PFN。

直接遍历整个数组的复杂度是 $O(n)$，所以可以使用 Hash Table 加速查找，理想情况下达到平均 $O(1)$。

你可以从数据结构的角度理解这几种页表：

| 页表 | 对应数据结构 |
|--------|--------|
| Linear Page Table | Array |
| Multi-level Page Table | Tree |
| Inverted Page Table | Array + Hash Table |

### 20.5 Swapping the Page Tables to Disk（将页表换出到磁盘）

页表本身也是数据结构，也需要占用内存。

某些操作系统允许将部分页表存储在内核虚拟内存中，并在物理内存紧张时将其换出到磁盘。

需要使用时，再将其加载回来。

这里教材只是引入这个概念，后面的 Swapping 章节才会详细介绍。需要注意，这不是说现代 Linux 会常规地将硬件正在使用的页表直接换出到磁盘。

### 20.6 Summary（总结）

| 方案 | 核心思想 | 主要代价 |
|--------|--------|--------|
| Bigger Pages | 减少虚拟页数量 | 内部碎片 |
| Hybrid | 每个段独立管理页表 | 灵活性不足、外部碎片 |
| Multi-level | 按需建立树状页表 | 多级访存 |
| Inverted | 根据物理页建立全局表 | 查找复杂 |
| Swapping | 将部分页表换出 | 磁盘 I/O |

## 四、Homework（实验）

[官方实验目录](https://github.com/remzi-arpacidusseau/ostep-homework/tree/master/vm-smalltables) · [WSL 实测与逐条核对](lab.md)

### 1\. 作业要求

教材最后一页包含三个问题，以下是题意：

| 题目 | 需要完成的内容 |
|--------|--------|
| Question 1 | 二级和三级页表分别需要多少个寄存器定位页表？ |
| Question 2 | 使用随机种子 0、1、2 进行地址转换，并统计访存次数 |
| Question 3 | 分析页表访问的 Cache Hit 和 Cache Miss 情况 |

### 2\. 实验目的

理解如何从物理内存中逐级寻找 PDE 和 PTE，手动完成地址转换，并区分以下概念：

- TLB Miss
- Cache Miss
- Page Fault
- Page Table Walk

### 3\. 如何完成实验

在你的 WSL 中进入之前下载的 OSTEP 实验仓库：

```bash
cd ~/projects/operating-systems/ostep-homework/vm-smalltables
ls -l
```

查看实验说明：

```bash
cat README.md
```

查看参数：

```bash
python3 paging-multilevel-translate.py -h
```

运行三个随机种子：

```bash
python3 paging-multilevel-translate.py -s 0
python3 paging-multilevel-translate.py -s 1
python3 paging-multilevel-translate.py -s 2
```

自己计算之后，使用 `-c` 验证答案：

```bash
python3 paging-multilevel-translate.py -s 0 -c
python3 paging-multilevel-translate.py -s 1 -c
python3 paging-multilevel-translate.py -s 2 -c
```

### 4\. 作业参考答案

**Question 1**

无论是一级、二级、三级还是五级页表，定位页表根节点通常只需要一个基址寄存器。

因为每一级页表都保存着下一级页表的位置。

例如 x86-64 使用 `CR3` 保存顶级页表的物理基址等信息。

**Question 2**

对于二级页表，在不考虑 TLB 和 Cache 的情况下：

| 情况 | 页表查找访存次数 |
|--------|--------|
| PDE 无效 | 1 |
| PDE 有效，PTE 无效 | 2 |
| PDE 和 PTE 均有效 | 2 |
| 地址转换成功并读取数据 | 3 |

**Question 3**

页表访问同样具有 Temporal Locality（时间局部性）和 Spatial Locality（空间局部性）。

例如连续访问相邻虚拟页时，通常会重复访问相同的 PDE，而且相邻 PTE 可能位于同一个 Cache Line 中。

因此页表遍历可以受益于 CPU Cache，但随机访问大范围虚拟内存时，也可能产生大量 Cache Miss。

WSL 实测 30 次请求，查表共 57 次，成功读取数据 14 次，合计 71 次逻辑访存。未计入异常处理。

## 五、本章必须掌握的术语

| 英文 | 中文 |
|--------|--------|
| Linear Page Table | 线性页表 |
| Multi-level Page Table | 多级页表 |
| Page Directory | 页目录 |
| PDE | 页目录项 |
| PTE | 页表项 |
| PDBR | 页目录基址寄存器 |
| PTBR | 页表基址寄存器 |
| Page Table Walk | 页表遍历 |
| Inverted Page Table | 反向页表 |
| Sparse Address Space | 稀疏地址空间 |
| Huge Page | 大页 |
| Time-Space Trade-off | 时间空间权衡 |

## 六、在整个操作系统知识体系中的位置

结合你之前学习的 OSTEP 内容，到这一章为止，CPU 虚拟化和内存地址转换的主要基础机制已经基本覆盖了。

对于你未来想做的 HFT Quant Developer，多级页表、TLB、Huge Pages、Cache Locality 都是值得重点掌握的底层知识，因为它们直接关系到内存访问延迟和程序性能。

**本章最核心的一句话：多级页表通过树状结构避免为未使用的虚拟地址区域分配页表空间，再利用 TLB 降低多级查找带来的时间开销。**
