# OSTEP 第 27 章：Thread API（线程 API）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/threads-api.pdf) · [第 26 章](../26-concurrency/summary.md) · [官方源码实验](threads-api.md) · [互斥锁答疑与实验](locks.md)

这一章主要介绍 POSIX Threads（简称 Pthreads），即如何在 C 语言中创建、管理和同步线程。

上一章 Concurrency: An Introduction 主要解释了为什么需要线程，以及多个线程访问共享变量时为什么会产生 Race Condition（竞态条件）。

这一章则进入实际编程，主要涉及以下 API：

| API | 功能 |
|--------|--------|
| `pthread_create()` | 创建线程 |
| `pthread_join()` | 等待线程结束 |
| `pthread_mutex_init()` | 初始化互斥锁 |
| `pthread_mutex_lock()` | 获取互斥锁 |
| `pthread_mutex_unlock()` | 释放互斥锁 |
| `pthread_mutex_trylock()` | 尝试获取锁 |
| `pthread_mutex_timedlock()` | 限时等待锁 |
| `pthread_cond_wait()` | 等待条件变量 |
| `pthread_cond_signal()` | 唤醒等待的线程 |

## 27.1 Thread Creation（线程创建）

### 1\. pthread\_create()

函数声明：

```c
#include <pthread.h>

int pthread_create(
    pthread_t *thread,
    const pthread_attr_t *attr,
    void *(*start_routine)(void *),
    void *arg
);
```

四个参数分别是：

| 参数 | 含义 |
|--------|--------|
| `thread` | 用于保存新线程的标识符 |
| `attr` | 线程属性，例如栈大小、调度属性 |
| `start_routine` | 线程执行的入口函数 |
| `arg` | 传递给入口函数的参数 |

返回值为 `0` 表示创建成功，否则返回错误编号。

### 2\. 理解函数指针

```c
void *(*start_routine)(void *)
```

拆开来看：

- `void *`：函数返回值类型。
- `(*start_routine)`：函数指针。
- `(void *)`：函数接受的参数类型。

因此，下面这个函数符合要求：

```c
void *mythread(void *arg) {
    printf("%s\n", (char *)arg);
    return NULL;
}
```

注意，`mythread` 本身是函数，而在传递给 `pthread_create()` 时，它会转换为函数指针。

`void *` 是通用对象指针，可以指向不同类型的对象，但不能直接解引用，需要先确定具体类型。

### 3\. 创建两个线程

```c
#include <stdio.h>
#include <pthread.h>

void *mythread(void *arg) {
    printf("%s\n", (char *)arg);
    return NULL;
}

int main() {
    pthread_t p1, p2;

    printf("main: begin\n");

    pthread_create(&p1, NULL, mythread, "A");
    pthread_create(&p2, NULL, mythread, "B");

    pthread_join(p1, NULL);
    pthread_join(p2, NULL);

    printf("main: end\n");
    return 0;
}
```

一种可能的线程执行顺序，时间从上往下推进。

可能输出：

```text
main: begin
A
B
main: end
```

也可能输出：

```text
main: begin
B
A
main: end
```

创建顺序不代表执行顺序。

### 4\. 如何传递多个参数？

由于线程入口函数只接受一个 `void *`，我们可以使用 `struct` 将多个参数打包。

```c
#include <stdio.h>
#include <pthread.h>

typedef struct {
    int a;
    int b;
} myarg_t;

void *worker(void *arg) {
    myarg_t *data = (myarg_t *)arg;

    printf("%d\n", data->a);
    printf("%d\n", data->b);

    return NULL;
}

int main() {
    pthread_t p;
    myarg_t args = {10, 20};

    pthread_create(&p, NULL, worker, &args);
    pthread_join(p, NULL);

    return 0;
}
```

输出：

```text
10
20
```

这里并没有复制整个结构体，而是将 `args` 的地址传递给线程。

这也是线程与 `fork()` 的重要区别：线程共享同一个虚拟地址空间，因此可以直接访问其他线程传递过来的有效内存地址。

---

## 27.2 Thread Completion（线程结束）

### 1\. pthread\_join()

```c
int pthread_join(
    pthread_t thread,
    void **retval
);
```

| 参数 | 含义 |
|--------|--------|
| `thread` | 要等待的线程 |
| `retval` | 用于接收线程返回的指针 |

例如：

```c
pthread_join(p1, NULL);
```

