# OSTEP 第 21 章：Beyond Physical Memory: Mechanisms

**超越物理内存：机制**

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-beyondphys.pdf) · [第 20 章](../20-smaller-tables/summary.md) · [换入与后台回收实验](simulator.html)（下载 HTML 后打开）

这一章主要解决一个问题：**当进程需要的内存超过实际物理内存（RAM）时，操作系统如何继续运行这些进程？**

前面学习的 Paging、TLB、Multi-level Page Table，主要解决虚拟地址到物理地址的转换问题。本章进一步引入磁盘作为内存的后备存储，以及 Page Fault（缺页异常）的处理机制。

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| Introduction | 超越物理内存的原因 | 1–2 | ★★★★ |
| 21.1 Swap Space | 交换空间 | 2–3 | ★★★★★ |
| 21.2 The Present Bit | 页存在位 | 3–4 | ★★★★★ |
| 21.3 The Page Fault | 缺页异常 | 4–5 | ★★★★★ |
| 21.4 What If Memory Is Full? | 页面置换 | 5–6 | ★★★★ |
| 21.5 Page Fault Control Flow | 完整地址转换流程 | 6–7 | ★★★★★ |
| 21.6 When Replacements Really Occur | 后台页面回收 | 7–8 | ★★★★ |
| 21.7 Summary | 本章总结 | 8 | ★★★ |
| Homework | vmstat 内存测量实验 | 10–11 | ★★★★ |

## 二、每个部分讲解

### 21.1 Swap Space（交换空间）

假设计算机只有 8 GB RAM，但是多个进程实际需要使用 12 GB 内存，怎么办？

操作系统可以暂时将部分不常使用的页面移动到磁盘。

同一个进程的不同页面可以分别位于 RAM 和磁盘中。

| 术语 | 含义 |
|--------|--------|
| Swap Space | 磁盘上的交换空间 |
| Swap Out / Page Out | 将页面换出物理内存 |
| Swap In / Page In | 将页面换入物理内存 |
| Demand Paging | 需要访问页面时才加载 |
| Backing Store | 内存页面的后备存储 |

注意，并不是所有页面被换出时都需要写入 Swap Space。例如，没有被修改的可执行文件代码页可以直接丢弃，需要时再从原始文件读取。

### 21.2 The Present Bit（存在位）

之前学习 Page Table Entry（PTE）时，我们已经接触了 Valid Bit、Protection Bits 等字段。

现在需要区分两个问题：

- Valid Bit：这个虚拟页面是否合法？
- Present Bit：这个页面目前是否位于物理内存中？

简化的 PTE 布局为 `PFN 或交换位置 | Valid | Present | R/W/X 权限`。先判断地址是否合法，再检查权限和驻留状态。

| VPN | PFN / Swap Location | Valid | Present |
|--------|--------|--------|--------|
| 0 | PFN 5 | 1 | 1 |
| 1 | Swap Block 10 | 1 | 0 |
| 2 | — | 0 | — |
| 3 | PFN 8 | 1 | 1 |

访问 VPN 0，可以正常转换地址。

访问 VPN 1 时，若权限允许，内核根据 Swap Block 10 找到页面，读入可用页框后更新映射，再重试原指令。

访问 VPN 2，属于非法访问，可能导致 Segmentation Fault。

这是教材中的抽象模型，真实 Linux 和 x86 的 PTE 编码不一定具有两个独立的 Valid 和 Present 位。

### 21.3 The Page Fault（缺页异常）

假设执行：

```c
int x = *p;
```

但是 `p` 指向的页面目前在磁盘中。

CPU 无法直接通过普通的内存访问指令读取磁盘中的页面，因此触发 Page Fault，由操作系统接管。

这里有一个非常重要的细节：磁盘 I/O 期间，当前进程通常进入 Blocked 状态，CPU 可以调度其他进程运行。

这就把之前学习的几个知识点串联起来了：

`Process State` → `CPU Scheduling` → `Virtual Memory` → `Disk I/O`

Page Fault 不一定是程序错误，它也可能是正常的内存管理行为。

在 Linux 中，还可以区分：

| 类型 | 含义 |
|--------|--------|
| Minor Page Fault | 不需要从存储设备读取页面即可解决 |
| Major Page Fault | 需要存储设备 I/O 才能解决 |
| Segmentation Fault | 非法访问等问题无法被正常解决，进程收到 SIGSEGV |

