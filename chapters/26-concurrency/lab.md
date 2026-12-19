# 线程编程答疑与 WSL 实测

[第 26 章正文](summary.md) · [hello.c](hello.c) · [counter.c](counter.c) · [逐步模拟](simulator.html)

## 1. 全局变量写在 main 外，fork 后共享吗？

普通全局变量 `int x = 100;` 在 fork 后有两份逻辑独立的副本。子进程写入 200，父进程等它退出后仍读到 100。即使两个进程打印的地址相同，它们也可以映射到不同的物理页。[第 23 章对照实验](../23-complete-vm/lab.md)解释了 COW 和 MAP_SHARED 的区别。

![进程的私有页面](images/fork.svg)

同一个进程内的两个线程访问同一个普通全局变量。工作线程写入 200 后，主线程成功 join 它再读取，就能看到 200。若两个线程同时修改，需要同步。

![线程共享同一页表](images/threads.svg)

## 2. 在哪里编译 pthread 程序？

在 WSL 终端进入本章目录。若 VS Code 编辑器提示找不到 pthread.h，检查窗口是否连接 WSL，C/C++ 扩展是否在 WSL 中启用，编译器路径是否指向 Linux GCC。先用终端确认实际编译结果。

~~~bash
pwd
which gcc
gcc -Wall -Wextra -pthread hello.c -o hello
./hello
~~~

本次打印顺序为 main: begin、A、B、main: end。两次 create 的先后不保证 A 先于 B 打印。

## 3. void *mythread(void *arg) 是函数指针吗？

~~~c
void *mythread(void *arg) {
    printf("%s\n", (char *)arg);
    return NULL;
}
void *(*fp)(void *) = mythread;
pthread_create(&p1, NULL, fp, "A");
~~~

第一段带函数体，是函数定义。第二句中 `(*fp)` 声明指向这类函数的指针。第三句把入口交给线程库，也可以直接传 `mythread`。写成 `mythread("A")` 会在当前线程立即调用它。

| 写法 | 含义 |
| --- | --- |
| `void f(void)` | 不返回值，不接收参数 |
| `void *arg` | 通用对象指针，传递地址，不携带所指对象的类型 |
| `void *` 返回值 | 返回对象地址，或用 NULL 表示不传回结果 |

`%s` 要求以零结尾的字符序列。示例传入字符串字面量，生命周期足够长，不应修改。若传入 int 的地址，请用 `*(int *)arg` 取值。不要返回已经退出的线程栈上局部变量的地址。

## 4. 两个 join 可以删吗？

![线程创建与等待](images/join.svg)

删掉仍然能编译，但 main 返回会结束整个进程，工作线程可能尚未开始。只 join 第一个线程也不能保证第二个执行完。两个 join 保证 main: end 在二者完成后打印，不规定 A 和 B 的相对顺序。

- `pthread_join(t, NULL)` 等待指定线程并回收其可连接状态，NULL 表示忽略返回值。
- `wait(NULL)` 等待并回收一个已退出的子进程。
- 主线程调用 `pthread_exit(NULL)` 可以让其他线程继续执行，但不能替代需要取得结果或安排后续逻辑的 join。无需等待的线程可采用 detached 模式。

## 5. 锁放在 main 还是 worker？

![两个线程共用一把锁](images/shared-lock.svg)

**锁对象要共享，加锁和解锁放在访问临界区的代码里。** 函数声明由 pthread.h 提供。下面的锁对象在文件作用域初始化，两个 worker 都拿同一把锁。

~~~c
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int counter;

void *worker(void *arg) {
    (void)arg;
    for (int i = 0; i < 10000000; ++i) {
        pthread_mutex_lock(&lock);
        ++counter;
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}
~~~

也可以在 main 中创建一个锁并通过参数传递其地址，只要所有线程拿到同一个对象，且 join 完成后才销毁。每个 worker 自建一把锁不能互斥。主线程拿着工作线程需要的锁等待 join，可能死锁。

把锁放在整个循环外也能保护计数，但两个循环将串行执行。若只关心最终总数，可先在线程局部累加，最后各加锁合并一次。单个计数器也可用 C11 原子加法。

**volatile** 限定对对象的访问，不提供线程间同步。它不能把读、加、写变成一个原子操作。所有访问均由同一把锁保护时，普通 int 就够了。

## 6. 两个线程各加 1000 万次

~~~bash
gcc -O0 -g -Wall -pthread counter.c -o race
gcc -O0 -g -Wall -pthread -DMUTEX counter.c -o mutex
gcc -O0 -g -Wall -pthread -DATOMIC counter.c -o atomic
for i in {1..10}; do ./race; done
taskset -c 0 ./race
./mutex
./atomic
~~~

| WSL 测试 | 实测结果 |
| --- | --- |
| 无锁 volatile，10 次 | 最小 10,708,411，最大 12,691,604 |
| 无锁，绑定 CPU 0，1 次 | 20,000,000 |
| 共享互斥锁，1 次 | 20,000,000 |
| atomic_fetch_add，1 次 | 20,000,000 |

无锁版故意包含 C 数据竞争，行为未定义。某次输出正确不能验证线程安全。下一个实验在模拟指令层面固定执行顺序，避免根据 C 程序的某次输出推断指令交错。

## 7. x86.py 单核复现

在教材 threads-intro 目录下执行：

~~~bash
python3 x86.py -p looping-race-nolock.s -t 2 -a bx=1,bx=1 -M 2000 -i 2 -c
~~~

| 执行顺序 | 操作 | 地址 2000 的值 |
| --- | --- | --- |
| T0 | 读 0，加 1，随后被中断 | 0 |
| T1 | 也读 0，加 1，随后被中断 | 0 |
| T0 | 写回 1 | 1 |
| T1 | 写回 1 | 1 |

本次模拟结果为 1。两个线程各有自己的寄存器，第二次写回覆盖了第一次更新。即使单核只能一次执行一个线程，中断仍可发生在读写之间。

正文八条模拟命令均已运行。loop.s 三组最后的 dx 都是 −1。共享计数器三组的最终内存值依次为 1、6、2。wait-for-me.s 两组均以地址 2000 的值为 1 结束。比较等待成本时应看循环执行了多少次，不能只看终值。
