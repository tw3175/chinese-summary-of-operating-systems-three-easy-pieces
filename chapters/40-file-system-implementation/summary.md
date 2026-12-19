# OSTEP 第 40 章：File System Implementation（文件系统的实现）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/file-implementation.pdf) · [第 39 章](../39-files-and-directories/summary.md) · [复制、链接与挂载](lab.md) · [交互实验](simulator.html)

这一章非常重要，尤其是对于 COMS 4118 Operating Systems I，以及你之前接触的 EZFS 文件系统作业。

上一章讲的是如何使用文件系统，这一章讲的是操作系统如何实现文件系统。

主要解决以下问题：

- 文件的数据在磁盘上如何存储？
- inode 到底是什么？
- 操作系统如何管理空闲磁盘块？
- 如何通过文件名找到文件的数据？
- open()、read()、write() 在内核中究竟做了什么？

## 1. Overall Organization：磁盘的整体布局

教材使用一个简化的文件系统 VSFS（Very Simple File System）。

假设磁盘有 64 个 block，每个 block 为 4 KB，那么总容量为 256 KB。

```text
块号     0       1       2       3 … 7       8 … 63
用途    超级块   inode位图 数据位图  inode表      数据区
块数     1       1       1         5           56
```

| 组成部分 | 功能 |
| --- | --- |
| Superblock | 记录整个文件系统的信息 |
| Inode Bitmap | 记录哪些 inode 已经被分配 |
| Data Bitmap | 记录哪些数据块已经被分配 |
| Inode Table | 存储各个文件的 metadata |
| Data Region | 存储文件内容、目录内容等 |

这是教材构建 VSFS 的基本布局。

### Superblock

可以将其理解为整个文件系统的说明书。

例如，一个简化的 superblock 可以写成：

```c
struct superblock {
    int magic;
    int block_size;
    int num_inodes;
    int num_data_blocks;
    int inode_table_start;
};
```

其中 magic 用于识别文件系统类型。

当操作系统执行 mount() 时，需要获取 superblock 中的信息，才能正确解释磁盘上的其他结构。

挂载已有文件系统时读取现有元数据即可。格式化会重新建立文件系统结构，可能破坏原有数据。

## 2. Bitmap：位图

Bitmap 用于管理资源的分配情况。

举例，`11001000` 表示按从左到右的顺序，编号 0、1、4 的数据块已分配。

1 表示已分配，0 表示空闲。

当需要为文件分配一个新的 data block 时，文件系统寻找一个值为 0 的 bit，将其设置为 1，并分配对应的 block。

删除文件并释放资源时则执行相反的操作。

注意，文件系统需要两种 bitmap：

- Inode Bitmap：管理 inode。
- Data Bitmap：管理 data block。

因为一个文件可以只有一个 inode，却占用多个 data blocks。

## 3. Inode：索引节点

这是本章最核心的概念。

inode 是描述文件的一个数据结构，而不是文件内容本身。

下面是一个教学用的简化结构：

```c
struct inode {
    int type;
    int size;
    int uid;
    int gid;
    int permissions;
    int link_count;

    int direct[12];
    int indirect;
    int double_indirect;
    int triple_indirect;
};
```

| 字段 | 含义 |
| --- | --- |
| type | 文件类型 |
| size | 文件大小 |
| uid | 文件所有者 |
| gid | 所属用户组 |
| permissions | 文件权限 |
| link_count | 硬链接数量 |
| direct | 直接数据块索引 |
| indirect | 一级间接索引 |
| double_indirect | 二级间接索引 |
| triple_indirect | 三级间接索引 |

例如一个无空洞的 12 KiB 文件，其前三个直接指针可以分别指向块 9、18、31，每块 4 KiB。

它们不需要在磁盘上连续存储，因为 inode 记录了各个块的位置。

注意：inode 通常不存储文件名。文件名存储在目录的数据块中。

### 如何通过 inode number 找到 inode？

假设：

- Block size = 4096 bytes
- Inode size = 256 bytes
- Inode table 从 Block 3 开始

