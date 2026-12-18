# OSTEP Chapter 14 — Homework (Code)

[返回正文](summary.md) · [Vector 实验](vector.html)

源码：[null.c](null.c) · [leak.c](leak.c) · [overflow.c](overflow.c) · [uaf.c](uaf.c) · [invalid_free.c](invalid_free.c) · [vector.c](vector.c) · [bench.c](bench.c)

这一章共有9道作业题。我按照以下顺序逐题讲解：

**英文题意 → 中文解释 → 学习目标 → 实验代码 → Linux 操作命令 → 预期结果。**

英文部分采用忠实转述，完整逐字原文可以对照[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-api.pdf)。

## 一、Homework 概述

教材要求你主动编写存在内存错误的 C 程序，然后使用两种工具发现这些错误：

| 工具 | 全称或类型 | 作用 |
|--------|--------|--------|
| GDB | GNU Debugger | 调试程序、定位错误 |
| Valgrind | Dynamic Analysis Tool | 检测内存错误 |
| Memcheck | Valgrind 的工具之一 | 检测非法内存访问和内存泄漏 |

本章不是让你实现操作系统的内存管理机制，而是让你掌握 C 语言内存管理及其调试方法。

### 实验环境准备

在你的 WSL Ubuntu 终端执行：

```bash
sudo apt update
sudo apt install gdb valgrind
```

用 `pwd` 和 `ls` 确认终端与编辑器打开了同一目录。若沿用原 WSL 工作目录，可执行下面的命令。也可直接进入仓库的 `chapters/14-memory-api` 目录。

```bash
cd /mnt/c/Users/wtupw/Desktop/Codeforces
```

---

## Q1. NULL Pointer（空指针）

**英文题意（转述）**

Create `null.c`, initialize an integer pointer to NULL, dereference it, compile the program, and observe its behavior.

### 1\. 要做什么？

编写一个名为 `null.c` 的程序，声明一个指向整数的指针，将其设置为 NULL，然后尝试解引用这个指针。

观察程序运行时会发生什么。

### 2\. 要学什么？

- NULL Pointer（空指针）
- Dereference（解引用）
- Segmentation Fault（段错误）
- SIGSEGV（非法内存访问相关信号）

### 3\. 怎么做？

创建 `null.c`：

```c
#include <stdio.h>

int main() {
    int *p = NULL;
    printf("%d\n", *p);
    return 0;
}
```

这就是你刚才截图中编写的代码。

编译：

```bash
gcc null.c -o null
```

运行：

```bash
./null
```

### 4\. 预期结果

```text
Segmentation fault (core dumped)
```

![内存示意图 6](images/fig-6.svg)

在典型 Linux 环境中，NULL 对应的零地址没有有效的用户态内存映射，因此尝试读取该地址通常会导致段错误。

**核心结论：程序能够成功编译，不代表程序能够正确运行。**

---

## Q2. GDB（程序调试器）

**英文题意（转述）**

Recompile with debugging symbols and execute the program inside GDB to examine the failure.

### 1\. 要做什么？

重新编译 Q1 的程序，这一次添加 `-g` 参数，然后使用 GDB 运行程序，观察 GDB 提供了哪些信息。

### 2\. 要学什么？

- Debugger（调试器）
- Debugging Symbols（调试符号）
- 如何定位程序崩溃的位置
- 如何查看变量的值

### 3\. 怎么做？

不需要修改 Q1 的代码。

重新编译：

```bash
gcc -g null.c -o null
```

这里的 `-g` 表示在可执行文件中加入调试信息。

启动 GDB：

```bash
gdb ./null
```

进入 GDB 后输入：

```text
(gdb) run
```

注意，`(gdb)` 是提示符，你只需要输入 `run`。

### 4\. 预期结果

```text
Program received signal SIGSEGV, Segmentation fault.

main () at null.c:5
5    printf("%d\n", *p);
```

GDB 不仅告诉你程序崩溃了，还告诉你具体是哪一个文件、哪一个函数、哪一行代码导致了崩溃。

继续输入：

```text
(gdb) print p
```

预期输出：

```text
$1 = (int *) 0x0
```

说明指针 `p` 的值为 NULL。

还可以输入：

```text
(gdb) backtrace
```

查看函数调用栈。

最后：

