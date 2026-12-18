# OSTEP Chapter 16 — Segmentation（分段机制）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-segmentation.pdf) · [下载地址转换实验](simulator.html) · [第 14 章内存分配](../14-memory-api/allocator.md)

本章沿用教材记号，1 KB = 1024 B。地址区间包含左端点，不包含右端点。

这一章主要介绍操作系统如何通过 **Segmentation（分段）** 实现更加灵活、高效的虚拟内存管理。

前面介绍的 Base and Bounds（基址与界限）机制，需要将一个进程的整个地址空间放在一块连续的物理内存中。但是，Heap 和 Stack 之间往往存在大量未使用的虚拟地址空间，没有必要为这些空间分配物理内存。

因此，本章引入一个新的思想：**将进程的虚拟地址空间划分成多个逻辑段，每个段独立进行地址转换和内存保护。**

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| Introduction | 为什么需要分段 | 1 | ★★★★★ |
| 16.1 Segmentation: Generalized Base/Bounds | 分段与地址转换 | 1–4 | ★★★★★ |
| 16.2 Which Segment Are We Referring To? | 如何识别所属段 | 4–6 | ★★★★★ |
| 16.3 What About The Stack? | 向低地址增长的栈 | 6 | ★★★★★ |
| 16.4 Support for Sharing | 内存共享与权限保护 | 7 | ★★★★ |
| 16.5 Fine-grained vs. Coarse-grained Segmentation | 细粒度与粗粒度分段 | 7–8 | ★★★ |
| 16.6 OS Support | 操作系统支持与外部碎片 | 8–10 | ★★★★★ |
| 16.7 Summary | 分段机制的优缺点 | 10 | ★★★★ |
| Homework | 分段地址转换实验 | 12 | ★★★★★ |

## 二、每个部分详细介绍

### 16.1 Segmentation: Generalized Base/Bounds

**分段是 Base and Bounds 机制的推广。**

原来的机制中，每个进程只有一组 Base 和 Bounds 寄存器。

现在，每个 Segment 都拥有自己独立的一组 Base 和 Bounds。

| 寄存器 | 作用 |
|--------|--------|
| Base Register | 该段在物理内存中的基准地址 |
| Bounds Register | 该段允许访问的范围大小 |

这样，Code、Heap、Stack 就不必全部放在同一块连续的物理内存中。

假设 MMU 中保存了以下信息：

| Segment | Base | Bounds |
|--------|--------|--------|
| Code | 32 KB | 2 KB |
| Heap | 34 KB | 3 KB |
| Stack | 28 KB | 2 KB |

对于向高地址增长的段，地址转换公式为：

$$
PA=Base[Segment]+Offset
$$

其中：

- PA：Physical Address，物理地址。
- VA：Virtual Address，虚拟地址。
- Offset：虚拟地址相对于所在段起点的偏移量。

**例子 1：访问 Code**

假设虚拟地址为 100：

$$
PA=32\times1024+100=32868
$$

**例子 2：访问 Heap**

假设 Heap 的虚拟起始地址为 4096，现在访问虚拟地址 4200。

首先计算偏移量：

$$
Offset=4200-4096=104
$$

再计算物理地址：

$$
PA=34\times1024+104=34920
$$

注意，不能直接将虚拟地址加上 Base，因为必须先计算段内偏移量。

**Segmentation Fault**

如果访问超出段允许的范围，硬件就会触发异常，操作系统可能终止进程。

这就是 C 语言中经常遇到的：

```text
Segmentation fault (core dumped)
```

这一名称的历史来源。

---

### 16.2 Which Segment Are We Referring To?

硬件怎么知道一个虚拟地址属于 Code、Heap 还是 Stack？

教材介绍了两种方法。

**方法一：Explicit Approach（显式识别）**

假设虚拟地址为 14 bits，那么整个虚拟地址空间为：

$$
2^{14}=16\text{ KB}
$$

使用最高两位表示 Segment，其余 12 位表示 Offset。

虚拟地址 4200 的 14 位二进制是 `01 | 0000 0110 1000`。高两位 `01` 选择 Heap，低 12 位等于 104。

| 最高两位 | 所属段 | 虚拟地址范围 |
|--------|--------|--------|
| 00 | Code | 0–4 KB |
| 01 | Heap | 4–8 KB |
| 10 | Unused | 8–12 KB |
| 11 | Stack | 12–16 KB |

以上是段编号所对应的地址范围，并不意味着整个范围都已经分配。

可以通过 C 语言的位运算提取 Segment 和 Offset：

```c
Segment = (VirtualAddress & 0x3000) >> 12;
Offset = VirtualAddress & 0xFFF;
```

