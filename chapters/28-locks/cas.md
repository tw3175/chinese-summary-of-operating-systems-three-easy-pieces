# 28.9 补充 · 从 CAS 到 x86 内联汇编

[第 28 章](summary.md) · [交互实验](simulator.html#cas) · [可编译的对照程序](cas.c)

## 同样是抢锁，为什么一个判断等于 0，另一个判断不等于 0？

设 `flag = 0` 表示空闲，`1` 表示已占用。线程尝试把 0 改成 1。普通的 `if` 与赋值之间可能插入另一个线程的操作，两个线程就可能都以为自己拿到了锁。CAS 把比较和条件写入合并为一次原子操作。

| 接口约定 | 抢到锁 | 锁已占用 | 失败时继续自旋 |
|---|---|---|---|
| 书中伪代码返回旧值 | 0 | 1 | `while (CompareAndSwap(&flag, 0, 1) != 0) {}` |
| 分享中的函数返回成功标志 | 1 | 0 | `while (compare_and_swap(&flag, 0, 1) == 0) {}` |

旧值版的一般成功条件是 **返回值等于本次预期值**。当预期值是 10 时，成功就返回 10。Linux 内核的 `cmpxchg()` 和 `atomic_cmpxchg()` 也采用旧值约定。

## 跟着 CPU 执行两次

```asm
lock cmpxchgl %2, %1
sete %0
```

- `lock` 是 x86 指令前缀，使后面针对内存的读改写具备原子性。它不会锁住整个 CPU。
- `cmpxchgl` 的后缀 `l` 表示 32 位。AT&T 语法中，`%2` 是新值，`%1` 是目标内存，预期值隐含在 EAX 中。
- `sete` 读取零标志 ZF，向一个字节写入 0 或 1。用 `unsigned char ret` 正好匹配大小，普通 `char` 也能表示这两个值。

| 操作前的内存 | EAX 预期值 | 新值 | 操作后的内存 | 比较后的 EAX | ZF | ret |
|---:|---:|---:|---:|---:|---:|---:|
| 0 | 0 | 1 | 1 | 0 | 1 | 1 |
| 1 | 0 | 1 | 1 | 1 | 0 | 0 |

第二次失败，内存的值保持为 1，CPU 把实际值 1 放进 EAX。表中 EAX 指执行完 `cmpxchgl`、尚未执行 `sete` 的瞬间。即使两行最终内存相同，只有第一次拿到了锁。

## GCC 的三个冒号怎么读？

```c
__asm__ __volatile__(
    "lock cmpxchgl %2,%1\n\t"
    "sete %0"
    : "=q" (ret), "=m" (*ptr)
    : "r" (new), "m" (*ptr), "a" (old)
    : "memory");
```

这是分享中的教学片段。三个冒号依次引出输出、输入、额外影响。操作数从输出开始连续编号。

| 编号 | 约束 | 作用 |
|---|---|---|
| %0 | `=q` | 写入有字节寄存器可用的输出 ret |
| %1 | `=m` | 写目标内存 |
| %2 | `r` | 从通用寄存器读取新值 |
| %3 | `m` | 声明会读取同一块内存 |
| %4 | `a` | 将预期值放进 EAX |

`__asm__` 是 GCC 扩展。`__volatile__` 提醒编译器保留有副作用的汇编，`"memory"` 约束编译器对内存访问的重排。两者都无法让普通的比较和赋值自动变成原子操作。

原片段漏报了失败时 EAX 会被改写。[可运行版本](cas.c) 用 `+a` 声明 EAX 可读写、`+m` 合并内存输入输出，并用 `cc` 声明条件码变化。合并后新值变成了 %3。

```c
static int cas_x86(int *ptr, int old, int desired) {
    unsigned char ret;
    __asm__ __volatile__(
        "lock cmpxchgl %3, %1\n\t"
        "sete %0"
        : "=q"(ret), "+m"(*ptr), "+a"(old)
        : "r"(desired)
        : "cc", "memory");
    return ret;
}
```

## 用 C11 写自旋锁

```c
#include <stdatomic.h>
static atomic_int flag = 0;

void lock(void) {
    for (;;) {
        int expected = 0;
        if (atomic_compare_exchange_strong(&flag, &expected, 1))
            return;
    }
}

void unlock(void) {
    atomic_store(&flag, 0);
}
```

**为什么每轮都要重置 expected？** 失败时 C11 会把实际值写回 `expected`。如果它变成 1，下一轮就可能成功地把 1 改成 1，错误地进入另一个线程正在执行的临界区。这里用默认的顺序一致性内存序。

## WSL 实测

```bash
gcc -O2 -std=c11 -Wall -Werror cas.c -o cas
./cas
objdump -d cas | grep -E 'cmpxchg|sete'
```

```text
asm=1 C11=1 x=1 expected=0
asm=0 C11=0 x=1 expected=1
```

本次 x86-64 构建的两条路径都生成了 `lock cmpxchg` 和 `sete`。程序验证两次顺序调用的结果，未做多线程压力测试。

## COMS 4118 复习顺序

1. 先练 C 指针、结构体、链表、内存管理、位掩码、系统调用与内核同步接口。
2. 能手推 CAS、TAS、取号锁和 LL/SC，解释互斥、公平性与性能。结合 [内核选锁](kernel.md) 说明为什么单核自旋可能白白耗掉时间片。
3. 读汇编时能指出 EAX、ZF 和原子操作的作用即可开始做题。GCC 约束可按需查阅。此处是复习建议，未核实课程考试范围。
