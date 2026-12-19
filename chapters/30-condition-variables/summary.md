# OSTEP 第 30 章：Condition Variables（条件变量）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/threads-cv.pdf) · [上一章](../29-lock-based-data-structures/summary.md) · [done 和 cond 答疑](done.md) · [交互实验](simulator.html)

**先写出线程继续运行需要满足的条件。** 例如，主线程要等 `done == 1`，消费者要等 `count > 0`，生产者要等 `count < MAX`。这些判断都在持锁时完成。

互斥锁保护共享状态。条件变量让暂时不能继续的线程释放锁并睡眠，等其他线程改变状态后再回来检查。

| 机制 | 主要作用 |
| --- | --- |
| Mutex Lock | 防止多个线程同时访问临界区 |
| Condition Variable | 等待某个条件成立 |
| Semaphore | 实现资源计数、互斥与同步 |
| pthread_join() | 等待指定线程结束 |

## 30.1 Definition and Routines（定义与基本操作）

### 1. 为什么有了 Lock 还需要 Condition Variable？

假设主线程需要等待子线程完成任务。

最简单的思路是设置一个共享变量：

```c
volatile int done = 0;

void *child(void *arg) {
    printf("child\n");
    done = 1;
    return NULL;
}
```

主线程执行：

```c
while (done == 0)
    ;
```

这就是 Busy Waiting（忙等待），也叫 Spinning（自旋）。

存在两个问题：

- 主线程不断检查 done，浪费 CPU 时间。
- volatile 并不能保证线程同步，这段代码在 C 语言内存模型下存在 data race。

更好的方法是让主线程进入睡眠状态，等子线程完成任务后再唤醒主线程。

这就是 Condition Variable 的作用。

### 2. Condition Variable 的基本 API

| API | 作用 |
| --- | --- |
| pthread_cond_t | 条件变量类型 |
| pthread_cond_init() | 初始化条件变量 |
| pthread_cond_wait() | 释放锁并等待 |
| pthread_cond_signal() | 唤醒至少一个等待线程（若存在） |
| pthread_cond_broadcast() | 唤醒所有等待线程 |
| pthread_cond_destroy() | 销毁条件变量 |

初始化同样有两种方式：

```c
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
```

或者：

```c
pthread_cond_t cond;
pthread_cond_init(&cond, NULL);
```

和上一章学习的 pthread_mutex_init() 非常类似。

### 3. pthread_cond_wait()

```c
pthread_cond_wait(&cond, &mutex);
```

为什么 Condition Variable 需要传入一个 Mutex？

1. 调用者持有 `mutex`，检查条件发现还不能继续。
2. `pthread_cond_wait()` 原子地释放互斥锁并进入等待，避免在检查与睡眠之间错过通知。
3. 唤醒后，线程要重新竞争同一把锁。函数成功返回时已经再次持锁。

因此：

```c
pthread_mutex_lock(&mutex);

pthread_cond_wait(&cond, &mutex);

pthread_mutex_unlock(&mutex);
```

虽然中间没有显式调用 pthread_mutex_unlock()，但是线程在睡眠期间并不持有这把锁。

否则其他线程无法获得锁，也就无法修改共享变量，可能导致死锁。

### 4. 使用 Condition Variable 实现类似 join 的功能

[下载完整示例 done.c](done.c) · [逐步跟踪主线程和子线程](done.md)

```c
#include <stdio.h>
#include <pthread.h>

int done = 0;

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;

void *child(void *arg) {
    printf("child\n");

    pthread_mutex_lock(&mutex);

    done = 1;
    pthread_cond_signal(&cond);

    pthread_mutex_unlock(&mutex);

    return NULL;
}

int main(void) {
    pthread_t p;

    printf("parent: begin\n");

    pthread_create(&p, NULL, child, NULL);

    pthread_mutex_lock(&mutex);

    while (done == 0) {
        pthread_cond_wait(&cond, &mutex);
    }

    pthread_mutex_unlock(&mutex);

    printf("parent: end\n");

    pthread_join(p, NULL);

    return 0;
}
```

编译：

```bash
gcc -Wall -pthread done.c -o done
./done
```

输出：

```text
parent: begin
child
parent: end
```

这里的 pthread_join() 用于真正等待子线程终止并回收线程资源。条件变量实现的是等待子线程完成指定任务的逻辑。

整个程序有两种可能的执行顺序。

### 情况一：主线程先运行

主线程持锁发现 `done == 0` → 等待并释放锁 → 子线程持锁设置 `done = 1`、通知、解锁 → 主线程重新持锁检查并继续。

### 情况二：子线程先运行

子线程先设 `done = 1` 并通知，此时无人等待。主线程稍后拿到锁，发现 `done == 1`，直接跳过等待。两种时序的打印顺序相同。