其中：

| 操作 | 作用 |
|--------|--------|
| `& 0x3000` | 保留最高两位 |
| `>> 12` | 将段编号移动到最低位 |
| `& 0xFFF` | 保留最低 12 位 |

下面是一个简化的硬件地址转换模拟，仅适用于正向增长的段：

```c
int segment = (va >> 12) & 3;
int offset = va & 0xFFF;

if (offset >= bounds[segment]) {
    // Protection fault
} else {
    int pa = base[segment] + offset;
}
```

**[交互式地址转换模拟](simulator.html)**　下载 HTML 后用浏览器打开。切换读、写、执行，观察段界限和权限怎样共同决定结果。

| 段 | 合法 VA（字节） | 合法物理地址（字节） |
| --- | --- | --- |
| Code | [0, 2048) | [32768, 34816) |
| Heap | [4096, 7168) | [34816, 37888) |
| Stack | [14336, 16384) | [26624, 28672) |

**方法二：Implicit Approach（隐式识别）**

硬件根据地址产生的方式推断所属段。

| 地址来源 | 教材示例中的所属段 |
|--------|--------|
| Program Counter（PC） | Code |
| Stack Pointer（SP） | Stack |
| Base Pointer（BP） | Stack |
| 其他地址 | Heap |

这是另一种历史上的分段设计，并不是现代 CPU 通用的地址分类规则。

---

### 16.3 What About The Stack?

Stack 和 Heap 最大的区别之一是增长方向不同。

![堆和栈的增长方向](images/growth.svg)

因此，MMU 还需要记录每个段的增长方向。

| Segment | Base | Size | Grows Positive? |
|--------|--------|--------|--------|
| Code | 32 KB | 2 KB | 1 |
| Heap | 34 KB | 3 KB | 1 |
| Stack | 28 KB | 2 KB | 0 |

对于 Stack，需要将原始偏移量转换成负数。

$$
Offset_{negative}=Offset_{raw}-MaxSegmentSize
$$

假设访问虚拟地址 15 KB：

Stack 对应的虚拟地址范围是 12–16 KB。

$$
Offset_{raw}=15-12=3\text{ KB}
$$

$$
Offset_{negative}=3-4=-1\text{ KB}
$$

因此：

$$
PA=28-1=27\text{ KB}
$$

Stack 的合法物理地址范围实际上是：

$$
[26\text{ KB},28\text{ KB})
$$

这里的 28 KB 是栈的上边界，而不是第一个可以访问的字节。

---

#### Code、Heap 往上加，Stack 往下减，对吗？

在 OSTEP 本章的 Segmentation 模型中：

- **Code Segment**：从 Base 向高地址计算，使用加法。
- **Heap Segment**：从 Base 向高地址增长，使用加法。
- **Stack Segment**：从 Base 向低地址增长，使用减法。

![三段的地址计算](images/offset.svg)

**同样距离基址 1 KiB 时**

| Segment | Base | Offset（距离） | Physical Address |
|--------|--------|--------|--------|
| Code | 32 KB | 1 KB | 33 KB |
| Heap | 34 KB | 1 KB | 35 KB |
| Stack | 28 KB | 1 KB | 27 KB |

不过需要区分**地址计算方向**和**内存增长方向**：

| Segment | 地址计算 | 是否动态增长 |
|--------|--------|--------|
| Code | Base + Offset | 通常不增长 |
| Heap | Base + Offset | 向高地址增长 |
| Stack | Base − 距离 | 向低地址增长 |

严格来说，三个段都可以统一使用公式：

$$
PA=Base+Offset
$$

只不过 Code 和 Heap 的 Offset 是非负数，而 Stack 的 Offset 是负数。

因此，MMU 需要记录每个 Segment 的三个属性：

- **Base**：基址。
- **Bounds**：合法访问范围。
- **Growth Direction**：增长方向。

注意，这是教材中的传统分段模型。现代 Linux 主要通过分页实现地址转换。

**做题时先看偏移量的定义。** 如果已经得到带符号的偏移 −1 KiB，就算 28 + (−1) = 27 KiB。若使用正的距离 1 KiB，算 28 − 1 = 27 KiB。不要把原始低 12 位的 3 KiB 直接从基址减掉。

### 16.4 Support for Sharing

分段还可以实现不同进程之间的内存共享。

例如，同时运行两个相同的程序，没有必要在物理内存中存储两份完全相同的机器指令。

为了安全地共享内存，硬件需要增加 Protection Bits（权限位）。