```text
(gdb) quit
```

### GDB 常用命令

| 命令 | 功能 |
|--------|--------|
| `run` | 运行程序 |
| `break main` | 在 main 函数设置断点 |
| `next` | 执行下一行，不进入被调用函数 |
| `step` | 单步执行，可以进入被调用函数 |
| `continue` | 继续运行 |
| `print p` | 查看变量 p |
| `backtrace` | 查看函数调用栈 |
| `list` | 查看源代码 |
| `quit` | 退出 GDB |

---

### 实测答疑 · 0x0000555555555161 是谁的地址？

~~~text
(gdb) print p
$1 = (int *) 0x0
(gdb) backtrace
#0  0x0000555555555161 in main () at test.c:4
~~~

| 命令 | 看什么 |
| --- | --- |
| `print p` | 指针保存的值，这里是 NULL |
| `print &p` | 指针变量自身的地址，可能因优化而不可见 |
| `print *p` | 目标对象的值，此处无法从空地址读取 |
| `p/x $pc` | 当前选中栈帧的程序计数器。停在第 0 帧时对应出错指令地址 |
| `x/i $pc` | 该地址的机器指令 |
| `bt` | 整条调用栈。这里只显示 main，#0 是当前帧 |

`print pc` 查找程序里的符号 pc。引用寄存器时要写美元符号。上面的 0x...5161 位于代码中，不能据此推出 p 变量的位置。

## Q3. Valgrind（内存错误检测）

**英文题意（转述）**

Analyze the same program with Valgrind's Memcheck tool and interpret its diagnostic output.

### 1\. 要做什么？

使用 Valgrind 检查 Q1 中的程序，并尝试理解 Valgrind 的输出。

### 2\. 要学什么？

- 动态内存错误检测
- Invalid Read（非法读取）
- Valgrind 与 GDB 的区别
- 如何阅读内存错误报告

### 3\. 怎么做？

继续使用 Q1 的代码。

```bash
gcc -g null.c -o null
```

运行教材指定的命令：

```bash
valgrind --leak-check=yes ./null
```

其中：

| 参数 | 含义 |
|--------|--------|
| `valgrind` | 启动 Valgrind |
| `--leak-check=yes` | 启用详细的内存泄漏检查 |
| `./null` | 被检测的程序 |

### 4\. 预期结果

```text
Invalid read of size 4
    at main (null.c:5)

Address 0x0 is not stack'd, malloc'd
or (recently) free'd

Process terminating with default action
of signal 11 (SIGSEGV)
```

逐句解释：

| 输出 | 含义 |
|--------|--------|
| `Invalid read of size 4` | 尝试非法读取4字节 |
| `at main (null.c:5)` | 错误发生在 main 函数第5行 |
| `Address 0x0` | 被访问的地址是零地址 |
| `SIGSEGV` | 程序因非法内存访问而终止 |

为什么是4字节？

因为你的代码中 `p` 是 `int *`，在你的 Linux 环境中，一个 `int` 通常占4字节。

---

## Q4. Memory Leak（内存泄漏）

**英文题意（转述）**

Allocate memory without releasing it, observe normal execution, and compare the diagnostic capabilities of GDB and Valgrind.

### 1\. 要做什么？

使用 `malloc()` 分配内存，但是在程序退出之前不调用 `free()`。

分别使用普通运行、GDB 和 Valgrind，观察它们能否发现问题。

### 2\. 要学什么？

- Memory Leak（内存泄漏）
- `malloc()` 与 `free()` 的配对关系
- 进程退出时操作系统的内存回收
- 普通调试器与内存检测工具的区别

### 3\. 怎么做？

创建 `leak.c`：

```c
#include <stdio.h>
#include <stdlib.h>

int main() {
    int *p = malloc(100 * sizeof(int));

    if (p == NULL)
        return 1;

    p[0] = 10;
    printf("%d\n", p[0]);

    return 0;
}
```

注意，这里故意没有调用 `free(p)`。

普通运行：

```bash
gcc -g leak.c -o leak
./leak
```

输出：

```text
10
```

程序看起来完全正常。

使用 GDB：

```bash
gdb ./leak
```

```text
(gdb) run
(gdb) quit
```

GDB 通常只会显示程序正常退出，不会自动报告内存泄漏。

