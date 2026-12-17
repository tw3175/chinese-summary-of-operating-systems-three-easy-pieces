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

[进程创建](#fork-notes) · [等待与同步](#wait-notes) · [程序替换](#exec-notes) · [重定向与管道](#shell-notes) · [信号与回调](#signal-notes) · [手册查询](#man-notes)

**配套实验**　[官方 cpu-api 源码逐题讲解](cpu-api-lab.md) · [p1 创建](cpu-api-lab.md#p1) · [p2 等待](cpu-api-lab.md#p2) · [p3 替换](cpu-api-lab.md#p3) · [p4 重定向与断言](cpu-api-lab.md#p4)

## 二、核心内容讲解

<a name="fork-notes"></a>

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
| `rc < 0` | 创建失败，原进程得到 `-1` |
| `rc == 0` | 当前是子进程 |
| `rc > 0` | 当前是父进程，返回值为子进程 PID |

需要理解：

- 子进程不会从 `main()` 重新执行。
- 父子进程拥有各自独立的地址空间。
- 父子进程谁先运行，由 Scheduler 决定。

#### 为什么从同一个位置继续，却走进不同的分支？

假设原进程的 PID 为 1000，子进程的 PID 为 1001。父进程中 `rc == 1001`，子进程中 `rc == 0`。**子进程的 PID 仍然是 1001**，它可以通过 `getpid()` 查到自己的 PID。

<details>
<summary>查看 PID、返回值与输出的对应关系</summary>

![父进程的 rc 为 1001，子进程的 rc 为 0](images/fork-pid.svg)

</details>

以普通 Linux x86-64 的系统调用返回现场为例，先看用户态寄存器。下表比较的是刚返回时的初始值，后续的库函数和用户代码还会修改它们。

| 寄存器 | 父子进程的初始关系 | 对程序的影响 |
| --- | --- | --- |
| `RIP`（指令指针） | 返回到相同的用户态指令位置 | 都沿着原程序继续执行 |
| `RSP`（用户栈指针） | 虚拟地址数值相同 | 两边各有自己的用户栈，可以独立修改局部变量 |
| `RAX`（返回值） | 父进程得到子进程 PID，子进程得到 0 | `rc` 得到不同的值，`if` 判断走向不同分支 |

**同一个虚拟地址，不代表共享同一个可写变量。** Linux 通常对私有可写页使用写时复制（Copy-on-Write，COW）。父子进程起初可以共用物理页，写入时由内核按需分开。显式建立的共享映射另当别论。

#### 进程的哪些部分复制，哪些独立，哪些共享？

| 资源 | 普通 `fork()` 成功后的关系 |
| --- | --- |
| PID、`task_struct`、内核栈 | 父子进程各自独立 |
| 用户寄存器现场（Trap Frame） | 子进程获得一份副本，返回值等字段有调整 |
| 内核上下文（Kernel Context） | 内核为子进程准备首次运行的入口和栈，父进程保留自己的执行现场 |
| 用户栈、堆和普通全局变量 | 初始内容相同，各自在独立虚拟地址空间中使用 |
| 只读代码 | 可以共享物理页 |
| 文件描述符表 | 各有一份表，继承的对应表项引用同一个打开文件描述（open file description），可共享文件偏移量 |

![父子进程的内核栈、寄存器现场和打开文件描述](images/fork-context.svg)

例如，父进程先打开一个普通文件再 `fork()`。子进程读走 10 字节后，父进程再读会从新的偏移量开始。子进程关闭自己的 fd，父进程那份 fd 仍然有效。

<details>
<summary>联系第 4 章：内核怎样让子进程返回 0？</summary>

Linux x86 的 [copy_thread() 实现](https://github.com/torvalds/linux/blob/master/arch/x86/kernel/process.c) 会复制保存的用户寄存器，再把子进程的返回寄存器设为 0。这两步可以简化为下面的代码。

```c
*childregs = *current_pt_regs();
childregs->ax = 0;
```

子进程第一次被调度时，从内核为它准备的返回路径进入用户态，无须复制父进程正在执行的整条内核调用栈。

可以对照[第 4 章的 Context 与 Trap Frame](../04-process/summary.md) 理解。前者解决“调度回来后，在内核里从哪里接着运行”，后者解决“回到用户态时，恢复哪些寄存器”。具体结构随内核和体系结构变化。详见 [fork(2)](https://man7.org/linux/man-pages/man2/fork.2.html)。

</details>

#### 实验观察：为什么调试时总是先看到 Child？

同一份代码，使用 VS Code + GDB 手动调试时，几次都先看到 `Child`。在 Ubuntu 终端中直接运行并通过管道统计 1,000 次，结果却反了过来。

| 第一行 | 次数 | 占比 |
| --- | ---: | ---: |
| `Parent` | 993 | 99.3% |
| `Child` | 7 | 0.7% |

**`fork()` 的返回值能区分父子进程，却不能预测哪一行先出现。** 两种顺序都允许，也没有各占 50% 的要求。这组数字只描述本次实验。

调试器可能改变执行时序，终端和管道也可能采用不同的输出缓冲方式。因此，先看到 `Child`，无法证明子进程先获得了 CPU。

[查看实验记录、时序图和 WSL 复现步骤](fork-lab.md)

<a name="wait-notes"></a>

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

![父进程阻塞、就绪、重新运行的一种可能时序](images/wait-states.svg)

<details>
<summary>展开查看这次调度中父子进程的完整执行流程</summary>

![父进程等待，子进程打印后退出，父进程被唤醒后打印](images/wait-flow.svg)

</details>

#### 3. 易错点：父进程先运行，能先打印 Parent 吗？

**父进程可以先运行，但在这个例子中只能后打印。** `wait()` 约束的是打印语句的执行顺序，父子进程谁先获得 CPU 仍由调度器决定。

[重复 1,000 次实验](fork-lab.md)时，若每次系统调用成功、子进程正常打印并退出，预期首行统计为 `1000 Child`。5.1 展示了输出顺序的**非确定性（Non-determinism）**，这里通过 `wait()` 实现了**进程同步（Process Synchronization）**。

**考题变式**　把 `wait(NULL)` 移到 `printf("Parent\n");` 后面，还能保证先看到 `Child` 吗？不能。父进程在等待之前就可能已经打印了 `Parent`。

<a name="exec-notes"></a>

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

#### 1. `execvp()` 就是 `exec()` 吗？

教材中的 **exec** 是一族接口的统称。上面调用的 `execvp(args[0], args)` 使用参数数组，在 `PATH` 中查找 `ls`。如果执行成功，原程序的代码和栈已被替换，只有失败时才会返回 `-1` 并执行后面的 `perror()`。

| 函数 | 参数形式 | 按 PATH 搜索 | 新程序的环境 |
| --- | --- | --- | --- |
| `execl()` | 逐个列出 | 否 | 继承 |
| `execlp()` | 逐个列出 | 是 | 继承 |
| `execle()` | 逐个列出 | 否 | 显式传入 |
| `execv()` | 数组 | 否 | 继承 |
| `execvp()` | 数组 | 是 | 继承 |
| `execve()` | 数组 | 否 | 显式传入 |
| `execvpe()` | 数组 | 是 | 显式传入，GNU 扩展 |

记后缀就能读懂函数名。**l** 表示 list，**v** 表示 vector，**p** 表示当文件名中没有 `/` 时搜索 `PATH`，**e** 表示显式传入环境数组。`execvpe()` 搜索时取调用者环境中的 `PATH`。详见 [exec(3)](https://man7.org/linux/man-pages/man3/exec.3.html)。

[p3 实验：为什么 `execvp(args[0], args)` 看起来传了两次 `wc`？](cpu-api-lab.md#execvp-args)

#### 2. 把 `fork()`、`execvp()` 和 `waitpid()` 串起来

| 调用 | 成功时发生了什么 | 后续执行位置 |
| --- | --- | --- |
| `fork()` | 创建新 PID | 父子进程都从调用后继续，返回值不同 |
| `execvp()` | 保留 PID，替换程序映像，建立新程序的栈等运行环境 | 转入新程序入口，原调用点不会再返回 |
| `waitpid(rc, NULL, 0)` | 等待并回收 PID 为 `rc` 的子进程 | 父进程从等待语句之后继续 |

下面模拟 Shell 执行一条前台命令。运行成功时，先看到 `ls -l` 的结果，再看到 `Parent`。

```c
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

int main(void) {
    pid_t rc = fork();
    if (rc < 0) {
        perror("fork");
        return 1;
    }
    if (rc == 0) {
        char *args[] = {"ls", "-l", NULL};
        execvp(args[0], args);
        perror("execvp");
        _exit(127);
    }
    if (waitpid(rc, NULL, 0) == -1) {
        perror("waitpid");
        return 1;
    }
    puts("Parent");
    return 0;
}
```

**考题变式**　把 `ls` 改成找不到的命令，父进程还会打印吗？会。子进程报告错误并以 127 退出，父进程仍能成功回收它。要判断命令执行结果，需用 `waitpid(rc, &status, 0)` 获取状态，先用 `WIFEXITED(status)` 判断是否正常退出，再用 `WEXITSTATUS(status)` 取退出码。

<a name="shell-notes"></a>

### 5.4 为什么 fork() 和 exec() 要分开？

这是理解 Linux Shell 的关键。

假设你在终端输入：

```bash
ls -l
```

Shell 的基本工作过程如下：

![Shell 启动前台命令，父进程等待，子进程执行 ls](images/shell.svg)

#### 1. 先看文件描述符（File Descriptor，fd）

文件描述符是进程描述符表的索引。Shell 可以先创建子进程，再在子进程里调整文件描述符、工作目录或环境变量，最后执行新程序。默认情况下，打开的描述符会跨越 `exec` 保留，设置了 `FD_CLOEXEC` 的描述符除外。见 [execve(2)](https://man7.org/linux/man-pages/man2/execve.2.html)。

| fd | `<unistd.h>` 中的宏 | `<stdio.h>` 中的流 | 常见用途 |
| --- | --- | --- | --- |
| 0 | `STDIN_FILENO` | `stdin` | 标准输入 |
| 1 | `STDOUT_FILENO` | `stdout` | 标准输出 |
| 2 | `STDERR_FILENO` | `stderr` | 标准错误 |

`stdout` 是 C 标准库的 `FILE *` 流，`fprintf(stdout, ...)` 可以格式化并缓冲数据。`STDOUT_FILENO` 是整数 1，`write()` 直接使用它，不经过 stdio 的用户态缓冲。

```c
ssize_t write(int fd, const void *buf, size_t count);
```

`fd` 决定往哪里写，`buf` 指向数据，`count` 指定请求写入的字节数。成功时返回实际写入的字节数，可能少于请求值，失败时返回 `-1`。见 [write(2)](https://man7.org/linux/man-pages/man2/write.2.html)。

假设程序 `hello` 只执行一次 `write(STDOUT_FILENO, "Hello\n", 6);`，同一份代码有三种用法。

```bash
./hello                 # 终端显示 Hello
./hello > output.txt    # 写入文件
./hello | wc -l         # wc 读到一个换行符，输出 1
```

**三次写入的 fd 都是 1，改变的是它指向的对象。** 文件、管道、终端和套接字等都可以通过文件描述符访问，这就是 I/O 抽象。

#### 2. `ls -l > output.txt` 中，右边是文件

![Shell 创建子进程，ls 的标准输出被重定向到 output.txt](images/redirect-file.svg)

子进程在 `execvp()` 前打开目标文件，再用 `dup2()` 让 fd 1 指向它。下面是替换 5.3 子进程分支的代码，另需包含 `<fcntl.h>`。运行时会创建或清空当前目录的 `output.txt`。

```c
if (rc == 0) {
    int fd = open("output.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd == -1) {
        perror("open");
        _exit(1);
    }
    if (fd != STDOUT_FILENO) {
        if (dup2(fd, STDOUT_FILENO) == -1) {
            perror("dup2");
            _exit(1);
        }
        close(fd);
    }
    char *args[] = {"ls", "-l", NULL};
    execvp(args[0], args);
    perror("execvp");
    _exit(127);
}
```

为什么能关闭原来的 `fd`？[dup2(2)](https://man7.org/linux/man-pages/man2/dup.2.html) 成功后，fd 1 已经引用了同一个打开文件描述。若 `open()` 恰好直接返回 1，就应保留它。此例只重定向标准输出，`perror()` 的消息仍走 fd 2。

#### 3. `ls -l | wc -l` 中，右边是另一条命令

![典型 Shell 分别创建 ls 和 wc，两者通过管道连接](images/pipe-processes.svg)

在这个典型实现里，`ls` 和 `wc` 是 Shell 创建的两个**兄弟进程**。管道箭头表示数据流向，不能据此判断父子关系。

1. Shell 调用 `pipe(p)`，得到读端 `p[0]` 和写端 `p[1]`。
2. 左侧子进程用 `dup2(p[1], STDOUT_FILENO)` 接好标准输出，再执行 `ls`。
3. 右侧子进程用 `dup2(p[0], STDIN_FILENO)` 接好标准输入，再执行 `wc`。
4. 两个子进程在执行新程序前关闭不再需要的原始管道描述符。Shell 启动两端后也关闭自己的两端，再等待子进程。

![ls 的标准输出经内核管道送入 wc 的标准输入](images/pipe.svg)

**为什么忘关写端，`wc` 可能一直不退出？** 管道里的数据读完后，只要还有进程持有写端，读端就不能据此认定输入结束。所有写端都关闭、缓冲数据也读完后，`read()` 才返回 0（EOF）。这属于进程间通信（IPC）。见 [pipe(7)](https://man7.org/linux/man-pages/man7/pipe.7.html)。

#### 4. `wc -l` 到底在数什么？

`wc` 是命令，`-l` 是选项，中间有空格。**它数的是换行符 `\n`**。例如下面有两段文字，却只有一个换行符。

```bash
printf 'a\nb' | wc -l     # 1
printf 'a\nb\n' | wc -l   # 2
```

因此，`ls -l | wc -l` 数的是输出中的换行符。长列表通常还有一行 `total`，文件名本身也可能包含换行符，结果不能直接当作文件数。

| 选项 | `-l` | `-w` | `-c` | `-m` | `-L`（GNU） |
| --- | --- | --- | --- | --- | --- |
| 统计对象 | 换行符 | 单词 | 字节 | 字符 | 最长行的显示宽度 |

用 C 执行 `wc -l test.txt` 时，参数数组是 `{"wc", "-l", "test.txt", NULL}`。执行管道右端的 `wc -l` 时省去文件名，从标准输入读数据。重定向符号和管道符由 Shell 解释，直接把 `"|"` 放进 `execvp()` 的参数数组不会自动创建管道。

<a name="signal-notes"></a>

### 5.5 Process Control and Users

#### 1. 谁发送信号，谁决定如何处理？

Signal（信号）是进程接收异步事件通知的一种机制。`kill(pid, sig)` 在 `pid > 0` 时向指定进程发送信号，`signal(signum, handler)` 设置当前进程收到该信号时的处理方式。

| 信号 | Linux x86-64 编号 | 默认动作或用途 |
| --- | ---: | --- |
| `SIGINT` | 2 | 终止，通常由 Ctrl+C 触发 |
| `SIGQUIT` | 3 | 终止，条件允许时生成 core dump |
| `SIGKILL` | 9 | 强制终止，不能捕获、忽略或阻塞 |
| `SIGTERM` | 15 | 请求终止，可由程序处理 |
| `SIGCHLD` | 17 | 通知父进程子进程的状态变化，默认动作是忽略 |
| `SIGCONT` | 18 | 继续已停止的进程 |
| `SIGSTOP` | 19 | 强制停止，不能捕获、忽略或阻塞 |
| `SIGTSTP` | 20 | 停止，通常由 Ctrl+Z 触发，可以捕获 |

例如，`kill(pid, SIGSTOP)` 暂停目标进程，`kill(pid, SIGCONT)` 让它继续。程序中用信号宏，终端里可用 `kill -l` 查看本机编号。部分编号随架构变化。

**权限检查**　用 `ps -ef` 可查看进程的用户和 PID。内核会检查 UID、目标用户命名空间中的 `CAP_KILL` 等条件。普通用户通常可向自己的进程发信号，root 通常有更广的权限。权限不足时可能得到 `EPERM`。详见 [kill(2)](https://man7.org/linux/man-pages/man2/kill.2.html)。

#### 2. Ctrl+C 和 Ctrl+Z 有什么区别？

启用作业控制时，终端通常把相应信号发给**前台进程组**，所以一条管道中的多个进程都可能收到信号。下图假设使用默认处理方式。

![Ctrl+Z 暂停，fg 恢复前台任务，Ctrl+C 默认终止](images/job-control.svg)

在交互式 Bash 里运行 `sleep 1000`，按 Ctrl+Z，再用 `jobs` 查看暂停的作业。输入 `fg` 把它带回前台，随后按 Ctrl+C 终止它。

| 状态 | 为什么暂时不能运行 | 如何恢复 |
| --- | --- | --- |
| Blocked（阻塞） | 等待事件，例如子进程退出或 I/O 完成 | 条件满足后被唤醒，等待调度 |
| Stopped（停止） | 收到停止信号等 | 收到 `SIGCONT` 后解除停止，若仍在等待事件，可能继续阻塞 |

#### 3. `signal(SIGINT, handler)` 为什么没写 `sig`？

```c
#include <signal.h>
#include <unistd.h>

static void handler(int sig) {
    static const char msg[] = "Signal received!\n";
    if (sig == SIGINT)
        write(STDOUT_FILENO, msg, sizeof msg - 1);
}

int main(void) {
    if (signal(SIGINT, handler) == SIG_ERR)
        return 1;
    while (1)
        sleep(1);
}
```

![signal 的两个实参分别是信号编号和处理函数的地址](images/signal-register.svg)

| 表达式 | 发生了什么 |
| --- | --- |
| `handler` | 作为实参时转换为函数指针，类型为 `void (*)(int)` |
| `handler(SIGINT)` | 现在就调用函数，由调用者传入信号编号 |
| `signal(SIGINT, handler)` | 注册回调。等到信号实际递送时，内核才安排执行处理函数并传入编号 |

`void (*)(int)` 表示指向一个接收 `int`、返回 `void` 的函数。Linux x86-64 上 `SIGINT` 的值是 2，所以这个回调收到的 `sig` 是 2。同一个回调还可以注册给其他可捕获信号，用 `sig` 区分事件。例如再注册 `signal(SIGTSTP, handler)`，按 Ctrl+Z 时同一个函数会收到 20。上面的函数只处理 `SIGINT`，因此此时不会打印，也不会按默认动作暂停。

**为什么用 `write()`？** 信号可能恰好打断了正在使用 stdio 缓冲区的代码。`write()` 有异步信号安全保证，`printf()` 没有。`sizeof msg - 1` 写出 17 个字节，包含换行符，排除字符串末尾的空字符。实际项目通常用 `sigaction()` 明确指定行为。见 [signal-safety(7)](https://man7.org/linux/man-pages/man7/signal-safety.7.html) 和 [signal(2)](https://man7.org/linux/man-pages/man2/signal.2.html)。

#### 4. 处理函数运行在哪个模式？

![SIGINT 打断原有流程，用户态处理函数执行后恢复现场](images/signal-return.svg)

1. 递送信号时，内核在用户栈（或已配置的备用信号栈）上构造 Signal Frame，保存被打断时的用户态现场。
2. 在 Linux x86-64 上，内核让 `RIP` 指向处理函数，调整 `RSP`，把信号编号放入 `RDI`。返回用户态后，处理函数就能读到 `sig`。
3. 处理函数返回后，用户态的返回代码通过 `rt_sigreturn` 请求内核恢复现场。`sleep()` 可能提前结束，程序继续下一轮循环。

**处理函数仍在原线程的用户态执行**，整个过程无须创建新进程或线程。可对照 [signal(7)](https://man7.org/linux/man-pages/man7/signal.7.html) 和 [Linux x86-64 信号递送源码](https://github.com/torvalds/linux/blob/master/arch/x86/kernel/signal_64.c)。

<details>
<summary>Ubuntu 实验：按 Ctrl+C 后没有看到 Signal received! 怎么查？</summary>

将上面的代码保存为 `sig-demo.c`，在普通 Ubuntu 终端中运行。

```bash
gcc -Wall -Wextra sig-demo.c -o sig-demo
./sig-demo
```

注册完成后按 Ctrl+C，会打印 `Signal received!` 并继续运行。GDB 可能截获 `SIGINT`，可以在 GDB 中用 `info signals SIGINT` 检查设置。要结束上面只注册了 `SIGINT` 的示例，按 Ctrl+Z 后用 `jobs` 确认作业号。例如仅当作业 1 确实是该示例时，执行 `kill -TERM %1` 后再用 `bg %1` 让它继续处理终止信号。

</details>

<a name="man-notes"></a>

### 5.6 Useful Tools

介绍常见的 Linux 进程管理命令。

| 命令 | 用途 |
|--------|--------|
| `ps` | 查看进程 |
| `top` | 实时查看进程及资源占用 |
| `kill` | 发送信号 |
| `killall` | 按名称向进程发送信号 |
| `man` | 查看使用手册 |

#### 1. `man 2` 和 `man 3` 都是查手册吗？

是。`man [章节号] 名称` 只打开说明页。输入 `man 2 fork` 不会创建进程，输入 `man 2 kill` 也不会发送信号。手册里的 `fork(2)` 就表示第 2 节的 `fork` 条目。

| 章节 | 查询内容 | 例子 |
| --- | --- | --- |
| 1 | 用户命令 | `man 1 ls`、`man 1 printf`、`man 1 kill` |
| 2 | Linux 系统调用接口 | `man 2 fork`、`man 2 wait`、`man 2 execve`、`man 2 kill` |
| 2 | 文件与管道接口 | `man 2 open`、`man 2 read`、`man 2 write`、`man 2 pipe`、`man 2 dup2` |
| 3 | 库函数 | `man 3 printf`、`man 3 strlen`、`man 3 execvp`、`man 3 malloc` |
| 7 | 机制与概念 | `man 7 signal`、`man 7 pipe` |

如果 Ubuntu 上找不到开发手册，可检查是否已安装 `man-db`、`manpages` 和 `manpages-dev`。查 `signal()` 的 Linux 接口用 `man 2 signal`，查信号递送、屏蔽与默认动作则用 `man 7 signal`。

#### 2. 库函数什么时候进入内核？

![printf 在需要输出时可通过 write 进入内核，strlen 可以直接在用户态计算](images/man-layers.svg)

- `strlen()` 可以在用户态完成长度计算。`printf()` 在用户态格式化并缓冲数据，实际输出时通常经由 `write()` 进入内核。一次 `printf()` 不一定对应一次 `write()`。
- `execvp(3)` 负责按需搜索 `PATH`，再通过 `execve(2)` 请求内核替换程序映像。
- **手册按公开接口分类。** C 程序调用的 `fork()` 通常经过 glibc 封装。Linux 上的 glibc 可以用 `clone()` 实现它，查阅入口仍是 [fork(2)](https://man7.org/linux/man-pages/man2/fork.2.html)。

#### 3. 同名条目怎么找？

`man 1 printf` 查命令，`man 3 printf` 查 C 函数。Linux 通常提供 `fork(2)`，不一定另有 `fork(3)`。安装 POSIX 手册后还可能有 `fork(3p)`。

```bash
whatis fork       # 列出已索引的同名条目
man -f fork       # 同类简短查询
man -a fork       # 依次打开本机所有匹配页
```

先看 **SYNOPSIS** 找头文件和声明，再看 **RETURN VALUE** 和 **ERRORS**，需要例子时查 **EXAMPLES**。使用常见的 `less` 分页器时，空格翻页，`b` 回上一页，`/关键词` 搜索，`n` 查下一处，`q` 退出。参见 [man(1)](https://man7.org/linux/man-pages/man1/man.1.html)。

### 5.7 本章总结

用 `ls -l | wc -l` 把本章串起来。Shell 用 `pipe()` 建立通道，用 `fork()` 创建子进程，用 `dup2()` 接好标准输入输出，再由子进程调用 `execvp()` 运行各自的命令。Shell 关闭自己持有的管道端，用 `waitpid()` 回收子进程。在前台运行期间，终端还可以向这一组进程发送信号。

**考前读代码时先问三件事**：现在是哪一个进程？它的 fd 0、1、2 分别指向什么？哪些操作之间有明确的先后顺序？

**实验自测**　[为什么 `assert(wc >= 0)` 通过，子进程仍可能执行失败？](cpu-api-lab.md#p4)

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
- [ ] 能画出父子进程各自的描述符表，解释关闭一个 fd 对另一进程的影响
- [ ] 能区分 `execvp()` 与 `execve()`，解释成功时为何不返回
- [ ] 能解释管道写端未全部关闭时，读端为什么可能一直等待
- [ ] 理解 Signal 和进程控制
- [ ] 能说明 `handler` 和 `handler(SIGINT)` 的区别，以及谁提供 `sig`
- [ ] 能区分 Blocked 与 Stopped、`stdout` 与 `STDOUT_FILENO`
- [ ] 能区分 `man 1`、`man 2`、`man 3` 和 `man 7`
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
| `dup2()` | ★★★★★ |
| `read()` / `write()` | ★★★★★ |
| `execve()` | ★★★★★ |
| `signal()` / `sigaction()` | ★★★★ |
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

下一章：[Chapter 6 — Limited Direct Execution（受限直接执行）](../06-limited-direct-execution/summary.md)，将正式进入用户态、内核态、Trap、System Call、Context Switch 等核心机制。

---

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-api.pdf) · [返回目录](../../README.md)