| 权限 | 含义 |
|--------|--------|
| R | Read，允许读取 |
| W | Write，允许写入 |
| X | Execute，允许执行 |

通常：

| Segment | Read | Write | Execute |
|--------|--------|--------|--------|
| Code | ✓ | ✗ | ✓ |
| Heap | ✓ | ✓ | ✗ |
| Stack | ✓ | ✓ | ✗ |

因此，地址转换过程中不仅要检查 Bounds，还要检查访问权限。

例如：

```c
char *p = "hello";
p[0] = 'H';
```

在现代 Linux 中，字符串字面量通常位于只读内存区域。尝试修改它属于未定义行为，可能触发 Segmentation Fault。

---

### 16.5 Fine-grained vs. Coarse-grained Segmentation

分段可以分成两种设计。

| 特征 | Coarse-grained | Fine-grained |
|--------|--------|--------|
| 中文 | 粗粒度分段 | 细粒度分段 |
| 段数量 | 少 | 多 |
| 段大小 | 通常较大 | 可以较小 |
| 管理复杂度 | 较低 | 较高 |
| 灵活性 | 较低 | 较高 |
| 硬件支持 | 少量段寄存器 | Segment Table |

粗粒度分段可以简单地划分为：

```text
Code
Heap
Stack
```

细粒度分段则可以进一步划分为：

```text
Code A
Code B
Read-only Data
Global Data
Data Structure A
Data Structure B
Stack
...
```

如果存在大量 Segment，就不能简单地为每个段设置一组独立的硬件寄存器，而需要引入存储在内存中的 Segment Table（段表）。

---

### 16.6 OS Support

引入分段之后，操作系统需要解决三个主要问题。

**1\. Context Switch（上下文切换）**

每个进程都有自己的地址空间和分段信息。

当 CPU 从 Process A 切换到 Process B 时，操作系统必须保存 A 的分段状态，并恢复 B 的分段状态。

否则，B 的虚拟地址可能被错误地转换到 A 的物理内存中。

**2\. Segment Growth（段增长）**

这部分与你前面学习的 `malloc()`、`brk()`、`sbrk()` 有直接关系。

例如：

```c
int *p = malloc(1000 * sizeof(int));
```

在教材的分段模型下：

~~~mermaid
flowchart TD
  A[申请内存块] --> B{有足够大的空闲块吗}
  B -->|有| C[分配内存块]
  B -->|没有| D[请求 OS 扩大堆段]
  D -->|成功| E[更新 Bounds] --> C
  D -->|失败且无其他可用空间| F[返回 NULL]
~~~

现代 Linux 的内存分配器也可以通过 `mmap()` 创建独立的虚拟内存映射，并不一定需要扩大传统 Heap。

**3\. External Fragmentation（外部碎片）**

这是本章最重要的问题之一。

假设物理内存中存在三个空闲区域，每个区域都是 8 KB。

虽然总空闲空间有 24 KB，但是如果一个进程需要一个连续的 20 KB Segment，操作系统仍然无法直接分配。

**Before Compaction**

`OS | 已用 | 空闲 8 KB | 已用 | 空闲 8 KB | 已用 | 空闲 8 KB`

总空闲空间：24 KB

最大连续空间：8 KB

Compaction（内存紧缩）

**After Compaction**

![紧缩后的连续空闲空间](images/compaction.svg)

总空闲空间：24 KB

最大连续空间：24 KB

Compaction 通过移动已有的 Segment，将分散的空闲内存合并起来。

但是移动内存数据需要消耗 CPU 时间和内存带宽，还需要更新相应的 Base。

另一种方法是使用更好的空闲空间管理算法。

| 算法 | 基本思想 |
|--------|--------|
| First Fit | 找到第一个足够大的空闲块 |
| Best Fit | 找到满足需求的最小空闲块 |
| Worst Fit | 选择最大的空闲块 |
| Buddy System | 按 2 的幂次拆分和合并内存块 |

这些算法将在后续的 Free-Space Management 章节中详细介绍。

---

### 16.7 Summary

Segmentation 的优缺点：

| 优点 | 缺点 |
|--------|--------|
| 支持稀疏虚拟地址空间 | 存在外部碎片 |
| 不需要整个地址空间物理连续 | 每个段内部仍要求物理连续 |
| 地址转换简单快速 | 段扩展可能失败 |
| 支持内存共享 | 内存紧缩成本较高 |
| 支持独立权限保护 | 无法灵活处理段内部的稀疏空间 |

这些缺点最终推动了 Paging（分页机制）的发展。

## 三、与现代 Linux 的关系

需要区分两个概念：

