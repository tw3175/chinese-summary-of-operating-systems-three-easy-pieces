# OSTEP 第 29 章：Lock-based Concurrent Data Structures

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/threads-locks-usage.pdf) · [上一章](../28-locks/summary.md) · [下载交互实验](simulator.html) · [互斥锁初始化答疑](mutex-init.md)

上一章 Threads: Locks 主要讲解如何实现锁，包括 Test-and-Set、Compare-and-Swap（CAS）、Spinlock 等。

这一章则讨论如何使用锁，将普通的数据结构改造成线程安全（Thread-safe）的数据结构，同时尽可能提高并发性能。

**怎样让多个线程并行工作，同时保证共享数据始终符合预期？**

## 29.1 Concurrent Counters（并发计数器）

### 1. 普通计数器

```c
typedef struct {
    int value;
} counter_t;

void increment(counter_t *c) {
    c->value++;
}
```

这个数据结构在单线程环境中没有问题，但在多线程环境中，c->value++ 并不是原子操作。

它可能包含三个步骤：

```assembly
load value
add 1
store value
```

两个线程可能读到同一个旧值，各自加一再写回，丢失一次更新。普通 C 变量发生数据竞争时行为未定义，这只是其中一种可能。

### 2. 使用 Mutex

```c
typedef struct {
    int value;
    pthread_mutex_t lock;
} counter_t;

void init(counter_t *c) {
    c->value = 0;
    pthread_mutex_init(&c->lock, NULL);
}

void increment(counter_t *c) {
    pthread_mutex_lock(&c->lock);
    c->value++;
    pthread_mutex_unlock(&c->lock);
}

int get(counter_t *c) {
    pthread_mutex_lock(&c->lock);
    int value = c->value;
    pthread_mutex_unlock(&c->lock);
    return value;
}
```

即使 `get()` 只读，也要和写入者使用同一把锁。`pthread_mutex_init(&c->lock, NULL)` 初始化当前对象的锁，`pthread_mutex_lock(&c->lock)` 才会获取它。参见 [两种初始化写法](mutex-init.md)。示例省略部分错误处理。

这种设计保证了正确性，但是存在性能问题：所有线程竞争同一把锁，无法充分利用多核 CPU。

### 3. Approximate Counter（近似计数器）

解决方法是将一个全局计数器拆分为多个局部计数器。

每个 CPU 优先更新自己的计数器，达到阈值 S 后再汇总至全局计数器。

下面的 `counter_t` 与单锁版不同，包含全局值 `global`、全局锁 `glock`、局部数组 `local`、对应的锁数组 `llock` 和阈值 `threshold`。`cpu` 是有效的分片下标。

```c
void update(counter_t *c, int cpu, int amt) {
    pthread_mutex_lock(&c->llock[cpu]);

    c->local[cpu] += amt;

    if (c->local[cpu] >= c->threshold) {
        pthread_mutex_lock(&c->glock);

        c->global += c->local[cpu];
        c->local[cpu] = 0;

        pthread_mutex_unlock(&c->glock);
    }

    pthread_mutex_unlock(&c->llock[cpu]);
}
```

这里存在一个 Trade-off（权衡）：

| 阈值 S | 准确性 | 并发性能 |
| --- | --- | --- |
| 较小 | 高 | 较低 |
| 较大 | 较低 | 高 |

### 近似计数器交互实验

