# OSTEP 第 36 章 I/O Devices（I/O 设备）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/file-devices.pdf) · [下载交互实验](simulator.html) · [回顾条件变量](../30-condition-variables/summary.md)

本章进入 Persistence（持久化）。读一个 I/O 请求时，先分清两个独立的问题。**Polling 和 Interrupt 决定 CPU 怎么知道操作完成，PIO 和 DMA 决定谁搬运数据。**

之前学习的 CPU Virtualization、Virtual Memory 和 Concurrency，主要解决如何管理 CPU、内存以及并发执行的问题。现在开始学习操作系统如何与外部硬件设备交互。

本章主要解决以下问题：

- CPU 如何与 I/O 设备通信？
- 操作系统如何知道设备已经完成任务？
- 为什么需要 Interrupt（中断）？
- 为什么需要 DMA（直接内存访问）？
- Device Driver（设备驱动程序）究竟是什么？

## 36.1 System Architecture（系统架构）

```mermaid
flowchart TD
 CPU <-->|Memory Bus| RAM
 CPU <--> IO[General I/O Bus]
 IO --- Fast[GPU / 网卡 / 高速 SSD]
 IO --- Bus[Peripheral Bus]
 Bus --- Devices[硬盘 / 键盘 / 鼠标]
```

Bus（总线）是硬件组件之间传输数据和控制信息的通信通道。

| 总线 | 连接对象 |
| --- | --- |
| Memory Bus | CPU、RAM |
| General I/O Bus | GPU、网卡、高速 SSD |
| Peripheral Bus | 硬盘、键盘、鼠标等 |

采用分层结构主要是为了平衡速度、物理限制和成本。现代计算机的实际连接方式更加复杂。

## 36.2 A Canonical Device（标准设备模型）

设备向驱动暴露接口（Interface），包括状态、命令和数据寄存器。设备内部（Internals）负责执行命令，例如通过控制器、固件和本地缓冲区完成读写。

设备接口中有三类重要的 Register（寄存器）。

| Register | 作用 |
| --- | --- |
| Status Register | 查询设备状态 |
| Command Register | 向设备发送指令 |
| Data Register | 与设备交换数据 |

注意，这些是设备自身的寄存器，而不是 CPU 内部的通用寄存器。

复杂的 I/O 设备甚至拥有自己的处理器、内存和固件（Firmware）。

## 36.3 The Canonical Protocol（标准通信协议）

假设操作系统需要向磁盘写入数据。

可以用以下伪代码描述：

```c
while (device_busy())
    ;

send_data(data);

send_command(WRITE);

while (device_busy())
    ;
```

整个过程分为四步：等待设备就绪、传输数据、发送命令、等待操作完成。

这里涉及两个重要概念。

Polling（轮询）：CPU 反复检查设备状态。

PIO（Programmed I/O）：CPU 亲自负责设备与内存之间的数据传输。

这两件事都会消耗 CPU 时间，但它们是不同的问题。

## 36.4 Lowering CPU Overhead With Interrupts（利用中断降低 CPU 开销）

Polling 最大的问题在于 CPU 不断检查状态，却没有完成任何有意义的计算。

回想第 30 章，线程可以在等待条件成立时让出 CPU。设备操作耗时较长时，内核也可以阻塞发起请求的线程，让其他就绪任务先运行。

[打开交互实验](simulator.html)，固定数据搬运方式，切换 Polling 与 Interrupt，观察 CPU 等待期间能否运行进程 2。

### 一次阻塞式读请求的中断时序

```mermaid
sequenceDiagram
 participant P as 进程 1
 participant K as 内核
 participant D as 设备
 participant Q as 进程 2
 P->>K: read 请求，需访问设备
 K->>D: 启动 I/O
 K->>Q: 进程 1 阻塞，调度进程 2
 D-->>K: 完成中断
 K->>K: 确认完成，唤醒进程 1
 K-->>P: 调度器选中进程 1 后继续执行
```

注意，Process 1 被唤醒后进入 Ready 状态，并不意味着它一定立即获得 CPU。

### Interrupt 一定比 Polling 好吗？

不一定。

|  | Polling | Interrupt |
| --- | --- | --- |
| CPU 开销 | 持续检查 | 中断处理开销 |
| 响应速度 | 可非常快 | 存在中断处理延迟 |
| 快速设备 | 可能更适合 | 不一定划算 |
| 慢速设备 | 浪费 CPU | 通常更适合 |

教材还介绍了三个优化问题：

- Hybrid Approach：先短暂轮询，未完成再等待中断。
- Livelock：中断过于频繁，CPU 忙于处理中断，应用程序无法取得有效进展。
- Interrupt Coalescing：将多个完成通知合并为一次中断，以降低开销，但可能增加延迟。

对于你未来想做的 HFT，这部分也很重要。低延迟网络系统可能主动使用 Busy Polling，以 CPU 资源换取更低的延迟。

## 36.5 More Efficient Data Movement With DMA（直接内存访问）

Interrupt 解决了等待的问题，但是数据传输本身仍可能需要 CPU 参与。

