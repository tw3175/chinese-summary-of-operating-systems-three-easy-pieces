# 第 5 章实验 · `fork()` 之后谁先打印？

[返回第 5 章](summary.md) · [笔记目录](../../README.md)

> **问题**　调试时连续看到 `Child → Parent`，能否据此判断 Linux 总让子进程先运行？

## 一、同一份代码，两组观察

使用 [5.1 的 C 程序](summary.md) 时，父子进程各打印一行。父进程没有调用 `wait()`。

| 运行方式 | 观察到的第一行 | 样本量 |
| --- | --- | --- |
| VS Code + GDB，输出到终端 | 手动调试时每次都先看到 `Child` | 未记录具体次数 |
| Ubuntu 直接运行，管道统计 | `Parent` 993 次（99.3%），`Child` 7 次（0.7%） | 1,000 次 |

**只要看到一次 `Parent` 在前，就能排除“子进程总是先打印”的说法。** 同理，7 次 `Child` 在前也排除了“父进程总是先打印”。

![fork() 的两条返回路径与操作系统调度器](images/fork-scheduling.svg)

`rc` 是示例里接收返回值的变量名，常写作 return code 的缩写。父进程拿到子进程的 PID，子进程拿到 0。两个进程都从 `fork()` 返回处继续执行，多核机器上还可能并行执行。

## 二、为什么调试时可能看到不同的顺序？

把三个时刻分开看。进程先获得 CPU，执行到 `printf()`，再把缓冲区中的数据写出去。进程可能在这些步骤之间被抢占，先运行的进程未必先输出。

![一种可能的时序，直接运行时父进程先输出，调试时子进程先输出](images/fork-gdb.svg)

上图只展示一种可能的时序。两组实验同时改变了两个条件。

- **调试器**　在 Linux 上，GDB 默认跟踪父进程并放开子进程。处理 `fork` 事件可能改变父子进程的相对进度。这种观察手段影响运行行为的现象称为 **Probe Effect（探测效应）**。[GDB 手册](https://sourceware.org/gdb/current/onlinedocs/gdb.html/Forks.html)
- **输出目的地**　标准输出连接终端时通常按行缓冲，连接管道时通常按块缓冲。程序从 `main()` 正常返回时会刷新缓冲区。[Linux 标准 I/O 缓冲说明](https://man7.org/linux/man-pages/man3/setbuf.3.html)

因此，这组数据还不能说明差异完全由 GDB 导致。要单独观察调试器的影响，可以让同一个可执行文件在两组中都输出到终端，保持输入一致，不设额外断点，分别记录相同次数的结果。

在 GDB 命令行查看当前设置：

```gdb
show follow-fork-mode
show detach-on-fork
```

## 三、复现与对照

把 [第 5 章](summary.md) 的 5.1 和 5.2 两段代码分别保存为 `fork.c` 和 `wait.c`，在 Ubuntu 终端中编译。

```bash
gcc -Wall -Wextra -g fork.c -o fork
gcc -Wall -Wextra -g wait.c -o wait
```

原实验把每次的输出交给 `head -n 1`。下面的版本用 `awk` 读完两行，只统计第一行，避免读端提前关闭。若输出不完整，会单独计入 `INVALID`。

```bash
for name in fork wait; do
    echo "$name"
    for i in $(seq 1 1000); do
        "./$name" | awk '
            NR == 1 { first = $0 }
            NR == 2 { second = $0 }
            END {
                pair = first " " second
                if (NR == 2 && (pair == "Parent Child" || pair == "Child Parent"))
                    print first
                else
                    print "INVALID"
            }'
    done | sort | uniq -c
done
```

### 加上 `wait(NULL)`，改变了什么？

![父进程先调用 wait，子进程退出后父进程才打印](images/wait-timeline.svg)

图中，父进程先进入 `wait(NULL)`，子进程随后打印并退出。若子进程早已退出，父进程可以直接回收它。两种情况下，只要这个唯一的子进程正常打印并退出，且等待成功，父进程都会在子进程退出后才执行打印语句。

| 程序 | 正常情况下可能的第一行 | 应检查的结论 |
| --- | --- | --- |
| 5.1 · `fork` | `Parent` 或 `Child` | 不要求复现 993∶7，也不要求两种结果都出现 |
| 5.2 · `wait` | `Child` | 父进程的打印位于等待成功之后 |

**考前自测**　如果父进程有多个子进程，如何只等目标子进程？用父进程从 `fork()` 得到的正 PID 调用 `waitpid(rc, NULL, 0)`，并检查返回值是否等于 `rc`。[fork(2)](https://man7.org/linux/man-pages/man2/fork.2.html) · [wait(2)](https://man7.org/linux/man-pages/man2/wait.2.html)

## 四、Windows 上的实验环境

| 现象 | 检查方法 |
| --- | --- |
| 已包含 `<unistd.h>`，仍提示 `fork was not declared` | 检查编译命令。Windows 原生 MinGW 工具链不提供本例所需的 POSIX `fork()`。在 WSL 的 Ubuntu 中使用 `gcc` 编译。 |
| WSL 提示没有已安装的发行版 | 在 PowerShell 中运行 `wsl -l -v`。如确实没有 Ubuntu，可用管理员 PowerShell 执行 `wsl --install -d Ubuntu`，按提示完成设置。 |
| Ubuntu 终端缺少编译或调试工具 | 执行 `sudo apt update` 和 `sudo apt install build-essential gdb`，再用 `which gcc gdb` 检查路径。 |
| VS Code 仍寻找 `g++.exe build active file` | 用 WSL 扩展打开 Ubuntu 工作区，在 WSL 端安装 C/C++ 扩展。备份原配置后，核对下表中的字段。 |

| 配置文件 | 字段 | Linux C 示例 |
| --- | --- | --- |
| `tasks.json` | `label` | `Linux GCC Build` |
| `tasks.json` | `command` | `/usr/bin/gcc` |
| `tasks.json` | `args` | `["-g", "${file}", "-o", "${fileDirname}/${fileBasenameNoExtension}"]` |
| `launch.json` | `preLaunchTask` | `Linux GCC Build`，与上面的任务名完全一致 |
| `launch.json` | `program` | `${fileDirname}/${fileBasenameNoExtension}` |
| `launch.json` | `miDebuggerPath` | `/usr/bin/gdb` |

[微软 WSL 安装说明](https://learn.microsoft.com/en-us/windows/wsl/install) · [VS Code 的 WSL 编译与调试配置](https://code.visualstudio.com/docs/cpp/config-wsl)