[下载后打开模拟器](simulator.html#counter)，将 S 调到 5，给四个分片各加 4 次。此时全局读数为 0，实际累计 16。再给任一分片加一次，全局值变成 5，误差降到 12。

对于 N 个局部计数器、每次递增 1 的情况，最大误差为：

**最大误差 = N × (S − 1)**。这里比较每次更新完成后、尚未主动汇总时的状态。每个局部最多留有 S − 1 次增量。S = 1 时每次都汇总。若要读取精确总数，可以在所有更新线程结束后加上各分片余量。

这种思想在高性能多核系统中非常有价值。

## 29.2 Concurrent Linked Lists（并发链表）

### 1. Coarse-grained Locking（粗粒度锁）

给整个链表设置一把锁。

```c
typedef struct node {
    int key;
    struct node *next;
} node_t;

typedef struct {
    node_t *head;
    pthread_mutex_t lock;
} list_t;
```

插入操作：

```c
int List_Insert(list_t *L, int key) {
    pthread_mutex_lock(&L->lock);

    node_t *new = malloc(sizeof(node_t));

    if (new == NULL) {
        pthread_mutex_unlock(&L->lock);
        return -1;
    }

    new->key = key;
    new->next = L->head;
    L->head = new;

    pthread_mutex_unlock(&L->lock);
    return 0;
}
```

这里有两个问题：

- malloc() 失败时，必须记得释放锁。
- malloc() 和初始化新节点实际上不需要占用链表的锁。

### 2. 缩小 Critical Section（临界区）

可以改成：

```c
int List_Insert(list_t *L, int key) {
    node_t *new = malloc(sizeof(node_t));

    if (new == NULL)
        return -1;

    new->key = key;

    pthread_mutex_lock(&L->lock);

    new->next = L->head;
    L->head = new;

    pthread_mutex_unlock(&L->lock);
    return 0;
}
```

真正需要保护的只有：

```c
new->next = L->head;
L->head = new;
```

因为只有这里涉及共享链表状态，而之前的新节点尚未被其他线程访问。

锁应该保护共享状态，而不是无差别地保护整个函数。

### 答疑：锁的粒度和临界区大小有什么区别？

**锁的粒度（Lock Granularity）看一把锁保护哪些共享资源。临界区大小（Critical Section Size）看持锁期间做多少工作。** 数据对象的数量可以帮助判断粒度，但一个对象也可能是一整张哈希表。这里的保护范围和 C 变量的词法作用域无关。

假设有四个独立计数器，线程 A 只更新 `data1`，线程 B 只更新 `data4`。

```c
// 粗粒度：四个计数器共用 lock。A 和 B 必须轮流执行。
// 线程 A
pthread_mutex_lock(&lock);
data1++;
pthread_mutex_unlock(&lock);

// 线程 B
pthread_mutex_lock(&lock);
data4++;
pthread_mutex_unlock(&lock);
```

```c
// 细粒度：每个计数器有自己的锁。A 和 B 可以并行。
// 线程 A
pthread_mutex_lock(&lock1);
data1++;
pthread_mutex_unlock(&lock1);

// 线程 B
pthread_mutex_lock(&lock4);
data4++;
pthread_mutex_unlock(&lock4);
```

两种方案中，每个临界区都只执行一次自增。改变的是哪些操作必须互相等待。锁本身不会识别受保护的数据，所有访问同一共享数据的路径都要遵守一致的加锁规则。

| 比较项 | 粗粒度锁 | 细粒度锁 |
|---|---|---|
| 单把锁的保护范围 | 整个结构 | 单个节点、桶或分片 |
| 锁数量与管理成本 | 通常较低 | 通常较高 |
| 竞争与并行度 | 独立操作也可能排队 | 操作分散时竞争较少，热点仍会排队 |
| 实现与死锁风险 | 较易推理 | 跨多个对象时要协调加锁顺序，避免循环等待 |

**回看上面的链表插入。** 把 `malloc()` 和新节点初始化移到锁外，整条链表仍共用一把锁。临界区缩短了，粒度没变。下一节改为每个节点一把锁，粒度才变细。

**自测**　如果要求读者看到四个计数器同时更新后的结果，能否逐个加锁、更新、解锁？不能保证。读者可能看到一部分新值和一部分旧值。可以让整组读写都使用同一把锁，或让整组操作按固定顺序拿齐相关锁再访问数据。

### 3. Hand-over-hand Locking（交替加锁）

又称 Lock Coupling，属于 Fine-grained Locking（细粒度锁）。

不是给整个链表设置一把锁，而是给每个节点设置一把锁。

[七步演示](simulator.html#list)展示从 A 走到 C 时手中有哪些锁。若先放开 A 再锁 B，其他线程可能在空档中删除并释放 B。

关键顺序是：

```c
pthread_mutex_lock(&next->lock);
pthread_mutex_unlock(&curr->lock);
curr = next;
```

先获得下一个节点的锁，再释放当前节点的锁。

不过，频繁获取和释放锁也有开销，因此这种设计未必比单锁链表更快。

## 29.3 Concurrent Queues（并发队列）

教材介绍了 Michael and Scott 的双锁队列。

队列有两个操作：

- Enqueue：从尾部插入。
- Dequeue：从头部删除。

既然两个操作发生在不同位置，就可以分别使用两把锁。

数据结构：

```c
typedef struct {
    node_t *head;
    node_t *tail;

    pthread_mutex_t head_lock;
    pthread_mutex_t tail_lock;
} queue_t;
```

### Dummy Node（哨兵节点）

这是这个队列设计中最巧妙的部分。

初始化时，即使队列为空，也分配一个节点：

```c
node_t *tmp = malloc(sizeof(node_t));
tmp->next = NULL;

q->head = tmp;
q->tail = tmp;
```

入队时在 tail 后面添加新节点。

出队时读取 head->next 的值，删除旧的 dummy node，并将下一个节点作为新的 dummy node。

```text
初始     head, tail → [dummy] → NULL
入队 7   head → [dummy] → [7] ← tail
入队 9   head → [dummy] → [7] → [9] ← tail
出队 7   head → [新 dummy，原 7] → [9] ← tail
出队 9   head, tail → [新 dummy，原 9] → NULL
```

每次成功出队释放旧哨兵，返回下一节点中的值。判空只需检查 `head->next == NULL`。

这样就不需要在普通出队操作中修改 tail。

需要注意，教材中的双锁队列是算法示意。严格按照现代 C 内存模型实现时，跨两把锁访问的共享 next 指针还需要适当的原子操作与内存序保证，不能直接认为教材代码是生产级实现。

## 29.4 Concurrent Hash Tables（并发哈希表）

哈希表天然适合细粒度锁。

因为哈希表由多个 Bucket（桶）组成，不同的 key 可能映射到不同的桶。

不同桶拥有独立的锁，因此访问不同桶的线程不必相互等待。

可以直接复用之前实现的线程安全链表：

```c
#define BUCKETS 101

typedef struct {
    list_t lists[BUCKETS];
} hash_t;

int Hash_Insert(hash_t *H, int key) {
    int bucket = key % BUCKETS;
    return List_Insert(&H->lists[bucket], key);
}

int Hash_Lookup(hash_t *H, int key) {
    int bucket = key % BUCKETS;
    return List_Lookup(&H->lists[bucket], key);
}
```

这里假设 key 为非负整数，且每个桶的链表和锁均已初始化。例如 1 和 102 都落入桶 1，需要竞争同一把锁。2 落入桶 2，可以独立操作。

相比于整个哈希表共用一把锁，这种方式可以减少锁竞争。但如果大量 key 映射到同一个桶，仍然会出现性能瓶颈。

## 29.5 Summary（总结）

本章主要涉及以下设计思想。

| 英文术语 | 中文 | 核心思想 |
| --- | --- | --- |
| Thread Safety | 线程安全 | 保证并发访问的正确性 |
| Lock Contention | 锁竞争 | 多个线程竞争同一把锁 |
| Scalability | 可扩展性 | 利用更多 CPU 提高吞吐量 |
| Coarse-grained Locking | 粗粒度锁 | 整个结构共用一把锁 |
| Fine-grained Locking | 细粒度锁 | 不同部分使用不同的锁 |
| Lock Coupling | 交替加锁 | 先获取下一把锁，再释放当前锁 |
| Approximate Counter | 近似计数器 | 局部更新，批量汇总 |
| Dummy Node | 哨兵节点 | 简化边界条件和并发操作 |

## 对 COMS 4118 的重要程度

以下按复习价值排序。

| 知识点 | 建议优先级 |
| --- | --- |
| Race Condition | ★★★★★ |
| Critical Section | ★★★★★ |
| Mutex 的正确使用 | ★★★★★ |
| 锁的粒度 | ★★★★★ |
| Lock Contention | ★★★★☆ |
| Approximate Counter | ★★★☆☆ |
| Hand-over-hand Locking | ★★★☆☆ |
| 双锁队列与 Dummy Node | ★★★☆☆ |
| 并发哈希表完整实现 | ★★☆☆☆ |

这是根据操作系统知识的重要性给出的复习建议，并非已确认的本学期期末考试范围。

这一章不需要像学习数据结构课程一样，把所有数据结构重新实现一遍。 你已经有算法和数据结构基础，重点应该放在共享状态、锁的作用范围、并发正确性以及性能之间的关系上。

对于你长期想做的 HFT Quant Developer，这一章的锁竞争、局部计数、减少共享状态等思想也很有实际价值。

下一章 Condition Variables（条件变量） 更值得你投入时间，因为它将进一步涉及线程休眠、唤醒、线程间同步以及经典的 Producer-Consumer Problem。
