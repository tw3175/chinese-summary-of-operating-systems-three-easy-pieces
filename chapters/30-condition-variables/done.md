# `done`、`cond` 和 `mutex` 各自做什么？

[返回第 30 章](summary.md) · [完整示例](done.c)

**`cond` 是条件变量，`done == 1` 才是主线程继续执行的条件。** `&cond` 把条件变量的地址传给线程库。线程库不会替你检查 `done`。

```c
int done = 0;
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
```

| 变量 | 类型 | 作用 |
| --- | --- | --- |
| done | 共享状态变量 | 记录子线程是否完成任务 |
| done == 1 | Condition | 主线程等待的条件 |
| cond | Condition Variable | 管理线程的等待与唤醒 |
| mutex | Mutex Lock | 保护共享变量 done |

所以，真正的 Condition Variable 是 cond，而不是 done。

### 具体执行过程

假设主线程先执行，子线程后执行。

### 第一步：主线程发现条件不成立

```c
while (done == 0) {
    pthread_cond_wait(&cond, &mutex);
}
```

此时主线程已经持有互斥锁。调用 `pthread_cond_wait()` 时，释放锁与进入等待是原子操作。

### 第二步：子线程修改条件并发送通知

```c
pthread_mutex_lock(&mutex);
done = 1;
pthread_cond_signal(&cond);
pthread_mutex_unlock(&mutex);
```

这里实际上做了两件独立的事情：

- done = 1：修改共享状态，使条件成立。
- pthread_cond_signal(&cond)：通知正在等待 cond 的线程。

&cond 是条件变量的地址，不是传递给主线程的消息内容。

### 第三步：主线程被唤醒

```c
while (done == 0) {
    pthread_cond_wait(&cond, &mutex);
}
```

主线程被唤醒后，重新获取 mutex，随后 pthread_cond_wait() 返回。

然后重新判断 done == 0。

此时 done == 1，所以退出 while 循环。

### 最关键的区别

主线程被唤醒后要重新获得锁，检查 `done == 1` 才能退出循环。`signal()` 本身不会释放互斥锁。

假如子线程只执行：

```c
pthread_cond_signal(&cond);
```

却没有执行：

```c
done = 1;
```

那么主线程即使被唤醒，也会发现 done == 0，于是再次进入睡眠。

你可以这样记忆：

- done：事情办完了吗？
- cond：有变化了，通知我一下。
- mutex：保证检查和修改状态的过程是线程安全的。

另外，这里是父线程（主线程）和子线程，而不是父进程和子进程。它们属于同一个进程，共享全局变量 done、mutex 和 cond。
