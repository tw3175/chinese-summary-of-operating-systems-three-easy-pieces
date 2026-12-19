# 互斥锁答疑

[返回第 27 章](summary.md) · [下载后打开交互实验](simulator.html)

## `pthread_mutex_init()` 为什么要接收返回值？

`int rc = pthread_mutex_init(&lock, NULL);` 中的 `rc` 是 return code。初始化成功返回 `0`，失败直接返回错误码，可用 `<string.h>` 中的 `strerror(rc)` 查看原因。失败后不能继续使用这把锁。不要把初始化调用写在 `assert()` 里面，定义 `NDEBUG` 后整个表达式都会被移除。

以下讨论普通、非 robust 的互斥锁，示例假设创建与回收线程等辅助调用成功。

这两个函数都是 `pthread_mutex_lock()` 的替代方式，区别在于：**当锁已经被其他线程占用时，当前线程应该怎么办？**

## 1\. pthread\_mutex\_trylock()

函数声明：

```c
int pthread_mutex_trylock(pthread_mutex_t *mutex);
```

| 返回值 | 含义 |
|--------|--------|
| `0` | 成功获取锁 |
| `EBUSY` | 锁已经被占用 |
| 其他非零值 | 其他错误 |

### 完整示例

```c
#include <stdio.h>
#include <pthread.h>
#include <errno.h>

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
    int rc = pthread_mutex_trylock(&lock);

    if (rc == 0) {
        printf("Worker: lock acquired\n");

        pthread_mutex_unlock(&lock);
    } else if (rc == EBUSY) {
        printf("Worker: lock is busy\n");
    }

    return NULL;
}

int main() {
    pthread_t p;

    pthread_mutex_lock(&lock);

    pthread_create(&p, NULL, worker, NULL);
    pthread_join(p, NULL);

    pthread_mutex_unlock(&lock);
    pthread_mutex_destroy(&lock);

    return 0;
}
```

输出：

```text
Worker: lock is busy
```

执行过程：

![trylock 执行流程](images/fig-3.svg)

如果这里将 `pthread_mutex_trylock()` 换成普通的 `pthread_mutex_lock()`，就会产生 Deadlock（死锁）：

- Main 持有锁，等待 Worker 结束。
- Worker 等待 Main 释放锁。
- 两个线程永远无法继续执行。

而 `trylock()` 不会等待，因此这个例子不会发生死锁。

---

## 2\. pthread\_mutex\_timedlock()

函数声明：

```c
int pthread_mutex_timedlock(
    pthread_mutex_t *mutex,
    const struct timespec *abstime
);
```

| 返回值 | 含义 |
|--------|--------|
| `0` | 成功获取锁 |
| `ETIMEDOUT` | 超过截止时间，获取失败 |
| 其他非零值 | 其他错误 |

### 完整示例

假设 Main 持有锁 5 秒，而 Worker 最多愿意等待 2 秒。

```c
#include <stdio.h>
#include <pthread.h>
#include <time.h>
#include <errno.h>
#include <unistd.h>

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
    struct timespec deadline;

    clock_gettime(CLOCK_REALTIME, &deadline);

    deadline.tv_sec += 2;

    printf("Worker: waiting for lock\n");

    int rc = pthread_mutex_timedlock(&lock, &deadline);

    if (rc == 0) {
        printf("Worker: lock acquired\n");

        pthread_mutex_unlock(&lock);
    } else if (rc == ETIMEDOUT) {
        printf("Worker: timeout\n");
    }

    return NULL;
}

int main() {
    pthread_t p;

    pthread_mutex_lock(&lock);

    pthread_create(&p, NULL, worker, NULL);

    sleep(5);

    pthread_mutex_unlock(&lock);

    pthread_join(p, NULL);
    pthread_mutex_destroy(&lock);

    return 0;
}
```

正常调度情况下，输出：

```text
Worker: waiting for lock
Worker: timeout
```

