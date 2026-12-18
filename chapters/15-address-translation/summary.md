# OSTEP 第 15 章：Mechanism: Address Translation（地址转换机制）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-mechanism.pdf) · [第 14 章](../14-memory-api/summary.md) · [第 16 章](../16-segmentation/summary.md) · [地址转换与进程切换实验](simulator.html)（下载 HTML 后打开）

程序从虚拟地址 0 开始寻址，操作系统却可以把它放在物理内存的不同位置。硬件如何找到正确的指令和数据，又如何阻止进程访问别人的内存？

本章采用单组 Base 和 Bounds，1 KB 按 1024 字节计算。**先用虚拟地址检查界限，合法时才加上物理基址。**

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| Introduction | 硬件地址转换 | 1–2 | ★★★★★ |
| 15.1 Assumptions | 简化假设 | 2 | ★★★ |
| 15.2 An Example | 地址转换实例 | 2–5 | ★★★★★ |
| 15.3 Dynamic Relocation | 动态重定位 | 5–8 | ★★★★★ |
| 15.4 Hardware Support | 硬件支持 | 8–9 | ★★★★★ |
| 15.5 Operating System Issues | 操作系统的职责 | 9–12 | ★★★★★ |
| 15.6 Summary | 总结 | 13 | ★★★ |
| Homework | 地址转换模拟实验 | 15 | ★★★★★ |

## 二、每个部分详细讲解

### 15.1 Assumptions（基本假设）

为了简化内存虚拟化，教材暂时假设：

- 每个进程的地址空间在物理内存中连续存放。
- 每个进程的地址空间小于物理内存。
- 所有进程的地址空间大小相同。

这些假设在现代操作系统中并不完全成立，但可以帮助理解最基础的地址转换机制。

### 15.2 An Example（地址转换实例）

假设有如下 C 代码：

```c
void func() {
    int x = 3000;
    x = x + 3;
}
```

对应的示例汇编：

```asm
128: movl 0x0(%ebx), %eax
132: addl $0x03, %eax
135: movl %eax, 0x0(%ebx)
```

| 指令 | 作用 |
|--------|--------|
| `movl` | 从内存读取 x 到 EAX |
| `addl` | 将 EAX 中的数值加 3 |
| `movl` | 将结果写回内存 |

假设变量 `x` 的虚拟地址为 15 KB，进程被加载到物理内存的 32 KB 处。

进程认为自己的地址从 0 KB 开始，但实际被放置在物理内存的 32 KB 处。

因此：

- 虚拟地址：15 KB
- 基址：32 KB
- 物理地址：47 KB

取指和读写数据都需要地址转换。假设 %ebx 保存 x 的虚拟地址 15360，Base = 32768。只看上面三条指令，忽略缓存。

| 操作 | VA（字节） | PA（字节） |
| --- | --- | --- |
| 取第一条 movl | 128 | 32896 |
| 读取 x | 15360 | 48128 |
| 取 addl | 132 | 32900 |
| 取第二条 movl | 135 | 32903 |
| 写回 x = 3003 | 15360 | 48128 |

寄存器加法本身不用访问数据内存，所以三条指令产生三次取指和两次数据访问。

### 15.3 Dynamic Relocation（动态重定位）

这是本章最重要的部分。

CPU 中设置两个特殊寄存器：

| 寄存器 | 中文 | 功能 |
|--------|--------|--------|
| Base Register | 基址寄存器 | 记录进程在物理内存中的起始位置 |
| Bounds Register | 界限寄存器 | 在本章模型中记录进程地址空间的大小 |

地址转换公式：

$$
PA=VA+Base
$$

其中：

- PA：Physical Address
- VA：Virtual Address
- Base：基址寄存器中的值

但是转换前必须检查：

$$
0\leq VA<Bounds
$$

如果不满足条件，CPU 就会触发异常。

[交互实验：Base 和 Bounds](simulator.html)　固定 Base = 32 KB、Bounds = 16 KB，依次尝试 VA = 15 KB 和 16 KB。后者恰好等于上界，必须拒绝。这里的 Bounds 表示长度，合法物理区间为 [32 KB, 48 KB)。

对应的伪代码（假设 VA 是无符号数，访问 1 字节）：

```c
if (VirtualAddress >= Bounds) {
    RaiseException(PROTECTION_FAULT);
} else {
    PhysicalAddress = VirtualAddress + Base;
    Register = AccessMemory(PhysicalAddress);
}
```

这部分操作通常由硬件完成，而不是操作系统每次执行一段 C 代码。

### 什么是 MMU？

MMU（Memory Management Unit，内存管理单元）是 CPU 中负责内存地址转换和访问保护的硬件单元。

![MMU 的地址转换与保护检查](images/mmu.svg)

现代 MMU 还涉及你前面学习的 Paging、TLB 和 Page Table Walk。

### 15.4 Hardware Support（硬件支持）

要实现动态重定位，硬件需要提供以下功能：

| 硬件支持 | 作用 |
|--------|--------|
| User Mode | 限制用户程序权限 |
| Kernel Mode | 允许操作系统执行特权操作 |
| Base Register | 地址转换 |
| Bounds Register | 内存访问范围检查 |
| Privileged Instructions | 修改特殊寄存器 |
| Exception Mechanism | 处理非法内存访问 |
| Trap Table | 确定异常处理程序的位置 |

