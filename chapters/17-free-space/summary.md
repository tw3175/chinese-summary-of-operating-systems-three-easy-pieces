# OSTEP 第 17 章：Free-Space Management（空闲空间管理）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-freespace.pdf) · [上一章：分段](../16-segmentation/summary.md) · [分割、合并和分配策略实验](simulator.html)（下载 HTML 后打开）

这一章主要讲的是：**操作系统和内存分配器如何管理空闲内存，以及如何高效地分配和回收不同大小的内存块。**

结合前面学习的 Address Space、Memory API 和 Segmentation，前面我们已经知道了如何通过 `malloc()` 申请内存，通过 `free()` 释放内存。这一章则深入研究这些函数背后的实现机制。

核心问题包括：

- 如何记录哪些内存已经被使用，哪些仍然空闲？
- `malloc()` 如何找到合适的内存块？
- `free()` 为什么不需要传入内存块的大小？
- 如何处理内存碎片（Fragmentation）？
- 如何设计一个高效的内存分配器（Memory Allocator）？

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| Introduction | 内存碎片问题 | 1 | ★★★★★ |
| 17.1 Assumptions | 内存分配的基本假设 | 2–3 | ★★★★ |
| 17.2 Low-level Mechanisms | 内存分配底层机制 | 3–11 | ★★★★★ |
| 17.3 Basic Strategies | 内存分配策略 | 11–13 | ★★★★★ |
| 17.4 Other Approaches | 其他内存管理方法 | 13–15 | ★★★★ |
| 17.5 Summary | 本章总结 | 15 | ★★★ |
| Homework | 内存分配模拟实验 | 末页 | ★★★★★ |

## 二、每个部分讲了什么？

### 17.1 Assumptions（基本假设）

首先需要理解两个概念。

**1\. External Fragmentation（外部碎片）**

`空闲 10 B | 已用 10 B | 空闲 10 B`

固定内存池内，`malloc(15)` 失败。

虽然总共有 20 Bytes 的空闲内存，但是它们不连续，因此无法满足一次 15 Bytes 的连续分配请求。

**2\. Internal Fragmentation（内部碎片）**

假设程序申请了 13 Bytes，但是分配器由于内存对齐等原因，实际提供了 16 Bytes 的空间。

![内部碎片](images/fragmentation.svg)

| 类型 | 浪费发生的位置 |
|--------|--------|
| External Fragmentation | 已分配内存块之间 |
| Internal Fragmentation | 已分配内存块内部 |

本章主要研究外部碎片问题。

### 17.2 Low-level Mechanisms（底层机制）

这是本章最重要的部分，介绍了六个核心机制。

#### 1\. Free List（空闲链表）

内存分配器需要一个数据结构来记录所有尚未分配的内存区域。

一种简单的实现就是 Linked List。

每一个节点记录一个空闲内存块的信息。

例如：

```c
typedef struct node {
    size_t size;
    struct node *next;
} node_t;
```

其中：

- `size`：当前空闲内存块的大小。
- `next`：指向下一个空闲内存块的指针。

#### 2\. Splitting（分割）

假设有一块 100 Bytes 的空闲内存，现在执行：

```c
void *p = malloc(30);
```

分配器可以将这块内存分成两个部分。

`空闲 100 B` → `已用 30 B | 空闲 70 B`

简化模型，暂不考虑 Header 和内存对齐。

剩余的空闲内存继续保留在 Free List 中。

#### 3\. Coalescing（合并）

当程序执行 `free()` 时，如果被释放的内存与其他空闲内存相邻，就可以合并它们。

例如，释放两块空闲区中间的 10 B 后，三个相邻的 10 B 块可以合并为 30 B，此时就能满足 15 B 请求。

注意：Coalescing 只能合并地址连续的空闲内存块，不需要移动仍在使用的内存。

#### 4\. Tracking the Size of Allocated Regions（记录已分配内存的大小）

这是一个非常值得思考的问题。

```c
int *p = malloc(100);
free(p);
```

