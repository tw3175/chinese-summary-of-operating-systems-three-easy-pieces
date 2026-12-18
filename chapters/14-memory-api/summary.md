# OSTEP 第14章：Memory API（内存管理接口）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/vm-api.pdf) · [第 13 章](../13-address-spaces/summary.md) · [作业讲义](homework.md) · [底层内存管理详解](allocator.md)

上一章 Address Spaces 介绍了进程的虚拟地址空间，以及 Code、Heap、Stack 的基本结构。

这一章则从程序员的角度出发，介绍如何使用 C 语言申请、使用和释放内存。

本章是学习操作系统内存管理的重要实践章节，也是理解后续地址转换、分页和虚拟内存机制的基础。

## 一、章节目录

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| 14.1 Types of Memory | 栈内存与堆内存 | 1–2 | ★★★★★ |
| 14.2 The malloc() Call | 动态内存分配 | 2–4 | ★★★★★ |
| 14.3 The free() Call | 动态内存释放 | 4 | ★★★★★ |
| 14.4 Common Errors | 常见内存管理错误 | 4–8 | ★★★★★ |
| 14.5 Underlying OS Support | 底层操作系统支持 | 8 | ★★★★★ |
| 14.6 Other Calls | calloc、realloc | 8 | ★★★★ |
| 14.7 Summary | 本章总结 | 9 | ★★★ |
| Homework | C 语言内存管理与调试实验 | 11–12 | ★★★★★ |

以上目录对应教材 Version 1.10，共12页。

## 二、每个部分讲了什么

### 14.1 Types of Memory（内存类型）

本节主要区分 Stack Memory 和 Heap Memory。

| 特征 | Stack（栈） | Heap（堆） |
|--------|--------|--------|
| 管理方式 | 自动管理 | 手动管理 |
| 分配方式 | 局部变量声明等 | `malloc()` |
| 释放方式 | 通常在函数返回时 | `free()` |
| 生命周期 | 取决于变量作用域 | 从分配到释放 |
| 常见用途 | 局部变量、函数调用 | 动态数组、链表、动态对象 |

例如：

```c
void func() {
    int x = 10;
    int *p = malloc(sizeof(int));
    *p = 20;
    free(p);
}
```

![内存示意图 1](images/fig-1.svg)

典型进程虚拟地址空间示意图，展示执行 free(p) 之前的状态。地址仅为示例。

特别注意：

```c
int *p = malloc(sizeof(int));
```

这一行涉及两种内存：

- `p`：指针变量，通常位于 Stack。
- `malloc()` 分配的空间：位于动态分配区域（Heap）。
- `*p`：访问该动态分配区域中的数据。

指针本身和指针指向的内存是两个不同的东西。

### 14.2 The malloc() Call（内存分配）

函数原型：

```c
#include <stdlib.h>

void *malloc(size_t size);
```

| 参数或返回值 | 含义 |
|--------|--------|
| `size_t size` | 申请的字节数 |
| `void *` | 通用指针类型 |
| `NULL` | 内存申请失败时的返回值 |

例如：

```c
int *p = malloc(10 * sizeof(int));
```

假设一个 `int` 占4字节，那么就申请了40字节的空间。

malloc 不保证内存的初始值为零。

实际编程时需要检查是否分配成功：

```c
int *p = malloc(10 * sizeof(int));

if (p == NULL) {
    fprintf(stderr, "Allocation failed\n");
    return 1;
}
```

#### 1\. sizeof 是什么？

`sizeof` 是 C 语言运算符，不是函数。

```c
printf("%zu\n", sizeof(char));
printf("%zu\n", sizeof(int));
printf("%zu\n", sizeof(double));
printf("%zu\n", sizeof(int *));
```

在常见的64位 Linux 环境下：

| 类型 | 大小 |
|--------|--------|
| `char` | 1 byte |
| `short` | 2 bytes |
| `int` | 4 bytes |
| `long` | 8 bytes |
| `long long` | 8 bytes |
| `float` | 4 bytes |
| `double` | 8 bytes |
| `void *` | 8 bytes |
| `size_t` | 8 bytes |

这里的 `%zu` 就是你之前学习过的用于输出 `size_t` 的格式说明符。

#### 2\. sizeof 数组与 sizeof 指针的区别

```c
int a[10];
int *p = malloc(10 * sizeof(int));

printf("%zu\n", sizeof(a));
printf("%zu\n", sizeof(p));

free(p);
```

输出：

```text
40
8
```

`sizeof(a)` 得到整个数组的大小，而 `sizeof(p)` 只得到指针自身的大小。

