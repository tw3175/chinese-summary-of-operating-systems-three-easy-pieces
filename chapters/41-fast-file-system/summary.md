# OSTEP Chapter 41：Locality and the Fast File System（FFS）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/file-ffs.pdf) · [第 40 章](../40-file-system-implementation/summary.md) · [下载交互实验后用浏览器打开](simulator.html)

这一章是上一章 File System Implementation（文件系统实现）的延续。

上一章讲的是如何构建一个基本的文件系统，而这一章讲的是：如何合理安排 inode 和 data blocks 在磁盘上的物理位置，从而提高文件系统的性能。

核心思想是 Locality（局部性）：将可能被连续访问的数据尽量存放在相近的磁盘位置，减少磁盘寻道（Seek）的开销。

## 41.1 The Problem: Poor Performance

早期 UNIX 文件系统采用如下布局：

Old UNIX File System

![早期 UNIX 文件系统中 inode 与数据块之间的长距离寻道](images/old-unix.svg)

存在三个问题：

- Inode 和对应的 data blocks 可能相距很远。
- 文件的数据块可能不连续，产生外部碎片。
- Block size 太小（512 bytes），导致传输效率低。

早期 UNIX 文件系统的实际性能甚至曾下降至磁盘峰值带宽的 2%。

### Fragmentation（碎片化）

假设磁盘上有四个文件 A、B、C、D，每个文件占用两个 blocks。

```text
初始布局       A A B B C C D D
删除 B 和 D    A A · · C C · ·
写入 E 四块    A A E E C C E E
```

