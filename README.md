# Operating Systems: Three Easy Pieces · 中文笔记

| 章节 | 笔记 | 图示 |
| --- | --- | --- |
| 第 4 章 | [The Abstraction: The Process（进程抽象）](chapters/04-process/summary.md) | CPU 时间线、进程结构、进程创建、状态转换 |
| 第 5 章 | [Interlude: Process API（进程 API）](chapters/05-process-api/summary.md) | `fork()`、`wait()`、`exec()`、Shell 执行流程、管道 |
| 第 6 章 | [Mechanism: Limited Direct Execution（受限直接执行）](chapters/06-limited-direct-execution/summary.md) | 特权级、系统调用、时钟中断、上下文切换 |
| 第 7 章 | [Scheduling: Introduction（CPU 调度导论）](chapters/07-scheduling/summary.md) | FIFO、SJF、STCF、RR、I/O 重叠、[调度模拟器](chapters/07-scheduling/simulator.html) |
| 第 8 章 | [Scheduling: The Multi-Level Feedback Queue（多级反馈队列）](chapters/08-mlfq/summary.md) | 五条规则、抢占时间线、累计配额、优先级提升、`mlfq.py` 实验 |
| 第 9 章 | [Scheduling: Proportional Share（比例份额调度）](chapters/09-proportional-share/summary.md) | Lottery、Stride、经典 CFS、[交互实验](chapters/09-proportional-share/simulator.html) |
| 第 10 章 | [Multiprocessor Scheduling（多处理器调度）](chapters/10-multiprocessor-scheduling/summary.md) | 缓存一致性、同步、SQMS、MQMS、[Linux 调度器详解](chapters/10-multiprocessor-scheduling/linux-schedulers.md)、[负载均衡实验](chapters/10-multiprocessor-scheduling/simulator.html) |
| 第 13 章 | [The Abstraction: Address Spaces（地址空间）](chapters/13-address-spaces/summary.md) | ASLR、[地址转换模拟器](chapters/13-address-spaces/simulator.html)、[memory-user.c 实验讲义](chapters/13-address-spaces/lab.md) |
| 第 14 章 | [Interlude: Memory API（内存管理接口）](chapters/14-memory-api/summary.md) | [Q1–Q9 作业](chapters/14-memory-api/homework.md)、[底层分配机制](chapters/14-memory-api/allocator.md)、[Vector 扩容实验](chapters/14-memory-api/vector.html) |
| 第 15 章 | [Mechanism: Address Translation（地址转换机制）](chapters/15-address-translation/summary.md) | Base、Bounds、MMU、[动态重定位实验](chapters/15-address-translation/simulator.html) |
| 第 16 章 | [Segmentation（分段机制）](chapters/16-segmentation/summary.md) | 栈的负偏移、权限保护、外部碎片、[地址转换实验](chapters/16-segmentation/simulator.html) |
| 第 17 章 | [Free-Space Management（空闲空间管理）](chapters/17-free-space/summary.md) | Header、空闲链表、伙伴系统、[分配策略实验](chapters/17-free-space/simulator.html) |
| 第 18 章 | [Paging: Introduction（分页机制）](chapters/18-paging/summary.md) | VPN、PFN、PTE、访存追踪、[地址转换与页表大小实验](chapters/18-paging/simulator.html) |
| 第 19 章 | [Paging: Faster Translations（TLB）](chapters/19-tlb/summary.md) | ASID、LRU、[交互实验](chapters/19-tlb/simulator.html)、[WSL 实测](chapters/19-tlb/result.csv) |
| 第 20 章 | [Paging: Smaller Tables（更小的页表）](chapters/20-smaller-tables/summary.md) | 多级页表、[地址拆分与按需分配](chapters/20-smaller-tables/simulator.html)、[实验记录](chapters/20-smaller-tables/lab.md) |
| 第 21 章 | [Beyond Physical Memory: Mechanisms（超越物理内存）](chapters/21-beyond-physical-memory/summary.md) | 缺页处理、交换空间、[页面回收实验](chapters/21-beyond-physical-memory/simulator.html)、vmstat 实测 |
| 第 22 章 | [Beyond Physical Memory: Policies（页面置换策略）](chapters/22-page-replacement/summary.md) | FIFO、LRU、OPT、[Clock 与 AMAT 实验](chapters/22-page-replacement/simulator.html)、[WSL 实测](chapters/22-page-replacement/lab.md) |
| 第 23 章 | [Complete Virtual Memory Systems（完整的虚拟内存系统）](chapters/23-complete-vm/summary.md) | VAX/VMS、Linux、[COW 对照实验](chapters/23-complete-vm/lab.md)、[交互演示](chapters/23-complete-vm/simulator.html) |
| 第 26 章 | [Concurrency: An Introduction（并发导论）](chapters/26-concurrency/summary.md) | [官方 t0、t1 实验](chapters/26-concurrency/threads-intro.md)、[线程答疑与实测](chapters/26-concurrency/lab.md)、[竞态模拟器](chapters/26-concurrency/simulator.html)、Mutex、原子操作 |
| 第 27 章 | [Interlude: Thread API（线程 API）](chapters/27-thread-api/summary.md) | [官方源码实验](chapters/27-thread-api/threads-api.md)、[互斥锁答疑](chapters/27-thread-api/locks.md)、[交互实验](chapters/27-thread-api/simulator.html) |
| 第 28 章 | [Locks（锁）](chapters/28-locks/summary.md) | [内核编程复习](chapters/28-locks/kernel.md)、[WSL 对照实验](chapters/28-locks/lab.md)、[交互模拟](chapters/28-locks/simulator.html) |
| 第 29 章 | [基于锁的并发数据结构](chapters/29-lock-based-data-structures/summary.md) | [互斥锁初始化](chapters/29-lock-based-data-structures/mutex-init.md)、[计数器与链表实验](chapters/29-lock-based-data-structures/simulator.html) |
| 第 30 章 | [Condition Variables（条件变量）](chapters/30-condition-variables/summary.md) | [done 与 cond 答疑](chapters/30-condition-variables/done.md)、[交互实验](chapters/30-condition-variables/simulator.html)、[生产者与消费者](chapters/30-condition-variables/buffer.c) |
| 第 36 章 | [I/O Devices（I/O 设备）](chapters/36-io-devices/summary.md) | [Polling、Interrupt、PIO 与 DMA 交互实验](chapters/36-io-devices/simulator.html)、MMIO、设备驱动 |
| 第 37 章 | [Hard Disk Drives（机械硬盘）](chapters/37-hard-disk-drives/summary.md) | [寻道演示、性能计算器与调度路径](chapters/37-hard-disk-drives/simulator.html) |
| 第 38 章 | [RAID（独立磁盘冗余阵列）](chapters/38-raid/summary.md) | [地址映射、镜像故障、异或恢复与性能计算器](chapters/38-raid/simulator.html) |
| 第 39 章 | [Files and Directories（文件与目录）](chapters/39-files-and-directories/summary.md) | [偏移、删除与权限实验](chapters/39-files-and-directories/simulator.html)、[WSL 脚本](chapters/39-files-and-directories/fd_demo.py) |
| 第 40 章 | [File System Implementation（文件系统实现）](chapters/40-file-system-implementation/summary.md) | [复制、链接与挂载](chapters/40-file-system-implementation/lab.md)、[inode、容量和路径实验](chapters/40-file-system-implementation/simulator.html) |
| 第 41 章 | [Locality and the Fast File System（FFS）](chapters/41-fast-file-system/summary.md) | [碎片化、大文件布局与带宽计算器](chapters/41-fast-file-system/simulator.html) |

### 第 5 章实验

[`fork()` 之后谁先打印？](chapters/05-process-api/fork-lab.md)　对比 1,000 次终端运行和 GDB 调试的结果，用 `wait()` 验证输出顺序。

[官方 cpu-api 实验：从 p1 到 p4](chapters/05-process-api/cpu-api-lab.md)　跟踪 PID 和标准输出，读懂 `execvp()`、重定向与 `assert(wc >= 0)`，附 12 项自测。

[OSTEP 教材官网](https://pages.cs.wisc.edu/~remzi/OSTEP/)