DMA 则进一步解决数据搬运的问题。

[打开交互实验](simulator.html)，固定通知方式，切换 PIO 与 DMA。比较 CPU 逐块搬运和设置一次传输描述符的区别。

DMA 全称是 Direct Memory Access。

操作系统需要提供的信息通常包括：

```text
Source Address
Destination / Device
Transfer Size
Transfer Direction
```

驱动准备好设备可用的 DMA 地址、长度和方向等信息后，DMA 引擎在设备与内存间搬运数据。CPU 仍需配置传输并处理完成事件。DMA 期间内存带宽也可能成为瓶颈。

### 四个概念的区别

| 机制 | 解决的问题 |
| --- | --- |
| Polling | CPU 主动查询设备状态 |
| Interrupt | 设备主动通知 CPU |
| PIO | CPU 负责搬运数据 |
| DMA | 专用硬件负责搬运数据 |

Polling 和 Interrupt 是一组对比；PIO 和 DMA 是另一组对比。

因此 DMA + Interrupt 可以同时使用，DMA + Polling 也可以同时使用。

## 36.6 Methods of Device Interaction（设备通信方式）

操作系统究竟如何访问设备的寄存器？

有两种主要方式。

### 1. Port-Mapped I/O（端口映射 I/O）

通过专门的 CPU 指令访问设备端口。

例如 x86 的：

```asm
in
out
```

一般由具备相应权限的内核代码执行。

### 2. Memory-Mapped I/O（MMIO）

将设备寄存器映射到地址空间，通过普通的内存读写指令访问设备。

![物理地址空间中的 RAM 与 MMIO 区域](images/mmio.svg)

访问普通地址时，硬件将请求发送给 RAM；访问 MMIO 地址时，硬件将请求发送给设备。

所以，地址空间中的地址不一定对应实际的 RAM。

你之前学过的 mmap() 也可以用于建立某些设备内存映射，但 MMIO 和 mmap() 并不是同一个概念。

## 36.7 Fitting Into the OS: The Device Driver（设备驱动程序）

为什么我们使用 read() 和 write() 时，不需要知道电脑使用的是哪一种磁盘？

因为操作系统提供了 Abstraction（抽象）。

```text
应用程序 read() / write()
          ↓
系统调用与 VFS
          ↓
文件系统 → 页缓存命中时可直接读出
          ↓ 需要块设备 I/O 时
块设备层 → 设备驱动 → 控制器 → 存储设备
```

例如：

```c
int fd = open("test.txt", O_RDONLY);

char buf[1024];

read(fd, buf, sizeof(buf));

close(fd);
```

应用程序只需要知道 POSIX API。

如果需要实际访问磁盘，文件系统和块设备层会将请求传递给相应的设备驱动程序。

Device Driver 的意义就是封装不同硬件设备的具体实现细节。

教材也指出，通用接口可能无法充分暴露某些设备独有的功能。

## 36.8 Case Study: A Simple IDE Disk Driver

教材使用 xv6 的 IDE 磁盘驱动作为实际案例。

| 函数 | 作用 |
| --- | --- |
| ide_rw() | 提交或排队 I/O 请求 |
| ide_start_request() | 启动设备操作 |
| ide_wait_ready() | 等待设备就绪 |
| ide_intr() | 处理中断、唤醒等待者 |

沿着一次请求追踪：驱动把请求放入队列，设备空闲时启动队首请求。需要等待的线程睡眠。中断处理程序确认完成，更新请求状态，唤醒等待者，再启动下一项。上表使用教材示例中的名称，不同 xv6 版本的函数名可能不同。

不需要为了理解这一章而背诵 IDE 的十六进制端口地址。

## 36.9 Historical Notes

这一节主要介绍 I/O 机制的历史发展。期末复习时可以低优先级处理。

## 对于 COMS 4118 期末考试，需要掌握到什么程度？

可用下表安排复习。

| 知识点 | 重要程度 |
| --- | --- |
| Polling vs. Interrupt | ★★★★★ |
| PIO vs. DMA | ★★★★★ |
| I/O 与进程状态转换 | ★★★★★ |
| Interrupt Handler | ★★★★★ |
| Memory-Mapped I/O | ★★★★☆ |
| Device Driver | ★★★★☆ |
| Interrupt Coalescing | ★★★☆☆ |
| Livelock | ★★★☆☆ |
| IDE Driver 源代码 | ★★☆☆☆ |
| 硬件端口地址 | ★☆☆☆☆ |

这是根据操作系统核心知识给出的复习优先级，并非已经核实的本学期期末考试范围。

这一章建议花30–45分钟，不必深入编写设备驱动程序。

### 自测：DMA 一定要配中断吗？

不一定。网卡可以用 DMA 将数据写入内存，CPU 轮询完成队列，也可以用 DMA 搬运数据，再由网卡发出中断。反过来，设备也能先用中断通知数据就绪，再由 CPU 通过 PIO 读取。

**易混点**　MMIO 描述寄存器如何寻址，PIO 描述 CPU 负责数据搬运。驱动也可以通过 MMIO 寄存器启动 DMA。