表示等待 `p1` 执行结束，但不接收其返回值。

### 2\. pthread\_join() 与 wait() 的区别

| 特征 | `wait()` | `pthread_join()` |
|--------|--------|--------|
| 等待对象 | 子进程 | 可 join 的线程 |
| 对应创建接口 | `fork()` | `pthread_create()` |
| 地址空间 | 相互独立 | 相互共享 |
| 返回结果 | 进程退出状态 | `void *` 类型的结果 |
| 所需头文件 | `sys/wait.h` | `pthread.h` |

两者都可能使调用者阻塞，但等待的对象不同。

### 3\. 为什么需要二级指针 void \*\*？

假设线程计算一个结果，并希望将其返回给主线程。

```c
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

void *worker(void *arg) {
    int *result = malloc(sizeof(int));

    if (result == NULL)
        return NULL;

    *result = 100;
    return result;
}

int main() {
    pthread_t p;
    void *retval;

    pthread_create(&p, NULL, worker, NULL);
    pthread_join(p, &retval);

    if (retval != NULL) {
        int *result = retval;
        printf("%d\n", *result);
        free(result);
    }

    return 0;
}
```

输出：

```text
100
```

这里的指针关系是：

![join 返回指针](images/fig-1.svg)

因为 `pthread_join()` 需要修改 `retval` 这个指针本身，所以必须传入它的地址。

这与下面的规律一致：

| 希望函数修改的变量 | 应该传递的类型 |
|--------|--------|
| `int` | `int *` |
| `char` | `char *` |
| `int *` | `int **` |
| `void *` | `void **` |

### 4\. 为什么不能返回 Stack 中的局部变量地址？

错误示例：

```c
void *worker(void *arg) {
    int result = 100;
    return &result;
}
```

`result` 位于线程的 Stack 中。当函数返回时，局部变量的生命周期已经结束。

正确示例：

```c
void *worker(void *arg) {
    int *result = malloc(sizeof(int));

    if (result != NULL)
        *result = 100;

    return result;
}
```

Heap 中分配的内存不会因为线程入口函数返回而自动释放。

因此主线程可以读取结果，最后调用 `free()`。

---

## 27.3 Locks（锁）

[答疑与实验](locks.md)涵盖 `rc`、`trylock`、`timedlock` 和持锁等待导致的死锁。

这是本章最重要的部分之一。

### 1\. 为什么需要锁？

例如你上一章研究的共享变量：

```c
volatile int counter = 0;
```

两个线程同时执行：

```c
counter = counter + 1;
```

这条 C 语言语句通常涉及三个逻辑操作：

```text
LOAD
ADD
STORE
```

因此两个线程可能发生 Lost Update（更新丢失）。

[六步模拟](../26-concurrency/simulator.html)

注意：`volatile` 并不能保证原子性，也不能解决线程间的数据竞争。在现代 C 语言标准中，未经同步的这种数据竞争属于未定义行为。上面的模拟只是展示一种典型的错误执行过程。

### 2\. pthread\_mutex\_lock() 和 pthread\_mutex\_unlock()

```c
int pthread_mutex_lock(pthread_mutex_t *mutex);

int pthread_mutex_unlock(pthread_mutex_t *mutex);
```

使用方式：

```c
pthread_mutex_lock(&lock);

counter = counter + 1;

pthread_mutex_unlock(&lock);
```

被锁保护的代码称为 Critical Section（临界区）。

![临界区互斥](images/fig-2.svg)

同一时刻，只有持有这把互斥锁的线程能够进入受保护的临界区。

### 3\. 如何初始化锁？

方式一：静态初始化。

```c
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
```

方式二：运行时初始化。

```c
pthread_mutex_t lock;

int rc = pthread_mutex_init(&lock, NULL);
```

不再使用时：

```c
pthread_mutex_destroy(&lock);
```

销毁之前必须确保没有线程持有或继续使用这把锁。

### 4\. 完整的多线程计数程序

这也是你之前问的 mutex 应该写在 `main()` 还是 `worker()` 中的问题。

```c
#include <stdio.h>
#include <pthread.h>

int counter = 0;

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
    for (int i = 0; i < 1000000; i++) {

        pthread_mutex_lock(&lock);

        counter++;

        pthread_mutex_unlock(&lock);
    }

    return NULL;
}

int main() {
    pthread_t p1, p2;

    pthread_create(&p1, NULL, worker, NULL);
    pthread_create(&p2, NULL, worker, NULL);

    pthread_join(p1, NULL);
    pthread_join(p2, NULL);

    printf("counter = %d\n", counter);

    pthread_mutex_destroy(&lock);

    return 0;
}
```