`sizeof(p)` 无法告诉你 malloc 分配了多少内存。

#### 3\. 字符串内存分配

```c
char *src = "hello";
char *dst = malloc(strlen(src) + 1);

strcpy(dst, src);
free(dst);
```

为什么要加1？

因为 C 语言字符串以 `\0` 作为结束标志。

#### 4\. 为什么 malloc 返回 void \*？

`void *` 是不指定具体数据类型的指针，因此可以用于分配各种类型的对象。

```c
int *a = malloc(sizeof(int));
double *b = malloc(sizeof(double));
char *c = malloc(sizeof(char));
```

在 C 语言中，不需要显式进行类型转换。

```c
int *p = (int *)malloc(sizeof(int));
```

和下面的写法都可以：

```c
int *p = malloc(sizeof(int));
```

在 C 中通常推荐第二种。

### 14.3 The free() Call（内存释放）

函数原型：

```c
void free(void *ptr);
```

使用方法：

```c
int *p = malloc(100 * sizeof(int));

free(p);
p = NULL;
```

一个值得思考的问题是：

**为什么 malloc 需要传入大小，而 free 不需要？**

因为内存分配器（Memory Allocator）会自行记录分配信息。

![内存示意图 2](images/fig-2.svg)

分配器可以通过隐藏的元数据记录内存块大小，具体布局取决于实现。

需要注意，`free(p)` 不会自动将 `p` 设置为 `NULL`，也不保证立即将内存归还给操作系统。

### 14.4 Common Errors（常见内存错误）

这是本章最重要的部分之一。

#### 1\. Forgetting to Allocate Memory（忘记分配内存）

错误代码：

```c
char *p;
strcpy(p, "hello");
```

这里只声明了指针，没有为字符串准备有效的存储空间。

正确代码：

```c
char *p = malloc(6);

strcpy(p, "hello");

free(p);
```

#### 2\. Buffer Overflow（缓冲区溢出）

```c
int *p = malloc(5 * sizeof(int));

p[5] = 100;  // 错误
```

数组合法下标是0到4。

越界访问属于 Undefined Behavior（未定义行为），不一定立即报错，但可能破坏其他数据。

#### 3\. Uninitialized Read（读取未初始化内存）

```c
int *p = malloc(sizeof(int));

printf("%d\n", *p);  // 错误

free(p);
```

`malloc()` 不保证初始化内存。

正确做法：

```c
int *p = malloc(sizeof(int));
*p = 0;

printf("%d\n", *p);
free(p);
```

#### 4\. Memory Leak（内存泄漏）

```c
while (1) {
    int *p = malloc(1024);
    if (p == NULL)
        break;

    p[0] = 1;
}
```

每次循环都分配新的内存，却没有释放之前分配的内存。

例如每轮丢失一块 1 KiB 的内存，连续三轮未释放的分配量依次为 1、2、3 KiB。

这是未释放的分配量示意，并非实际测得的物理内存占用。

长期运行的服务器、数据库和操作系统尤其需要避免内存泄漏。

#### 5\. Dangling Pointer / Use After Free（悬空指针与释放后访问）

```c
int *p = malloc(sizeof(int));
*p = 100;

free(p);

printf("%d\n", *p);  // 错误
```

![内存示意图 3](images/fig-3.svg)

这块内存可能已经被分配给其他对象，因此不能继续使用。

一种良好的习惯是：

```c
free(p);
p = NULL;
```

不过，这不会自动修复其他指向同一内存的指针。

#### 6\. Double Free（重复释放）

```c
int *p = malloc(sizeof(int));

free(p);
free(p);  // 错误
```

可能导致内存分配器内部数据结构被破坏。

但以下写法合法：

```c
free(p);
p = NULL;
free(p);
```

因为 `free(NULL)` 不执行任何操作。

#### 7\. Invalid Free（非法释放）

```c
int *p = malloc(10 * sizeof(int));

free(p + 1);  // 错误
```

或者：

```c
int x = 10;

free(&x);  // 错误
```

不能用 `free()` 释放普通栈变量，也不能传入动态内存块中间的地址。

#### 常见错误汇总

| 错误 | 英文名称 | 产生原因 |
|--------|--------|--------|
| 未分配内存 | Unallocated Memory | 使用无效指针 |
| 缓冲区溢出 | Buffer Overflow | 访问范围越界 |
| 未初始化读取 | Uninitialized Read | 未赋值便读取 |
| 内存泄漏 | Memory Leak | 分配后未释放 |
| 释放后访问 | Use After Free | 继续使用已释放内存 |
| 重复释放 | Double Free | 多次释放同一块内存 |
| 非法释放 | Invalid Free | 传入不合法的地址 |

