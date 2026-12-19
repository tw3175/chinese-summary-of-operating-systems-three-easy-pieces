# 第 27 章实验 · 线程怎样把结果交给 main？

[章节笔记](summary.md) · [官方 threads-api 目录](https://github.com/remzi-arpacidusseau/ostep-code/tree/master/threads-api) · [不依赖教材头文件的版本](join_result.c)

**工作线程返回一个地址，主线程告诉 `join` 把这个地址写在哪里。** 前者用 `void *`，后者用 `void **`。

## 1. 先跑三个程序

在官方仓库根目录执行以下命令。保留相邻的 `include/` 目录，Makefile 会用 `-I../include` 查找头文件。

```bash
cd threads-api
make
./thread_create
./thread_create_with_return_args
./thread_create_simple_args
```

| 源文件 | WSL 实测输出（依次两行） | 读代码时先找什么 |
|---|---|---|
| [thread_create.c](https://github.com/remzi-arpacidusseau/ostep-code/blob/master/threads-api/thread_create.c) | `10 20` → `done` | 为什么传 `&args`，却给 join 传 `NULL`？ |
| [thread_create_with_return_args.c](https://github.com/remzi-arpacidusseau/ostep-code/blob/master/threads-api/thread_create_with_return_args.c) | `args 10 20` → `returned 1 2` | 谁分配内存，谁释放？ |
| [thread_create_simple_args.c](https://github.com/remzi-arpacidusseau/ostep-code/blob/master/threads-api/thread_create_simple_args.c) | `100` → `returned 101` | 线程有没有解引用地址 100？ |

## 2. 输入参数为什么能放在主线程栈上？

```c
myarg_t args = {10, 20};
int rc = pthread_create(&p, NULL, mythread, &args);
assert(rc == 0);
(void) pthread_join(p, NULL);
```

`myarg_t` 把两个整数打包成一个对象。第四个参数只传递指针值，线程启动后用 `myarg_t *args = arg;` 取回类型，再读 `args->a`、`args->b`。两个线程共享地址空间，因此工作线程可以通过地址访问主线程栈上的对象。

这里主线程一直等到工作线程结束，期间 `args` 仍在作用域内，也没有被并发改写。若在循环中反复修改同一个结构体并把它的地址交给多个线程，就需要重新考虑同步和生命周期。

`pthread_join(p, NULL)` 仍然等待线程结束，只丢弃线程返回值。前面的 `(void)` 则表示忽略 join 自身的错误码。两者作用不同。

## 3. 重点拆解结构体返回值

![主线程栈、工作线程栈和堆的关系](images/return-0.svg)

工作线程读取输入的 `10, 20`，再单独构造输出。**输出的 1 和 2 是源码直接赋的值**，改动输入不会自动改变它们。

```c
myret_t *rvals = malloc(sizeof(myret_t));
assert(rvals != NULL);
rvals->x = 1;
rvals->y = 2;
return (void *) rvals;
```

线程退出后，其栈上的局部指针变量失效，堆里的结构体仍然存在。C 允许对象指针隐式转换成 `void *`，最后一行也可以写成 `return rvals;`。若改成 `myret_t tmp = {1, 2}; return &tmp;`，线程退出后再解引用该地址就会产生未定义行为。

### 为什么 return 只有一个星号，join 却有两个？

![指针变量的地址与堆对象地址](images/return-1.svg)

以图中的假设地址为例，在主线程成功回收结果后：

| 表达式 | 值 | 含义 |
|---|---|---|
| `&rvals` | `0x1000` | 主线程保存指针的变量所在位置 |
| `rvals` | `0x2000` | 堆上结构体的地址 |
| `rvals->x` | `1` | 结构体中的第一个成员 |

两个函数里的 `rvals` 是两个独立的局部变量。工作线程交出 `0x2000`，主线程提供一个存放地址的位置。可以把 join 的写回动作理解为 `*value_ptr = thread_result;`。

教材写作 `Pthread_join(p, (void **) &rvals);`。这里 `&rvals` 原本是 `myret_t **`。强转二级指针不能保证通过它写入另一类型的指针对象是安全的。自己写 C 时，直接准备类型匹配的接收变量：

```c
void *result = NULL;
int rc = pthread_join(p, &result);
if (rc != 0 || result == NULL) return 1;
myret_t *rvals = result;
printf("returned %d %d\n", rvals->x, rvals->y);
free(rvals);
```

此例约定分配失败时工作线程返回 `NULL`。**即使 join 成功，工作线程也可能返回 NULL。** join 负责等待与取回结果，堆对象由主线程在读完后释放一次。

## 4. 为什么简写版能输出 101？

官方第三个程序把整数 100 转成 `void *`，工作线程再转回整数，加一后按相反方向返回。它没有执行 `*(int *)100`。整数与指针之间的转换依赖实现，而且把 `long long int *` 强转为 `void **` 写入也有类型与大小风险。考试写可移植版本时，优先传真实对象的地址并保证对象活到使用结束。

## 5. 大写 P 从哪里来？

[common_threads.h](https://github.com/remzi-arpacidusseau/ostep-code/blob/master/include/common_threads.h) 把 `Pthread_create` 和 `Pthread_join` 定义为宏，将实际调用放在 `assert(... == 0)` 中。定义 `NDEBUG` 会连调用一起去掉。第一个程序先执行小写的 `pthread_create` 再断言，因而创建动作会保留。

[独立练习版](join_result.c)使用小写 POSIX 接口并检查分配失败。在本章目录执行：

```bash
gcc -Wall -Wextra -Werror -pthread join_result.c -o join_result
./join_result
# args 10 20
# returned 1 2
```

**自测**　若第二个程序改成 `pthread_join(p, NULL)`，还会等待吗？会。但本例中主线程就拿不到堆对象地址了，无法按原来的方式访问或释放它。