使用 Valgrind：

```bash
valgrind --leak-check=yes ./leak
```

### 4\. 预期结果

```text
HEAP SUMMARY:
    in use at exit: 400 bytes in 1 blocks

LEAK SUMMARY:
    definitely lost: 400 bytes in 1 blocks
```

![内存示意图 7](images/fig-7.svg)

进程内部丢失对动态内存的引用，但该内存尚未被 free。

修复方法是在 `return 0;` 之前添加：

```c
free(p);
```

然后重新编译并使用 Valgrind 检查。

预期：

```text
All heap blocks were freed -- no leaks are possible
```

需要注意，进程退出后，操作系统仍然会回收该进程的内存。这里检测的是程序内部没有正确释放动态内存的问题。

---

## Q5. Buffer Overflow（缓冲区溢出）

**英文题意（转述）**

Allocate 100 integers dynamically, assign zero to `data[100]`, and determine whether execution and Valgrind reveal an error.

### 1\. 要做什么？

使用 `malloc()` 创建一个包含100个整数的数组 `data`，然后执行：

```c
data[100] = 0;
```

观察程序是否正常运行，以及 Valgrind 是否能够发现错误。

### 2\. 要学什么？

- Buffer Overflow（缓冲区溢出）
- Out-of-Bounds Access（越界访问）
- Undefined Behavior（未定义行为）
- C 语言不自动检查数组边界

### 3\. 怎么做？

创建 `overflow.c`：

```c
#include <stdlib.h>

int main() {
    int *data = malloc(100 * sizeof(int));

    if (data == NULL)
        return 1;

    data[100] = 0;

    free(data);

    return 0;
}
```

编译并运行：

```bash
gcc -g overflow.c -o overflow
./overflow
```

程序可能正常退出，也可能报错。

然后执行：

```bash
valgrind --leak-check=yes ./overflow
```

### 4\. 预期结果

```text
Invalid write of size 4

Address ... is 0 bytes after a block
of size 400 alloc'd
```

合法的数组下标是0至99。

`data[100]` 等价于：

```c
*(data + 100)
```

假设 `int` 占4字节，那么访问的位置就是起始地址之后400字节处，已经超出申请范围。

**即使程序没有崩溃，它依然是错误的程序。**

---

## Q6. Use After Free（释放后访问）

**英文题意（转述）**

Allocate an integer array, release it, and then read an element. Examine the behavior with and without Valgrind.

### 1\. 要做什么？

创建一个动态数组，调用 `free()` 释放它，然后尝试输出数组中的某个元素。

### 2\. 要学什么？

- Dangling Pointer（悬空指针）
- Use After Free（释放后访问）
- 内存生命周期
- `free()` 不会自动清空指针变量

### 3\. 怎么做？

创建 `uaf.c`：

```c
#include <stdio.h>
#include <stdlib.h>

int main() {
    int *data = malloc(100 * sizeof(int));

    if (data == NULL)
        return 1;

    data[0] = 123;

    free(data);

    printf("%d\n", data[0]);

    return 0;
}
```

运行：

```bash
gcc -g uaf.c -o uaf
./uaf
```

可能输出123，也可能输出其他数字，甚至崩溃。

使用 Valgrind：

```bash
valgrind --leak-check=yes ./uaf
```

### 4\. 预期结果

```text
Invalid read of size 4

Address ... is 0 bytes inside a block
of size 400 free'd
```

![内存示意图 8](images/fig-8.svg)

`free(data)` 释放的是动态分配的内存，而不是 `data` 这个指针变量本身。

正确的编程习惯是：

```c
free(data);
data = NULL;
```

但之后仍然不能解引用 `data`。

---

## Q7. Invalid Free（非法释放）

**英文题意（转述）**

Pass an interior array pointer to `free()` and investigate whether diagnostic tools are necessary to detect the mistake.

### 1\. 要做什么？

分配一个数组，但不把 `malloc()` 返回的起始地址传给 `free()`，而是传入数组中间的地址。

### 2\. 要学什么？

- Invalid Free（非法释放）
- 指针运算
- 内存分配器对内存块的管理
- `free()` 的参数要求

### 3\. 怎么做？

创建 `invalid_free.c`：