总空闲空间有四块，最长的连续空闲区却只有两块。顺序读 E 时需要跨过 C。[分步查看碎片形成](simulator.html#frag)。

## 41.2–41.3 FFS 与 Cylinder Group

FFS（Fast File System）由 Berkeley 的研究人员开发。

它并没有改变用户使用的 API：

```c
open();
read();
write();
close();
```

改变的是底层的数据组织和分配策略。

### Cylinder Group（柱面组）

| 概念 | 含义 |
| --- | --- |
| Track | 磁道 |
| Cylinder | 不同盘面上半径相同的磁道集合 |
| Cylinder Group | 多个相邻柱面组成的组 |
| Block Group | 连续逻辑磁盘块组成的组 |

现代 Linux 的 ext2、ext3、ext4 使用 Block Group，因为现代磁盘通常隐藏了实际物理几何结构。

### FFS 的磁盘布局

```text
组 0  [ S | ib | db | inode 表 | 数据区 … ]
组 1  [ S | ib | db | inode 表 | 数据区 … ]
组 2  [ S | ib | db | inode 表 | 数据区 … ]
```

S 表示超级块或其备份，ib 和 db 分别管理 inode、数据块的分配。组内就能找到相关元数据和数据，减少跨组寻道。

每个组都具有相对独立的 inode 区域、数据区域和分配管理结构。这样可以在较小的磁盘范围内完成相关文件的访问。Superblock 的备份也可以提高可靠性。

## 41.4 Allocation Policies（分配策略）

这是本章最重要的部分。

FFS 采用三条基本规则：

| 对象 | 分配策略 |
| --- | --- |
| Directory | 尽量分散到不同的组，选择目录较少、空闲 inode 较多的组 |
| File inode | 尽量与父目录位于同一组 |
| File data blocks | 尽量与自身 inode 位于同一组 |

例如根目录下有 `/a` 和 `/b`。`/a` 包含文件 c、d、e，`/b` 包含文件 f。假设每个普通文件占两个数据块。

对应的磁盘分配：

| Group | Inodes | Data Blocks |
| --- | --- | --- |
| 0 | / | / |
| 1 | a c d e | a cc dd ee |
| 2 | b f | b ff |

为什么这样设计？

例如你在编译一个 C 项目：

```text
project/
    main.c
    utils.c
    utils.h
    Makefile
```

这些文件很可能在短时间内被连续访问。

因此，目录结构上的局部性可以转化为磁盘存储上的局部性。

## 41.5 Measuring File Locality

教材通过实际文件访问记录验证上述假设。

### 连续文件访问的局部性

根据[教材图 41.1 与正文](https://pages.cs.wisc.edu/~remzi/OSTEP/file-ffs.pdf#page=7)，SEER 记录中，约 7% 的连续访问指向同一个文件，近 40% 指向同一文件或同目录中的文件。后者已经包含前者。另有约 25% 的访问距离为 2。

| 目录树距离上限 | 近似累计比例 | 示例 |
|---|---:|---|
| 0 | 7% | `/a/c` → `/a/c` |
| 1 | 40% | `/a/c` → `/a/d` |
| 2 | 65% | 前两类加上距离为 2 的访问 |

这说明 FFS 的分配策略具有实际依据，但并不能捕获所有跨目录的局部性。

## 41.6 The Large-File Exception（大文件例外）

假设一个文件特别大，如果一直将它放在同一个 Group 中，就会挤占其他相关文件的空间。

[切换大文件布局](simulator.html#large)。集中分配可以让大文件自身更连续，但会挤掉同目录其他文件的空间。分成较大的连续段后，每段内仍能顺序读取，原组也留有空位。

在教材的示例设计中：

- 前 12 个 direct blocks 与 inode 位于同一组。
- 后续 indirect blocks 所管理的数据按较大的 chunk 分散到其他组。

### Amortization（摊销）

分散存储虽然增加了寻道次数，但只要每次寻道后传输足够多的数据，就能降低寻道开销的相对占比。

令 T 为每段定位时间（寻道加旋转，单位秒），R 为峰值传输速率（MiB/s），C 为连续传输量（MiB）。假设每段只定位一次，传输耗时 C/R。

实际吞吐量为 $C/(T+C/R)$，除以峰值 R 得利用率 $u$。

$$
u=\frac{C/R}{T+C/R}=\frac{C}{RT+C}
$$

移项得到 $uRT=C(1-u)$。因此达到目标利用率所需的最小连续传输量为

$$
C=RT\frac{u}{1-u}
$$

例如 90% 利用率要求传输时间是定位时间的 9 倍，99% 则需要 99 倍。

### 磁盘传输效率计算器

[调整定位时间、速率与目标利用率](simulator.html#calc)。若题目要求整数个磁盘块，最后用所需字节数除以块大小并向上取整。

取 [教材示例](https://pages.cs.wisc.edu/~remzi/OSTEP/file-ffs.pdf#page=9)的定位时间 10 ms，按二进制单位计速率 40 MiB/s。代入前先把时间换成 0.010 秒。

| 目标性能 | 所需 Chunk Size |
| --- | --- |
| 50% | 409.6 KiB |
| 90% | 3.6 MiB |
| 99% | 39.6 MiB |

越接近理论峰值，需要的连续传输量越大。

## 41.7 Other Improvements

### Sub-block（子块）

如果 Block Size 为 4 KB，而一个文件只有 1 KB，就会浪费 3 KB 的空间。

FFS 引入了 512-byte 的子块。

```text
每格 512 B，■ 为文件数据，× 为内部碎片，· 为可分配空间
整块分配   ■ ■ × × × × × ×
子块分配   ■ ■ · · · · · ·
```

剩余子块可以分配给其他文件。

这样既能利用大块提高传输效率，又能减少小文件造成的 Internal Fragmentation。

## 对于 COMS 4118 考试，需要掌握什么？

复习时，先画出早期 UNIX 与 FFS 的磁盘布局，再解释目录分散和文件聚集为何能同时成立。

| 知识点 | 建议优先级 |
| --- | --- |
| Locality | ★★★★★ |
| Block Group 的结构 | ★★★★★ |
| Inode 与 Data 的分配策略 | ★★★★★ |
| Large-File Exception | ★★★★☆ |
| Amortization 计算 | ★★★★☆ |
| Internal / External Fragmentation | ★★★★☆ |
| Sub-block | ★★★☆☆ |
| FFS 历史及实验细节 | ★☆☆☆☆ |

这是基于操作系统核心知识给出的复习优先级，并非已经核实的本学期期末考试范围。

一句话总结：

FFS 通过将磁盘划分为多个 Block Groups，使相关文件及其元数据尽量靠近，并通过大文件分散策略和子块机制，在访问性能、空间利用率与局部性之间取得平衡。