### 5. 为什么必须有 done 变量？

假设我们删除 done：

```c
// Child
pthread_mutex_lock(&mutex);
pthread_cond_signal(&cond);
pthread_mutex_unlock(&mutex);
```

```c
// Parent
pthread_mutex_lock(&mutex);
pthread_cond_wait(&cond, &mutex);
pthread_mutex_unlock(&mutex);
```

如果子线程先运行，发出 signal 时没有任何线程正在等待，那么这个 signal 就丢失了。

随后主线程进入等待状态，可能永远无法被唤醒。

这叫作 Lost Wakeup（丢失唤醒）。

Condition Variable 本身不会保存条件状态，也不会累计 signal。

三者的分工是：

| 变量 | 职责 |
| --- | --- |
| done | 记录实际状态 |
| mutex | 保护共享状态 |
| cond | 管理线程等待与唤醒 |

### 6. 为什么需要 Mutex？

假设检查 done 和进入等待不是原子的：

| 步骤 | 主线程 | 子线程 |
|---|---|---|
| 1 | 检查发现 `done == 0`，随后被抢占 | |
| 2 | | 写入 `done = 1`，发出通知，此时无人等待 |
| 3 | 恢复后直接睡眠，可能再也等不到通知 | |

Mutex 和 pthread_cond_wait() 的原子释放锁与等待机制，就是为了消除这个竞争窗口。

### 

## 30.2 Producer-Consumer Problem（生产者消费者问题）

也叫 Bounded Buffer Problem（有限缓冲区问题）。

这是本章最重要的应用。

生产者负责写入数据，消费者负责读取数据。

你之前学习过的 Linux Pipe 就是一个实际应用：

```bash
grep hello file.txt | wc -l
```

grep 是生产者，wc 是消费者，Pipe 内部的缓冲区负责传递数据。

### 1. 最简单的 Buffer

假设 Buffer 只能存储一个整数。

```c
int buffer;
int count = 0;

void put(int value) {
    buffer = value;
    count = 1;
}

int get(void) {
    count = 0;
    return buffer;
}
```

其中：

- count == 0：Buffer 为空。
- count == 1：Buffer 已满。

生产者必须等待 Buffer 有空间，消费者必须等待 Buffer 有数据。

### 2. 为什么使用 while 而不是 if？

错误写法：

```c
pthread_mutex_lock(&mutex);

if (count == 0)
    pthread_cond_wait(&cond, &mutex);

int value = get();

pthread_mutex_unlock(&mutex);
```

假设有一个生产者 P，两个消费者 C1、C2。

### 线程竞争模拟

