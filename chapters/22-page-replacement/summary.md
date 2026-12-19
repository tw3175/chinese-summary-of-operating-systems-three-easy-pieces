# OSTEP Chapter 22 — Beyond Physical Memory: Policies

**超越物理内存：页面置换策略**

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-beyondphys-policy.pdf) · [第 21 章](../21-beyond-physical-memory/summary.md) · [离线交互实验](simulator.html) · [WSL 实测](lab.md)

上一章介绍的是 **Mechanisms（机制）**，即操作系统如何通过 Swap Space、Page Fault 等机制，让进程使用超过物理内存容量的虚拟内存。

这一章介绍的是 **Policies（策略）**，即当物理内存不足时，操作系统应该选择哪个 Page 进行驱逐（Eviction）。

核心问题是：

**How to minimize the number of page faults?（如何尽可能减少缺页次数？）**

这一章与之前学习的 CPU Scheduling 类似：CPU Scheduling 决定哪个进程获得 CPU，而 Page Replacement Policy 决定哪些页面可以继续留在物理内存中。

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| 22.1 Cache Management | 缓存管理与 AMAT | 1–2 | ★★★★★ |
| 22.2 The Optimal Replacement Policy | 最优置换算法 OPT | 2–4 | ★★★★★ |
| 22.3 A Simple Policy: FIFO | 先进先出算法 | 4–5 | ★★★★★ |
| 22.4 Another Simple Policy: Random | 随机置换算法 | 6 | ★★★ |
| 22.5 Using History: LRU | LRU、LFU 与局部性 | 7–8 | ★★★★★ |
| 22.6 Workload Examples | 不同负载下的算法表现 | 8–11 | ★★★★ |
| 22.7 Implementing Historical Algorithms | 基于历史的算法实现 | 11 | ★★★★ |
| 22.8 Approximating LRU | Clock Algorithm | 12 | ★★★★★ |
| 22.9 Considering Dirty Pages | 脏页处理 | 13 | ★★★★★ |
| 22.10 Other VM Policies | 其他虚拟内存策略 | 13–14 | ★★★★ |
| 22.11 Thrashing | 内存抖动 | 14 | ★★★★★ |
| 22.12 Summary | 总结 | 14–15 | ★★★ |
| Homework | 页面置换模拟实验 | 末尾 | ★★★★★ |

## 二、每个部分讲了什么

### 22.1 Cache Management（缓存管理）

从虚拟内存的角度来看，物理内存实际上可以被视为一层缓存。

访问页面时存在两种情况：

| 情况 | 含义 |
|--------|--------|
| Hit | 页面已经在物理内存中 |
| Miss | 页面不在物理内存中，需要进行缺页处理 |

教材引入了 AMAT（Average Memory Access Time，平均内存访问时间）。

$$
AMAT=T_M+P_{Miss}\times T_D
$$

其中：

- $T_M$：访问物理内存的时间。
- $T_D$：从磁盘读取页面的额外时间。
- $P_{Miss}$：页面未命中的概率。

假设内存访问需要 100 ns，磁盘访问需要 10 ms。

[AMAT 计算器](simulator.html)使用教材中的简化延迟模型，假设每次 Miss 都需要磁盘读取。

即使缺页率只有 0.1%，平均访问时间也会达到 10.1 μs，是纯内存访问的 101 倍。

这也是为什么操作系统必须尽可能减少需要磁盘 I/O 的 Page Fault。

### 22.2 The Optimal Replacement Policy（OPT）

OPT，也称为 Belady's Optimal Algorithm，是理论上的最优页面置换算法。

它的思想是：**淘汰未来最晚才会被访问的页面。**

例如，物理内存只能存储三个页面：

```text
当前内存：0  1  2

未来访问：3  0  3  1  2  1
```

现在需要访问 Page 3，但内存已经满了。

| 当前页面 | 未来第几次访问 |
|--------|--------|
| Page 0 | 第 2 次 |
| Page 1 | 第 4 次 |
| Page 2 | 第 5 次 |

因此淘汰 Page 2。

`[0, 1, 2] → 淘汰 2 → [0, 1, 3]`

OPT 的问题是操作系统无法提前知道程序未来的所有内存访问行为。

因此 OPT 主要用于衡量其他算法与理论最优结果之间的差距。

### 22.3 FIFO（First In, First Out）

先进先出算法。

哪个页面最早进入物理内存，就优先淘汰哪个页面。

```text
Oldest                 Newest
  ↓                       ↓
[Page 0] [Page 1] [Page 2]
```

访问 Page 3 后：

```text
[Page 1] [Page 2] [Page 3]
```