例如，首次写入新分配的匿名页时，内核通常可以直接准备一个清零的物理页，无须读盘。相反，访问已被换出且不在内存缓存中的匿名页，可能需要等待磁盘读取。**缺页是异常处理事件，换入是其中一种处理方式。**

### 21.4 What If Memory Is Full?

如果需要将页面加载到 RAM，但是 RAM 已经没有空闲的 Page Frame，就需要进行 Page Replacement（页面置换）。

例如，物理内存只有四个 Page Frame：

假设 A、B、C、D 已驻留，E 位于交换区。访问 E 时选中 B 作为牺牲页，且 B 是需要保存的脏匿名页。

| 阶段 | 页框 0 | 页框 1 | 页框 2 | 页框 3 | 发生了什么 |
| --- | --- | --- | --- | --- | --- |
| 初始 | A | B | C | D | 访问 E，触发缺页 |
| 回收 | A | 空闲 | C | D | 保存 B，撤销旧映射并使相关 TLB 项失效 |
| 换入 | A | E | C | D | 更新 E 的页表项，重试访问 |

[逐步模拟页面置换](simulator.html)。若 B 是未修改且有文件后备的代码页，可以直接丢弃，以后从文件重新读取。

那么，应该淘汰哪个页面？

这就涉及下一章的 Page Replacement Policy：

| 算法 | 基本思想 |
|--------|--------|
| OPT | 淘汰未来最晚使用的页面 |
| FIFO | 淘汰最早进入内存的页面 |
| LRU | 淘汰最长时间没有访问的页面 |
| Clock | 利用访问位近似实现 LRU |
| Random | 随机淘汰页面 |

这些算法属于第 22 章的内容，本章暂时不需要深入研究。

### 21.5 Page Fault Control Flow（完整控制流程）

**这是本章最重要的一节。**

它将之前的 Paging、TLB、Page Table 和 Page Fault 全部结合起来。

![TLB 命中、查页表与缺页处理流程](images/page-fault.svg)

简化的硬件管理 TLB 地址转换流程，权限检查失败也会产生异常。

特别注意 **TLB Miss 和 Page Fault 完全不是一回事**。

|  | TLB Miss | Page Fault |
|--------|--------|--------|
| 缺少什么 | 地址转换缓存 | 页面映射需要异常处理 |
| 查询位置 | Page Table | 由 OS 判断 |
| 是否需要磁盘 I/O | 单纯的 TLB Miss 无须读盘 | 取决于缺页原因 |
| 处理者 | 硬件或 OS | OS |
| 开销 | 通常较小 | 可能非常大 |

对于从 Swap Space 换入页面的情况，Page Fault Handler 可以简化为以下伪代码：

```c
frame = find_free_frame();

if (frame == -1)
    frame = evict_page();

load_page_from_disk(swap_location, frame);

pte.pfn = frame;
pte.present = 1;

retry_instruction();
```

这不是实际 Linux 内核代码，而是帮助理解机制的伪代码。

### 21.6 When Replacements Really Occur

真实操作系统通常不会等到 RAM 完全耗尽才开始回收页面。

操作系统会设置两个阈值：

| 阈值 | 含义 |
|--------|--------|
| Low Watermark | 空闲页面低于此值时启动后台回收 |
| High Watermark | 空闲页面恢复到此值时停止后台回收 |

[空闲页回收实验](simulator.html)使用假设的低水位 20 页和高水位 40 页。

- 从 25 页降至 19 页时，启动后台回收。
- 回升到 25 页时，回收仍在继续，直到达到 40 页。
- 从 40 页降回 25 页时，不会立即重启回收。

同为 25 页，回收状态取决于此前是否已经触发低水位。两个阈值能减少频繁启停。

Linux 中负责后台内存回收的内核线程之一叫作 `kswapd`。

提前回收可以减少进程申请内存时的等待，并提高批量 I/O 的效率。页面回收也不一定意味着写入 Swap Space。

### 21.7 Summary

至此，虚拟内存不仅实现了地址空间隔离、地址转换和非连续物理内存分配，还实现了虚拟页面与物理内存之间的动态管理。上述各节对应教材第 21 章的机制部分。

## 三、Homework（实验）

这一章的作业主要是学习如何观察真实操作系统的内存、CPU 和 I/O 使用情况。

### 1\. 进入实验目录