为什么 `malloc()` 需要传入大小，而 `free()` 不需要？

因为分配器可以在返回给用户的内存之前存储一个 **Header（头部信息）**。

![Header 中的 size 和 magic](images/header.svg)

简化的 Header 结构：

```c
typedef struct {
    int size;
    int magic;
} header_t;
```

**size 和 magic 分别有什么用？**

| 字段 | 图中的值 | 分配器用它回答什么问题 |
| --- | --- | --- |
| `size` | 100 | 用户区有多大？回收时还要加上头部本身。 |
| `magic` | 1234567 | 读到的头部是否带有分配时写入的约定标记？ |

假设每个 int 占 4 B，没有额外填充。两个字段都只占 4 B，与字段里存的数字大小无关。

~~~text
地址    1000          1004             1008                 1108
        | size = 100 | magic = 1234567 | 用户可用 100 B       |
        ↑ Header 起点                   ↑ p                  ↑ 块尾（不含）
~~~

分配器在分配时写入这两个字段。释放时可以先检查 `hptr->magic == 1234567`，不匹配就报告异常。这个数由分配器自己选定。匹配也不能证明指针一定合法，随意读取非法指针前面的地址本身就可能出错。

当调用 `free(p)` 时，分配器可以通过指针运算找到 Header：

```c
header_t *hptr = (header_t *)p - 1;
```

然后读取：

```c
hptr->size;
```

就知道这块内存有多大了。

这里的 `-1` 不是向前移动 1 Byte，而是向前移动一个 `header_t` 的大小。

在这个简化模型中：

$$
100+8=108\text{ Bytes}
$$

用户申请了 100 Bytes，分配器实际需要管理 108 Bytes。

真实分配器还需要考虑对齐、状态标记等额外信息。

#### 5\. Embedding a Free List（嵌入式空闲链表）

还有一个问题：如果我们正在实现 `malloc()`，那么如何为 Free List 的节点分配内存？

总不能在实现 `malloc()` 的过程中，再调用自己的 `malloc()`。

解决办法是直接利用空闲内存本身存储链表节点。

例如：

```c
node_t *head = mmap(
    NULL,
    4096,
    PROT_READ | PROT_WRITE,
    MAP_ANONYMOUS | MAP_PRIVATE,
    -1,
    0
);

if (head == MAP_FAILED)
    return 1;

head->size = 4096 - sizeof(node_t);
head->next = NULL;
```

这段示例代码做了三件事：通过 `mmap()` 获取一块 4096 Bytes 的内存；在内存起始位置建立链表节点；将剩余空间标记为空闲。

在你使用的 64 位 Linux 环境中，上述 `node_t` 通常占用 16 Bytes，而教材示意图采用的是 8 Bytes 的简化结构。

#### 6\. Growing the Heap（扩展堆）

当现有的内存池无法满足请求时，分配器可以向操作系统申请更多内存。

这也把你前面学习的 `malloc()`、`brk()`、`sbrk()` 和 `mmap()` 串联起来了。

`malloc()` 并不是每次都需要进行 System Call。如果现有的内存池还有合适的空间，直接在用户态完成分配即可。

### 17.3 Basic Strategies（基本分配策略）

假设 Free List 中有多个空闲内存块，应该选择哪一个？

这就涉及 Allocation Policy（分配策略）。

#### 1\. Best Fit（最佳适应）

选择能够满足请求的最小空闲块。

优点是尽量保留较大的内存块，缺点是可能产生大量难以利用的小碎片。

#### 2\. Worst Fit（最坏适应）

选择最大的空闲块。

希望分割之后仍然留下较大的空闲空间，但实际效果通常不理想。

#### 3\. First Fit（首次适应）

从链表头部开始寻找，遇到第一个满足要求的内存块就停止。

优点是简单、搜索速度快。

#### 4\. Next Fit（循环首次适应）

与 First Fit 类似，但是记录上一次搜索的位置，下一次从该位置继续搜索，必要时循环回链表头部。

这样可以避免每次都从头开始搜索。

#### 分配策略例题

