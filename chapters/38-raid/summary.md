# OSTEP 第 38 章：RAID（独立磁盘冗余阵列）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/file-raid.pdf) · [第 37 章](../37-hard-disk-drives/summary.md) · [下载交互实验后用浏览器打开](simulator.html)

这一章承接上一章 Hard Disk Drives。上一章讨论的是单个磁盘的工作原理，这一章讨论如何将多个物理磁盘组合成一个逻辑磁盘，从而提高存储系统的性能、容量和可靠性。

对于你的 COMS W4118 Operating Systems I 期末复习，这一章建议重点掌握 RAID 0、RAID 1、RAID 4、RAID 5，以及它们的容量、容错能力和读写性能计算。

## 38.1 Interface and RAID Internals（接口与内部结构）

RAID 的核心思想是：对外表现为一个逻辑磁盘，对内管理多个物理磁盘。

文件系统不需要知道底层有多少个磁盘。RAID Controller 负责将 Logical I/O 转换成 Physical I/O。

这种设计体现了操作系统中的一个重要思想：Transparency（透明性）。

## 38.2 Fault Model（故障模型）

教材采用 Fail-stop Fault Model：

- Working：磁盘正常工作。
- Failed：整个磁盘失效。
- 磁盘故障能够被控制器检测到。
- 暂时不考虑静默数据损坏、部分扇区损坏等复杂情况。

## 38.3 How to Evaluate a RAID

评价 RAID 有三个维度。

| 指标 | 含义 |
| --- | --- |
| Capacity | 实际可用存储容量 |
| Reliability | 能够容忍多少磁盘故障 |
| Performance | 读写性能 |

下面统一假设：

- N 为同规格磁盘数量，B 为单盘容量。
- S 为单盘顺序吞吐量，R 为单盘随机吞吐量。两者使用相同单位，通常 S 远大于 R。

## 38.4 RAID 0：Striping（条带化）

RAID 0 将数据分散到不同磁盘，使多个磁盘能够并行工作。

```text
          盘 0   盘 1   盘 2   盘 3
条带 0      0      1      2      3
条带 1      4      5      6      7
```

例如读取 Block 0、1、2、3，可以让四个磁盘同时工作。

### Logical Block Mapping（逻辑块映射）

假设每个 Chunk 只有一个 Block：

```c
disk = A % N;
offset = A / N;
```

其中 A 是逻辑块编号，offset 是磁盘内部的块编号。

### RAID 0 地址映射模拟器