### 14.5 Underlying OS Support（底层操作系统支持）

这一节开始真正涉及操作系统。

**malloc 和 free 不是 System Calls，而是 Library Calls。**

![内存示意图 4](images/fig-4.svg)

用户态内存分配器与内核内存管理的层级关系。并非每次 malloc 都会触发系统调用。

[深入理解 Program Break、指针与 mmap](allocator.md)

#### 1\. brk()

改变进程的 Program Break，即传统堆区域的结束位置。

![内存示意图 5](images/fig-5.svg)

#### 2\. sbrk()

与 `brk()` 类似，但使用相对增量，而不是新的结束地址。

```c
void *sbrk(intptr_t increment);
```

现代应用程序通常不应该直接使用这两个接口管理普通动态内存。

#### 3\. mmap()

`mmap()` 可以在进程虚拟地址空间中建立新的内存映射。

主要用途包括匿名内存分配、文件映射和进程间共享内存。

现代 Linux 的内存分配器可以利用 `brk()` 和 `mmap()` 获取内存。

| 接口 | 类型 | 功能 |
|--------|--------|--------|
| `malloc()` | Library Call | 分配内存块 |
| `free()` | Library Call | 释放内存块 |
| `brk()` | System Call 接口 | 调整传统堆边界 |
| `sbrk()` | Library Interface | 相对调整堆边界 |
| `mmap()` | System Call 接口 | 建立内存映射 |
| `munmap()` | System Call 接口 | 解除内存映射 |

可以在你的 WSL Ubuntu 中查看手册：

```bash
man 3 malloc
man 3 free
man 2 brk
man 2 mmap
man 2 munmap
```

这也正好对应你之前学习的 `man 2` 和 `man 3` 的区别。

### 14.6 Other Calls（其他内存管理接口）

#### 1\. calloc()

```c
void *calloc(size_t nmemb, size_t size);
```

例如：

```c
int *p = calloc(10, sizeof(int));
```

与 malloc 的区别：

malloc(5 \* sizeof(int))

calloc(5, sizeof(int))

`calloc()` 会将分配的内存字节初始化为零。

#### 2\. realloc()

```c
void *realloc(void *ptr, size_t size);
```

第一个参数是原内存块的起始指针（或 NULL），第二个参数是调整后的总字节数。扩到 10 个 int 要传 `10 * sizeof *p`。它不会把元素设置成 10。成功后使用新指针，保留新旧大小中较小范围内的内容。新增加的区域未初始化。

用于调整已经分配的内存块大小。

```c
int *p = malloc(5 * sizeof(int));

int *tmp = realloc(p, 10 * sizeof(int));

if (tmp != NULL) {
    p = tmp;
}

free(p);
```

原有数据得到保留，新增空间未初始化。内存块可能原地扩展，也可能移动到新地址。

C++ 中的 `std::vector` 就涉及类似的动态扩容思想，不过它还需要处理对象构造、析构与移动，通常不会直接使用 `realloc()`。

### 14.7 Summary（本章总结）

本章需要掌握的四个核心函数：

| 函数 | 分配内存 | 初始化为零 | 调整大小 | 释放内存 |
|--------|--------|--------|--------|--------|
| `malloc()` | ✓ | ✗ | ✗ | ✗ |
| `calloc()` | ✓ | ✓ | ✗ | ✗ |
| `realloc()` | ✓ | ✗ | ✓ | 可能释放旧块 |
| `free()` | ✗ | ✗ | ✗ | ✓ |

## 三、Homework（实验）

[Q1–Q9 作业讲义](homework.md) · [动态数组扩容实验](vector.html) · [Vector 源码](vector.c)

## 四、本章在 OSTEP 中的位置

第 13 章介绍地址空间，第 14 章学习如何管理对象的生命周期，第 15 章将解释 CPU 如何把虚拟地址转换为物理地址。

## 五、学习建议

这一章对于你学习 COMS 4118、Linux Kernel、C/C++ Systems Programming，以及未来的 HFT Quant Developer 都非常有价值。

建议完整完成9道实验题，尤其是 Q8 动态数组实现。它能够把你之前学习的指针、`size_t`、`malloc`、结构体、算法复杂度和 C++ STL 联系起来。

本章的核心是理解两个层次的内存管理：

- **用户态内存管理：** `malloc`、`free`、内存分配器。
- **内核态内存管理：** 虚拟地址空间、物理内存、页表和地址转换。

接下来的章节就会逐渐从使用内存的程序员视角，转向实现内存管理的操作系统设计者视角。