[打开模拟器](simulator.html)。链表依次有 10、30、20、40 B 四块空闲区，请求 15 B，暂不计头部与对齐。

| 策略 | 选中 | 剩余 |
| --- | --- | --- |
| Best Fit | 20 B | 5 B |
| Worst Fit | 40 B | 25 B |
| First Fit | 30 B | 15 B |
| Next Fit（假定从第四块开始） | 40 B | 25 B |

四种策略对比：

| 策略 | 选择方式 | 普通链表最坏搜索复杂度 |
|--------|--------|--------|
| Best Fit | 最小的合适块 | O(n) |
| Worst Fit | 最大的合适块 | O(n) |
| First Fit | 第一个合适块 | O(n) |
| Next Fit | 从上次位置继续寻找 | O(n) |

没有一种策略能够在所有工作负载下取得最好的效果。

### 17.4 Other Approaches（其他分配方法）

#### 1\. Segregated Lists（分类空闲链表）

不再使用一个 Free List 管理所有大小的内存块，而是根据内存块大小建立多个链表。

如果程序需要分配 32 Bytes，就可以直接从对应的链表中获取内存，而不用遍历所有空闲块。

这种方式尤其适合频繁申请相同大小内存的程序。

#### 2\. Slab Allocator（Slab 分配器）

Slab Allocator 是一种针对特定类型对象进行缓存和分配的机制。

例如，Linux 内核经常需要创建：

| 内核对象 | 用途 |
|--------|--------|
| `task_struct` | 进程及线程管理 |
| `inode` | 文件元数据 |
| `dentry` | 目录项 |
| 其他内核对象 | 各类内核数据结构 |

可以为常用对象建立专门的缓存池，减少重复分配及初始化的开销。

现代 Linux 广泛使用 SLUB 分配器，它属于这一类内存管理机制。

#### 3\. Buddy Allocation（伙伴分配算法）

Buddy System 将内存块按照 2 的整数次幂进行管理。

$$
2^0,2^1,2^2,\ldots,2^n
$$

假设有 64 KB 内存，现在需要申请 7 KB。

分配 8 KB，产生 1 KB 内部碎片。

分割过程：

```text
64 KB
  ↓
32 KB
  ↓
16 KB
  ↓
8 KB
```

当释放这块 8 KB 内存时，如果它对应的 Buddy 也是空闲的，就可以逐级向上合并。

Buddy System 的一个重要性质是可以通过位运算找到伙伴块。

```c
buddy_offset = block_offset ^ block_size;
```

这里的 `^` 是 XOR（按位异或），地址使用相对于内存池起点的偏移量。

优点是分割和合并方便，缺点是可能产生内部碎片。

Linux 内核的物理页分配器就使用了伙伴系统的思想。

#### 4\. Other Ideas（其他思想）

更复杂的内存分配器还可以利用平衡二叉搜索树、Splay Tree、多线程缓存等技术减少搜索成本和锁竞争。

现实中的内存分配器，例如 glibc malloc、jemalloc、TCMalloc，需要同时考虑内存利用率、分配延迟以及多线程扩展性。

## 三、核心知识点总结

| 概念 | 含义 |
|--------|--------|
| Free List | 记录空闲内存块 |
| External Fragmentation | 外部碎片 |
| Internal Fragmentation | 内部碎片 |
| Splitting | 分割空闲内存 |
| Coalescing | 合并相邻空闲内存 |
| Header | 保存内存块元数据 |
| Best Fit | 最小合适块 |
| Worst Fit | 最大合适块 |
| First Fit | 第一个合适块 |
| Next Fit | 从上次位置继续搜索 |
| Segregated Lists | 按大小分类管理 |
| Slab Allocator | 特定对象缓存分配 |
| Buddy System | 按二的幂分割和合并 |

## 四、Homework（实验）

教材第 18 页共有七道模拟实验题，使用 `malloc.py` 研究不同分配策略的表现。