可以直接使用 Queue 实现。

FIFO 的缺点是它不关心页面是否正在被频繁使用。即使 Page 0 刚刚被访问过，只要它最早进入内存，仍然会被淘汰。

#### Belady's Anomaly（Belady 异常）

通常我们认为增加物理内存会减少 Page Fault，但 FIFO 不一定满足这一规律。

例如访问序列：

```text
1 2 3 4 1 2 5 1 2 3 4 5
```

物理页框从 3 个增加到 4 个，缺页次数反而从 9 次增加到了 10 次。

LRU 和 OPT 具有 Stack Property，不会出现这种异常。

### 22.4 Random（随机置换）

随机选择一个页面进行淘汰。

例如：

```c
int victim = rand() % num_frames;
```

优点是实现简单、维护成本低，缺点是没有利用页面访问历史，性能存在随机性。

它与之前学习的 Lottery Scheduling 有一点相似：都利用了随机数，但两者解决的问题完全不同。

### 22.5 Using History: LRU

LRU（Least Recently Used，最近最少使用）是本章最重要的算法之一。

**淘汰距离上一次访问时间最久的页面。**

例如：

```text
访问顺序：0 1 2 0 1
```

此时三个页面的最近访问顺序为：

```text
Least Recent          Most Recent
     ↓                     ↓
 [Page 2] [Page 0] [Page 1]
```

当访问 Page 3 时，LRU 淘汰 Page 2，而 FIFO 淘汰 Page 0。

LRU 的依据是 Locality（局部性原理）。

| 局部性 | 含义 | 例子 |
|--------|--------|--------|
| Temporal Locality | 最近访问过的数据可能再次被访问 | 循环变量 |
| Spatial Locality | 相邻地址的数据可能很快被访问 | 遍历数组 |

例如：

```c
for (int i = 0; i < 1000; i++) {
    sum += arr[i];
}
```

`sum` 被反复访问，体现时间局部性；`arr[i]` 被连续访问，体现空间局部性。

其他基于历史的算法：

| 算法 | 淘汰对象 |
|--------|--------|
| LRU | 最久没有访问的页面 |
| LFU | 访问次数最少的页面 |
| MRU | 最近访问的页面 |
| MFU | 访问次数最多的页面 |

注意，LRU 考虑的是**最近访问时间**，而 LFU 考虑的是**累计访问次数**。

## 三、页面置换算法交互模拟

下面使用教材中的访问序列进行实验。你可以切换算法、改变物理页框数量，并逐步观察每次页面置换。

[下载模拟器](simulator.html)，用浏览器打开。默认序列为 `0 1 2 0 1 3 0 3 1 2 1`，初始页框为空。

| 3 个页框 | 第 6 次访问 3 时淘汰 | 最终命中 | 最终缺页 |
| --- | --- | --- | --- |
| FIFO | 0 | 4 | 7 |
| LRU | 2 | 6 | 5 |
| OPT | 2 | 6 | 5 |

先停在第 5 步。FIFO 仍记得 0 最先进入，LRU 则根据最近两次命中把 0、1 移到队尾。下一步就会出现不同的淘汰结果。再切换到 Belady 序列，比较 3 个和 4 个页框。

## 四、后半部分：实际操作系统如何实现

### 22.6 Workload Examples（工作负载）

不同的内存访问模式会导致不同的算法表现。

| Workload | 特征 | 算法表现 |
|--------|--------|--------|
| No Locality | 完全随机访问 | FIFO、LRU、Random 接近 |
| 80-20 Workload | 少量页面承担大部分访问 | LRU 通常更好 |
| Looping Sequential | 循环顺序访问 | LRU、FIFO 可能表现极差 |

例如，只有三个物理页框，但是不断循环访问四个页面：

```text
0 1 2 3 0 1 2 3 0 1 2 3 ...
```

使用 LRU：

```text
访问 0：[0]
访问 1：[0 1]
访问 2：[0 1 2]
访问 3：[1 2 3]
访问 0：[2 3 0]
访问 1：[3 0 1]
访问 2：[0 1 2]
```

每次访问都是 Miss，命中率为 0%。

这说明 LRU 并不是在所有情况下都优于 Random。

### 22.7 Implementing Historical Algorithms

如何实现 LRU？

如果是 LeetCode 146 — LRU Cache，你可以使用：

```cpp
unordered_map<int, Node*> map;
```

再配合 Doubly Linked List，实现 $O(1)$ 的查询和更新。

但是操作系统中的 LRU 更复杂。

CPU 执行每一条涉及内存的指令时，都可能需要更新页面的访问记录。如果每次都让操作系统介入，开销将非常大。