为什么不能让用户程序直接修改 Base Register？

因为如果用户程序能够任意修改基址，它就可能访问其他进程甚至操作系统的内存。

因此，修改这些寄存器必须是特权操作。

### 15.5 Operating System Issues（操作系统的职责）

硬件负责转换，操作系统负责管理。

主要涉及以下四种情况。

**1\. Process Creation（进程创建）**

操作系统从 Free List 中找到一块可用的物理内存，为新进程分配空间，并记录其 Base 和 Bounds。

**2\. Process Termination（进程终止）**

进程退出后，操作系统回收物理内存，将其重新加入 Free List。

**3\. Context Switch（上下文切换）**

假设有两个进程：

| Process | Base | Bounds |
|--------|--------|--------|
| A | 16 KB | 16 KB |
| B | 48 KB | 16 KB |

[模拟上下文切换](simulator.html)。固定 VA = 2 KB，进程 A 访问 16 + 2 = 18 KB，进程 B 访问 48 + 2 = 50 KB。相同的虚拟地址通过不同的基址指向不同物理位置。

当 CPU 从进程 A 切换到进程 B 时，操作系统需要保存 A 的 Base 和 Bounds，并恢复 B 的 Base 和 Bounds。

这些信息可以保存在 PCB（Process Control Block）中。

**4\. Exception Handling（异常处理）**

如果进程访问超出 Bounds 的地址，硬件触发异常，进入 Kernel Mode，由操作系统处理。对于非法内存访问，操作系统通常会终止该进程。

### 15.6 Summary（总结）

硬件在每次访问时完成检查和加法。操作系统在进程创建、切换和退出时维护映射，在访问越界时接管控制权。

## 三、Base and Bounds 的缺点

虽然这种方法非常简单，但是存在明显的空间浪费。

![堆栈之间的内部碎片](images/fragmentation.svg)

Heap 和 Stack 之间虽然存在大量未使用空间，但是整个连续地址空间已经占用了物理内存。

这就是 **Internal Fragmentation（内部碎片）**。

为了进一步解决这个问题，后续引入了 Segmentation 和 Paging。

## 四、Homework（实验）

[官方实验目录](https://github.com/remzi-arpacidusseau/ostep-homework/tree/master/vm-mechanism) · [C 模拟程序](relocation.c)

在 WSL Ubuntu 中运行：

```bash
cd ~/projects/operating-systems/ostep-homework/vm-mechanism
ls -l
```

查看模拟器参数：

```bash
python3 relocation.py -h
```

### 实验 1：基本地址转换

```bash
python3 relocation.py -s 0
```

自行判断每一个虚拟地址是否合法，并计算对应的物理地址。

查看答案：

```bash
python3 relocation.py -s 0 -c
```

**WSL 实测**　种子 0 给出 Base = 12418、Limit = 472。VA 430、265、414 分别映射到 12848、12683、12832。VA 523 和 802 都越界。

### 实验 2：指定 Base 和 Bounds

```bash
python3 relocation.py -a 16k -p 64k -b 32768 -l 16384 -c
```

| 参数 | 含义 |
|--------|--------|
| `-b` | Base Register |
| `-l` | Bounds / Limit Register |
| `-s` | 随机种子 |
| `-a` | 虚拟地址空间大小 |
| `-p` | 物理内存大小 |
| `-n` | 生成的虚拟地址数量 |
| `-c` | 显示计算结果 |

模拟器的默认物理内存只有 16 KB，放不下从 32 KB 开始的进程。显式指定 64 KB 后，首个 VA 13835 映射到 46603。

### 实验 3：使用 C 实现地址转换

```c
#include <stdio.h>

int main(void) {
    unsigned int base = 32768;
    unsigned int bounds = 16384;
    unsigned int va;

    printf("Enter virtual address: ");

    if (scanf("%u", &va) != 1)
        return 1;

    if (va >= bounds) {
        printf("Protection Fault!\n");
    } else {
        unsigned int pa = base + va;
        printf("Physical Address: %u\n", pa);
    }

    return 0;
}
```

编译运行：

```bash
gcc -Wall -Wextra relocation.c -o relocation
./relocation
```

输入：

```text
Enter virtual address: 15360
Physical Address: 48128
```

再次运行，输入非法地址：

```text
Enter virtual address: 20000
Protection Fault!
```

**WSL 边界测试**　15360 → 48128，16383 → 49151。16384 和 20000 均输出 `Protection Fault!`。

注意，这个 C 程序只是我补充的教学模拟，并不是真正修改 CPU 的 MMU 寄存器。

## 五、与之前章节的关系

按照你目前学习过的内存虚拟化知识，可以将这些机制串联起来：

- **Base and Bounds**　整个地址空间使用一组基址和界限

- **Segmentation**　Code、Heap、Stack 分别使用基址和界限

- **Paging**　固定大小的 Page 和 Frame，通过页表映射

- **TLB**　减少地址转换的时间开销

- **Multi-level Page Table**　减少页表的空间开销

- **Swapping**　突破物理内存容量的限制

本章实际上是整个 Memory Virtualization 的基础。你已经学过的 Segmentation、Paging、TLB 都是在这个基本思想之上发展出来的。

最重要的是理解：**用户程序使用虚拟地址，MMU 负责地址转换，操作系统负责管理映射关系和访问权限。**