按教材从 0 编号，每块可容纳的 inode 数量为

$$
\frac{4096}{256}=16
$$

个 inode。

因此 inode 32 位于：

$$
3+\left\lfloor\frac{32}{16}\right\rfloor=5
$$

即磁盘的 Block 5。

### Inode 地址计算模拟器

[试算 inode 0–79](simulator.html#inode)。块号为 `3 + floor(inum / 16)`，块内字节偏移为 `(inum % 16) × 256`。例如 inode 31 位于块 4 的字节 3840，inode 32 正好跨到块 5 的起点。

## 4. Multi-Level Index：多级索引

假设 inode 只有 12 个 direct pointers，每个 block 为 4 KB。

那么一个文件最大只能达到：

$$
12\times4\text{ KB}=48\text{ KB}
$$

显然不够，因此引入 indirect pointer。

```text
inode ──直接指针─────────────────────→ 数据块
      ├─一级间接 → 索引块 ───────────→ 数据块
      ├─二级间接 → 索引块 → 索引块 ──→ 数据块
      └─三级间接 → 索引块 → 索引块 → 索引块 → 数据块
```

假设每个磁盘地址占 4 bytes，那么一个 indirect block 可以存储：

$$
4096/4=1024
$$

个指针。

| 索引方式 | 可额外寻址的数据块 | 对应容量 |
| --- | --- | --- |
| 12 Direct | 12 | 48 KiB |
| Single Indirect | 1024 | 4 MiB |
| Double Indirect | 1024² | 4 GiB |
| Triple Indirect | 1024³ | 4 TiB |

### 最大文件容量计算

设块大小为 B 字节，指针大小为 P 字节，每个索引块有 K = B / P 个指针。具有 12 个直接指针和一至三级间接指针时，寻址上限为 **(12 + K + K² + K³) × B 字节**。索引块自身不计入文件内容。实际大小还受文件长度字段、文件系统容量等限制。

### 最大文件容量计算器

[容量计算器](simulator.html#capacity)。4 KiB 块、4 字节指针、最高二级间接时，容量为 48 KiB + 4 MiB + 4 GiB。

### 和多级页表有什么关系？

你之前学过的 Multi-Level Page Table 和这里的 Multi-Level Index 在设计思想上非常相似。

| Virtual Memory | File System |
| --- | --- |
| Virtual Page Number | Logical File Block Number |
| Page Table | 文件块索引结构 |
| Page Table Entry | 磁盘块指针 |
| Physical Frame | 磁盘数据块 |
| 多级页表 | 多级间接索引 |

两者都通过分层索引实现地址映射，并且可以按需分配下一级索引结构。

不过它们是两个独立的机制。

## 5. Directory Organization：目录的实现

目录本身也是一种文件，也有自己的 inode 和 data blocks。

但是目录的数据块中存储的不是普通文本，而是文件名与 inode number 的对应关系。

例如：

```text
/home/rick/
```

假设这个目录的 inode number 为 5。

其目录内容可能如下：

| Name | Inode Number |
| --- | --- |
| . | 5 |
| .. | 2 |
| hello.c | 12 |
| test.c | 13 |
| notes.txt | 24 |

这也解释了为什么 Hard Link 可以让多个文件名对应同一个 inode。

例如：

```bash
touch hello.txt
ln hello.txt world.txt
ls -li
```

你会发现 hello.txt 和 world.txt 的 inode number 相同。

删除其中一个文件名，并不意味着必须立即释放文件的数据块。

## 6. Free Space Management：空闲空间管理

创建文件时：

```c
open("hello.txt", O_CREAT | O_WRONLY, 0644);
```

文件系统需要分配一个 inode，并在父目录中建立对应的目录项。

写入文件时：

```c
write(fd, buffer, 4096);
```

如果文件需要新的磁盘块，则需要更新 data bitmap、inode 中的块索引以及文件大小等信息。

因此，创建一个空文件和为文件分配数据块是两件不同的事情。

## 7. Access Paths：文件的访问过程

这是本章最值得掌握的考试内容之一。

假设：

```c
int fd = open("/foo/bar", O_RDONLY);
read(fd, buf, 4096);
close(fd);
```

操作系统如何找到 bar？

### 文件路径查找模拟

[六步路径演示](simulator.html#path)

```text
open    根 inode → 根目录数据（查 foo）→ foo inode → foo 目录数据（查 bar）→ bar inode
read    bar inode 的首个直接指针 → bar 的第一个数据块
```

目录项把名字映射到 inode 号，inode 把文件的逻辑块号映射到数据块。

假设没有缓存命中，每个目录只读一个数据块，文件首块通过直接指针访问，不计挂载和额外元数据更新。以下是 `open` 加首次 `read` 的合计。

| 操作 | 磁盘读取次数 |
| --- | --- |
| 读取 root inode | 1 |
| 读取 root data | 1 |
| 读取 foo inode | 1 |
| 读取 foo data | 1 |
| 读取 bar inode | 1 |
| 读取 bar data | 1 |
| 合计 | 6 |

这也解释了为什么文件系统需要缓存。

## 8. Caching and Buffering：缓存与缓冲

磁盘访问远慢于内存访问。

如果每次执行 open() 都需要多次访问磁盘，性能会非常差。

因此操作系统会在内存中缓存文件系统相关的数据。

| 缓存 | 功能 |
| --- | --- |
| Inode Cache | 缓存 inode |
| Dentry Cache | 缓存目录项和路径查找结果 |
| Page Cache | 缓存文件数据 |
| Write Buffering | 暂存并合并写入操作 |

需要注意的是：

```c
write(fd, buf, size);
```

成功返回，并不一定意味着数据已经持久化到磁盘。

如果需要请求文件数据及相关 metadata 持久化，可以使用：

```c
fsync(fd);
```

这也为后面的 Crash Consistency 和 Journaling 做了铺垫。

## 9. Linux 实践

在独立的空目录中练习。若第 5 节已创建同名链接，请换目录。另见 [WSL 实测与挂载答疑](lab.md)。

### 查看 inode

```bash
touch hello.txt
ls -li hello.txt
stat hello.txt
```

### 验证 Hard Link

```bash
ln hello.txt world.txt
ls -li hello.txt world.txt
stat hello.txt
```

观察两个文件的 inode number 和 link count。

### 查看文件系统的 inode 使用情况

```bash
df -i
```

### 查看磁盘空间使用情况

```bash
df -h
```

### 创建一个 12 KB 文件

```bash
dd if=/dev/zero of=testfile bs=4096 count=3
stat testfile
```

注意 stat 输出中的 Blocks 通常以 512 bytes 为计量单位，不一定等于文件系统的 block 数量。

## 10. COMS 4118 考试需要掌握到什么程度？

考虑到你目前正在集中复习期末考试，而且之前的 HW6 涉及 EZFS，我建议按照以下优先级学习。

| 知识点 | 复习优先级 |
| --- | --- |
| 文件系统整体磁盘布局 | 极高 |
| Superblock | 极高 |
| Inode 与 Data Block 的关系 | 极高 |
| Inode 地址计算 | 极高 |
| Direct / Indirect Pointer | 极高 |
| 最大文件大小计算 | 极高 |
| Path Traversal | 极高 |
| Bitmap | 极高 |
| Hard Link 与 Link Count | 极高 |
| Caching / Buffering | 高 |
| Extent-based Allocation | 高 |
| ext2 inode 具体字段大小 | 低 |
| 完整实现 Linux 文件系统 | 暂不优先 |

以上是基于课程方向和教材内容给出的复习建议，并非已经核实的本次期末考试范围。

## 11. 本章核心总结

`路径名 → 逐级查询目录项 → inode 号 → inode → 直接或间接指针 → 数据块`。文件偏移除以块大小得到逻辑块号，余数是块内偏移。

如果说之前的 Virtual Memory 解决的是如何将虚拟地址映射到物理内存，那么这一章解决的就是如何将文件名和文件内部偏移量映射到磁盘上的数据块。

两者都是操作系统中非常重要的资源管理与地址映射机制。