另一种方法是让硬件记录时间戳，但是寻找最早的时间戳也存在开销。

假设：

$$
RAM=4GB,\quad PageSize=4KB
$$

$$
N=\frac{2^{32}}{2^{12}}=2^{20}
$$

也就是 1,048,576 个物理页框。

因此，操作系统通常不追求完全精确的 LRU，而是使用 Approximate LRU。

### 22.8 Approximating LRU（近似 LRU）

#### Reference Bit（访问位）

硬件可以在页面被访问时设置 Reference Bit，也称为 Accessed Bit 或 Use Bit。

| Reference Bit | 含义 |
|--------|--------|
| 0 | 自上次清零以来没有记录到访问 |
| 1 | 自上次清零以来被访问过 |

硬件负责将其设置为 1，操作系统负责清零。

#### Clock Algorithm（时钟算法）

将物理页框组织成一个环形结构，用一个指针依次扫描。

[单步扫描 Clock](simulator.html)。假设 A、B、C、D 的访问位依次为 1、1、0、1，指针从 A 开始。先把 A、B 的访问位清零，遇到 C 的 0 时选中 C，下一次从 D 开始。

Clock Algorithm 也叫 Second Chance Algorithm。

其核心逻辑可以用以下伪代码表示：

```c
while (frames[hand].reference == 1) {
    frames[hand].reference = 0;
    hand = (hand + 1) % num_frames;
}

victim = hand;
hand = (hand + 1) % num_frames;
```

这样就不需要维护每个页面的精确访问时间。

### 22.9 Considering Dirty Pages（考虑脏页）

之前学习 Page Table Entry 时，已经接触过 Dirty Bit。

Dirty Bit 表示页面内容是否被修改过。

| 页面状态 | 淘汰时的处理 |
|--------|--------|
| Clean Page | 如果存在有效后备副本，可以直接丢弃 |
| Dirty Page | 通常需要先保存修改后的内容 |

因此，改进后的 Clock Algorithm 可以同时考虑 Reference Bit 和 Dirty Bit。

| Reference Bit | Dirty Bit | 淘汰优先级 |
|--------|--------|--------|
| 0 | 0 | 最高 |
| 0 | 1 | 较高 |
| 1 | 0 | 较低 |
| 1 | 1 | 最低 |

这是典型的 Enhanced Second Chance 策略。

现在可以将之前学习的几个 Page Table Entry 字段联系起来：

| Bit | 功能 |
|--------|--------|
| Valid Bit | 映射是否有效 |
| Present Bit | 页面是否驻留在物理内存 |
| Protection Bits | 访问权限 |
| Reference Bit | 页面是否被访问 |
| Dirty Bit | 页面是否被修改 |

具体字段名称和语义取决于硬件架构。

### 22.10 Other VM Policies（其他虚拟内存策略）

除了选择淘汰哪个页面，还需要决定什么时候加载页面，以及如何写回页面。

**Demand Paging（请求分页）**

只有真正访问页面时，才按需建立或加载页面。

**Prefetching（预取）**

提前加载预计即将访问的页面，例如访问 Page 5 时，提前读取 Page 6。

**Clustering（聚集写入）**

将多个待写回的页面合并处理，减少零散 I/O 带来的开销。

### 22.11 Thrashing（内存抖动）

假设系统只有 8 GB 物理内存，但三个进程正在频繁访问的数据分别需要 4 GB、3 GB 和 3 GB。

若三个工作集互不共享，则 4 + 3 + 3 = 10 GB，超过物理容量 2 GB。

![内存抖动与频繁换页](images/thrashing.svg)

页面不断被换出又换入，系统大量时间消耗在分页 I/O 上。

这种现象称为 Thrashing。

相关概念：

- Working Set：进程当前活跃使用的页面集合。
- Admission Control：限制同时运行的进程数量。
- OOM Killer：Linux 在无法满足内存分配等内存耗尽情形下，可能终止进程以释放内存。

需要注意，发生 Thrashing 不代表一定会触发 OOM Killer。

### 22.12 Summary

本章最后还介绍了 Scan Resistance（抗扫描污染能力），以及 ARC（Adaptive Replacement Cache）等改进方向。

实际系统需要在命中率、维护成本、I/O 成本之间进行权衡，而不是单纯追求理论上的最优算法。

## 五、Homework（实验）