```c
#include <stdlib.h>

int main() {
    int *data = malloc(100 * sizeof(int));

    if (data == NULL)
        return 1;

    free(data + 50);

    return 0;
}
```

编译运行：

```bash
gcc -g invalid_free.c -o invalid_free
./invalid_free
```

### 4\. 预期结果

GCC 可能在编译时给出警告，运行时也可能出现：

```text
free(): invalid pointer
Aborted (core dumped)
```

使用 Valgrind：

```bash
valgrind --leak-check=yes ./invalid_free
```

可能看到：

```text
Invalid free() / delete / delete[] / realloc()
```

`free()` 必须接收有效的动态内存分配起始指针，或者 NULL。

本题还要求你思考是否必须使用调试工具才能发现问题。答案是不一定：编译器或内存分配器可能直接发现错误，但不能保证每次都能检测出来。

---

## Q8. Dynamic Vector（动态数组）

**英文题意（转述）**

Implement an array-backed vector using `realloc()`, evaluate its performance against a linked list, and check for memory bugs with Valgrind.

### 1\. 要做什么？

使用 C 语言实现一个类似 C++ `std::vector` 的数据结构。

每次添加元素时，如果空间不足，就使用 `realloc()` 扩大内存空间。

同时比较 Vector 和 Linked List 的性能，并使用 Valgrind 检查程序。

### 2\. 要学什么？

- `realloc()`
- Dynamic Array（动态数组）
- Size 与 Capacity
- Amortized Analysis（均摊分析）
- Cache Locality（缓存局部性）
- 动态数组与链表的区别

### 3\. 怎么做？

创建 `vector.c`：

```c
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

typedef struct {
    int *data;
    size_t size;
    size_t capacity;
} Vector;

void init(Vector *v) {
    v->data = NULL;
    v->size = 0;
    v->capacity = 0;
}

int push_back(Vector *v, int value) {
    if (v->size == v->capacity) {

        if (v->capacity > SIZE_MAX / sizeof *v->data / 2)
            return 0;
        size_t new_capacity;

        if (v->capacity == 0)
            new_capacity = 1;
        else
            new_capacity = v->capacity * 2;

        int *tmp = realloc(
            v->data,
            new_capacity * sizeof(int)
        );

        if (tmp == NULL)
            return 0;

        v->data = tmp;
        v->capacity = new_capacity;
    }

    v->data[v->size] = value;
    v->size++;

    return 1;
}

void destroy(Vector *v) {
    free(v->data);

    v->data = NULL;
    v->size = 0;
    v->capacity = 0;
}

int main() {
    Vector v;
    init(&v);

    for (int i = 0; i < 10; i++) {

        if (!push_back(&v, i)) {
            destroy(&v);
            return 1;
        }

        printf("size=%zu capacity=%zu\n",
               v.size, v.capacity);
    }

    destroy(&v);

    return 0;
}
```

编译运行：

```bash
gcc -g vector.c -o vector
./vector
```

### 4\. 预期结果

```text
size=1 capacity=1
size=2 capacity=2
size=3 capacity=4
size=4 capacity=4
size=5 capacity=8
size=6 capacity=8
size=7 capacity=8
size=8 capacity=8
size=9 capacity=16
size=10 capacity=16
```

[下载扩容模拟器](vector.html)，用浏览器打开。依次插入第 8、9 个元素，容量从 8 变为 16。若 int 占 4 B，申请量从 32 B 增至 64 B。

使用 Valgrind 检查：

```bash
valgrind --leak-check=yes ./vector
```

预期没有内存泄漏和非法访问。

### 5\. 为什么使用 tmp？

为什么不直接写：

```c
v->data = realloc(v->data, new_size);
```

因为如果 `realloc()` 失败，它会返回 NULL，而原来的内存块仍然存在。

直接赋值会丢失原来的地址，造成内存泄漏。

所以应该先使用临时指针：

```c
int *tmp = realloc(v->data, new_size);

if (tmp != NULL) {
    v->data = tmp;
}
```

### 6\. Vector 与 Linked List 的性能比较

