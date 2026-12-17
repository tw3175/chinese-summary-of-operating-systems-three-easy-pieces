这是 OSTEP（《Operating Systems: Three Easy Pieces》）的第 5 章：

# Chapter 5 — Interlude: Process API（进程 API）

上一章讲的是**什么是进程**，这一章讲的是**如何通过 C 语言创建、执行和管理进程**。

这一章开始涉及真正的 Linux C Programming，也是学习 Linux 系统编程非常重要的一章。

三个最核心的函数：

- `fork()`：创建子进程。
- `wait()`：等待子进程结束。
- `exec()`：将当前进程中的程序替换为另一个程序。

## 一、章节目录

原文共 15 页，包含 7 个正文小节以及课后编程练习。

| 小节 | 内容 | PDF 页码 | 重要程度 |
|--------|--------|--------|--------|
| 5.1 | `fork()` 系统调用 | 1–4 | ★★★★★ |
| 5.2 | `wait()` 系统调用 | 4 | ★★★★★ |
| 5.3 | `exec()` 系统调用 | 4–6 | ★★★★★ |
| 5.4 | 为什么这样设计 API | 6–8 | ★★★★★ |
| 5.5 | 进程控制与用户权限 | 8–9 | ★★★★ |
| 5.6 | 常用 Linux 工具 | 9–10 | ★★★★ |
| 5.7 | 总结 | 10 | ★★★ |

## 二、核心内容讲解

### 5.1 fork()：创建子进程

```c
#include <stdio.h>
#include <unistd.h>

int main() {
    int rc = fork();

    if (rc < 0) {
        printf("Failed\n");
    } else if (rc == 0) {
        printf("Child\n");
    } else {
        printf("Parent\n");
    }

    return 0;
}
```

`fork()` 最特殊的地方在于：**调用一次，成功时返回两次。**

![fork() 后父进程得到子进程 PID，子进程得到 0](images/fork.svg)

| 返回值 | 含义 |
|--------|--------|
| `rc < 0` | 创建失败 |
| `rc == 0` | 当前是子进程 |
| `rc > 0` | 当前是父进程 |

需要理解：

- 子进程不会从 `main()` 重新执行。
- 父子进程拥有各自独立的地址空间。
- 父子进程谁先运行，由 Scheduler 决定。

#### 实验观察：为什么调试时总是先看到 Child？

同一份代码，使用 VS Code + GDB 手动调试时，几次都先看到 `Child`。在 Ubuntu 终端中直接运行并通过管道统计 1,000 次，结果却反了过来。

| 第一行 | 次数 | 占比 |
| --- | ---: | ---: |
| `Parent` | 993 | 99.3% |
| `Child` | 7 | 0.7% |

**`fork()` 的返回值能区分父子进程，却不能预测哪一行先出现。** 两种顺序都允许，也没有各占 50% 的要求。这组数字只描述本次实验。

调试器可能改变执行时序，终端和管道也可能采用不同的输出缓冲方式。因此，先看到 `Child`，无法证明子进程先获得了 CPU。

[查看实验记录、时序图和 WSL 复现步骤](fork-lab.md)

### 5.2 wait()：等待子进程

```c
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

int main() {
    int rc = fork();

    if (rc < 0) {
        perror("fork");
        return 1;
    } else if (rc == 0) {
        printf("Child\n");
    } else {
        if (wait(NULL) == -1) {
            perror("wait");
            return 1;
        }
        printf("Parent\n");
    }

    return 0;
}
```

![父进程等待子进程退出后继续执行](images/wait.svg)

在两个系统调用成功、子进程正常打印并退出的情况下，输出如下。

```text
Child
Parent
```

#### 1. `wait(NULL)` 中的 `NULL` 是什么意思？

```c
#include <sys/wait.h>
pid_t wait(int *status);
```

**`NULL` 表示不接收子进程的退出状态。** 父进程仍会等待并回收子进程。

| 写法 | 等待哪个子进程 | 是否保存退出状态 |
| --- | --- | --- |
| `wait(NULL)` | 任意一个子进程 | 否 |
| `wait(&status)` | 任意一个子进程 | 是，写入 `int status` |
| `waitpid(rc, NULL, 0)` | PID 为 `rc` 的子进程（`rc > 0`） | 否 |

以上三种调用成功时返回**被回收的子进程 PID**，失败时返回 `-1`。返回值和退出状态是两回事。

#### 2. 父进程阻塞时，Context 发生了什么？

假设父进程先调用 `wait(NULL)`，此时唯一的子进程还没退出。结合[第 4 章的进程状态与内核上下文](../04-process/summary.md)，可以分三步看。

1. **Running → Blocked**　父进程进入内核，发现子进程尚未退出，于是阻塞。切换出去时，内核保存父进程的 Kernel Context，CPU 可以执行其他就绪进程。
2. **Blocked → Ready**　子进程打印 `Child` 后退出，内核唤醒父进程。**被唤醒只表示可以运行**，父进程仍需等待调度。
3. **Ready → Running**　父进程再次获得 CPU，恢复 Kernel Context，从内核中暂停的位置继续执行。回收子进程后，`wait()` 返回用户态，父进程打印 `Parent`。

阻塞期间，父进程不占用 CPU 反复检查子进程是否退出，因此没有忙等待（Busy Waiting）。如果子进程在父进程调用 `wait()` 前已经退出，父进程可以直接回收它，无须阻塞。

#### 3. 易错点：父进程先运行，能先打印 Parent 吗？