[教材实验目录与 mem.c 源码](https://github.com/remzi-arpacidusseau/ostep-homework/tree/master/vm-beyondphys)

在 WSL 中执行：

```bash
cd ~/projects/operating-systems/ostep-homework/vm-beyondphys
ls -l
```

### 2\. 学习 vmstat

打开一个终端：

```bash
vmstat 1
```

第一行的速率通常是开机以来的平均值，后续每秒输出一次区间统计。按 Ctrl+C 停止。

查看手册：

```bash
man vmstat
```

重点关注以下字段：

| 字段 | 含义 |
|--------|--------|
| r | 可运行任务数量 |
| b | 等待 I/O 的阻塞任务数量 |
| swpd | 已使用的交换空间 |
| free | 空闲内存 |
| si | 每秒从 Swap 换入的数据量 |
| so | 每秒换出到 Swap 的数据量 |
| bi | 从块设备读取的数据量速率 |
| bo | 向块设备写入的数据量速率 |
| us | User Mode CPU 时间占比 |
| sy | Kernel Mode CPU 时间占比 |
| id | CPU 空闲时间占比 |
| wa | I/O 等待时间占比 |

### 3\. 编译并运行 mem.c

打开另一个终端：

```bash
gcc -O2 -Wall mem.c -o mem
./mem 1
```

参数 1 表示申请 1 MiB。程序反复访问这块内存，按 Ctrl+C 停止。

然后观察第一个终端中的 `vmstat` 输出，特别是 `us`、`free`、`si` 和 `so`。

#### WSL 实测 · 没有换入换出就没有缺页吗？

一个终端运行 `vmstat 1 5`，另一个终端运行 `timeout 3s stdbuf -oL ./mem 16`。本次使用 16 MiB，取后四行的部分字段。

| 区间 | free（KiB） | si | so | bi | us（%） |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 14214284 | 0 | 0 | 472 | 6 |
| 2 | 14214284 | 0 | 0 | 0 | 6 |
| 3 | 14219660 | 0 | 0 | 0 | 6 |
| 4 | 14223076 | 0 | 0 | 0 | 0 |

程序报告第 0 轮遍历耗时 31.86 ms，第 273 轮为 0.54 ms。首次触页可能带来额外成本，仅凭计时无法确认原因。第一秒 `bi` 有读入量，但 `si` 是 0，说明块设备读取不能直接当作交换区读取。

**本次未观察到换入换出。** `vmstat` 的 `si/so` 不能统计进程的全部缺页。若要区分两类缺页，可在程序运行时用 `ps -C mem -o pid,min_flt,maj_flt` 查看累计次数。

### 4\. 观察内存压力

先检查你的 WSL 内存和 Swap 配置：

```bash
free -h
swapon --show
cat /proc/meminfo
```

以下是可选步骤，本次没有运行。根据可用内存选择合适的大小，无须刻意耗尽内存。

```bash
timeout 10s ./mem 100
timeout 10s ./mem 500
timeout 10s ./mem 1000
```

以上是适合入门的补充实验步骤，并非教材全部作业题目的逐字复现。

注意，WSL2 的内存和 Swap 配置受到虚拟机配置的影响。不要直接申请远超可用内存的空间，否则可能触发 OOM Killer。

## 四、本章需要掌握的知识点

| 知识点 | 要求 |
|--------|--------|
| Swap Space | 熟练掌握 |
| Swap In / Swap Out | 熟练掌握 |
| Valid Bit vs Present Bit | 熟练掌握 |
| TLB Miss vs Page Fault | 熟练掌握 |
| Page Fault Handler | 能够独立描述完整流程 |
| Demand Paging | 熟练掌握 |
| Page Replacement | 理解基本机制 |
| High / Low Watermark | 理解 |
| vmstat | 能够实际使用 |
| kswapd | 了解 |

## 五、与 COMS 4118 和 HFT 的关系

这章值得认真学习。特别是你未来想做低延迟系统和高频交易，Page Fault 是一个非常重要的延迟来源。

低延迟系统常见的相关技术包括：

- `mlock()`：锁定指定内存区域。
- `mlockall()`：锁定进程的相关内存映射。
- Memory Pre-faulting：提前访问页面，避免关键路径上发生缺页。
- Memory Pre-allocation：提前分配内存。
- Huge Pages：减少 TLB 压力。

这些属于本章知识的实际工程延伸，并非本章教材直接讲授的内容。

**建议学习时间：45–60 分钟阅读，30 分钟实验。重要程度：★★★★★。** 下一章第 22 章则进一步研究如何选择被淘汰的页面，即 Page Replacement Policy。