| 概念 | 含义 |
|--------|--------|
| Logical Segments | Code、Data、BSS、Heap、Stack 等逻辑区域 |
| Hardware Segmentation | 使用段基址和界限实现地址转换的硬件机制 |

现代 x86-64 Linux 仍然存在 Code、Heap、Stack、BSS 和 `mmap()` 区域，但普通用户空间的地址转换主要依赖 **Paging，而不是本章介绍的传统硬件分段机制**。

因此：

```c
int *p = malloc(sizeof(int));
```

如果 `p` 是普通局部变量，通常 `p` 本身位于 Stack，而它指向的内存来自动态内存分配区域。

但是，现代 Linux 不需要为 Heap 和 Stack 分别寻找完整、连续的物理内存区域。

这正是 Paging 相对于传统 Segmentation 的重要改进。

## 四、Homework（实验）

[官方实验目录](https://github.com/remzi-arpacidusseau/ostep-homework/tree/master/vm-segmentation)

在你的 WSL 中运行：

```bash
cd ~/projects/operating-systems/ostep-homework/vm-segmentation

ls -l

python3 segmentation.py -h
```

### 实验一：基本地址转换

```bash
python3 segmentation.py -s 0
```

程序会生成 Segment 的 Base、Limit 和一组虚拟地址。

你需要手动判断每个虚拟地址是否合法，如果合法，则计算对应的物理地址。

查看答案：

```bash
python3 segmentation.py -s 0 -c
```

### 实验二：改变随机种子

```bash
python3 segmentation.py -s 1 -c
python3 segmentation.py -s 2 -c
python3 segmentation.py -s 3 -c
```

观察不同 Base 和 Limit 如何影响地址转换。

### 实验三：手动指定虚拟地址

```bash
python3 segmentation.py -A 0,100,500,900,1023 -c
```

观察哪些地址有效，哪些地址触发 Segmentation Violation。

### 实验四：手动指定 Segment

```bash
python3 segmentation.py \
  -a 1k -p 16k \
  -b 0 -l 128 \
  -B 8192 -L 128 \
  -A 0,127,128,895,896,1023 -c
```

| 参数 | 含义 |
|--------|--------|
| `-a` | 虚拟地址空间大小 |
| `-p` | 物理内存大小 |
| `-b` | Segment 0 的 Base |
| `-l` | Segment 0 的 Limit |
| `-B` | Segment 1 的 Base |
| `-L` | Segment 1 的 Limit |
| `-A` | 指定虚拟地址列表 |
| `-s` | 随机种子 |
| `-c` | 显示计算答案 |

注意：实验模拟器采用两个 Segment，一个向高地址增长，一个向低地址增长，与正文中的三个 Segment 示例有所不同。

**实验四 · WSL 实测**　这里的虚拟空间总长为 1024 B。正向段要求 VA < 128，反向段要求 VA ≥ 1024 − 128 = 896。

| VA | 计算或越界原因 | 模拟器结果 |
| --- | --- | --- |
| 0 | 0 + 0 | 0 |
| 127 | 0 + 127 | 127 |
| 128 | 正向偏移等于界限 | 越界 |
| 895 | 距顶端 129 B | 越界 |
| 896 | 8192 + (896 − 1024) | 8064 |
| 1023 | 8192 + (1023 − 1024) | 8191 |

四组命令为配套练习，本次运行了第四组。

## 五、本章知识点检查

- [ ] 解释单组 Base 和 Bounds 的空间浪费
- [ ] 区分段号、基址、界限和偏移
- [ ] 用掩码和移位提取段号
- [ ] 计算 Code、Heap 的物理地址
- [ ] 计算 Stack 的负偏移并判断边界
- [ ] 判断段错误的原因
- [ ] 检查读、写、执行权限
- [ ] 解释外部碎片和内存紧缩
- [ ] 区分 Linux 逻辑区域和硬件分段

## 六、整个虚拟内存知识体系

**Chapter 13 — Address Spaces**

什么是虚拟地址空间？

**Chapter 14 — Memory API**

程序如何申请和释放内存？

**Chapter 15 — Address Translation**

如何实现虚拟地址转换？

**Chapter 16 — Segmentation**

如何实现各段独立映射？


**Chapter 17 — Free-Space Management**

如何管理空闲内存与碎片？

**Chapter 18 — Paging**

如何通过固定大小的页管理内存？

**Chapter 19 — TLB**

如何加速虚拟地址转换？

本章最核心的思想就是：**从整个进程必须物理连续，发展到只有每个 Segment 必须物理连续。而接下来的 Paging，将进一步消除对整个 Segment 物理连续性的要求。**