[映射实验](simulator.html#mapping)。设每个 chunk 有 C 个块，逻辑块号 A、磁盘号和盘内偏移均从 0 开始。先确定 chunk 编号，再计算它在第几行和第几列。

```text
q      = floor(A / C)
disk   = q % N
offset = floor(q / N) × C + A % C
```

例如 N = 4、C = 2、A = 13，则 q = 6，结果为磁盘 2、盘内块偏移 3。

### Chunk 与 Stripe 的区别

Chunk 是连续分配给同一个磁盘的数据单位，而 Stripe 是横跨所有磁盘的一组 Chunk。

例如 4 个磁盘，每个 Block 为 4 KB，每个 Chunk 包含两个 Block：

$$
Chunk=2\times4=8\text{ KB}
$$

$$
Stripe=4\times8=32\text{ KB}
$$

较小的 Chunk 有利于单个文件的并行访问，较大的 Chunk 可以减少单次请求涉及多个磁盘的情况。

### RAID 0 性能

| 指标 | 结果 |
| --- | --- |
| 可用容量 | NB |
| 可容忍坏盘数 | 0 |
| 顺序读 | NS |
| 顺序写 | NS |
| 随机读 | NR |
| 随机小写 | NR |

RAID 0 最大的问题是没有冗余。任何一个磁盘损坏，阵列就可能失去完整数据。

## 38.5 RAID 1：Mirroring（镜像）

每份数据保存两份，分别存储在不同磁盘中。

教材采用成对镜像后再条带化的布局，也称 RAID 10。

### Read 和 Write

读取 Block 0 时，可以选择 Disk 0 或 Disk 1。

写入 Block 0 时，必须同时更新 Disk 0 和 Disk 1。

虽然两次写入可以并行，但一次逻辑写入需要消耗两次物理写入的资源。

### 磁盘损坏模拟

[镜像故障实验](simulator.html#mirror)。假设 0 与 1 配对，2 与 3 配对。坏掉 0、2 时每对还各有一份数据。坏掉 0、1 时第一对的两份副本同时丢失。因此只能保证承受任意一块盘损坏。

### RAID 1 性能

| 指标 | 结果 |
| --- | --- |
| 可用容量 | NB/2 |
| 可容忍坏盘数 | 保证 1，最多 N/2 |
| 顺序读 | NS/2 |
| 顺序写 | NS/2 |
| 随机读 | NR |
| 随机小写 | NR/2 |

这里的顺序读取性能采用 OSTEP 的简化磁盘访问模型，实际 RAID 实现可能通过优化读取调度获得更高吞吐量。

### Consistent Update Problem（一致性更新问题）

假设两个镜像磁盘都存储 A，现在要将它修改为 B。

一种恢复方案是预写日志（WAL）。先持久化更新计划，再写镜像，崩溃后按日志恢复一致性。

这和后面文件系统的 Crash Consistency、Journaling 有密切关系。

## 38.6 RAID 4：Saving Space with Parity

RAID 1 浪费了 50% 的磁盘容量。能不能不保存完整副本，也能够恢复损坏的数据？

答案是使用 Parity（奇偶校验）。

```text
盘 0   盘 1   盘 2   校验盘
 D0     D1     D2      P0
 D3     D4     D5      P1
```

### XOR（异或运算）

RAID 4 使用 XOR 计算 Parity。

| A | B | A XOR B |
| --- | --- | --- |
| 0 | 0 | 0 |
| 0 | 1 | 1 |
| 1 | 0 | 1 |
| 1 | 1 | 0 |

XOR 有一个重要性质：

$$
A\oplus A=0
$$

$$
A\oplus0=A
$$

因此，如果：

$$
P=A\oplus B\oplus C
$$

那么 A 丢失时：

$$
A=P\oplus B\oplus C
$$

不需要保存 A 的完整副本，也可以恢复 A。

### Parity 数据恢复模拟器

[异或恢复实验](simulator.html#xor)。例如数据位为 1、0、1、1，校验位 P = 1。丢失第二位时，用 `1 XOR 1 XOR 1 XOR 1 = 0` 恢复。丢失校验位时，直接对所有数据位求异或。

### RAID 4 的两种写入方式

方式一：Additive Parity

读取其他数据块，结合新的数据块，重新计算 Parity。

$$
P_{new}=D_{0,new}\oplus D_1\oplus D_2\oplus D_3
$$

方式二：Subtractive Parity

利用旧数据和旧 Parity 计算新 Parity。

$$
\boxed{P_{new}=P_{old}\oplus D_{old}\oplus D_{new}}
$$

这意味着修改一个数据块需要四次物理 I/O：

![读取旧数据和旧校验，计算并写回新数据及新校验](images/small-write.svg)

一次逻辑写入产生两次物理读取和两次物理写入。

这就是 RAID 的 Small Write Penalty（小写入惩罚）。

如果一次写入完整的 Stripe，就可以直接利用所有新数据计算 Parity，无需读取旧数据。

### RAID 4 最大的问题

Parity Disk Bottleneck（校验磁盘瓶颈）。

无论修改哪个数据磁盘，都需要更新同一个 Parity Disk。

因此，即使其他磁盘能够并行写入，校验磁盘仍然会限制整个系统的随机写入性能。

| 指标 | 结果 |
| --- | --- |
| 可用容量 | (N−1)B |
| 可容忍坏盘数 | 1 |
| 顺序读 | (N−1)S |
| 顺序写 | (N−1)S |
| 随机读 | (N−1)R |
| 随机小写 | R/2 |

## 38.7 RAID 5：Rotating Parity

RAID 5 与 RAID 4 使用相同的校验思想，但不再使用固定的 Parity Disk，而是将 Parity 分散到不同磁盘中。

```text
盘 0   盘 1   盘 2   盘 3
 D0     D1     D2     P0
 D3     D4     P1     D5
 D6     P2     D7     D8
 P3     D9    D10    D11
```

这样，每个磁盘都可以承担数据和校验任务，不再有一个固定磁盘成为瓶颈。

但是，RAID 5 并没有消除 Small Write Penalty。一次小规模随机写入仍然通常需要四次物理 I/O。

因此：

$$
Random\ Write=\frac{NR}{4}
$$

| 指标 | 结果 |
| --- | --- |
| 可用容量 | (N−1)B |
| 可容忍坏盘数 | 1 |
| 顺序读 | (N−1)S |
| 顺序写 | (N−1)S |
| 随机读 | NR |
| 随机小写 | NR/4 |

## 38.8 RAID Comparison（全章核心总结）

这张表是整章最值得记住的内容。

| 指标 | RAID 0 | RAID 1（成对镜像） | RAID 4 | RAID 5 |
| --- | --- | --- | --- | --- |
| 可用容量 | NB | NB/2 | (N−1)B | (N−1)B |
| 可容忍坏盘数 | 0 | 保证 1，最多 N/2 | 1 | 1 |
| 顺序读 | NS | NS/2 | (N−1)S | (N−1)S |
| 顺序写 | NS | NS/2 | (N−1)S | (N−1)S |
| 随机读 | NR | NR | (N−1)R | NR |
| 随机小写 | NR | NR/2 | R/2 | NR/4 |

表中为教材理想化吞吐量模型，假定阵列健康、请求足够多、随机请求均匀分布，顺序写按完整条带计算。镜像采用偶数盘两两配对。随机小写按读改写计算。

**为什么 RAID 4 是 R/2，RAID 5 是 NR/4？** RAID 4 每次小写都要在同一校验盘上读一次、写一次，瓶颈是单盘。RAID 5 将校验分散，每次仍要做四次物理 I/O，但可以利用全部 N 块盘的随机吞吐量。

### RAID 性能与容量计算器

[调整 N、B、S、R](simulator.html#calc)。例如 6 块盘，每盘 4 TB，随机吞吐量 2 MB/s。RAID 4 与 RAID 5 都有 20 TB 可用容量，随机小写吞吐量分别为 1 MB/s 和 3 MB/s。

## 38.9 Other Interesting RAID Issues

其他值得了解的问题包括磁盘损坏后的重建（Rebuild）、故障期间的性能下降，以及多磁盘更新的一致性。

另外，RAID 并不等于 Backup。RAID 可以抵抗特定的磁盘硬件故障，但不能保证在误删除文件、软件错误等情况下恢复数据。

## 对于 COMS W4118，需要掌握到什么程度？

以下按复习价值排序，课程实际考试范围以授课安排为准。

| 知识点 | 优先级 |
| --- | --- |
| RAID 0、1、4、5 的存储布局 | 极高 |
| Logical Block 到 Physical Block 映射 | 极高 |
| XOR 与数据恢复 | 极高 |
| 容量与容错计算 | 极高 |
| Small Write Penalty | 极高 |
| 吞吐量计算 | 高 |
| Consistent Update Problem | 中高 |
| Chunk Size 的权衡 | 中 |
| RAID Controller 的具体实现 | 低 |
| Linux RAID 驱动源代码 | 低 |

建议花 30–45 分钟掌握这一章，暂时不需要编写 Linux RAID 相关代码。

这一章本质上只有三个核心技术：

- Striping：利用并行性提高性能。
- Mirroring：利用数据副本提高可靠性。
- Parity：利用数学关系降低冗余的存储成本。

理解这三个技术之后，RAID 的容量、可靠性和性能公式基本都可以自行推导，不需要死记硬背。