[官方实验目录](https://github.com/remzi-arpacidusseau/ostep-homework/tree/master/vm-beyondphys-policy) · [五组实测及解读](lab.md) · [复现脚本](experiments.py)

进入你的 WSL 实验目录：

```bash
cd ~/projects/operating-systems/ostep-homework/vm-beyondphys-policy

ls -l

python3 paging-policy.py -h
```

### Question 1：比较 FIFO、LRU、OPT

题目要求使用三个随机种子生成访问序列，并比较不同算法。

```bash
python3 paging-policy.py -s 0 -n 10 -p FIFO -c
python3 paging-policy.py -s 0 -n 10 -p LRU -c
python3 paging-policy.py -s 0 -n 10 -p OPT -c
```

批量完成九组实验：

```bash
for seed in 0 1 2; do
    for policy in FIFO LRU OPT; do
        python3 paging-policy.py \
            -s $seed -n 10 -p $policy -c
    done
done
```

观察 Hits、Misses 和 Hit Rate。

### Question 2：构造最坏情况

题目要求为容量为 5 的缓存构造 FIFO、LRU、MRU 的最坏访问序列。

对于 FIFO 和 LRU，可以使用六个页面的循环访问。

```bash
python3 paging-policy.py \
    -a 0,1,2,3,4,5,0,1,2,3,4,5 \
    -C 5 -p LRU -c
```

然后将缓存大小改为 6：

```bash
python3 paging-policy.py \
    -a 0,1,2,3,4,5,0,1,2,3,4,5 \
    -C 6 -p LRU -c
```

预期结果：

| Cache Size | Hits | Misses | Hit Rate |
|--------|--------|--------|--------|
| 5 | 0 | 12 | 0% |
| 6 | 6 | 6 | 50% |

MRU 的最坏情况可以使用以下序列：

```text
0 1 2 3 4 5 4 5 4 5 4 5
```

### Question 3：生成随机访问序列

```python
import random

random.seed(0)

pages = [random.randrange(100) for _ in range(10000)]

with open("random.txt", "w") as f:
    for p in pages:
        f.write(f"{p}\n")
```

运行：

```bash
python3 paging-policy.py -f random.txt -C 20 -p LRU -c
```

将 `LRU` 分别替换成 `FIFO`、`RAND` 和 `OPT` 进行比较。

### Question 4：生成具有局部性的访问序列

构造 80-20 Workload。

```python
import random

random.seed(0)

with open("locality.txt", "w") as f:
    for _ in range(10000):
        if random.random() < 0.8:
            p = random.randrange(0, 20)
        else:
            p = random.randrange(20, 100)

        f.write(f"{p}\n")
```

比较：

```bash
for policy in FIFO LRU RAND CLOCK OPT; do
    python3 paging-policy.py \
        -f locality.txt -C 20 -p $policy -c
done
```

再比较不同 Clock Bits 数量：

```bash
python3 paging-policy.py \
    -f locality.txt -C 20 -p CLOCK -b 1 -c

python3 paging-policy.py \
    -f locality.txt -C 20 -p CLOCK -b 2 -c
```

### Question 5：分析真实程序的内存访问

如果尚未安装 Valgrind：

```bash
sudo apt install valgrind
```

获取真实程序的内存访问记录：

```bash
valgrind --tool=lackey --trace-mem=yes ls
```

假设页面大小为 4 KB，需要将 Virtual Address 转换为 VPN：

```c
vpn = virtual_address >> 12;
```

然后将生成的 VPN 序列输入模拟器，改变 Cache Size，绘制缓存大小与命中率之间的关系。

[实测记录](lab.md)采用临时目录中的 `/bin/ls`，仅统计前 30,000 条数据访问记录，忽略取指。

## 六、与之前学习内容的关系

## 七、这一章需要掌握到什么程度？

结合你的 COMS 4118 Operating Systems 和未来 HFT Quant Developer 的学习目标，我建议完整学习本章。

| 知识点 | 掌握要求 |
|--------|--------|
| AMAT | 能够计算 |
| OPT | 能够手动模拟 |
| FIFO | 能够手动模拟 |
| Belady's Anomaly | 理解产生原因 |
| LRU | 能够独立编程实现 |
| LFU | 理解与 LRU 的区别 |
| Temporal / Spatial Locality | 熟练掌握 |
| Clock Algorithm | 能够手动模拟及编程实现 |
| Reference / Dirty Bit | 熟练掌握 |
| Demand Paging | 熟练掌握 |
| Thrashing | 理解产生原因 |
| Working Set | 理解基本概念 |

尤其是 **LRU、Clock Algorithm、Locality、Page Fault**，不仅是操作系统知识，也是理解数据库、CPU Cache、高性能计算和低延迟交易系统的重要基础。

建议学习时间：2–3 小时，包括前四道实验。第五道 Valgrind 实验可以之后单独完成。
