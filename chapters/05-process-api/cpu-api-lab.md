# 第 5 章实验 · 从 `p1.c` 到 `p4.c`

[第 5 章正文](summary.md) · [上一个实验：谁先打印？](fork-lab.md) · [教材源码与 Makefile](https://github.com/remzi-arpacidusseau/ostep-code/tree/master/cpu-api)

读这四段代码时，始终追踪三个问题。**现在有几个进程？每个 PID 对应哪个程序？每个进程的 fd 1 指向哪里？** 先在纸上写出预测，再运行验证。

| 源码 | 这一版的关键变化 | 运行前先猜 |
| --- | --- | --- |
| [p1.c](https://github.com/remzi-arpacidusseau/ostep-code/blob/master/cpu-api/p1.c) | `fork()` 创建子进程 | 父子进程谁先打印？ |
| [p2.c](https://github.com/remzi-arpacidusseau/ostep-code/blob/master/cpu-api/p2.c) | 子进程 `sleep(1)`，父进程 `wait(NULL)` | 谁保证了输出顺序？ |
| [p3.c](https://github.com/remzi-arpacidusseau/ostep-code/blob/master/cpu-api/p3.c) | 子进程执行 `execvp()` | `wc` 是第三个进程吗？ |
| [p4.c](https://github.com/remzi-arpacidusseau/ostep-code/blob/master/cpu-api/p4.c) | 在 `execvp()` 前调整 fd 1 | 为什么终端没有统计结果？ |

## 一、在 Ubuntu 中运行

已经克隆过教材仓库，可以直接进入 `cpu-api`。首次使用时，在 WSL 的 Ubuntu 终端执行下面几行。

```bash
mkdir -p ~/projects/operating-systems
cd ~/projects/operating-systems
git clone https://github.com/remzi-arpacidusseau/ostep-code.git
```

在源码目录中运行，保证 `wc` 能通过相对路径找到 `p3.c` 和 `p4.c`。下方的 `./p4` 会创建或清空当前目录的 `p4.output`。

```bash
cd ~/projects/operating-systems/ostep-code/cpu-api
code .          # 可选，用 VS Code 的 WSL 窗口打开
make
./p1
./p2
./p3
./p4
cat p4.output
```

[Makefile](https://github.com/remzi-arpacidusseau/ostep-code/blob/master/cpu-api/Makefile) 的默认目标会编译四个程序。修改单个示例后可用 `make p3` 等命令重新编译。`make clean` 清除四个可执行文件，保留 `p4.output`。建议在副本中做变式实验，之后在干净的教材仓库里用 `git pull --ff-only` 更新。

<a name="p1"></a>

## 二、p1 · 一次调用，两条返回路径

终端中一次可能的输出如下。PID 每次运行都可能变化。

```text
hello world (pid:180703)
hello, I am parent of 180704 (pid:180703)
hello, I am child (pid:180704)
```

- 第一行发生在 `fork()` 前。此时只有原进程，PID 为 180703。
- 父进程的 `getpid()` 仍返回 180703，`fork()` 返回 180704。子进程的 `getpid()` 返回 180704，`fork()` 返回 0。
- 父子进程都从调用后继续，后两行可以交换。参见[之前的 1,000 次实验](fork-lab.md)。

### 为什么 `./p1 | cat` 可能出现两行 hello world？

试着分别运行 `./p1` 和 `./p1 | cat`。第二种情况下观察到两行相同的开场白，而且里面都是**父进程的 PID**。

1. 标准输出连到终端时通常按行缓冲，第一行的换行符使缓冲区在 `fork()` 前刷新。
2. 连到管道时通常采用全缓冲，第一行可能还留在进程的用户态缓冲区中。此时 `fork()` 让父子进程各自得到一份已经格式化好的文本。
3. 两个进程都从 `main()` 正常返回，各自刷新自己的缓冲区。虽然第一条 `printf()` 只执行一次，文本却被写出了两次。

**验证**　在 `fork()` 前加一行 `fflush(stdout);`，重新编译后再接管道。本次 Ubuntu 对照实验中，开场白从两行变为一行。详见 [setbuf(3)](https://man7.org/linux/man-pages/man3/setbuf.3.html)。

<details>
<summary>考题变式：连续三次无条件 fork()，最后一条打印执行几次？</summary>

假设每次调用都成功，所有进程都继续往下执行，进程数依次为 1 → 2 → 4 → 8。最后的打印语句执行 8 次，共新建 7 个进程。一般地，连续 n 次后有 2ⁿ 个进程。遇到条件分支、提前退出或成功的 `exec`，应逐条画出执行路径。

</details>

<a name="p2"></a>

## 三、p2 · 谁在休眠，谁在等待？

![父进程在 wait 处阻塞，子进程打印后休眠一秒再退出](images/p2-wait.svg)

子进程先打印，再 `sleep(1)`，最后退出。父进程即使先拿到 CPU，也可能先在 `wait(NULL)` 处阻塞。若子进程已结束，父进程可以直接回收它。

| 父进程中的表达式 | 本次运行的值 | 含义 |
| --- | ---: | --- |
| `getpid()` | 180706 | 当前父进程的 PID |
| `rc = fork()` | 180707 | 新建子进程的 PID |
| `wc = wait(NULL)` | 180707 | 被回收的子进程 PID |

只有一个子进程且两次调用成功，所以父进程中 **`rc == wc`**。`NULL` 表示不接收终止状态，返回值仍是 PID。若有多个子进程，`wait(NULL)` 可以回收其中任意一个已结束的子进程。

`rc` 常用作 return code 的缩写。作者未说明变量 `wc` 的全称，读作 `wait_result` 即可。它和下一节的 Linux 命令 `wc`（Word Count）没有关系。

**对照实验**　只删掉 `sleep(1)`，父进程仍须等子进程结束。反过来，只删掉等待、保留休眠，父进程就可能抢先打印。修改时记得一并去掉最后一条 `printf()` 中的 `wc` 和对应格式符。

<a name="p3"></a>

## 四、p3 · 为什么出现了 32、123、966？

这是在 Ubuntu 终端实际得到的一次输出。

```text
hello world (pid:184631)
hello, I am child (pid:184632)
 32 123 966 p3.c
hello, I am parent of 184632 (wc:184632) (pid:184631)
```

### 1. 从参数数组还原命令

```c
char *myargs[3];
myargs[0] = strdup("wc");
myargs[1] = strdup("p3.c");
myargs[2] = NULL;
execvp(myargs[0], myargs);
```

`myargs` 是三个字符指针组成的数组。[strdup(3)](https://man7.org/linux/man-pages/man3/strdup.3.html) 分配内存并复制字符串。`NULL` 标记数组结束，不会作为第三个字符串传给命令。`execvp` 中的 **v** 指参数向量，**p** 表示此处要在 `PATH` 中查找 `wc`。

| 直接运行 | 实测数字 | [wc(1)](https://man7.org/linux/man-pages/man1/wc.1.html) 统计的对象 |
| --- | ---: | --- |
| `wc -l p3.c` | 32 | 换行符 |
| `wc -w p3.c` | 123 | 由空白分隔的单词，不按 C 语言语法分词 |
| `wc -c p3.c` | 966 | 字节 |

直接运行 `wc p3.c` 就能同时看到这三列。统计对象是磁盘上的源文件，修改注释、空格或换行方式都可能改变数字。

<a name="execvp-args"></a>

#### 为什么 `execvp(args[0], args)` 看起来传了两次 `wc`？

教材把数组叫作 `myargs`。改用短名称 `args`，并省去这个例子中不必使用的 `strdup()`，就能看清两个实参的分工。

```c
char *args[] = {"wc", "p3.c", NULL};
execvp(args[0], args);
```

| 实参 | 传入的内容 | 用途 |
| --- | --- | --- |
| `args[0]` | 指向字符串 `"wc"` 的指针 | 指定要运行的文件。这里没有斜杠，`execvp` 会搜索 `PATH` |
| `args` | 指向数组首元素的指针，指向整组参数的开头 | 为新程序提供 `argv`，其中也包含程序名 |

**数组中只写了一次 `"wc"`。** 第一个实参用于找程序，第二个实参从数组开头传递整组参数。新程序收到的是 `wc p3.c`，不会多出一个要统计的文件 `wc`。

```text
execvp(args[0], args)
       │        └──► argv[0] = "wc"     程序名
       │             argv[1] = "p3.c"   输入文件
       │             argv[2] = NULL     结束标记
       └───────────► 在 PATH 中查找 wc
```

**`argv[0]` 会被读取吗？** 可以。按 Unix 惯例，程序通常从下标 1 开始解析选项和操作数，但可以读取下标 0 来显示帮助、报告错误，甚至像 BusyBox 那样根据调用名选择功能。

| 命令 | argc | argv[0] | argv[1] | argv[2] | argv[3] |
| --- | ---: | --- | --- | --- | --- |
| `wc p3.c` | 2 | `"wc"` | `"p3.c"` | `NULL` | — |
| `wc -l p3.c` | 3 | `"wc"` | `"-l"` | `"p3.c"` | `NULL` |

`argc` 包含程序名，不计末尾的空指针。`argv[argc]` 是 `NULL`，字符串 `"NULL"` 则是一个真实参数。

**反例**　下面仍然执行 `wc`，但新程序看到的 `argv[0]` 是 `"hello"`。两者可以不同，通常让它们一致更清楚。参见 [exec(3)](https://man7.org/linux/man-pages/man3/exec.3.html)。

```c
char *args[] = {"hello", "p3.c", NULL};
execvp("wc", args);
```

### 2. 从 PID 追踪同一个子进程

![父进程 184631 等待，子进程 184632 从 p3 切换到 wc 并输出统计结果](images/p3-pid.svg)

**进程始终是 PID 184632，执行的程序从 `p3` 变成了 `wc`。** 这个例子里，父进程仍是 184631，工作目录和默认继承的文件描述符保持不变。子进程原来的代码、数据、堆和栈由新程序映像替换。

最后一行的 `parent of 184632` 来自 `rc`，`wc:184632` 来自 `wait(NULL)`，`pid:184631` 来自父进程自己的 `getpid()`。这里没有第三个进程。

<details>
<summary>看图对比：fork 创建进程，execvp 替换程序，wait 回收进程</summary>

下图用 100 和 101 作为示例 PID。先看进程数量，再看同一 PID 上的程序名。

![fork 使运行 p3 的进程从一个变为两个](images/p3-fork.svg)

![execvp 前后 PID 都是 101，程序从 p3 变为 wc](images/p3-exec.svg)

父进程先进入等待时，完整时序如下。

![p3 从启动到子进程执行 wc、父进程继续打印的完整时序](images/p3-flow.svg)

</details>

### 3. 哪一种失败会执行 `execvp()` 后面的打印？

| 修改 | 发生了什么 | 原程序中紧跟 `execvp()` 的打印 |
| --- | --- | --- |
| 把 `"wc"` 改成找不到的命令 | `execvp()` 返回 -1，仍在运行 `p3` | 执行 |
| 保留 `"wc"`，把 `"p3.c"` 改成不存在的文件名 | `execvp()` 成功，随后 `wc` 打开输入文件失败 | 不执行 |

教材用一条打印语句展示失败路径。实际编程时，子进程通常在此用 `perror("execvp");` 报错，再调用 `_exit(127);`，避免把执行失败误报为成功。

<a name="p4"></a>

## 五、p4 · 为什么终端没有输出？

```bash
./p4
cat p4.output
wc p4.c
```

在这份官方源码上，后两条命令都显示 `34 114 884 p4.c`。第一条命令的效果相当于 `wc p4.c > p4.output`。检查时应比较本机后两条命令的结果，无须背数字。

| p3 · 输出到终端 | p4 · 输出到文件 |
| --- | --- |
| ![wc 通过标准输出写到终端](images/p3-terminal.svg) | ![wc 通过标准输出写到 p4.output](images/p4-output.svg) |

### 1. 为什么没有接收 `open()` 的返回值？

```c
close(STDOUT_FILENO);
open("./p4.output", O_CREAT | O_WRONLY | O_TRUNC, S_IRWXU);
```

[open(2)](https://man7.org/linux/man-pages/man2/open.2.html) 成功时分配编号最小的空闲描述符。本例假设 0、1、2 原本都已打开，子进程成功关闭 1，期间没有别的操作占用它。

| 子进程中的描述符 | 初始状态 | `close(1)` 后 | `open()` 成功后 | `execvp()` 成功后 |
| --- | --- | --- | --- | --- |
| 0 · 标准输入 | 终端 | 终端 | 终端 | 终端 |
| **1 · 标准输出** | **终端** | **空闲** | **p4.output** | **p4.output** |
| 2 · 标准错误 | 终端 | 终端 | 终端 | 终端 |
| 当前程序 | p4 | p4 | p4 | wc |

`STDOUT_FILENO` 是标准输出的约定编号 1。子进程修改自己的描述符表，父进程的 fd 1 仍然指向终端。[execve(2)](https://man7.org/linux/man-pages/man2/execve.2.html) 默认保留已打开的描述符，设置了 close-on-exec 的除外。于是 `wc` 照常向 1 写数据，结果就进入了文件。

| 参数 | 在本例中的作用 |
| --- | --- |
| `O_CREAT` | 若文件不存在则创建 |
| `O_WRONLY` | 以只写方式打开 |
| `O_TRUNC` | 若普通文件已存在且可写，将长度截为 0 |
| `S_IRWXU` | 创建时请求所有者读、写、执行权限，即八进制 0700，通常受 umask 影响。普通文本输出一般无须执行权限 |

**试着删掉 `close(1)`。** 若 0、1、2 都已占用，`open()` 会取得其他空闲编号。文件仍可能被创建或清空，但统计结果会出现在终端。先 `open()` 再 `close(1)` 也不会自动重排已有的描述符。

教材利用了最小空闲编号这条规则。实际写程序时要检查返回值，再用 [5.4 的 `dup2()` 方法](summary.md#shell-notes) 明确指定 fd 1。这样即使 fd 0 原本空闲，也能正确重定向。

### 2. `assert(wc >= 0)` 究竟检查了什么？

```c
int wc = wait(NULL);
assert(wc >= 0);
```

第一行等待并回收子进程。成功时返回正 PID，失败时返回 -1。第二行用 `<assert.h>` 中的断言检查刚才的返回值。启用断言时，条件为假会报告错误并调用 `abort()`。

![wait 返回值非负则继续，断言失败时调用 abort](images/p4-assert.svg)

**反例：让统计命令失败，断言照样通过。** 在 `p4.c` 的副本里保留 `"wc"`，只把输入文件名改成不存在的文件。Ubuntu 实测结果如下。

| 观察点 | 结果 | 原因 |
| --- | --- | --- |
| 终端 | 出现文件不存在的错误 | fd 2 仍然连接终端 |
| `p4.output` | 空文件 | fd 1 已重定向，`wc` 没有写出正常统计结果 |
| 父进程的断言 | 通过 | 子进程已被成功回收 |
| 改用 `wait(&status)` 检查 | `WIFEXITED(status)` 为真，退出码为 1 | 子进程正常走到退出路径，但报告任务失败 |

要区分这几种情况，把父进程里的等待和断言换成下面的代码。

```c
int status;
pid_t waited = wait(&status);
if (waited == -1) {
    perror("wait");
    return 1;
}
if (WIFEXITED(status)) {
    printf("exit code = %d\n", WEXITSTATUS(status));
} else if (WIFSIGNALED(status)) {
    printf("signal = %d\n", WTERMSIG(status));
}
```

- **是否成功回收？** 检查 `wait()` 的返回值。
- **怎样结束？** 用 `WIFEXITED` 判断是否正常退出，或用 `WIFSIGNALED` 判断是否因信号终止。
- **任务成功了吗？** 确认正常退出后再读 `WEXITSTATUS`。对 `wc` 而言，0 表示成功，非零表示失败。

**考试变式**　能把两行合成 `assert(wait(NULL) >= 0);` 吗？不建议。在包含 `<assert.h>` 时若已定义 `NDEBUG`，断言表达式不会求值，连等待操作也会被跳过。原版把 `wait()` 单独写一行，即使关闭断言也仍然会等待。参见 [assert(3)](https://man7.org/linux/man-pages/man3/assert.3.html) 和 [wait(2)](https://man7.org/linux/man-pages/man2/wait.2.html)。

## 六、12 项实验自测

### p1 · 创建

- [ ] 记录父进程和子进程各自的 PID。
- [ ] 解释为什么父进程得到正数、子进程得到 0。
- [ ] 多次运行，区分允许的输出顺序和实际观察到的顺序。

### p2 · 同步

- [ ] 比较 p1 和 p2 中父子进程的打印顺序。
- [ ] 区分 `rc`、`wc`、`getpid()` 和退出状态。
- [ ] 分别移除 `sleep(1)` 和 `wait(NULL)`，说明哪一处影响顺序保证。

### p3 · 程序替换

- [ ] 用 `wc -l`、`wc -w`、`wc -c` 逐列核对结果。
- [ ] 分别试一次命令不存在和输入文件不存在，预测哪次会执行后面的打印。
- [ ] 把命令改成 `ls -l`，说明参数数组和 PID 各有什么变化。

### p4 · 重定向

- [ ] 对比 `cat p4.output` 和 `wc p4.c`。
- [ ] 画出 `close()`、`open()`、`execvp()` 前后 fd 1 的指向。
- [ ] 让 `wc` 返回非零退出码，解释为什么父进程的断言仍可通过。

[返回第 5 章](summary.md) · [返回仓库目录](../../README.md)