[打开五步演示](simulator.html#race)。C1 发现缓冲区为空并等待。P 放入一项并通知 C1。C1 重新拿到锁前，C2 先取走了这一项。如果 C1 从 `if` 后面直接执行 `get()`，就会从空缓冲区取数据。

因此正确写法是：

```c
while (count == 0)
    pthread_cond_wait(&cond, &mutex);
```

线程被唤醒之后，必须重新检查共享状态。

此外，POSIX 条件变量还允许 Spurious Wakeup（虚假唤醒），这也是使用 while 的原因。

### 3. Mesa Semantics 与 Hoare Semantics

| 语义 | 特点 |
| --- | --- |
| Mesa Semantics | 被唤醒的线程重新参与调度，条件可能已经改变 |
| Hoare Semantics | 唤醒时立即向等待线程移交 monitor 的执行权 |

POSIX Condition Variable 采用类似 Mesa 的语义。

被唤醒不代表条件一定成立，也不代表立即获得 CPU 或 Mutex。

### 4. 为什么只用一个条件变量配合 signal 可能卡住？

即使将 if 改成 while，多个生产者、消费者共享同一个条件变量仍然可能出现问题。

例如消费者取走数据之后，本来应该唤醒生产者，却唤醒了另一个消费者。

这个消费者发现 Buffer 为空，又进入睡眠，而生产者仍然没有被唤醒。某些执行顺序下，所有线程可能都陷入等待。

把两类等待者分开，就能用 `signal` 通知正确的一类线程。也可以共享一个条件变量，每次 `broadcast` 后让所有线程检查各自的条件，代价是更多无效唤醒。

```c
pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;
pthread_cond_t not_full = PTHREAD_COND_INITIALIZER;
```

| 条件变量 | 等待者 | 唤醒者 |
| --- | --- | --- |
| not_empty | Consumer | Producer |
| not_full | Producer | Consumer |

注意：这里是两个 Condition Variables，但仍然可以使用同一把 Mutex，因为它们保护的是同一个共享 Buffer。

### 5. 最终正确版本：多元素循环缓冲区

```c
#define MAX 10

int buffer[MAX];
int fill = 0;
int use = 0;
int count = 0;

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;
pthread_cond_t not_full = PTHREAD_COND_INITIALIZER;
```

写入数据：

```c
void put(int value) {
    buffer[fill] = value;
    fill = (fill + 1) % MAX;
    count++;
}
```

读取数据：

```c
int get(void) {
    int value = buffer[use];
    use = (use + 1) % MAX;
    count--;
    return value;
}
```

这里使用的是 Circular Buffer（环形缓冲区）。

### Circular Buffer 交互演示

[下载交互实验](simulator.html#ring)，连续放入 10 项，再取出 1 项并放入 1 项。观察 `fill` 如何回绕。空和满都可能出现 `fill == use`，要用 `count` 区分。

Producer：

```c
void *producer(void *arg) {
    for (int i = 0; i < 100; i++) {
        pthread_mutex_lock(&mutex);

        while (count == MAX)
            pthread_cond_wait(&not_full, &mutex);

        put(i);

        pthread_cond_signal(&not_empty);

        pthread_mutex_unlock(&mutex);
    }

    return NULL;
}
```

Consumer：

```c
void *consumer(void *arg) {
    for (int i = 0; i < 100; i++) {
        pthread_mutex_lock(&mutex);

        while (count == 0)
            pthread_cond_wait(&not_empty, &mutex);

        int value = get();

        pthread_cond_signal(&not_full);

        pthread_mutex_unlock(&mutex);

        printf("%d\n", value);
    }

    return NULL;
}
```

这里以一个生产者和一个消费者、各执行 100 次为例。扩展到多个线程时，需要保证总生产量与总消费量匹配，或者设计终止机制。

[完整可运行代码 buffer.c](buffer.c) 补齐了线程创建和回收。在 WSL 中连续运行 20 次，每次都与 `seq 0 99` 逐行一致。示例只测试一个生产者和一个消费者。

```bash
gcc -Wall -pthread buffer.c -o buffer
./buffer
```

### 

## 30.3 Covering Conditions（覆盖条件）

有时，系统无法确定应该唤醒哪个线程。

例如内存分配器：

```c
void *allocate(int size);
void free(void *ptr);
```

假设当前可用内存为 0，三个线程正在等待：

| Thread | 需要的内存 |
| --- | --- |
| T1 | 100 bytes |
| T2 | 500 bytes |
| T3 | 1000 bytes |

此时另一个线程释放了 200 bytes。

如果使用：

```c
pthread_cond_signal(&cond);
```

可能唤醒 T3，但 T3 需要 1000 bytes，于是它又睡着了。而真正可以继续执行的 T1 却没有被唤醒。

解决办法是：

```c
pthread_cond_broadcast(&cond);
```

唤醒所有等待线程，让每个线程重新检查自己的条件。

| API | 优点 | 缺点 |
| --- | --- | --- |
| signal() | 开销较小 | 可能唤醒不合适的线程 |
| broadcast() | 所有等待者都能重新检查条件 | 可能产生不必要的唤醒与锁竞争 |

### 

## 30.4 Summary（总结）

Condition Variable 的标准使用模板：

等待方：

```c
pthread_mutex_lock(&mutex);

while (!condition) {
    pthread_cond_wait(&cond, &mutex);
}

// 执行任务

pthread_mutex_unlock(&mutex);
```

通知方：

```c
pthread_mutex_lock(&mutex);

// 修改共享状态

pthread_cond_signal(&cond);

pthread_mutex_unlock(&mutex);
```

## 对于 COMS 4118，需要掌握哪些内容？

| 知识点 | 学习优先级 |
| --- | --- |
| Busy Waiting 与 Sleeping 的区别 | ★★★★★ |
| pthread_cond_wait() 的释放锁与重新加锁机制 | ★★★★★ |
| Lost Wakeup | ★★★★★ |
| 为什么使用 while 而不是 if | ★★★★★ |
| Producer-Consumer Problem | ★★★★★ |
| 两个 Condition Variables 与一把 Mutex | ★★★★★ |
| Circular Buffer | ★★★★☆ |
| signal 与 broadcast | ★★★★☆ |
| Mesa 与 Hoare Semantics | ★★★☆☆ |
| Covering Conditions | ★★★☆☆ |

以上是根据操作系统知识的重要性给出的复习优先级，并非已经核实的本学期期末考试范围。

Linux Kernel 中没有用户态的 pthread_cond_wait()，但是存在类似的等待与唤醒机制：

```c
wait_event()
wait_event_interruptible()
wake_up()
wake_up_all()
```

因此，即使你的目标是编写 Linux Kernel 代码，而不是普通的用户态多线程程序，这一章也值得认真学习。

Lock 解决的是线程能不能安全访问资源，Condition Variable 解决的是线程什么时候可以访问资源。