[官方实验目录](https://github.com/remzi-arpacidusseau/ostep-homework/tree/master/vm-freespace)

进入你之前下载的 OSTEP 实验仓库：

```bash
cd ~/projects/operating-systems/ostep-homework/vm-freespace

ls -l

python3 malloc.py -h
```

### 1\. 比较不同分配策略

```bash
python3 malloc.py -n 10 -H 0 -p BEST -s 0 -c

python3 malloc.py -n 10 -H 0 -p WORST -s 0 -c

python3 malloc.py -n 10 -H 0 -p FIRST -s 0 -c
```

参数含义：

| 参数 | 功能 |
|--------|--------|
| `-n 10` | 执行 10 次随机操作 |
| `-H 0` | Header 大小设置为 0 |
| `-p BEST` | 使用 Best Fit |
| `-s 0` | 随机种子为 0 |
| `-c` | 显示计算结果 |

### 2\. 比较不同链表排序方式

```bash
python3 malloc.py -n 10 -H 0 -p FIRST -l ADDRSORT -c

python3 malloc.py -n 10 -H 0 -p FIRST -l SIZESORT+ -c

python3 malloc.py -n 10 -H 0 -p FIRST -l SIZESORT- -c
```

分别观察按地址、大小升序和大小降序排列时，内存分配结果有何区别。

### 3\. 观察 Coalescing 的作用

不进行合并：

```bash
python3 malloc.py -n 1000 -H 0 -p BEST -c
```

进行合并：

```bash
python3 malloc.py -n 1000 -H 0 -p BEST -C -c
```

重点观察空闲链表长度、分配失败次数以及内存碎片的变化。

### 4\. 改变分配与释放的比例

```bash
python3 malloc.py -n 100 -P 90 -c

python3 malloc.py -n 100 -P 10 -c
```

`-P` 控制随机操作中申请内存的概率。

### 5\. 手动制造内存碎片

```bash
python3 malloc.py -S 100 -H 0 \
-A +20,+20,+20,-0,-2,+70 -c
```

尝试观察总空闲空间足够、连续空闲空间却不足的情况。

**WSL 实测**　在上一条命令加上 `-C` 后，末尾 20 B 和 40 B 合并为 60 B。前面的 20 B 被仍在使用的第二块隔开，合计 80 B 空闲，申请 70 B 仍返回 −1。

### 6. 单独验证 Header 开销

~~~bash
python3 malloc.py -S 128 -H 8 -A +100,-0 -C -c
~~~

实测初始地址为 1000。申请后空闲区从 1108 开始，还剩 20 B。释放并合并后回到 128 B。这里模拟器输出的 1000 是整块起点，按 17.2 图示，实际交给用户的指针应指向 1008。参数 `-H 8` 只模拟开销，不检查 magic。

## 五、与之前章节的关系

| 章节 | 解决的问题 |
|--------|--------|
| Chapter 13: Address Spaces | 进程的虚拟地址空间是什么 |
| Chapter 14: Memory API | 程序如何申请和释放内存 |
| Chapter 15: Address Translation | 虚拟地址如何转换为物理地址 |
| Chapter 16: Segmentation | 如何分段管理内存 |
| **Chapter 17: Free-Space Management** | **如何管理和分配空闲内存** |
| Chapter 18: Paging | 如何使用固定大小的页管理内存 |

## 六、为什么这一章对你很重要？

你未来如果想做 HFT Quant Developer，这一章的实用价值很高。

高频交易系统尤其关注内存分配延迟、Cache Locality、内存池、锁竞争以及尾部延迟（Tail Latency）。

例如，在延迟敏感的交易处理路径中，通常会尽量避免频繁调用 `malloc()` 和 `free()`，而采用预分配内存、Object Pool、Memory Pool 等方式降低延迟波动。

**建议你学完这一章后，尝试使用 C 语言和 `mmap()` 自己实现一个简单的 `malloc()` 和 `free()`，支持 Free List、First Fit、Splitting 和 Coalescing。**

这样可以把你这两天学习的 Linux System Call、指针运算、链表、结构体和虚拟内存管理真正串联起来。