输出：

```text
counter = 2000000
```

这里的分工是：

| 操作 | 所在位置 |
|--------|--------|
| 声明共享锁 | 全局区域 |
| 初始化锁 | 全局初始化或 `main()` |
| 获取锁 | `worker()` 的临界区之前 |
| 释放锁 | `worker()` 的临界区之后 |
| 销毁锁 | `main()` 中所有线程结束之后 |

关键不在于函数名称，而在于所有访问共享资源的线程都必须遵守同一套加锁规则。

### 5\. 其他获取锁的方式

```c
pthread_mutex_trylock(&lock);
```

如果锁已经被占用，立即返回，不继续等待。

```c
pthread_mutex_timedlock(&lock, &deadline);
```

等待获取锁，但设置一个绝对截止时间。

| API | 锁被占用时 |
|--------|--------|
| `pthread_mutex_lock()` | 等待获取锁 |
| `pthread_mutex_trylock()` | 立即返回失败 |
| `pthread_mutex_timedlock()` | 等待至指定截止时间 |

---

## 27.4 Condition Variables（条件变量）

Mutex 解决的是互斥访问问题，而 Condition Variable 解决的是线程之间的等待和通知问题。

例如，线程 A 必须等待线程 B 完成数据准备，才能继续执行。

### 1\. 基本 API

```c
int pthread_cond_wait(
    pthread_cond_t *cond,
    pthread_mutex_t *mutex
);

int pthread_cond_signal(
    pthread_cond_t *cond
);
```

初始化：

```c
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
```

### 2\. 完整示例

```c
#include <stdio.h>
#include <pthread.h>

int ready = 0;

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;

void *worker(void *arg) {

    pthread_mutex_lock(&lock);

    while (ready == 0) {
        pthread_cond_wait(&cond, &lock);
    }

    printf("Worker: data is ready!\n");

    pthread_mutex_unlock(&lock);

    return NULL;
}

int main() {
    pthread_t p;

    pthread_create(&p, NULL, worker, NULL);

    pthread_mutex_lock(&lock);

    ready = 1;
    pthread_cond_signal(&cond);

    pthread_mutex_unlock(&lock);

    pthread_join(p, NULL);

    pthread_cond_destroy(&cond);
    pthread_mutex_destroy(&lock);

    return 0;
}
```

### 3\. pthread\_cond\_wait() 到底做了什么？

这是理解条件变量的核心。

```c
pthread_cond_wait(&cond, &lock);
```

它会在同步语义上完成以下过程：

1. A 持锁检查，发现 `ready == 0`。
2. A 调用 `pthread_cond_wait()`，原子地释放锁并进入等待。
3. B 获取锁，设置 `ready = 1`，调用 `pthread_cond_signal(&cond)`，然后释放锁。
4. A 重新获得锁后，`pthread_cond_wait()` 才返回。A 在 `while` 中再次检查 `ready`。

为什么等待的时候要释放锁？

因为如果线程 A 一直持有锁，线程 B 就无法获取锁，也就无法修改 `ready`。

双方可能永远等待下去。

### 4\. 为什么使用 while 而不是 if？

正确写法：

```c
while (ready == 0) {
    pthread_cond_wait(&cond, &lock);
}
```

不推荐：

```c
if (ready == 0) {
    pthread_cond_wait(&cond, &lock);
}
```

因为线程被唤醒，并不代表条件一定已经满足。

可能发生 Spurious Wakeup（虚假唤醒），也可能有其他线程先一步改变了共享状态。

因此必须重新检查条件。

### 5\. 为什么不直接使用 while 循环等待？

例如：

```c
while (ready == 0) {
}
```

这种方式叫 Busy Waiting（忙等待）。

| 特征 | Busy Waiting | Condition Variable |
|--------|--------|--------|
| 等待方式 | 不断检查变量 | 阻塞等待通知 |
| CPU 消耗 | 持续占用 CPU | 等待时通常不占用 CPU |
| 同步安全性 | 普通共享变量存在数据竞争 | 正确使用时安全 |
| 适用情况 | 特定的极短等待场景 | 一般线程同步场景 |