### deadline 是什么？

```c
struct timespec deadline;
```

`timespec` 是一个结构体，包含两个成员：

```c
struct timespec {
    time_t tv_sec;  // 秒
    long tv_nsec;   // 纳秒
};
```

```c
clock_gettime(CLOCK_REALTIME, &deadline);
```

获取当前系统时间。

```c
deadline.tv_sec += 2;
```

将截止时间设置为当前时间之后的两秒。

注意，`pthread_mutex_timedlock()` 接受的是**绝对截止时间，而不是相对等待时长**。

---

## 3\. 三种获取锁的方式对比

[交互实验](simulator.html)可调整持锁时间和等待上限。假设工作线程从第 0 秒开始竞争，主线程第 5 秒解锁，等待上限为 2 秒。

| 调用 | 结果 |
|---|---|
| `lock` | 第 5 秒获得锁 |
| `trylock` | 立即返回 `EBUSY` |
| `timedlock` | 第 2 秒返回 `ETIMEDOUT` |

## 4\. 实际应用场景

| API | 适用场景 |
|--------|--------|
| `pthread_mutex_lock()` | 必须完成当前任务，可以等待 |
| `pthread_mutex_trylock()` | 获取不到锁就先执行其他任务 |
| `pthread_mutex_timedlock()` | 可以等待，但不能超过时间限制 |

例如在高频交易系统中，某个线程需要访问共享数据，但又有严格的延迟要求，就可能考虑使用非阻塞或限时获取锁的机制。当然，这并不意味着这些 API 能保证确定的延迟。

**最重要的一点：只有成功获取锁（`rc == 0`）之后，才能访问受保护的临界区，并在结束时调用 `pthread_mutex_unlock()`。**

## 为什么 main 和 worker 都要加锁？

这里在 `main()` 中加锁，是为了**故意制造锁已经被占用的情况，从而测试 `pthread_mutex_trylock()` 的行为**。

注意，`main()` 和 `worker()` 使用的是同一把全局锁：

```c
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
```

不是两把独立的锁。

### 1\. 执行过程

![主线程与工作线程时序](images/fig-4.svg)

### 2\. 如果删除 main() 中的锁呢？

完全可以。

```c
int main() {
    pthread_t p;

    pthread_create(&p, NULL, worker, NULL);
    pthread_join(p, NULL);

    pthread_mutex_destroy(&lock);

    return 0;
}
```

此时 `worker()` 执行：

```c
int rc = pthread_mutex_trylock(&lock);
```

由于没有其他线程占用锁，因此 `rc == 0`。

输出：

```text
Worker: lock acquired
```

### 3\. 两种情况对比

| 操作 | Main 加锁 | Main 不加锁 |
|--------|--------|--------|
| Worker 尝试获取锁 | 失败 | 成功 |
| `rc` | `EBUSY` | `0` |
| Worker 是否阻塞 | 否 | 否 |

### 4\. 声明锁和获取锁是两回事

```c
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
```

创建并初始化一把锁，此时锁没有被占用。

```c
pthread_mutex_lock(&lock);
```

当前线程获取这把锁。

```c
pthread_mutex_trylock(&lock);
```

当前线程尝试获取同一把锁。

```c
pthread_mutex_unlock(&lock);
```

当前线程释放自己持有的锁。

**所以，正常情况下，如果 `main()` 不需要访问共享资源，就不需要在 `main()` 中加锁。这里纯粹是为了演示 `trylock()` 获取失败的情况。**



## WSL 实测

用 `gcc -Wall -pthread trylock.c -o trylock` 编译后运行 `./trylock`，输出 `Worker: lock is busy`。同样编译运行 [timedlock.c](timedlock.c)，本次先输出 `Worker: waiting for lock`，随后输出 `Worker: timeout`。对比 [trylock.c](trylock.c) 时留意 `join` 的位置。限时示例中主线程睡眠约 5 秒后先解锁，再回收工作线程。