**父进程可以先运行，但在这个例子中只能后打印。** `wait()` 约束的是打印语句的执行顺序，父子进程谁先获得 CPU 仍由调度器决定。

[重复 1,000 次实验](fork-lab.md)时，若每次系统调用成功、子进程正常打印并退出，预期首行统计为 `1000 Child`。5.1 展示了输出顺序的**非确定性（Non-determinism）**，这里通过 `wait()` 实现了**进程同步（Process Synchronization）**。

**考题变式**　把 `wait(NULL)` 移到 `printf("Parent\n");` 后面，还能保证先看到 `Child` 吗？不能。父进程在等待之前就可能已经打印了 `Parent`。

### 5.3 exec()：执行另一个程序

```c
#include <unistd.h>
#include <stdio.h>

int main() {
    char *args[] = {"ls", "-l", NULL};

    execvp(args[0], args);

    perror("execvp failed");
    return 1;
}
```

![exec() 替换程序映像，进程 PID 保持不变](images/exec.svg)

注意：

- `exec()` 不创建新进程。
- PID 保持不变。
- 原程序的代码、数据、堆、栈被新的程序映像替换。
- 成功执行的 `exec()` 不会返回。

### 5.4 为什么 fork() 和 exec() 要分开？

这是理解 Linux Shell 的关键。

假设你在终端输入：

```bash
ls -l
```

Shell 的基本工作过程如下：

![Shell 启动前台命令，父进程等待，子进程执行 ls](images/shell.svg)

分开设计的好处是，可以在 `fork()` 和 `exec()` 之间修改子进程的运行环境。

例如实现：

```bash
ls -l > output.txt
```

或者：

```bash
ls -l | wc -l
```

这就引出了两个重要概念：

**Redirection（重定向）**：将输出发送到文件，而不是屏幕。

**Pipe（管道）**：将一个进程的输出作为另一个进程的输入。

![ls 的标准输出经内核管道送入 wc 的标准输入](images/pipe.svg)

这里还会接触 File Descriptor（文件描述符）。

| fd | 名称 | 默认用途 |
|--------|--------|--------|
| 0 | stdin | 标准输入 |
| 1 | stdout | 标准输出 |
| 2 | stderr | 标准错误输出 |

### 5.5 Process Control and Users

介绍如何控制进程，以及 Linux 的用户权限。

| 操作 | 作用 |
|--------|--------|
| `kill()` | 向进程发送信号 |
| `signal()` | 设置进程的信号处理方式 |
| `Ctrl+C` | 发送 SIGINT |
| `Ctrl+Z` | 发送 SIGTSTP |
| `fg` | 将任务恢复到前台 |
| `root` | 超级用户 |

注意 `kill()` 不一定意味着终止进程，它本质上是发送信号。

### 5.6 Useful Tools

介绍常见的 Linux 进程管理命令。

| 命令 | 用途 |
|--------|--------|
| `ps` | 查看进程 |
| `top` | 实时查看进程及资源占用 |
| `kill` | 发送信号 |
| `killall` | 按名称向进程发送信号 |
| `man` | 查看使用手册 |

例如：

```bash
man 2 fork
man 2 wait
man 2 execve
man 2 open
man 2 pipe
```

`man 2` 指的是 Linux 手册中的系统调用部分。

## 三、本章学习检查清单

### Chapter 5 掌握进度

- [ ] 理解 fork() 的三个返回值
- [ ] 理解父子进程的执行顺序
- [ ] 能解释为什么父进程先运行，仍可能先看到 Child
- [ ] 理解父子进程的独立地址空间
- [ ] 能够使用 wait() 和 waitpid()
- [ ] 能够使用 execvp()
- [ ] 理解 Shell 如何执行命令
- [ ] 理解文件描述符 fd
- [ ] 理解输出重定向 >
- [ ] 理解管道 |
- [ ] 理解 Signal 和进程控制
- [ ] 能够使用 man 查询系统调用

## 四、这一章需要掌握哪些 C 语言函数？

| 函数 | 重要程度 |
|--------|--------|
| `fork()` | ★★★★★ |
| `execvp()` | ★★★★★ |
| `wait()` | ★★★★★ |
| `waitpid()` | ★★★★★ |
| `open()` | ★★★★★ |
| `close()` | ★★★★★ |
| `pipe()` | ★★★★★ |
| `getpid()` | ★★★★ |
| `kill()` | ★★★★ |
| `exit()` | ★★★★ |
| `strdup()` | ★★★ |

## 五、与 COMS 4118 的关系

你之前接触过的系统调用、Scheduler、文件描述符等知识，都可以从这里重新建立基础。

但要注意两个层次的区别：

| 本章学习内容 | COMS 4118 内核编程 |
|--------|--------|
| 使用系统调用 | 实现系统调用 |
| User Space | Kernel Space |
| 使用 `fork()` | 理解内核如何创建进程 |
| 使用 `open()` | 理解内核如何管理文件 |
| 使用进程 | 实现进程管理机制 |

**建议学习时间：3–5 小时（估计）。**

这一章的代码最好全部亲手编写、编译和运行，而不是仅仅阅读。它是从操作系统理论走向 Linux C 系统编程的第一步。

下一章：[Chapter 6 — Limited Direct Execution（受限直接执行）](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-mechanisms.pdf)，将正式进入用户态、内核态、Trap、System Call、Context Switch 等核心机制。

---

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-api.pdf) · [返回目录](../../README.md)