条件变量本身并不是一个布尔变量。真正的条件是 `ready == 1`，条件变量负责等待和通知。

---

## 27.5 Compiling and Running（编译与运行）

示例源码　[线程创建](hello.c) · [参数传递](args.c) · [返回值](result.c) · [计数器](counter.c) · [条件变量](condition.c) · [立即尝试](trylock.c) · [限时等待](timedlock.c)

在你的 WSL Ubuntu 环境中，可以这样编译：

```bash
gcc test.c -o test -Wall -Wextra -pthread
```

运行：

```bash
./test
```

如果需要 GDB 调试：

```bash
gcc test.c -o test -g -Wall -pthread
gdb ./test
```

如果需要检查数据竞争，可以尝试 ThreadSanitizer：

```bash
gcc test.c -o test -g -fsanitize=thread -pthread
./test
```

其中：

| 参数 | 含义 |
|--------|--------|
| `-pthread` | 启用 POSIX 线程相关的编译和链接支持 |
| `-Wall` | 启用常见编译警告 |
| `-Wextra` | 启用额外警告 |
| `-g` | 生成调试信息 |
| `-fsanitize=thread` | 检测线程数据竞争 |

---

## 27.6 Summary（总结）

本章建立了多线程编程的基本 API 体系。教材后续章节会进一步解释锁和条件变量的底层实现与使用方式。

| 机制 | 解决的问题 |
|--------|--------|
| Thread Creation | 如何创建线程 |
| Thread Join | 如何等待线程结束 |
| Mutex | 如何保护共享资源 |
| Condition Variable | 如何等待某个条件成立 |

教材还强调初始化同步对象、检查 API 返回值、注意指针生命周期以及尽量减少不必要的线程交互。

为了突出核心机制，上面的部分教学代码省略了 Pthread API 的错误处理，正式项目中应当检查返回值。

---

## 七、实践实验

以下是我为这一章设计的补充实验，并非教材原题。

### 实验 1：删除 pthread\_join()

将两个 `pthread_join()` 删除，多次运行程序。

观察主线程提前结束时，其他线程是否有机会完成任务。

### 实验 2：比较有锁和无锁的 counter

使用两个线程分别执行 100 万次 `counter++`。

分别测试以下四种情况：

| 实验 | volatile | Mutex |
|--------|--------|--------|
| A | 无 | 无 |
| B | 有 | 无 |
| C | 无 | 有 |
| D | 有 | 有 |

预期 C、D 在 API 调用成功的情况下始终得到 2000000，而 A、B 存在数据竞争。

### 实验 3：比较锁的粒度

细粒度加锁：

```c
for (int i = 0; i < 1000000; i++) {
    pthread_mutex_lock(&lock);
    counter++;
    pthread_mutex_unlock(&lock);
}
```

粗粒度加锁：

```c
pthread_mutex_lock(&lock);

for (int i = 0; i < 1000000; i++) {
    counter++;
}

pthread_mutex_unlock(&lock);
```

使用：

```bash
time ./test
```

比较运行时间，思考锁操作开销和并行程度之间的关系。

### 实验 4：查询 Linux 手册

```bash
man 3 pthread_create
man 3 pthread_join
man 3 pthread_mutex_lock
man 3 pthread_cond_wait
man 3 pthread_cond_signal
```

这些都是 POSIX 线程库接口，所以这里使用 `man 3`。

## 八、与 COMS 4118 的关系


不过需要区分用户空间的 Pthreads 与 Linux Kernel 中的同步机制：

| 用户空间 | Linux Kernel |
|--------|--------|
| `pthread_create()` | `kthread_run()` |
| `pthread_mutex_lock()` | `mutex_lock()` |
| `pthread_mutex_unlock()` | `mutex_unlock()` |
| Pthread Spinlock | `spin_lock()` |
| Condition Variable | Wait Queue 等等待机制 |

它们在概念上有相似之处，但不能直接互换。

**本章需要重点掌握的三个知识点：**

1. 线程共享地址空间，但拥有独立的 Stack 和寄存器上下文。
2. Mutex 保护临界区，防止共享数据发生竞争。
3. Condition Variable 实现线程之间的等待与通知。

下一章是第 28 章 Locks，将深入讨论锁本身是如何实现的，包括 Test-And-Set、Compare-And-Swap、Spinlock 等重要机制。