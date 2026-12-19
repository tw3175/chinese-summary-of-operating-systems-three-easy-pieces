# `pthread_mutex_init()` 和那串大写宏是一个意思吗？

[返回第 29 章](summary.md)

**使用默认属性时，两种写法都得到一把已初始化、尚未上锁的互斥锁。** `pthread_mutex_t` 是类型，`pthread_mutex_lock()` 才是加锁操作。

### 1. 静态初始化（Static Initialization）

```c
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
```

声明锁的同时完成初始化，使用默认属性。

PTHREAD_MUTEX_INITIALIZER 是一个宏（Macro），不是函数。

### 2. 动态初始化（Dynamic Initialization）

```c
pthread_mutex_t lock;
pthread_mutex_init(&lock, NULL);
```

分为两个步骤：

- 声明一个 pthread_mutex_t 类型的变量。
- 调用 pthread_mutex_init() 初始化该变量。

其中 NULL 表示使用默认的 Mutex 属性。

### 3. 为什么教材这里使用 init？

因为锁是结构体的成员：

```c
typedef struct {
    int value;
    pthread_mutex_t lock;
} counter_t;
```

在初始化整个结构体时，顺便初始化其中的锁：

```c
void init(counter_t *c) {
    c->value = 0;
    pthread_mutex_init(&c->lock, NULL);
}
```

这样每个 counter_t 对象都可以拥有自己独立的锁。

### 4. 六个容易混淆的名字

| 语法 | 作用 |
| --- | --- |
| pthread_mutex_t | 锁的数据类型 |
| PTHREAD_MUTEX_INITIALIZER | 静态初始化锁 |
| pthread_mutex_init() | 动态初始化锁 |
| pthread_mutex_lock() | 获取锁 |
| pthread_mutex_unlock() | 释放锁 |
| pthread_mutex_destroy() | 销毁锁 |

初始化不等于加锁。 初始化只是让锁处于可以使用的状态，默认是未上锁的。

通常一把锁只需要初始化一次，但可以反复执行 lock() 和 unlock()。

### 5. 写代码时怎么选？

- 能在定义时确定默认属性，就可以用宏。例如 `counter_t c = { .value = 0, .lock = PTHREAD_MUTEX_INITIALIZER };`。锁放在结构体内也可以这样初始化。
- 运行时逐个构造计数器或需要指定属性时，用 `pthread_mutex_init()`，检查返回值，成功为 0。这里的动态初始化不要求对象在堆上。
- 同一把锁在一次生命周期内只选一种初始化方式。所有线程都不再使用它且锁已释放时，才调用 `pthread_mutex_destroy()`。不要复制已经初始化的互斥锁。