| 操作 | Vector | Linked List |
|--------|--------|--------|
| 随机访问 | O(1) | O(n) |
| 尾部插入 | 均摊 O(1) | O(1)，维护尾指针时 |
| 头部插入 | O(n) | O(1) |
| 已知位置插入 | O(n) | O(1)，已知前驱时 |
| 内存布局 | 连续 | 通常不连续 |
| Cache Locality | 较好 | 通常较差 |
| 扩容 | 可能需要搬移数据 | 不需要整体扩容 |
| 额外内存 | 预留容量 | 节点指针 |

### 7\. 进一步完成性能实验

教材还要求实际比较性能，而不仅仅是分析时间复杂度。

建议分别实现三种数据结构：

- 每次插入都调用 `realloc()` 的 Vector。
- 容量不足时倍增扩容的 Vector。
- 维护尾指针的 Linked List。

[对照实验源码](bench.c)使用相同输入，分别测量三种结构。下面的程序在一次运行中执行三组测试。

~~~bash
gcc -O2 bench.c -o bench
./bench
~~~

本次 WSL 单次测试插入 100,000 个整数，仅统计插入阶段的 CPU 时间。逐次扩容 2.024 ms，倍增 0.488 ms，尾插链表 4.400 ms。三者遍历校验和均为 4,999,950,000。单次结果仅用于验证实验流程。

性能测试时需要去掉循环中的 `printf()`，否则输出操作会严重影响实验结果。

倍增扩容是我在教材基础上补充的优化策略。实际性能取决于分配器、硬件、访问方式等因素，不能只通过理论复杂度确定。

---

## Q9. Learn Your Tools（深入学习调试工具）

**英文题意（转述）**

Develop greater proficiency with GDB and Valgrind for UNIX and C debugging.

### 1\. 要做什么？

进一步阅读 GDB 和 Valgrind 的文档，掌握 UNIX 和 C 语言环境中的调试工具。

### 2\. 要学什么？

不仅要会编写程序，还要具备独立定位程序错误的能力。

### 3\. 怎么做？

查看 Linux 手册：

```bash
man gdb
man valgrind
```

查看工具参数：

```bash
gdb --help
valgrind --help
```

在 GDB 内部：

```text
(gdb) help
(gdb) help break
(gdb) help print
(gdb) help next
```

另外，作为教材之外的补充，可以学习现代 C/C++ 常用的 AddressSanitizer：

```bash
gcc -g -fsanitize=address \
    -fno-omit-frame-pointer \
    overflow.c -o overflow
```

```bash
./overflow
```

它通常会直接报告：

```text
ERROR: AddressSanitizer: heap-buffer-overflow
```

| 工具 | 主要用途 |
|--------|--------|
| GDB | 程序执行流程、断点、变量、调用栈 |
| Valgrind | 内存泄漏、非法访问、未初始化读取 |
| AddressSanitizer | 内存越界、释放后访问 |
| LeakSanitizer | 内存泄漏 |
| UndefinedBehaviorSanitizer | 部分未定义行为 |

---

## 二、作业完成进度

- [ ] Q1. NULL Pointer（空指针）
- [ ] Q2. GDB（程序调试器）
- [ ] Q3. Valgrind（内存错误检测）
- [ ] Q4. Memory Leak（内存泄漏）
- [ ] Q5. Buffer Overflow（缓冲区溢出）
- [ ] Q6. Use After Free（释放后访问）
- [ ] Q7. Invalid Free（非法释放）
- [ ] Q8. Dynamic Vector（动态数组）
- [ ] Q9. Learn Your Tools（深入学习调试工具）

## 三、本章作业的核心思想

这9道题实际上可以分成三个阶段：

| 阶段 | 题目 | 学习目标 |
|--------|--------|--------|
| 调试工具入门 | Q1–Q3 | 学会 GDB 和 Valgrind |
| 内存错误实验 | Q4–Q7 | 理解常见内存管理错误 |
| 综合编程实践 | Q8–Q9 | 动态数据结构与独立调试能力 |

对于你未来学习 Linux Kernel、Systems Programming 和 HFT C++ 开发，这些都是非常基础且重要的技能。

这七份参考源码已在 WSL 编译。`invalid_free.c` 的偏移释放警告符合题意。实际运行了 vector 和 bench，Valgrind 检查 vector 得到 0 errors，退出时剩余 0 字节。五个故意出错的程序仅编译，文中的错误输出为示意。

**本章最重要的结论：编译成功 ≠ 运行成功 ≠ 程序正确。**
